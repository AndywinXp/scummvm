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

#include "video/quicktime/modern/audio_unit_mixer.h"

namespace QuickTimeModern {

namespace {

const float kInitialSampleRate = 22050.0f;

} // End of anonymous namespace

AudioMixer::AudioMixer() : AudioEffectUnit(kInitialSampleRate), _inputCount(0) {
	setInputParameters(kInputs);
}

// Each input has two parameters, a volume of 1.0 and a flag that is 1.0 for the odd inputs, and
// there is one more for the whole mixer.
void AudioMixer::setInputParameters(int32 count) {
	setInputCount((uint32)count);
	_inputCount = count;
	makeParameters((uint32)(2 * count + 1));

	for (int32 input = 0; input < count; input++) {
		setParameter((uint32)(2 * input), 1.0f);
		setParameter((uint32)(2 * input + 1), (input & 1) ? 1.0f : 0.0f);
	}

	setParameter((uint32)(2 * count), 1.0f);
}

int32 AudioMixer::convertInput(const float *input, float *output, uint32 frames, uint32 channels) {
	return kAudioUnitOk;
}

void AudioMixer::accumulateInput(uint32 input, float *mix, const AudioTimeStamp &stamp,
		uint32 frames) {
	if ((int32)input >= _inputCount)
		return;

	AudioBuffer buffer;
	buffer.channels = 2;
	buffer.frames = frames;
	buffer.data = nullptr;

	if (pullInput(input, stamp, &buffer) != 0 || !buffer.data)
		return;

	const float *source = buffer.data;
	for (uint32 frame = 0; frame < frames; frame++) {
		mix[0] = source[0] + mix[0];
		mix[1] = source[1] + mix[1];
		source += 2;
		mix += 2;
	}
}

int32 AudioMixer::render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) {
	const uint32 frames = data->frames;
	if (bus != 0)
		return kAudioUnitInvalidElement;

	if (frames > kBlockFrames)
		return kAudioUnitTooManyFrames;

	const int32 sampleTime = (int32)(int64)stamp.sampleTime;
	const int32 previousSampleTime = _lastSampleTime;
	_lastSampleTime = sampleTime;

	// A second call for the same time answers the sum that was made for the first
	if (sampleTime != previousSampleTime) {
		for (uint32 i = 0; i < frames * 2; i++)
			_block[i] = 0.0f;

		for (int32 input = 0; input < _inputCount; input++) {
			if (hasInput((uint32)input))
				accumulateInput((uint32)input, _block.data(), stamp, frames);
		}
	}

	if (data->data)
		memcpy(data->data, _block.data(), sizeof(float) * 2 * frames);
	else
		data->data = _block.data();

	return kAudioUnitOk;
}

} // End of namespace QuickTimeModern
