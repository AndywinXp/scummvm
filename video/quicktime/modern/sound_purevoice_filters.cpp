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

#include "common/util.h"

#include "video/quicktime/modern/sound_purevoice.h"

namespace QuickTimeModern {

namespace {

inline double d(float value) {
	return (double)value;
}

inline double product(float a, float b) {
	return d(a) * d(b);
}

// The filters of ten taps have a faster form that sums the taps in an order of its own. It is used
// until the first filter of one tap runs (the tilt of the postfilter, in the first frame that has
// one); after that the plain form is used for good, by all the decoders.
bool gFastFilters = true;

// The first ten samples of the fast form of the synthesis filter sum in an order of their own,
// which counts in the last bit. One list of steps for every sample: a step adds its terms from left
// to right and rounds to a float. A term is a tap number 0 to 9 (the tap times the output that many
// samples back), kInput (the input sample) or kPrevious (the result of the step before). kNext ends
// a step and kDone ends the sample.
enum {
	kInput = 10,
	kPrevious = 11,
	kNext = -1,
	kDone = -2
};

const int8 kHeadSteps[] = {
	/* 0 */ 7, 9, kInput, 8, 6, kNext, 5, kPrevious, 4, kNext, 3, kPrevious, 2, kNext, 1, kPrevious, 0, kNext, kDone,
	/* 1 */ 7, 9, kInput, 8, 6, kNext, 1, 5, kPrevious, 4, 3, 2, 0, kNext, kDone,
	/* 2 */ 7, 9, kInput, 8, 6, kNext, 5, kPrevious, 4, kNext, 3, kPrevious, 2, kNext, 1, kPrevious, kNext, 0, kPrevious, kNext, kDone,
	/* 3 */ 7, 9, kInput, 8, 6, kNext, 1, 5, kPrevious, 4, 3, 2, kNext, 0, kPrevious, kNext, kDone,
	/* 4 */ 9, kInput, 8, kNext, 7, kPrevious, 6, kNext, 5, kPrevious, 4, kNext, 3, kPrevious, kNext, 2, kPrevious, kNext, 1, kPrevious, 0, kNext, kDone,
	/* 5 */ 7, 9, kInput, 8, 6, kNext, 3, 5, kPrevious, 4, kNext, 2, kPrevious, 1, kNext, 0, kPrevious, kNext, kDone,
	/* 6 */ 9, kInput, 8, kNext, 7, kPrevious, 6, kNext, 5, kPrevious, kNext, 4, kPrevious, kNext, 3, kPrevious, 2, kNext, 1, kPrevious, 0, kNext, kDone,
	/* 7 */ 9, kInput, 8, kNext, 7, kPrevious, 6, kNext, 5, kPrevious, kNext, 4, kPrevious, 3, kNext, 0, 2, kPrevious, 1, kNext, kDone,
	/* 8 */ 9, kInput, 8, kNext, 7, kPrevious, kNext, 6, kPrevious, kNext, 5, kPrevious, 4, kNext, 3, kPrevious, 2, kNext, 1, kPrevious, 0, kNext, kDone,
	/* 9 */ 9, kInput, 8, kNext, 7, kPrevious, kNext, 6, kPrevious, 5, kNext, 4, kPrevious, 3, kNext, 0, 2, kPrevious, 1, kNext, kDone};

void iirHead(const float *input, float *output, const float *taps, const float *history) {
	float past[20];
	for (int tap = 0; tap < 10; tap++)
		past[9 - tap] = history[tap];

	const int8 *step = kHeadSteps;
	for (int position = 0; position < 10; position++) {
		float result = 0.0f;
		while (*step != kDone) {
			double sum = 0.0;
			bool first = true;
			for (; *step != kNext; step++) {
				double term;
				if (*step == kInput)
					term = d(input[position]);
				else if (*step == kPrevious)
					term = d(result);
				else
					term = product(taps[*step], past[10 + position - 1 - *step]);

				sum = first ? term : sum + term;
				first = false;
			}

			step++;
			result = (float)sum;
		}

		step++;
		output[position] = result;
		past[10 + position] = result;
	}
}

// The weights of the interpolation between two samples of the pitch (taps 4 and 5 from the middle,
// then 3 and 6, and so on outwards)
const float kHalfSampleMiddle = 0.588863432f;
const float kHalfSampleNear = -0.143458948f;
const float kHalfSampleFar = -0.0412485823f;
const float kHalfSampleOuter = -0.00682232762f;

} // End of anonymous namespace

// The nearest whole number for a positive number, up on a half; a number that is not positive is
// cut towards zero
int PureVoiceDecoder::roundHalfUp(float value) {
	const int truncated = (int)(int64)value;
	if (d(value) > 0.0 && d(value) - (double)truncated >= 0.5)
		return truncated + 1;

	return truncated;
}

// The synthesis filter and the poles of the formant filter: every output is the input and the
// outputs before it times the taps
void PureVoiceDecoder::filterIir(const float *input, float *output, int count, Filter &filter) {
	const int length = filter.length;

	if (length == 10 && gFastFilters) {
		const float *taps = filter.taps;
		iirHead(input, output, taps, filter.history);
		for (int n = 10; n < count; n++) {
			const double oldest = product(output[n - 10], taps[9]);
			const double older = product(output[n - 9], taps[8]);
			float sum = (float)(product(output[n - 8], taps[7]) + oldest + d(input[n]) + older + product(output[n - 7], taps[6]));
			sum = (float)(product(output[n - 6], taps[5]) + d(sum) + product(output[n - 5], taps[4]));
			sum = (float)(product(output[n - 4], taps[3]) + d(sum) + product(output[n - 3], taps[2]));
			output[n] = (float)(product(output[n - 2], taps[1]) + d(sum) + product(output[n - 1], taps[0]));
		}

		for (int j = 0; j < 10; j++)
			filter.history[j] = output[count - 1 - j];

		return;
	}

	if (length == 1) {
		// The tilt of the postfilter. The input and the output are the same samples.
		gFastFilters = false;
		const float tilt = filter.taps[0];
		output[0] = (float)(d(filter.history[0]) * d(tilt) + d(input[0]));
		for (int n = 1; n < count; n++)
			output[n] = (float)(d(input[n - 1]) * d(tilt) + d(input[n]));

		filter.history[0] = output[count - 1];
		return;
	}

	float buffer[300];
	for (int j = 0; j < length; j++)
		buffer[j] = filter.history[length - 1 - j];

	memcpy(&buffer[length], input, count * sizeof(float));
	float *accumulator = &buffer[length];
	for (int n = 0; n < count; n++) {
		const float *tap = &filter.taps[length - 1];
		const float *sample = &buffer[n];
		for (int j = 0; j < length; j++)
			*accumulator = (float)(d(*tap--) * d(*sample++) + d(*accumulator));

		output[n] = *accumulator++;
	}

	for (int j = 0; j < length; j++)
		filter.history[j] = buffer[length - 1 + count - j];
}

// The zeros of the formant filter: every output is the input and the inputs before it times the
// taps
void PureVoiceDecoder::filterFir(const float *input, float *output, int count, Filter &filter) {
	const int length = filter.length;
	float buffer[300];
	for (int j = 0; j < length; j++)
		buffer[j] = filter.history[length - 1 - j];

	memcpy(&buffer[length], input, count * sizeof(float));
	if (length == 10 && gFastFilters) {
		const float *c = filter.taps;
		for (int n = 0; n < count; n++) {
			float sum = (float)(product(buffer[n + 2], c[7]) + product(buffer[n], c[9]) + d(input[n]) + product(buffer[n + 1], c[8]) +
			                    product(buffer[n + 3], c[6]));
			sum = (float)(product(buffer[n + 4], c[5]) + d(sum) + product(buffer[n + 5], c[4]));
			const double nextToLast = product(buffer[n + 8], c[1]);
			const double last = product(buffer[n + 9], c[0]);
			sum = (float)(product(buffer[n + 6], c[3]) + d(sum) + product(buffer[n + 7], c[2]));
			output[n] = (float)(nextToLast + d(sum) + last);
		}
	} else {
		for (int n = 0; n < count; n++) {
			output[n] = input[n];
			for (int j = 0; j < length; j++)
				output[n] = (float)(d(filter.taps[length - 1 - j]) * d(buffer[n + j]) + d(output[n]));
		}
	}

	for (int j = 0; j < length; j++)
		filter.history[j] = buffer[length + count - 1 - j];
}

// The filter that shapes the noise: the taps read the same both ways, and the output is the sum of
// the taps times the samples
void PureVoiceDecoder::filterSymmetric(const float *input, float *output, int count, Filter &filter) {
	const int length = filter.length;
	const int kept = length - 1;
	float buffer[300];
	for (int j = 0; j < kept; j++)
		buffer[j] = filter.history[length - 2 - j];

	memcpy(&buffer[kept], input, count * sizeof(float));
	for (int n = 0; n < count; n++) {
		const float *tap = &filter.taps[length - 1];
		const float *sample = &buffer[n];
		output[n] = 0.0f;
		for (int j = 0; j < length; j++)
			output[n] = (float)(d(*sample++) * d(*tap--) + d(output[n]));
	}

	for (int j = 0; j < kept; j++)
		filter.history[j] = buffer[length + count - 2 - j];
}

// The pitch: every sample gets the sample one lag back, times the gain, added; the lag may be a
// whole number of samples or between two of them
void PureVoiceDecoder::filterPitch(const float *input, float *output, int count, PitchFilter &filter) {
	float buffer[400];
	const int history = kPitchHistory;
	for (int i = 0; i < history; i++)
		buffer[i] = filter.history[history - 1 - i];

	memcpy(&buffer[history], input, count * sizeof(float));
	if (filter.mode == 0) {
		for (int n = 0; n < count; n++) {
			const float value = (float)(d(buffer[history - filter.lag + n]) * d(filter.gain));
			const double sum = (double)roundHalfUp(value) + d(buffer[history + n]);
			buffer[history + n] = (float)sum;
			output[n] = (float)sum;
		}
	} else {
		for (int n = 0; n < count; n++) {
			const int base = history - filter.lag - 4 + n;
			const double interpolated = (d(buffer[base + 4]) + d(buffer[base + 3])) * d(kHalfSampleMiddle)
			                            - ((d(buffer[base + 6]) + d(buffer[base + 1])) * d(kHalfSampleFar)
			                               - (d(buffer[base + 5]) + d(buffer[base + 2])) * d(kHalfSampleNear)
			                               - (d(buffer[base + 7]) + d(buffer[base])) * d(kHalfSampleOuter));
			const double sum = interpolated * d(filter.gain) + d(buffer[history + n]);
			buffer[history + n] = (float)sum;
			output[n] = (float)sum;
		}
	}

	for (int i = 0; i < history; i++)
		filter.history[i] = buffer[history - 1 + count - i];
}

} // End of namespace QuickTimeModern
