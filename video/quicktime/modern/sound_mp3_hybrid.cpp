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

#include "video/quicktime/modern/sound_mp3_hybrid.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

// The numbers of the transforms are floats; the sums of a function are worked out in doubles and stored as floats
const float kCos10Degrees = 0.9848077f;
const float kCos20Degrees = 0.9396926f;
const float kCos30Degrees = 0.8660254f;
const float kCos40Degrees = 0.76604444f;
const float kCos50Degrees = 0.64278764f;
const float kCos60Degrees = 0.5f;
const float kCos70Degrees = 0.34202015f;
const float kCos80Degrees = 0.17364818f;
const float kShortTwiddle0 = 1.9318516f;
const float kShortTwiddle1 = 1.4142135f;
const float kShortTwiddle2 = 0.5176381f;
const float kSqrt3 = 1.7320508f;
const float kLongTwiddle[9] = {1.9923894f, 1.9318516f, 1.8126156f, 1.6383041f, 1.4142135f, 1.1471529f, 0.84523654f, 0.5176381f, 0.17431149f};
const float kHalf = 0.5f;

} // End of anonymous namespace

Mp3Hybrid::Mp3Hybrid() : _params(nullptr) {
	memset(_transformBuffer, 0, sizeof(_transformBuffer));
	reset();
}

void Mp3Hybrid::reset() {
	memset(_overlap, 0, sizeof(_overlap));
}

void Mp3Hybrid::synthesizeGranule(int channel, const Mp3GranuleInfo &granule, float *spectrum) {
	const int subbandCount = 32;
	int codedSubbandCount = subbandCount;
	if (codedSubbandCount >= granule.subbandCount + 1)
		codedSubbandCount = granule.subbandCount + 1;

	// A mixed block is long in its lowest subbands, which are four at 8 kHz
	int mixedLongSubbands = 2;
	if (_params->bandTableGroup == 2 && _params->samplingFrequencyIndex == 2)
		mixedLongSubbands = 4;

	for (int subband = 0; subband < subbandCount; subband++) {
		float *overlap = _overlap[channel][subband];
		float *lines = spectrum + 18 * subband;
		int blockType = granule.blockType;
		if (granule.windowSwitching && granule.mixedBlock && subband < mixedLongSubbands)
			blockType = 0;

		if (subband >= codedSubbandCount) {
			for (int i = 0; i < 18; i++) {
				lines[i] = overlap[i];
				overlap[i] = 0;
			}
		} else if (blockType == 2) {
			imdct12Short(overlap, lines, kMp3ShortWindow);
		} else {
			imdct36Long(overlap, lines, kMp3LongWindows[blockType]);
		}

		if (subband & 1) {
			for (int i = 0; i < 9; i++)
				lines[1 + 2 * i] = -lines[1 + 2 * i];
		}
	}
}

void Mp3Hybrid::imdct12Window(const float *input, float *output, const float *window) {
	const double x5 = input[15];
	const double sub12 = input[12] - x5;
	const double sub9 = input[9] - sub12;
	const double sub6 = input[6] - sub9;
	const double sub3 = input[3] - sub6;
	const double sub0 = input[0] - sub3;
	const double alt9 = sub9 - x5;
	const double alt3 = sub3 - alt9;
	const double sqrt3Sub6 = sub6 * kSqrt3;
	const double sqrt3Alt9 = kSqrt3 * alt9;
	const double a = sub12 + sqrt3Sub6 + sub0;
	const double b = sub0 - (sub12 + sub12);
	const double c = sub12 + sub0 - sqrt3Sub6;
	const double d = (x5 + sqrt3Alt9 + alt3) * kShortTwiddle0;
	const double e = (alt3 - (x5 + x5)) * kShortTwiddle1;
	const double f = (x5 + alt3 - sqrt3Alt9) * kShortTwiddle2;
	const double eb = e + b;
	const double cf = c - f;
	const double fc = f + c;
	const double be = b - e;
	const double ad = a - d;
	const double da = d + a;

	output[8] = (float)(da * window[8] + output[8]);
	output[9] = (float)(da * window[9] + output[9]);
	output[7] = (float)(eb * window[7] + output[7]);
	output[10] = (float)(eb * window[10] + output[10]);
	output[6] = (float)(fc * window[6] + output[6]);
	output[11] = (float)(fc * window[11] + output[11]);
	output[0] = (float)(cf * window[0] + output[0]);
	output[5] = (float)(cf * window[5] + output[5]);
	output[1] = (float)(be * window[1] + output[1]);
	output[4] = (float)(be * window[4] + output[4]);
	output[2] = (float)(ad * window[2] + output[2]);
	output[3] = (float)(ad * window[3] + output[3]);
}

void Mp3Hybrid::imdct36Long(float *overlap, float *spectrum, const float *window) {
	float *s = spectrum;

	// The lines are summed from the top: every one takes the one above it away
	double run = (double)s[16] - s[17];
	s[16] = (float)run;
	const double odd = s[15] - run;
	double next = s[14] - odd;
	s[14] = (float)next;
	run = s[13] - next;
	s[13] = (float)run;
	next = s[12] - run;
	s[12] = (float)next;
	run = s[11] - next;
	s[11] = (float)run;
	next = s[10] - run;
	s[10] = (float)next;
	run = s[9] - next;
	s[9] = (float)run;
	next = s[8] - run;
	s[8] = (float)next;
	run = s[7] - next;
	s[7] = (float)run;
	next = s[6] - run;
	s[6] = (float)next;
	run = s[5] - next;
	s[5] = (float)run;
	next = s[4] - run;
	s[4] = (float)next;
	run = s[3] - next;
	s[3] = (float)run;
	next = s[2] - run;
	s[2] = (float)next;
	run = s[1] - next;
	s[1] = (float)run;
	s[0] = (float)(s[0] - run);

	run = odd - s[17];
	s[15] = (float)run;
	next = s[13] - run;
	s[13] = (float)next;
	run = s[11] - next;
	s[11] = (float)run;
	next = s[9] - run;
	s[9] = (float)next;
	run = s[7] - next;
	s[7] = (float)run;
	next = s[5] - run;
	s[5] = (float)next;
	run = s[3] - next;
	s[3] = (float)run;
	s[0] = (float)((double)s[0] * kHalf);
	s[1] = (float)(((double)s[1] - run) * kHalf);

	dct9(s, _transformBuffer + 36);
	dct9(s + 1, _transformBuffer + 45);
	for (int i = 0; i < 9; i++)
		_transformBuffer[45 + i] = (float)((double)kLongTwiddle[i] * _transformBuffer[45 + i]);

	windowOverlapAdd36(overlap, spectrum, window);
}

void Mp3Hybrid::imdct12Short(float *overlap, float *spectrum, const float *window) {
	float *buffer = _transformBuffer;
	memset(buffer, 0, 36 * sizeof(float));

	float *output = buffer + 6;
	for (int i = 0; i < 3; i++) {
		imdct12Window(spectrum + i, output, window);
		output += 6;
	}

	for (int i = 0; i < 18; i++) {
		spectrum[i] = (float)((double)buffer[i] + overlap[i]);
		overlap[i] = buffer[i + 18];
	}
}

void Mp3Hybrid::dct9(const float *input, float *output) {
	const double x0 = input[0];
	const double x1 = input[2];
	const double x2 = input[4];
	const double x3 = input[6];
	const double x4 = input[8];
	const double x5 = input[10];
	const double x6 = input[12];
	const double x7 = input[14];
	const double x8 = input[16];

	output[4] = (float)(x0 - x2 + x4 - x6 + x8);

	const double q = (x2 - x4 - x8) * kCos60Degrees + (x0 - x6);
	const double r = (x1 - x5 - x7) * kCos30Degrees;
	output[1] = (float)(r + q);
	output[7] = (float)(q - r);

	double t = kCos80Degrees * x8 + kCos40Degrees * x4 + kCos60Degrees * x6 + kCos20Degrees * x2 + x0;
	double u = kCos10Degrees * x1 + kCos70Degrees * x7 + kCos30Degrees * x3 + kCos50Degrees * x5;
	output[0] = (float)(u + t);
	output[8] = (float)(t - u);

	t = x0 - kCos80Degrees * x2 - kCos20Degrees * x4 + kCos40Degrees * x8 + kCos60Degrees * x6;
	u = kCos50Degrees * x1 - kCos30Degrees * x3 - kCos70Degrees * x5 + kCos10Degrees * x7;
	output[2] = (float)(u + t);
	output[6] = (float)(t - u);

	t = x0 - kCos40Degrees * x2 + kCos80Degrees * x4 + kCos60Degrees * x6 - kCos20Degrees * x8;
	u = kCos70Degrees * x1 - kCos30Degrees * x3 + kCos10Degrees * x5 - kCos50Degrees * x7;
	output[3] = (float)(u + t);
	output[5] = (float)(t - u);
}

void Mp3Hybrid::windowOverlapAdd36(float *overlap, float *spectrum, const float *window) {
	const float *first = _transformBuffer + 36;
	const float *second = _transformBuffer + 45;

	for (int k = 0; k < 9; k++) {
		const int j = 8 - k;
		const double difference = (double)first[j] - second[j];
		const double sum = (double)second[j] + first[j];
		spectrum[k] = (float)(difference * window[k] + overlap[k]);
		spectrum[17 - k] = (float)(difference * window[17 - k] + overlap[17 - k]);
		overlap[k] = (float)(sum * window[18 + k]);
		overlap[17 - k] = (float)(sum * window[35 - k]);
	}
}

} // End of namespace QuickTimeModern
