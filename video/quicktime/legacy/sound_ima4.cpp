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

#include "video/quicktime/legacy/sound_ima4.h"

#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

const int16 kStepSize[89] = {
	7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
	34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
	157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
	724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
	3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
	15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

const int8 kIndexAdjust[16] = {-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8};

const uint kPacketBytes = 34;
const uint kCodeBytes = 32;
const int32 kMaxStepIndex = 88;

} // End of anonymous namespace

Ima4Decoder::Ima4Decoder(bool modern) : _modern(modern) {
	reset();
}

void Ima4Decoder::reset() {
	for (uint i = 0; i < 2; i++) {
		_channels[i].predictor = 0;
		_channels[i].stepIndex = 0;
	}
}

void Ima4Decoder::takeHeader(Channel &channel, const byte *packet) const {
	const int32 headerStep = packet[1] & 0x7F;
	const int32 headerSample = (int16)(((uint32)packet[0] << 8) | (uint32)(packet[1] & 0x80));
	const int32 difference = headerSample - channel.predictor;

	// the state of the channel is kept while it agrees with the header
	if (headerStep != channel.stepIndex || difference > 127 || difference < -127) {
		channel.predictor = headerSample;
		channel.stepIndex = MIN<int32>(headerStep, kMaxStepIndex);
	}
}

void Ima4Decoder::store(byte *dst, int32 sample, bool sixteenBit) const {
	if (!sixteenBit) {
		*dst = (byte)((uint32)sample >> 8);
	} else if (_modern) {
		dst[0] = (byte)sample;
		dst[1] = (byte)((uint32)sample >> 8);
	} else {
		// the second byte of a negative sample is always 0xFF
		dst[0] = (byte)((uint32)sample >> 8);
		dst[1] = (byte)((uint32)sample | ((uint32)sample >> 16));
	}
}

void Ima4Decoder::decodeChannel(Channel &channel, const byte *src, byte *dst, uint32 packets, bool stereo, bool sixteenBit) {
	takeHeader(channel, src);

	const uint sampleBytes = sixteenBit ? 2 : 1;
	const uint stride = stereo ? 2 * sampleBytes : sampleBytes;
	const uint skip = stereo ? kPacketBytes + 2 : 2;
	const byte *source = src + 2;
	int32 predictor = channel.predictor;
	int32 stepIndex = channel.stepIndex;

	for (uint32 packet = 0; packet < packets; packet++) {
		for (uint i = 0; i < kCodeBytes; i++) {
			const byte codes = source[i];
			for (uint half = 0; half < 2; half++) {
				const uint code = half == 0 ? (codes & 0xF) : (codes >> 4);
				const int32 step = kStepSize[stepIndex];
				int32 difference = step >> 3;
				if (code & 4)
					difference += step;
				if (code & 2)
					difference += step >> 1;
				if (code & 1)
					difference += step >> 2;
				if (code & 8)
					difference = -difference;

				predictor = CLIP<int32>(predictor + difference, -32768, 32767);
				stepIndex = CLIP<int32>(stepIndex + kIndexAdjust[code], 0, kMaxStepIndex);
				store(dst, predictor, sixteenBit);
				dst += stride;
			}
		}
		source += kCodeBytes + skip;
	}

	channel.predictor = predictor;
	channel.stepIndex = stepIndex;
}

void Ima4Decoder::decode(const byte *src, byte *dst, uint32 packets, bool stereo, bool sixteenBit) {
	if (!_modern)
		sixteenBit = true;

	if (!stereo) {
		decodeChannel(_channels[0], src, dst, packets, false, sixteenBit);
		return;
	}

	// the two decoders read each other's packet, which is why 2.12 and 2.01 put the channels the
	// other way round
	const uint sampleBytes = sixteenBit ? 2 : 1;
	const byte *first = _modern ? src + kPacketBytes : src;
	const byte *second = _modern ? src : src + kPacketBytes;
	decodeChannel(_channels[0], first, dst, packets, true, sixteenBit);
	decodeChannel(_channels[1], second, dst + sampleBytes, packets, true, sixteenBit);
}

} // End of namespace QuickTimeLegacy
