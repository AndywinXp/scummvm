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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/modern/dls_device.h"

#include "video/quicktime/modern/dls_voice_manager.h"
#include "video/quicktime/modern/dls_voice_math.h"

namespace QuickTimeModern {

DLSVoiceManager::DLSVoiceManager(DLSMusicDevice *owner, DLSEffectProcessor *effect) : _owner(owner), _effect(effect), _noteCount(0),
		_activeVoiceCount(0), _lastStamp(-1), _timeOffset(0), _countBlocksOnce(false) {
	_voices.resize(kVoiceCount);
	_bufferA.resize(kMaxRenderFrames * 2);
	_bufferB.resize(kMaxRenderFrames * 2);

	// Without the effect of its own the device sends every channel to the dry output
	const uint16 bus = owner->effectsEnabled() ? 0 : 1;

	for (int i = 0; i < kChannelTableSize; i++)
		_channelTable[i] = bus;
}

void DLSVoiceManager::setEffectRate(float rate) {
	if (_effect)
		_effect->setSampleRate(rate);
}

void DLSVoiceManager::allSoundOffChannel(int32 channel) {
	for (int i = 0; i < kVoiceCount; i++) {
		if ((uint8)_voices[i].channel == channel)
			_voices[i].allSoundOff();
	}
}

void DLSVoiceManager::allSoundOff() {
	for (int i = 0; i < kVoiceCount; i++)
		_voices[i].allSoundOff();
}

void DLSVoiceManager::allNotesOffChannel(int32 channel) {
	for (int i = 0; i < kVoiceCount; i++) {
		if ((int32)(uint8)_voices[i].channel == channel)
			_voices[i].release(0);
	}
}

DLSVoice *DLSVoiceManager::findFreeVoice() {
	for (int i = 0; i < kVoiceCount; i++) {
		if (!_voices[i].isActive())
			return &_voices[i];
	}

	return nullptr;
}

void DLSVoiceManager::handleNoteEvent(uint32 patch, int32 part, int32 frameOffset, const DLSNoteEvent &event) {
	DLSCollection *collection = _owner->collection();

	if (!collection)
		return;

	uint32 instrumentNumber = patch & 0x7F;
	const DLSInstrument *instrument = collection->findInstrument(instrumentNumber, patch >> 7);

	if (!instrument) {
		instrument = collection->findInstrument(instrumentNumber, instrumentNumber >> 7);

		if (!instrument)
			return;
	}

	if (event.type != DLSNoteEvent::kNote)
		return;

	uint8 key = (uint8)dlsTruncate(event.key);
	uint8 velocity = (uint8)dlsTruncate(event.velocity);

	if (velocity == 0) {
		noteOffForPart((uint8)part, key, frameOffset);
		_noteCount--;
		return;
	}

	if (!collection->areWavesLoaded(*instrument))
		return;

	DLSVoice *voice = findFreeVoice();

	if (!voice)
		return;

	uint16 bus = 0;

	if ((int16)part >= 0 && (int16)part < kChannelTableSize)
		bus = _channelTable[(int16)part];

	voice->start(_owner, instrument, (int16)part, bus, key, velocity, frameOffset + _timeOffset, frameOffset);
	_noteCount++;
	_activeVoiceCount++;
}

void DLSVoiceManager::noteOff(int32 part, int32 key, int32 frameOffset) {
	for (int i = 0; i < kVoiceCount; i++) {
		DLSVoice &voice = _voices[i];

		if (voice.isActive() && !voice.releasing && (int32)(uint16)voice.channel == part && (int32)(int16)voice.key == key) {
			voice.release(frameOffset);
			_noteCount--;
		}
	}
}

void DLSVoiceManager::releaseSustained(int32 part, int32 frameOffset) {
	for (int i = 0; i < kVoiceCount; i++) {
		DLSVoice &voice = _voices[i];

		if (voice.isActive() && !voice.releasing && (int32)(uint16)voice.channel == part)
			voice.releaseSustained(frameOffset);
	}
}

void DLSVoiceManager::stopVoice(int32 index, bool fast) {
	if (fast)
		_voices[index].kill();
	else
		_voices[index].allSoundOff();
}

// The number of voices that may sound is the number of active voices times one minus the ratio of the
// limits, plus one; the voices that were killed already count against it.
void DLSVoiceManager::reduceVoices(const float *limits) {
	if (!((double)limits[1] > (double)limits[0]))
		return;

	bool fast = (double)limits[1] > 0.9;
	int32 allowed = dlsTruncate((double)_activeVoiceCount * (1.0 - (double)limits[0] / (double)limits[1]) + 1.0);
	int32 killedCount = 0;

	for (int i = 0; i < kVoiceCount; i++) {
		if (_voices[i].isActive() && _voices[i].killed)
			killedCount++;
	}

	int32 remaining = allowed - killedCount;

	if (remaining < 1)
		return;

	do {
		int32 quietest = -1;
		double lowestLevel = 10000.0;

		for (int i = 0; i < kVoiceCount; i++) {
			const DLSVoice &voice = _voices[i];

			if (!voice.isActive() || voice.killed || !voice.releasing)
				continue;

			double level = 0.0;

			for (int32 layer = 0; layer < voice.layerCount; layer++)
				level = level + voice.layers[layer]->outputLevel;

			if (level < lowestLevel) {
				quietest = i;
				lowestLevel = level;
			}
		}

		if (quietest == -1)
			break;

		stopVoice(quietest, fast);
		remaining--;
	} while (remaining > 0);

	for (int32 count = remaining - 1; count >= 0; count--) {
		int32 oldest = -1;
		uint32 oldestStart = 0xFFFFFFFFu;

		for (int i = 0; i < kVoiceCount; i++) {
			const DLSVoice &voice = _voices[i];

			if (voice.isActive() && !voice.killed) {
				uint32 start = (uint32)voice.startTime;

				if (start < oldestStart) {
					oldestStart = start;
					oldest = i;
				}
			}
		}

		if (oldest == -1)
			break;

		stopVoice(oldest, fast);
	}
}

void DLSVoiceManager::setMasterController(uint16 controller, float value) {
	if (controller == 0)
		_owner->setMasterControl0((double)value);
	else if (controller == 1)
		_owner->setMasterControl1((double)value);
}

void DLSVoiceManager::handleController(int32 channel, uint16 controller, float value, int32 frameOffset) {
	if (channel == -1) {
		setMasterController(controller, value);
		return;
	}

	DLSChannelState *state = _owner->channelPool()->channelState((uint32)channel);

	if (!state)
		return;

	if (controller > 0x40) {
		switch (controller) {
		case 0x41:
			state->portamento = value >= 64.0f;
			break;
		case 0x42:
			state->sostenuto = value >= 64.0f;
			break;
		case 0x5B:
			state->setReverbSend((uint8)dlsTruncate(value));
			break;
		case 0x64:
			state->setRpnLSB((uint8)dlsTruncate(value));
			break;
		case 0x65:
			state->setRpnMSB((uint8)dlsTruncate(value));
			break;
		case 0x78:
			allSoundOffChannel(channel);
			break;
		case 0x79:
			state->resetControllers();
			break;
		case 0x7B:
			allNotesOffChannel(channel);
			break;
		case DLSMusicDevice::kControllerChannelPressure:
			state->setChannelPressure((uint8)dlsTruncate(value));
			break;
		case DLSMusicDevice::kControllerPitchBend: {
			int32 bend = dlsTruncate(value);

			state->setPitchBend((uint8)(bend & 0x7F), (uint8)((uint32)bend >> 7));
			break;
		}
		case DLSMusicDevice::kControllerGain:
			if (value >= 0.0f && (double)value < 4.0)
				state->gain = value;

			break;
		default:
			return;
		}
	} else if (controller == 64) {
		state->sustainPedal = value >= 64.0f;

		if (!(value >= 64.0f))
			releaseSustained(channel, frameOffset);
	} else {
		switch (controller) {
		case 0:
			state->setBankSelectMSB((uint8)dlsTruncate(value));
			break;
		case 1:
			state->setModulationMSB((uint8)dlsTruncate(value));
			break;
		case 6:
			state->setDataEntryMSB((uint8)dlsTruncate(value));
			break;
		case 7:
			state->setVolumeMSB((uint8)dlsTruncate(value));
			break;
		case 10:
			state->setPanMSB((uint8)dlsTruncate(value));
			break;
		case 11:
			state->setExpressionMSB((uint8)dlsTruncate(value));
			break;
		case 0x20:
			state->setBankSelectLSB((uint8)dlsTruncate(value));
			break;
		case 0x21:
			state->setModulationLSB((uint8)dlsTruncate(value));
			break;
		case 0x26:
			state->setDataEntryLSB((uint8)dlsTruncate(value));
			break;
		case 0x27:
			state->setVolumeLSB((uint8)dlsTruncate(value));
			break;
		case 0x2A:
			state->setPanLSB((uint8)dlsTruncate(value));
			break;
		case 0x2B:
			state->setExpressionLSB((uint8)dlsTruncate(value));
			break;
		default:
			return;
		}
	}
}

void DLSVoiceManager::noteOnForPart(uint8 part, uint8 key, uint8 velocity, int32 frameOffset) {
	DLSCollection *collection = _owner->collection();
	const DLSInstrument *program = collection ? collection->partInstrument(part) : nullptr;

	if (!program)
		return;

	DLSNoteEvent event;

	event.key = (float)key;
	event.velocity = (float)velocity;
	handleNoteEvent((uint16)program->patchNumber, part, frameOffset, event);
}

void DLSVoiceManager::noteOffForPart(uint8 part, uint8 key, int32 frameOffset) {
	noteOff(part, key, frameOffset);
}

void DLSVoiceManager::setChannelBus(uint32 channel, uint16 bus) {
	if (channel < (uint32)kChannelTableSize)
		_channelTable[channel] = bus;
}

const float *DLSVoiceManager::render(int32 stamp, int32 frameCount, uint16 bus) {
	if (bus >= 2 || frameCount > kMaxRenderFrames || frameCount < 0)
		return nullptr;

	float *dry = &_bufferB[0];
	float *send = &_bufferA[0];

	if (_lastStamp != stamp) {
		_lastStamp = stamp;

		if (_countBlocksOnce)
			_timeOffset += frameCount;

		for (int32 i = 0; i < 2 * frameCount; i++)
			dry[i] = 0.0f;

		for (int32 i = 0; i < 2 * frameCount; i++)
			send[i] = 0.0f;

		if (_owner->effectsEnabled()) {
			for (int i = 0; i < kVoiceCount; i++) {
				DLSVoice &voice = _voices[i];

				if ((int32)voice.bus == (int16)bus && voice.isActive())
					voice.render(stamp, dry, send, frameCount);
			}

			if (_effect)
				_effect->process(send, dry, (uint32)frameCount);
		} else {
			for (int i = 0; i < kVoiceCount; i++) {
				if (_voices[i].isActive())
					_voices[i].render(stamp, dry, send, frameCount);
			}
		}
	}

	const float *source;

	if (_owner->effectsEnabled())
		source = dry;
	else if (bus == 0)
		source = send;
	else
		source = dry;

	if (!_countBlocksOnce)
		_timeOffset += frameCount;

	return source;
}

} // End of namespace QuickTimeModern
