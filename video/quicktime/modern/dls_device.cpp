/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 */

#include "video/quicktime/modern/dls_device.h"

namespace QuickTimeModern {

enum {
	kStatusNoteOff = 0x80,
	kStatusNoteOn = 0x90,
	kStatusControlChange = 0xB0,
	kStatusProgramChange = 0xC0,
	kStatusChannelPressure = 0xD0,
	kStatusPitchBend = 0xE0
};

DLSMusicDevice::DLSMusicDevice(DLSCollection *collection) : _collection(collection), _sampleRate(22050.0f), _effectsEnabled(true),
		_effectFactory(nullptr), _queueEvents(false), _widePitchBendRange(false), _outputLevelMode(2), _initialized(false),
		_masterControl0(0.0), _masterControl1(0.0) {
}

DLSMusicDevice::~DLSMusicDevice() {
	// The voices go first: they give their channels back to the pool
	_voiceManager.reset();
	_channelPool.reset();
}

void DLSMusicDevice::setSampleRate(float rate) {
	_sampleRate = rate;

	if (_voiceManager)
		_voiceManager->setEffectRate(rate);
}

bool DLSMusicDevice::initialize() {
	if (!_collection || !_collection->isValid())
		return false;

	DLSEffectProcessor *effect = nullptr;

	if (_effectsEnabled && _effectFactory)
		effect = _effectFactory(_sampleRate);

	_voiceManager.reset(new DLSVoiceManager(this, effect));
	_channelPool.reset(new DLSChannelPool(this));
	_initialized = true;
	return true;
}

void DLSMusicDevice::handleMIDIEvent(uint8 status, uint8 channel, int32 data1, int32 data2, int32 frameOffset) {
	if (!_initialized)
		return;

	switch (status) {
	case kStatusNoteOff:
		noteOff(channel, data1, data2, frameOffset);
		break;
	case kStatusNoteOn:
		if ((uint8)data2)
			noteOn(channel, data1, data2, frameOffset);
		else
			noteOff(channel, data1, 0, frameOffset);

		break;
	case kStatusControlChange:
		controlChange(channel, (uint8)data1, (uint8)data2, frameOffset);
		break;
	case kStatusProgramChange:
		programChange(channel, data1);
		break;
	case kStatusChannelPressure:
		channelPressure(channel, (uint8)data1, frameOffset);
		break;
	case kStatusPitchBend:
		pitchBend(channel, (uint8)data1, (uint8)data2, frameOffset);
		break;
	default:
		break;
	}
}

void DLSMusicDevice::noteOn(int32 channel, int32 key, int32 velocity, int32 frameOffset) {
	if (_initialized)
		_voiceManager->noteOnForPart((uint8)channel, (uint8)key, (uint8)velocity, frameOffset);
}

void DLSMusicDevice::noteOff(int32 channel, int32 key, int32 velocity, int32 frameOffset) {
	if (_initialized)
		_voiceManager->noteOffForPart((uint8)channel, (uint8)key, frameOffset);
}

void DLSMusicDevice::pitchBend(int32 channel, uint8 lsb, uint8 msb, int32 frameOffset) {
	if (_initialized)
		sendController(channel, kStatusPitchBend, (float)(uint16)((msb << 7) | lsb), frameOffset);
}

void DLSMusicDevice::channelPressure(int32 channel, uint8 pressure, int32 frameOffset) {
	if (_initialized)
		sendController(channel, kStatusChannelPressure, (float)pressure, frameOffset);
}

void DLSMusicDevice::controlChange(int32 channel, uint8 controller, uint8 value, int32 frameOffset) {
	if (_initialized)
		sendController(channel, controller, (float)value, frameOffset);
}

void DLSMusicDevice::programChange(int32 channel, int32 program) {
	if (!_initialized)
		return;

	DLSChannelState *state = _channelPool->channelState((uint32)channel);

	if (state)
		state->setProgram((uint8)program);
}

// Events beyond 128 are dropped
void DLSMusicDevice::queueEvent(uint32 patch) {
	if (!_initialized)
		return;

	if (_queueEvents) {
		if (_queuedEvents.size() < kQueuedEventLimit)
			_queuedEvents.push_back(patch);
	} else {
		playEvent(patch);
	}
}

// The bank 0 is tried when the bank has no such instrument
void DLSMusicDevice::playEvent(uint32 patch) {
	if (!_initialized || !_collection)
		return;

	uint32 program = patch & 0x7F;
	const DLSInstrument *instrument = _collection->findInstrument(program, patch >> 7);

	if (!instrument)
		instrument = _collection->findInstrument(program, program >> 7);

	if (instrument)
		_collection->prepare(*instrument);
}

void DLSMusicDevice::playQueuedEvents() {
	if (!_initialized)
		return;

	Common::Array<uint32> events;

	events.swap(_queuedEvents);

	for (uint i = 0; i < events.size(); i++)
		playEvent(events[i]);
}

// The waves stay in memory: the collection has no use count for them
void DLSMusicDevice::releaseEvent(uint32 patch) {
}

void DLSMusicDevice::startNote(uint32 patch, int32 part, int32 frameOffset, const DLSNoteEvent &note) {
	if (_initialized)
		_voiceManager->handleNoteEvent(patch, part, frameOffset, note);
}

void DLSMusicDevice::stopNote(int32 part, int32 key, int32 frameOffset) {
	if (_initialized)
		_voiceManager->noteOff(part, key, frameOffset);
}

void DLSMusicDevice::setMasterController(uint16 controller, float value) {
	if (_initialized)
		_voiceManager->setMasterController(controller, value);
}

void DLSMusicDevice::getMasterController(uint16 controller, float *value) const {
	if (!_initialized)
		return;

	if (controller == 0)
		*value = (float)_masterControl0;
	else if (controller == 1)
		*value = (float)_masterControl1;
	else
		*value = 0.0f;
}

void DLSMusicDevice::sendController(int32 channel, int32 controller, float value, int32 frameOffset) {
	if (_initialized)
		_voiceManager->handleController(channel, (uint16)controller, value, frameOffset);
}

void DLSMusicDevice::allSoundOff() {
	if (_initialized)
		_voiceManager->allSoundOff();
}

void DLSMusicDevice::resetChannel(int32 channel) {
	if (!_initialized)
		return;

	_voiceManager->allSoundOffChannel(channel);

	DLSChannelState *state = _channelPool->channelState((uint32)channel);

	if (state)
		state->resetControllers();
}

void DLSMusicDevice::setChannelBus(uint32 channel, uint16 bus) {
	if (_voiceManager)
		_voiceManager->setChannelBus(channel, bus);
}

void DLSMusicDevice::reduceVoices(const float *limits) {
	if (_voiceManager)
		_voiceManager->reduceVoices(limits);
}

void DLSMusicDevice::setChannelProgram(uint32 channel, uint8 program, int16 bank) {
	if (_collection)
		_collection->setPartProgram(channel, program, bank);
}

const float *DLSMusicDevice::render(int32 stamp, int32 frameCount, uint16 bus) {
	if (!_initialized)
		return nullptr;

	return _voiceManager->render(stamp, frameCount, bus);
}

} // End of namespace QuickTimeModern
