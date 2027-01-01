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

#include "video/quicktime/modern/audio_graph.h"

#include "common/util.h"

namespace QuickTimeModern {

AudioGraph::AudioGraph(double sampleRate) : _sampleRate(sampleRate), _observer(nullptr),
		_deviceCount(0), _running(false), _framesRendered(0), _pcmUsed(kBlockFrames) {
	_pcmBlock.resize(kBlockFrames * 2);
	buildUnits();
}

AudioGraph::~AudioGraph() {
}

void AudioGraph::buildUnits() {
	_sendMixer.reset(new AudioMixer());
	_mainMixer.reset(new AudioMixer());
	_reverb.reset(new AudioMatrixReverb());
	_limiter.reset(new AudioPeakLimiter());
	_output.reset(new AudioOutputUnit());

	_reverb->makeConnection(0, _sendMixer.get(), 0);
	_mainMixer->makeConnection(0, _reverb.get(), 0);
	_limiter->makeConnection(0, _mainMixer.get(), 0);
	_output->makeConnection(0, _limiter.get(), 0);
	_output->setRenderNotify(this);

	// The first input of the main mixer is the reverb, so the devices take the others
	for (int32 i = 0; i < kMaxDevices; i++) {
		_sendBusUsed[i] = false;
		_mainBusUsed[i] = false;
	}

	_mainBusUsed[0] = true;
	_sendMixer->setSampleRate(_sampleRate);
	_mainMixer->setSampleRate(_sampleRate);
	_reverb->setSampleRate(_sampleRate);
	_limiter->setSampleRate(_sampleRate);
	_output->setSampleRate(_sampleRate);
	_limiter->initialize();
}

void AudioGraph::tearDown() {
	_running = false;
	_actions.clear();
	_devices.clear();
	_framesRendered = 0;
	_pcmUsed = kBlockFrames;
	buildUnits();
}

int32 AudioGraph::findFreeBus(const bool *used) const {
	for (int32 index = 0; index < kMaxDevices; index++) {
		if (!used[index])
			return index;
	}

	return -1;
}

void AudioGraph::queueAction(const Action &action) {
	if (_actions.size() >= kMaxQueuedActions)
		return;

	_actions.push_back(action);
}

int32 AudioGraph::addDevice(AudioSource *device) {
	const int32 sendBus = findFreeBus(_sendBusUsed);
	const int32 mainBus = findFreeBus(_mainBusUsed);

	if (sendBus < 0 || mainBus < 0 || sendBus >= AudioMixer::kInputs || mainBus >= AudioMixer::kInputs)
		return kAudioUnitInvalidElement;

	device->setSampleRate(_sampleRate);

	Action action;
	action.connect = true;
	action.source = device;
	action.sendBus = sendBus;
	action.mainBus = mainBus;
	queueAction(action);

	_sendBusUsed[sendBus] = true;
	_mainBusUsed[mainBus] = true;

	Device entry;
	entry.source = device;
	entry.sendBus = sendBus;
	entry.mainBus = mainBus;
	_devices.push_back(entry);
	_deviceCount++;
	_running = true;
	return kAudioUnitOk;
}

int32 AudioGraph::removeDevice(AudioSource *device) {
	for (uint i = 0; i < _devices.size(); i++) {
		if (_devices[i].source != device)
			continue;

		Action action;
		action.connect = false;
		action.source = device;
		action.sendBus = _devices[i].sendBus;
		action.mainBus = _devices[i].mainBus;
		queueAction(action);

		_sendBusUsed[action.sendBus] = false;
		_mainBusUsed[action.mainBus] = false;
		_devices.remove_at(i);
		_deviceCount--;

		if (_deviceCount == 0)
			tearDown();

		return kAudioUnitOk;
	}

	return kAudioUnitParamErr;
}

void AudioGraph::applyActions() {
	for (uint i = 0; i < _actions.size(); i++) {
		const Action &action = _actions[i];

		if (action.connect) {
			_sendMixer->makeConnection(action.sendBus, action.source, kReverbSendBus);
			_mainMixer->makeConnection(action.mainBus, action.source, kDryBus);
		} else {
			_sendMixer->makeConnection(action.sendBus, nullptr, 0);
			_mainMixer->makeConnection(action.mainBus, nullptr, 0);
		}
	}

	_actions.clear();
}

int32 AudioGraph::renderNotify(uint32 actionFlags, const AudioTimeStamp &stamp, uint32 bus,
		const AudioBuffer &data) {
	applyActions();

	if (_observer)
		return _observer->renderNotify(actionFlags, stamp, bus, data);

	return 0;
}

double AudioGraph::outputTime() const {
	return (double)_framesRendered * 1000000.0 / _sampleRate;
}

void AudioGraph::renderQuantum() {
	const float *block = nullptr;
	const int32 status = _output->renderBlocks(_pcmBlock.data(), kBlockFrames, &block);

	if (status || !block) {
		for (uint i = 0; i < _pcmBlock.size(); i++)
			_pcmBlock[i] = 0;
		_floatBlock.clear();
	} else {
		_floatBlock.resize(kBlockFrames * 2);
		memcpy(_floatBlock.data(), block, sizeof(float) * kBlockFrames * 2);
	}

	_framesRendered += kBlockFrames;
	_pcmUsed = 0;
}

void AudioGraph::renderPcm16(int16 *out, uint32 frames) {
	while (frames) {
		if (_pcmUsed == kBlockFrames)
			renderQuantum();

		const uint32 count = MIN<uint32>(frames, kBlockFrames - _pcmUsed);
		memcpy(out, _pcmBlock.data() + _pcmUsed * 2, count * 2 * sizeof(int16));
		_pcmUsed += count;
		out += count * 2;
		frames -= count;
	}
}

} // End of namespace QuickTimeModern
