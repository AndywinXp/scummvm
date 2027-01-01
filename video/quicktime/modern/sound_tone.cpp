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

// The coefficients are built with the doubles of the original, and a product that is added to
// another number must not be fused with it.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/modern/sound_tone.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

const int16 kGainLimit = 256;

// A coefficient in 15 bit fixed point: the value times the normalisation and the scale (1/2 or 1/4,
// a shelf is the mean of its two halves), rounded to the nearest and cut to 16 bits
int16 coefficient(double value, double normalization, double scale) {
	const double scaled = value * normalization * scale * 32768.0 + 0.5;
	return (int16)(int64)scaled;
}

// The five terms of a shelf for the inputs and outputs it keeps
uint32 shelfSum(const int16 *c, int16 input, int16 in1, int16 in2, int16 out1, int16 out2) {
	return (uint32)((int32)c[0] * input) + (uint32)((int32)c[1] * in1) + (uint32)((int32)c[2] * in2) - (uint32)((int32)c[3] * out1) -
		(uint32)((int32)c[4] * out2);
}

bool fitsShelfOutput(int32 value) {
	return value <= 0x7FFF && value > -32768;
}

// With g the power of the gain, t the tangent of the corner, r = t sqrt(2), s = t t and k the
// normalisation, the four sets of coefficients that the shelves can have

void bassBoost(int16 *c, double g, double t, double r, double s, double k) {
	const double root = sqrt(g + g) * t;
	const double scaled = g * s;

	c[0] = coefficient(scaled + root + 1.0, k, 0.5);
	c[1] = coefficient((scaled - 1.0) + (scaled - 1.0), k, 0.5);
	c[2] = coefficient((1.0 - root) + scaled, k, 0.5);
	c[3] = coefficient(s - 1.0 + (s - 1.0), k, 0.5);
	c[4] = coefficient((1.0 - r) + s, k, 0.5);
}

void bassCut(int16 *c, double g, double t, double r, double s, double k) {
	const double scaled = g * s;
	const double root = sqrt(g + g) * t;

	c[0] = coefficient(r + s + 1.0, k, 0.5);
	c[1] = coefficient(s - 1.0 + (s - 1.0), k, 0.5);
	c[2] = coefficient((1.0 - r) + s, k, 0.5);
	c[3] = coefficient((scaled - 1.0) + (scaled - 1.0), k, 0.5);
	c[4] = coefficient((1.0 - root) + scaled, k, 0.5);
}

void trebleBoost(int16 *c, double g, double t, double r, double s, double k) {
	const double root = sqrt(g + g) * t;

	c[0] = coefficient(root + g + s, k, 0.25);
	c[1] = coefficient(s - g + (s - g), k, 0.25);
	c[2] = coefficient(g - root + s, k, 0.25);
	c[3] = coefficient(s - 1.0 + (s - 1.0), k, 0.5);
	c[4] = coefficient((1.0 - r) + s, k, 0.5);
}

void trebleCut(int16 *c, double g, double t, double r, double s, double k, double secondK) {
	const double ratio = s / g;

	c[0] = coefficient(r + s + 1.0, k, 0.25);
	c[1] = coefficient(s - 1.0 + (s - 1.0), k, 0.25);
	c[2] = coefficient((1.0 - r) + s, k, 0.25);
	c[3] = coefficient((ratio - 1.0) + (ratio - 1.0), secondK, 0.5);
	c[4] = coefficient((1.0 - sqrt(2.0 / g) * t) + ratio, secondK, 0.5);
}

} // End of anonymous namespace

SoundToneFilter::SoundToneFilter() : _version(QuickTime::kVersion4_12), _on(false), _changed(false), _rate16(0), _bassGain(0.0f), _trebleGain(0.0f) {
	memset(_bass, 0, sizeof(_bass));
	memset(_treble, 0, sizeof(_treble));
	memset(_channel, 0, sizeof(_channel));
}

void SoundToneFilter::setVersion(QuickTime::Version version) {
	_version = version;
}

void SoundToneFilter::setControls(int16 bass, int16 treble) {
	if (bass == 0 && treble == 0) {
		_on = false;
		return;
	}

	if (!_on) {
		// A filter that is switched on starts clear
		_bassGain = 0.0f;
		_trebleGain = 0.0f;
		memset(_bass, 0, sizeof(_bass));
		memset(_treble, 0, sizeof(_treble));
		memset(_channel, 0, sizeof(_channel));
		_on = true;
		_changed = true;
	}

	// The gains come in steps of 1/32 dB; a bass that is out of range leaves both as they were,
	// a treble that is out of range leaves the treble and the coefficients as they were
	if (bass > kGainLimit || bass < -kGainLimit)
		return;

	_bassGain = (float)((double)(8 * (int32)bass) * 0.00390625);
	if (treble > kGainLimit || treble < -kGainLimit)
		return;

	_trebleGain = (float)((double)(8 * (int32)treble) * 0.00390625);
	_changed = true;
}

void SoundToneFilter::startSound(uint32 rate16) {
	_rate16 = rate16;
	_changed = true;
}

// The frames that a block holds: the filter takes 2048; a sound that is not filtered takes 256
// frames below 11025 Hz, 512 below 22050 Hz, 1024 below 44100 Hz and 2048 above
uint32 SoundToneFilter::blockFrames(uint32 rate16) const {
	if (_on)
		return 2048;

	if (rate16 >= 0xAC440000u)
		return 2048;

	if (rate16 >= 0x56220000u)
		return 1024;

	if (rate16 >= 0x2B110000u)
		return 512;

	return 256;
}

void SoundToneFilter::updateCoefficients() {
	// The numbers that the original hands from one step to the next are floats
	const double rate = (double)_rate16 * 0.0000152587890625;
	const float rateAsFloat = (float)rate;
	const double bassTangent = tan(1036.7255756846316 / rate);
	float tangent = (float)bassTangent;
	float tangentSquared = (float)(bassTangent * (double)tangent);
	float tangentTimesRoot2 = (float)((double)tangent * 1.414213562373095);

	if (_bassGain < 0.0f) {
		const double power = pow(10.0, -(double)_bassGain * 0.05);
		const float powerAsFloat = (float)power;
		const float normalization = (float)(1.0 / (sqrt(power + power) * (double)tangent + (double)powerAsFloat * (double)tangentSquared + 1.0));

		bassCut(_bass, powerAsFloat, tangent, tangentTimesRoot2, tangentSquared, normalization);
	} else {
		const float normalization = (float)(1.0 / ((double)tangentTimesRoot2 + (double)tangentSquared + 1.0));
		const float power = (float)pow(10.0, (double)_bassGain * 0.05);

		bassBoost(_bass, power, tangent, tangentTimesRoot2, tangentSquared, normalization);
	}

	// The treble turns at 0.325 times the rate of the sound, at most 6000 Hz
	double corner = (double)rateAsFloat * 0.5 * 0.65;
	if (corner > 6000.0)
		corner = 6000.0;

	const double trebleTangent = tan(corner * 3.141592653589793 / (double)rateAsFloat);
	tangent = (float)trebleTangent;
	tangentSquared = (float)(trebleTangent * (double)tangent);
	tangentTimesRoot2 = (float)((double)tangent * 1.414213562373095);

	if (_trebleGain < 0.0f) {
		const double power = pow(10.0, -(double)_trebleGain * 0.05);
		const float powerAsFloat = (float)power;
		const float secondNormalization = (float)(1.0 / (sqrt(2.0 / power) * (double)tangent + (double)tangentSquared / (double)powerAsFloat + 1.0));
		const float normalization = (float)(1.0 / (sqrt((double)powerAsFloat + (double)powerAsFloat) * (double)tangent + (double)powerAsFloat + (double)tangentSquared));

		trebleCut(_treble, powerAsFloat, tangent, tangentTimesRoot2, tangentSquared, normalization, secondNormalization);
	} else {
		const float normalization = (float)(1.0 / ((double)tangentTimesRoot2 + (double)tangentSquared + 1.0));
		const float power = (float)pow(10.0, (double)_trebleGain * 0.05);

		trebleBoost(_treble, power, tangent, tangentTimesRoot2, tangentSquared, normalization);
	}
}

void SoundToneFilter::process(const int16 *source, int16 *destination, uint32 frames, uint8 bits, uint16 channels, int16 *filtered) {
	if (_changed) {
		updateCoefficients();
		_changed = false;
	}

	if (bits == 8)
		processBytes(source, destination, frames, channels, filtered);
	else
		processWords(source, destination, frames, channels, filtered);
}

// A sound of unsigned bytes goes through the filters as 16 bit numbers: the byte written in both
// halves of the word, turned to signed. The mono sound feeds its treble shelf with the byte
// itself, shifted, and keeps the new output of that shelf as its older one; the stereo sound does
// neither.
void SoundToneFilter::processBytes(const int16 *source, int16 *destination, uint32 frames, uint16 channels, int16 *filtered) {
	const bool mono = channels == 1;
	const uint16 count = mono ? 1 : 2;

	for (uint32 i = 0; i < frames; i++) {
		for (uint16 c = 0; c < count; c++) {
			ChannelHistory &history = _channel[c];
			const uint8 sample = (uint8)source[i * count + c];
			const uint8 flipped = (uint8)(sample ^ 0x80);
			const int16 expanded = (int16)(uint16)((flipped << 8) | flipped);
			const int16 bassInput = (int16)(expanded >> 4);
			const int16 trebleInput = mono ? (int16)(sample >> 3) : (int16)(expanded >> 3);

			const uint32 bassSum = shelfSum(_bass, bassInput, history.bass.in1, history.bass.in2, history.bass.out1, history.bass.out2);
			const int32 bassOutput = (int32)(bassSum + 0x2000u) >> 14;
			const int16 olderBassOutput = history.bass.out1;
			if (fitsShelfOutput(bassOutput))
				history.bass.out1 = (int16)bassOutput;

			history.bass.out2 = olderBassOutput;
			history.bass.in2 = history.bass.in1;
			history.bass.in1 = bassInput;

			const uint32 trebleSum = shelfSum(_treble, trebleInput, history.treble.in1, history.treble.in2, history.treble.out1, history.treble.out2);
			const int32 trebleOutput = (int32)(trebleSum + 0x2000u) >> 14;
			const int16 olderTrebleOutput = history.treble.out1;
			if (fitsShelfOutput(trebleOutput))
				history.treble.out1 = (int16)trebleOutput;

			history.treble.out2 = mono ? history.treble.out1 : olderTrebleOutput;
			history.treble.in2 = history.treble.in1;
			history.treble.in1 = trebleInput;

			const int32 mixed = (int32)(trebleSum + bassSum + 1024u) >> 11;
			int16 kept;
			if (mixed > 0x7FFF) {
				destination[i * count + c] = 0xFF;
				kept = 0x7FFF;
			} else if (mixed > -32768) {
				destination[i * count + c] = (int16)(uint8)((mixed + 0x8000) >> 8);
				kept = (int16)mixed;
			} else {
				destination[i * count + c] = 0;
				kept = (int16)0x8000;
			}

			if (filtered)
				filtered[i * count + c] = kept;
		}
	}
}

// The mono sound of 4.1.2 keeps the new output of the treble shelf as its older one
void SoundToneFilter::processWords(const int16 *source, int16 *destination, uint32 frames, uint16 channels, int16 *filtered) {
	const bool mono = channels == 1;
	const uint16 count = mono ? 1 : 2;
	const bool lateOlderOutput = mono && _version < QuickTime::kVersion5_02;

	for (uint32 i = 0; i < frames; i++) {
		for (uint16 c = 0; c < count; c++) {
			ChannelHistory &history = _channel[c];
			const int16 sample = source[i * count + c];
			const int16 bassInput = (int16)(sample >> 4);
			const int16 trebleInput = (int16)(sample >> 3);

			const uint32 bassSum = shelfSum(_bass, bassInput, history.bass.in1, history.bass.in2, history.bass.out1, history.bass.out2);
			const int32 bassOutput = (int32)(bassSum + 0x2000u) >> 14;
			const int16 olderBassOutput = history.bass.out1;
			if (fitsShelfOutput(bassOutput))
				history.bass.out1 = (int16)bassOutput;

			history.bass.out2 = olderBassOutput;
			history.bass.in2 = history.bass.in1;
			history.bass.in1 = bassInput;

			const uint32 trebleSum = shelfSum(_treble, trebleInput, history.treble.in1, history.treble.in2, history.treble.out1, history.treble.out2);
			const int32 trebleOutput = (int32)(trebleSum + 0x2000u) >> 14;
			const int16 olderTrebleOutput = history.treble.out1;
			if (fitsShelfOutput(trebleOutput))
				history.treble.out1 = (int16)trebleOutput;

			history.treble.out2 = lateOlderOutput ? history.treble.out1 : olderTrebleOutput;
			history.treble.in2 = history.treble.in1;
			history.treble.in1 = trebleInput;

			const int32 mixed = (int32)(trebleSum + bassSum + 1024u) >> 11;
			destination[i * count + c] = (int16)CLIP<int32>(mixed, -32768, 32767);
			if (filtered)
				filtered[i * count + c] = destination[i * count + c];
		}
	}
}

} // End of namespace QuickTimeModern
