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

#include "video/quicktime/modern/audio_unit_output.h"

namespace QuickTimeModern {

namespace {

const double kDefaultSampleRate = 22050.0;

// The low 32 bits of the truncated value; a value that does not fit gives 0
int32 truncateLowDword(double value) {
	if (!(value > -9223372036854775808.0 && value < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)(uint64)(int64)value;
}

} // End of anonymous namespace

AudioOutputUnit::AudioOutputUnit() : _sampleRate(kDefaultSampleRate), _sampleTime(0) {
	setInputCount(1);
}

void AudioOutputUnit::reset() {
	_sampleTime = 0;
	_sampleRate = kDefaultSampleRate;
}

int32 AudioOutputUnit::render(const AudioTimeStamp &stamp, uint32 bus, AudioBuffer *data) {
	return kAudioUnitFormatNotSupported;
}

void AudioOutputUnit::convertFloatToPcm16(const float *source, int16 *destination, int32 frames) {
	for (int32 frame = 0; frame < frames; frame++) {
		int32 left = truncateLowDword((double)source[0] * 32768.0);
		int32 right = truncateLowDword((double)source[1] * 32768.0);
		source += 2;

		if (left > 0x7FFF)
			left = 0x7FFF;
		else if (left < -0x8000)
			left = -0x8000;

		if (right > 0x7FFF)
			right = 0x7FFF;
		else if (right < -0x8000)
			right = -0x8000;

		destination[0] = (int16)left;
		destination[1] = (int16)right;
		destination += 2;
	}
}

int32 AudioOutputUnit::renderPcm16(const AudioTimeStamp &stamp, uint32 bus, int16 *out, uint32 frames, const float **floatBlock) {
	if (bus)
		return kAudioUnitInvalidElement;

	if (!hasInput(0)) {
		for (uint32 i = 0; i < frames * 2; i++)
			out[i] = 0;

		return kAudioUnitNoConnection;
	}

	if (frames > kMaxRenderFrames)
		return kAudioUnitTooManyFrames;

	AudioBuffer samples;
	samples.channels = 2;
	samples.frames = frames;
	samples.data = nullptr;
	callRenderNotify(false, 0, stamp, 0, samples);

	samples.data = nullptr;
	const int32 status = pullInput(0, stamp, &samples);
	if (status)
		return status;

	convertFloatToPcm16(samples.data, out, (int32)frames);
	if (floatBlock)
		*floatBlock = samples.data;

	AudioBuffer converted;
	converted.channels = 2;
	converted.frames = frames;
	callRenderNotify(true, 0, stamp, 0, converted);
	return kAudioUnitOk;
}

int32 AudioOutputUnit::renderBlocks(int16 *out, uint32 frames, const float **floatBlock) {
	const uint32 blocks = frames / kBlockFrames;
	int32 status = 0;

	for (uint32 block = 0; block < blocks; block++) {
		AudioTimeStamp stamp;
		stamp.sampleTime = (double)_sampleTime;
		status = renderPcm16(stamp, 0, out, kBlockFrames, floatBlock);
		out += kBlockFrames * 2;
		_sampleTime += kBlockFrames;
	}

	return status;
}

} // End of namespace QuickTimeModern
