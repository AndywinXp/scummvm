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

#include "video/quicktime/modern/synth_wave.h"

#include "common/util.h"

#include "video/quicktime/modern/synth_math.h"

namespace QuickTimeModern {

namespace {

// Eight taps of the filter that doubles the rate of a sample, for the 8 bit and the 16 bit run
int32 interpolateHalf(int32 s0, int32 s1, int32 s2, int32 s3, int32 s4, int32 s5, int32 s6, int32 s7) {
	return -42 * (s2 + s5) - 5 * (s0 + s7) + 158 * (s3 + s4) + 17 * (s1 + s6);
}

} // End of anonymous namespace

SynthWave::SynthWave() : dataFormat(0), channelCount(0), sampleSize(0), sampleRate(0), sampleID(0), frameCount(0), loopMode(0), loopStart(0),
		loopEnd(0), rootKey(0), lowKey(0), highKey(0) {
}

void SynthWave::setHandleSize(uint32 size) {
	_data.resize(size - kHeaderSize);
}

bool SynthWave::build(const SynthSample &sample, uint32 outputRate) {
	dataFormat = sample.dataFormat;
	channelCount = (int16)sample.channels;
	sampleSize = (int16)sample.sampleSize;
	sampleRate = sample.sampleRate;
	sampleID = sample.sampleId;
	frameCount = sample.frameCount;
	loopMode = sample.loopMode;
	loopStart = sample.loopStart;
	loopEnd = sample.loopEnd;
	rootKey = (int32)sample.rootKey;
	lowKey = (int32)sample.lowKey;
	highKey = (int32)sample.highKey;

	uint32 frames = frameCount;
	if (sampleSize == 16)
		frames += frames;

	uint32 byteCount = (uint32)((int32)channelCount * (int32)frames);
	if (byteCount > 0x10000000)
		return false;

	// The description of the file is followed by the bytes of the sample and four more
	_data.clear();
	_data.resize(byteCount + 4);
	memcpy(_data.data(), sample.data.data(), MIN<uint32>(sample.data.size(), byteCount));

	if (!normalize())
		return false;

	// A loop has to lie inside the sample
	if (loopStart > loopEnd || loopEnd > frameCount)
		return false;

	mirrorLoop();

	for (int attempts = 2;; attempts--) {
		// The step of the lowest note of the region: a sample that is short and played slowly is
		// doubled
		int32 lowOctaves = (int32)((uint32)lowKey << 16);
		int32 rootOctaves = (int32)((uint32)rootKey << 16);
		int32 ratio = synthFixExp2((lowOctaves - rootOctaves) / 12);
		int32 step = synthUnsignedMulDiv((uint32)ratio, sampleRate, outputRate);

		if (step >= 0x1C000)
			break;

		if ((int32)frameCount * (int32)channelCount >= 40000)
			break;

		if (attempts <= 0)
			break;

		upsample();
	}

	finalize();
	return true;
}

// Turns the sample into mono, signed, native sample data: the format of the sample file says which
// of the four forms it was.
bool SynthWave::normalize() {
	int32 frames = (int32)frameCount;

	if ((channelCount != 1 && channelCount != 2) || (sampleSize != 8 && sampleSize != 16) ||
			(dataFormat != kFormatRaw && dataFormat != kFormatTwos && dataFormat != kFormatSowt) || frames <= 0)
		return false;

	uint16 bias = 0;
	if (dataFormat == kFormatRaw)
		bias = (uint16)((sampleSize == 8 ? 0x8080 : 0) - 0x8000);

	byte *data = _data.data();

	if (sampleSize == 16 && dataFormat == kFormatTwos) {
		int32 samples = channelCount == 2 ? 2 * frames : frames;
		for (int32 i = 0; i < samples; i++)
			SWAP(data[i * 2], data[i * 2 + 1]);
	}

	uint32 newSize = 0;

	if (channelCount == 2) {
		// Only the first channel is kept
		if (sampleSize == 16) {
			for (int32 i = 0; i < frames; i++) {
				uint16 value = (uint16)(data[i * 4] | (data[i * 4 + 1] << 8)) ^ bias;
				data[i * 2] = (byte)value;
				data[i * 2 + 1] = (byte)(value >> 8);
			}

			newSize = kHeaderSize + 2 * frames;
		} else {
			for (int32 i = 0; i < frames; i++)
				data[i] = (byte)((uint16)(int16)(int8)data[i * 2] ^ bias);

			newSize = kHeaderSize + frames;
		}
	} else if (dataFormat == kFormatRaw) {
		if (sampleSize == 8) {
			for (int32 i = 0; i < frames; i++)
				data[i] ^= (byte)bias;
		} else {
			for (int32 i = 0; i < frames; i++) {
				data[i * 2] ^= (byte)bias;
				data[i * 2 + 1] ^= (byte)(bias >> 8);
			}
		}
	}

	dataFormat = kFormatSowt;
	channelCount = 1;

	if (newSize)
		setHandleSize(newSize);

	return true;
}

// A loop of mode 1 is played forward and then backward: the mirror image is appended to the loop.
void SynthWave::mirrorLoop() {
	if (loopMode != 1)
		return;

	int32 length = (int32)(loopEnd - loopStart);
	if (loopEnd == 0 || length < 10)
		return;

	uint32 extraBytes = sampleSize > 8 ? 2 * length : length;
	setHandleSize(handleSize() + extraBytes);

	if (sampleSize == 8) {
		for (int32 i = 0; i < length; i++)
			_data[loopEnd + i] = (byte)(0xFF - _data[loopEnd - 1 - i]);
	} else {
		for (int32 i = 0; i < length; i++) {
			int16 value = (int16)(-(int32)at16(loopEnd - 1 - i));
			_data[(loopEnd + i) * 2] = (byte)value;
			_data[(loopEnd + i) * 2 + 1] = (byte)((uint16)value >> 8);
		}
	}

	loopEnd += length;
	frameCount = loopEnd;
	loopMode = 0;
}

// Append frames that continue the loop, or repeat the last frame of a sample without one.
void SynthWave::extend(uint32 extra, bool setFrameCount) {
	uint32 loopLength = loopEnd - loopStart;
	uint32 frames;

	if (loopEnd != 0) {
		frameCount = loopEnd;
		frames = loopEnd;
	} else {
		frames = frameCount;
	}

	uint32 newFrames = frames + extra;
	uint32 shift = sampleSize == 16 ? 1 : 0;
	setHandleSize((newFrames << shift) + 0x32);

	if (sampleSize == 8) {
		uint32 end = frameCount;
		if (loopEnd != 0) {
			for (uint32 i = 0; i < extra; i++)
				_data[end + i] = _data[end + i - loopLength];
		} else {
			byte last = _data[end - 1];
			for (uint32 i = 0; i < extra; i++)
				_data[end + i] = last;
		}
	} else {
		uint32 end = frameCount;
		for (uint32 i = 0; i < extra; i++) {
			uint32 from = loopEnd != 0 ? end + i - loopLength : end - 1;
			_data[(end + i) * 2] = _data[from * 2];
			_data[(end + i) * 2 + 1] = _data[from * 2 + 1];
		}
	}

	if (setFrameCount)
		frameCount = newFrames;
}

// Doubles the number of frames with a filter of eight frames; the first frames of the result are
// those of the sample three frames in.
void SynthWave::upsample() {
	if (rootKey < 36)
		return;

	extend(12, false);

	uint32 bytes = frameCount;
	if (sampleSize != 8)
		bytes += bytes;

	setHandleSize(handleSize() + bytes);
	byte *data = _data.data();
	memmove(data + bytes, data, bytes + 12);

	loopStart *= 2;
	loopEnd *= 2;
	frameCount *= 2;
	rootKey -= 12;

	const byte *copy = data + bytes;

	if (sampleSize == 16) {
		uint32 count = bytes / 2;
		const uint32 base = bytes / 2;   // the copy, as an index of samples
		for (uint32 i = 0; i < count; i++) {
			int32 s[8];
			for (int k = 0; k < 8; k++)
				s[k] = at16(base + i + k);

			int32 sum = interpolateHalf(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]) >> 8;
			sum = CLIP<int32>(sum, -32767, 0x7FFF);

			_data[i * 4] = (byte)s[3];
			_data[i * 4 + 1] = (byte)((uint32)s[3] >> 8);
			_data[i * 4 + 2] = (byte)sum;
			_data[i * 4 + 3] = (byte)((uint32)sum >> 8);
		}
	} else {
		for (uint32 i = 0; i < bytes; i++) {
			int32 s[8];
			for (int k = 0; k < 8; k++)
				s[k] = (int8)copy[i + k];

			int32 sum = interpolateHalf(s[0], s[1], s[2], s[3], s[4], s[5], s[6], s[7]);
			sum = CLIP<int32>(sum, -32767, 0x7FFF);

			data[i * 2] = (byte)s[3];
			data[i * 2 + 1] = (byte)(sum >> 8);
		}
	}
}

// Trim the sample to the frames that are played and, past a loop, repeat its first frames for
// the interpolation of the last one.
void SynthWave::finalize() {
	uint32 shift = sampleSize == 16 ? 1 : 0;
	uint32 loopLength = loopEnd - loopStart;
	uint32 frames = loopLength != 0 ? loopEnd + (4 >> shift) : frameCount;

	setHandleSize((frames << shift) + kHeaderSize);
	frameCount = frames;

	byte *loopPoint = _data.data() + (loopStart << shift);
	memmove(loopPoint + (loopLength << shift), loopPoint, 4);

	// The mixers read the frame after the last one: it is silence
	_data.resize(_data.size() + 4);
}

} // End of namespace QuickTimeModern
