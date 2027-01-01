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

#include "video/quicktime/modern/sound_mp3_synth.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

// The sums of the window go to an integer as the floating point unit did it: to the nearest, a tie to
// the even one; one that does not fit gives the least number
int roundToInt(double value) {
	const double rounded = nearbyint(value);
	if (!(rounded >= -2147483648.0 && rounded <= 2147483647.0))
		return (int)0x80000000u;

	return (int)rounded;
}

// The 8 samples of the subbands of one half of a slot: the transform that the 16 and the 32 point ones
// are made of
void dct8Kernel(const float *input, float *results) {
	const float *c = kMp3DctCoefficients;
	double mirroredSum[4];
	double mirroredDifference[4];
	double butterfly[2][4];

	for (int i = 0; i < 4; i++) {
		mirroredSum[i] = (double)input[i] + input[7 - i];
		mirroredDifference[i] = ((double)input[i] - input[7 - i]) * c[24 + i];
	}

	for (int half = 0; half < 2; half++) {
		const double *values = half == 0 ? mirroredSum : mirroredDifference;
		const double outerSum = values[0] + values[3];
		const double innerSum = values[1] + values[2];
		const double innerDifference = (values[1] - values[2]) * c[29];
		const double outerDifference = (values[0] - values[3]) * c[28];
		const double last = (outerDifference - innerDifference) * c[30];

		butterfly[half][0] = outerSum + innerSum;
		butterfly[half][1] = outerDifference + innerDifference + last;
		butterfly[half][2] = (outerSum - innerSum) * c[30];
		butterfly[half][3] = last;
	}

	for (int i = 0; i < 4; i++)
		results[2 * i] = (float)butterfly[0][i];

	results[1] = (float)(butterfly[1][1] + butterfly[1][2]);
	results[3] = (float)(butterfly[1][0] + butterfly[1][1]);
	results[5] = (float)(butterfly[1][2] + butterfly[1][3]);
	results[7] = (float)butterfly[1][3];
}

// The 32 point transform of the 32 samples of a slot
void dct32(const float *input, float *output) {
	static const byte kOddOutputTerm[15] = {4, 1, 1, 2, 2, 3, 3, 0, 4, 5, 5, 6, 6, 7, 7};
	const float *c = kMp3DctCoefficients;
	float evenSum[8];
	float evenDifference[8];
	float oddSum[8];
	float oddDifference[8];
	float firstKernel[8];
	float secondKernel[8];
	double pairSum[8];

	for (int i = 0; i < 8; i++) {
		const double outerSum = (double)input[i] + input[31 - i];
		const double innerSum = (double)input[15 - i] + input[16 + i];
		const double outerDifference = ((double)input[i] - input[31 - i]) * c[i];
		const double innerDifference = ((double)input[15 - i] - input[16 + i]) * c[15 - i];

		evenSum[i] = (float)(outerSum + innerSum);
		evenDifference[i] = (float)((outerSum - innerSum) * c[16 + i]);
		oddSum[i] = (float)(outerDifference + innerDifference);
		oddDifference[i] = (float)((outerDifference - innerDifference) * c[16 + i]);
	}

	dct8Kernel(evenSum, firstKernel);
	for (int i = 0; i < 8; i++)
		output[4 * i] = firstKernel[i];

	dct8Kernel(evenDifference, secondKernel);
	output[2] = secondKernel[4] + secondKernel[1];
	output[6] = secondKernel[1] + secondKernel[2];
	output[10] = secondKernel[2] + secondKernel[3];
	output[14] = secondKernel[3] + secondKernel[0];
	output[18] = secondKernel[4] + secondKernel[5];
	output[22] = secondKernel[5] + secondKernel[6];
	output[26] = secondKernel[6] + secondKernel[7];
	output[30] = secondKernel[7];

	// The pairs of the second kernel of the differences are kept in double and each serves two outputs
	dct8Kernel(oddSum, firstKernel);
	dct8Kernel(oddDifference, secondKernel);
	pairSum[0] = (double)secondKernel[4] + secondKernel[1];
	pairSum[1] = (double)secondKernel[1] + secondKernel[2];
	pairSum[2] = (double)secondKernel[2] + secondKernel[3];
	pairSum[3] = (double)secondKernel[3] + secondKernel[0];
	pairSum[4] = (double)secondKernel[4] + secondKernel[5];
	pairSum[5] = (double)secondKernel[5] + secondKernel[6];
	pairSum[6] = (double)secondKernel[6] + secondKernel[7];
	pairSum[7] = secondKernel[7];

	for (int i = 0; i < 15; i++)
		output[2 * i + 1] = (float)(firstKernel[kOddOutputTerm[i]] + pairSum[i / 2]);

	output[31] = secondKernel[7];
}

} // End of anonymous namespace

Mp3Synthesis::Mp3Synthesis() : _params(nullptr) {
	reset();
}

void Mp3Synthesis::reset() {
	memset(_ring, 0, sizeof(_ring));
	_ringPosition = 32;
}

// The sums of the window of one slot for every channel: the first sample of the slot has its own
// loop, and the other fifteen take two sums each, one for the sample and one for the one that mirrors it
void Mp3Synthesis::window(int channelCount, int *results) const {
	const float *base = kMp3SynthesisWindow + 32;
	const int position = _ringPosition;
	double even[2] = {0.0, 0.0};
	double odd[2] = {0.0, 0.0};

	int lead = position;
	for (int offset = -32; offset < 0; offset += 4) {
		const int trail = (lead + 32) & 0x1FF;
		for (int lane = 0; lane < channelCount; lane++) {
			const float *laneRing = _ring[lane];
			const double product = (double)laneRing[lead + 16] * base[offset];
			odd[lane] = odd[lane] + (double)laneRing[trail] * base[offset + 3];
			even[lane] = even[lane] + product + (double)laneRing[trail + 16] * base[offset + 2];
		}

		lead = (trail + 32) & 0x1FF;
	}

	for (int lane = 0; lane < channelCount; lane++) {
		results[lane] = roundToInt(even[lane]);
		results[channelCount * 16 + lane] = roundToInt(odd[lane]);
	}

	const float *coefficients = base;
	for (int sample = 1; sample < 16; sample++) {
		double evenSum[2] = {0.0, 0.0};
		double oddSum[2] = {0.0, 0.0};
		coefficients += 32;
		lead = position + sample;

		for (int offset = -32; offset < 0; offset += 4) {
			const int trail = (lead + 32) & 0x1FF;
			for (int lane = 0; lane < channelCount; lane++) {
				const float *laneRing = _ring[lane];
				const double first = laneRing[lead + 16];
				const double second = laneRing[trail];
				evenSum[lane] = evenSum[lane] + first * coefficients[offset];
				oddSum[lane] = oddSum[lane] + first * coefficients[offset + 1];
				evenSum[lane] = evenSum[lane] + second * coefficients[offset + 2];
				oddSum[lane] = oddSum[lane] + second * coefficients[offset + 3];
			}

			lead = (trail + 32) & 0x1FF;
		}

		for (int lane = 0; lane < channelCount; lane++) {
			results[channelCount * sample + lane] = roundToInt(evenSum[lane]);
			results[channelCount * (32 - sample) + lane] = roundToInt(oddSum[lane]);
		}
	}
}

int16 *Mp3Synthesis::synthesizeGranule(const float *subbandSamples, int16 *output) {
	const int channelCount = _params->channelCount;
	int results[64];

	for (int slot = 18; slot > 0; slot--) {
		_ringPosition = (_ringPosition - 32) & 0x1FF;

		const float *input = subbandSamples;
		for (int channel = 0; channel < channelCount; channel++) {
			dct32(input, &_ring[channel][_ringPosition]);
			input += 576;
		}

		window(channelCount, results);

		for (int i = 0; i < channelCount * 32; i++)
			output[i] = (int16)CLIP<int>(results[i], -32768, 32767);

		output += channelCount * 32;
		subbandSamples += 32;
	}

	return output;
}

} // End of namespace QuickTimeModern
