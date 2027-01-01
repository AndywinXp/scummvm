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

#include "video/quicktime/modern/audio_unit.h"

#include "common/util.h"

namespace QuickTimeModern {

AudioUnit::AudioUnit() : _observer(nullptr) {
}

void AudioUnit::setInputCount(uint32 count) {
	_inputs.resize(count);
}

int32 AudioUnit::makeConnection(uint32 element, AudioSource *source, uint32 sourceBus) {
	if (element >= _inputs.size())
		return kAudioUnitInvalidElement;

	_inputs[element].source = source;
	_inputs[element].bus = sourceBus;
	return kAudioUnitOk;
}

int32 AudioUnit::setInputSource(uint32 element, AudioSource *source) {
	if (element >= _inputs.size())
		return kAudioUnitInvalidElement;

	_inputs[element].source = source;
	_inputs[element].bus = element;
	return kAudioUnitOk;
}

bool AudioUnit::hasInput(uint32 element) const {
	return element < _inputs.size() && _inputs[element].source != nullptr;
}

int32 AudioUnit::pullInput(uint32 element, const AudioTimeStamp &stamp, AudioBuffer *data) {
	if (element >= _inputs.size())
		return kAudioUnitInvalidElement;

	const Input &input = _inputs[element];
	if (!input.source)
		return kAudioUnitNoConnection;

	return input.source->render(stamp, input.bus, data);
}

int32 AudioUnit::callRenderNotify(bool postRender, uint32 actionFlags,
		const AudioTimeStamp &stamp, uint32 bus, const AudioBuffer &data) {
	if (!_observer)
		return 0;

	const uint32 phase = postRender ? kAudioActionPostRender : kAudioActionPreRender;
	return _observer->renderNotify(actionFlags | phase, stamp, bus, data);
}

AudioEffectUnit::AudioEffectUnit(float sampleRate) : _lastSampleTime(-1), _sampleRate(sampleRate) {
	setInputCount(1);
	_block.resize(kChannels * kBlockFrames);
	for (uint i = 0; i < _block.size(); i++)
		_block[i] = 0.0f;
}

int32 AudioEffectUnit::getParameter(uint32 parameter, float *value) {
	if (parameter >= _parameters.size() || !value)
		return kAudioUnitParamErr;

	*value = _parameters[parameter];
	return kAudioUnitOk;
}

int32 AudioEffectUnit::setParameter(uint32 parameter, float value) {
	if (parameter >= _parameters.size())
		return kAudioUnitParamErr;

	_parameters[parameter] = value;
	return kAudioUnitOk;
}

int32 AudioEffectUnit::render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) {
	if (bus != 0)
		return kAudioUnitInvalidElement;

	const uint32 frames = data->frames;
	const uint32 channels = data->channels;
	if (!hasInput(0))
		return kAudioUnitNoConnection;

	// The block that is kept holds two channels of 1024 frames
	if (channels > kChannels || frames > kBlockFrames)
		return kAudioUnitTooManyFrames;

	const int32 sampleTime = (int32)(int64)stamp.sampleTime;
	const int32 previousSampleTime = _lastSampleTime;
	_lastSampleTime = sampleTime;

	// A second call for the same time answers the block that was made for the first
	if (sampleTime != previousSampleTime) {
		AudioBuffer input;
		input.channels = channels;
		input.frames = frames;
		input.data = nullptr;

		int32 status = pullInput(0, stamp, &input);
		if (status)
			return status;

		status = convertInput(input.data, _block.data(), frames, channels);
		if (status)
			return status;
	}

	if (data->data)
		memcpy(data->data, _block.data(), sizeof(float) * frames * channels);
	else
		data->data = _block.data();

	return kAudioUnitOk;
}

AudioChannelEffectUnit::AudioChannelEffectUnit(float sampleRate) : AudioEffectUnit(sampleRate) {
	_processors[0] = nullptr;
	_processors[1] = nullptr;
}

AudioChannelEffectUnit::~AudioChannelEffectUnit() {
	delete _processors[0];
	delete _processors[1];
}

int32 AudioChannelEffectUnit::initialize() {
	if (_processors[0])
		return kAudioUnitOk;

	for (uint channel = 0; channel < kChannels; channel++)
		_processors[channel] = createChannelProcessor();

	return kAudioUnitOk;
}

int32 AudioChannelEffectUnit::convertInput(const float *input, float *output,
		uint32 frames, uint32 channels) {
	if (channels > kChannels)
		return kAudioUnitFormatNotSupported;

	if (!_processors[0])
		return kAudioUnitUninitialized;

	for (uint32 channel = 0; channel < channels; channel++)
		_processors[channel]->process(input + channel, output + channel, frames, channels);

	return kAudioUnitOk;
}

} // End of namespace QuickTimeModern
