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

#include "video/quicktime/modern/synth_engine.h"

#include "common/util.h"

#include "video/quicktime/modern/synth_math.h"

namespace QuickTimeModern {

namespace {

// The size of a delay of a number of milliseconds, in frames. Where a factor has its top bit set
// the original halves it and the divisor, as a signed division would otherwise not give its result.
int32 scaleToRate(uint32 milliseconds, uint32 sampleRate) {
	uint32 divide = 0x3E80000;
	uint32 factor = milliseconds;
	uint32 scale = sampleRate;

	if (factor & 0x80000000) {
		factor >>= 1;
		divide >>= 1;
	}

	if (scale & 0x80000000) {
		scale >>= 1;
		divide >>= 1;
	}

	return synthUnsignedMulDiv(factor, scale, divide);
}

} // End of anonymous namespace

// The reverb adds an echo of the buffer of the voices that are sent to it into the same buffer: the
// sum of two taps of its past, 68 and 44 chunks or so behind, a fourth of it (an eighth in mono). A
// buffer that has been without input for 250 slices is left alone.
void SynthEngine::processReverb() {
	SynthMixBuffer &reverb = _reverbBuffer;
	if (!reverb.isAllocated())
		return;

	reverb.hasReverbTail = false;
	if (!reverb.dirty) {
		if (reverb.silentSlices >= 250)
			return;

		reverb.silentSlices++;
	}

	reverb.hasReverbTail = true;

	// The delays are a number of chunks of the buffer: 1024 bytes of it hold 128 frames
	uint32 delay1 = (uint32)scaleToRate(0x320, _sampleRate) & 0xFFFFFC00;
	uint32 delay2 = (uint32)scaleToRate(0x208, _sampleRate) & 0xFFFFFC00;
	delay1 += delay1;
	delay2 += delay2;

	const int32 *tap1 = reverb.data.data() + ((reverb.offset - delay1) & reverb.mask) / 4;
	const int32 *tap2 = reverb.data.data() + ((reverb.offset - delay2) & reverb.mask) / 4;
	int32 *write = reverb.chunk();
	int32 history1 = _reverbHistory1;
	int32 history2 = _reverbHistory2;

	for (int frame = 0; frame < kSliceFrames; frame++) {
		int32 sum = synthSaturatingAdd(tap1[0], tap2[0]);
		sum = synthSaturatingAdd(sum, tap1[1]);
		int32 input = synthSaturatingAdd(sum, tap2[1]);
		tap1 += 2;
		tap2 += 2;

		// The first history sample is added to the input but the sum is not used
		int32 echo = synthSaturatingAdd(input, history2);
		history2 = history1;
		history1 = input;
		write[0] = synthSaturatingAdd(write[0], echo >> 4);
		write[1] = synthSaturatingAdd(write[1], echo >> 4);
		write += 2;
	}

	_reverbHistory1 = history1;
	_reverbHistory2 = history2;
}

// The echo that is made is added to the voices that were mixed directly.
void SynthEngine::accumulateReverb() {
	SynthMixBuffer &reverb = _reverbBuffer;
	if (!reverb.hasReverbTail || !reverb.isAllocated())
		return;

	const int32 *source = reverb.chunk();
	int32 *dest = _mixBuffer.chunk();
	for (int i = 0; i < kSliceFrames * 2; i++)
		dest[i] = synthSaturatingAdd(dest[i], source[i]);
}

// The words are scaled down to 16 bits, with the headroom that the mixing needs, and clamped.
void SynthEngine::convertToOutput(int16 *out) {
	accumulateReverb();

	const int32 *source = _mixBuffer.chunk();
	const uint shift = (uint)(16 - _headroomShift) & 31;

	for (int i = 0; i < kSliceFrames * 2; i++)
		out[i] = (int16)CLIP<int32>(source[i] >> shift, -32768, 32767);
}

} // End of namespace QuickTimeModern
