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

// The sums of products are taken in double precision without fused multiply-add, in the order
// of the original.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/modern/audio_unit_reverb.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

const float kInitialSampleRate = 22050.0f;
const int32 kUnitLines = 8;

} // End of anonymous namespace

PrimeTable::PrimeTable() {
	Common::Array<byte> isCandidate;
	isCandidate.resize(kSieveSize);
	for (int32 number = 0; number < kSieveSize; number++)
		isCandidate[number] = 1;

	for (int32 number = 2; number < kSieveSize && _primes.size() < kCount; number++) {
		if (!isCandidate[number])
			continue;

		_primes.push_back(number);
		for (int32 multiple = 2 * number; multiple < kSieveSize; multiple += number)
			isCandidate[multiple] = 0;
	}
}

int32 PrimeTable::nearestPrime(int32 value) const {
	int32 found = -1;
	for (uint index = 0; index < _primes.size(); index++) {
		if (_primes[index] > value) {
			found = (int32)index;
			break;
		}
	}

	if (found == 0)
		return _primes[0];

	if (found == -1)
		return _primes[_primes.size() - 1];

	const int32 above = _primes[found];
	const int32 below = _primes[found - 1];
	if (above - value >= value - below)
		return below;

	return above;
}

MatrixReverb::MatrixReverb(float sampleRate, int32 lineCount) : _sampleRate(sampleRate),
		_lineCount(0), _lineLength(0), _lineMask(0), _writePosition(0), _echoMask(0) {
	for (int32 i = 0; i < 6; i++)
		_coefficients[i] = 0.0f;

	for (int32 i = 0; i < kMaxLines; i++) {
		_delayLengths[i] = 0;
		_readPositions[i] = 0;
	}

	for (int32 i = 0; i < kEchoTaps; i++)
		_echoTaps[i] = 0;

	allocateLineBuffers(lineCount);
	setCoefficients();
	computeEchoTaps();
	computeDelayLengths();
}

void MatrixReverb::allocateLineBuffers(int32 lines) {
	_lineCount = lines;
	if (lines == 4 || lines == 8 || lines == 12)
		_lineLength = 4096;

	if (_sampleRate > 22050.0)
		_lineLength *= 2;

	_lineMask = _lineLength - 1;
	_writePosition = _lineMask;

	for (int32 line = 0; line < kMaxLines; line++)
		_lineBuffers[line].clear();

	for (int32 line = 0; line < _lineCount; line++) {
		_lineBuffers[line].resize(_lineLength);
		for (int32 i = 0; i < _lineLength; i++)
			_lineBuffers[line][i] = 0.0f;
	}

	_echoBuffer.resize(kEchoLength);
	for (int32 i = 0; i < kEchoLength; i++)
		_echoBuffer[i] = 0.0f;

	_echoMask = kEchoLength - 1;
}

void MatrixReverb::setSampleRate(float rate) {
	_sampleRate = rate;
	computeEchoTaps();
}

// The taps are spread over 60 ms with a curve that crowds them near the end
void MatrixReverb::computeEchoTaps() {
	const float span = (float)(_sampleRate * 0.06);

	for (int32 tap = 0; tap < kEchoTaps; tap++) {
		const int64 offset = (int64)(pow((double)tap * 0.125, (double)0.3f) * span);
		_echoTaps[tap] = ((uint16)_echoMask - (uint16)offset) & 0xFFF;
	}
}

void MatrixReverb::setCoefficients() {
	_coefficients[0] = 0.5f;

	switch (_lineCount) {
	case 4:
		_coefficients[3] = 0.35f;
		_coefficients[1] = 0.2f;
		_coefficients[2] = 0.2f;
		_coefficients[4] = 0.8f;
		_coefficients[5] = 1.0f;
		break;
	case 8:
		_coefficients[1] = 0.5f;
		_coefficients[2] = 0.25f;
		_coefficients[3] = 0.65f;
		_coefficients[4] = 0.4f;
		_coefficients[5] = 1.0f;
		break;
	case 12:
		_coefficients[1] = 0.5f;
		_coefficients[2] = 0.15f;
		_coefficients[3] = 0.65f;
		_coefficients[4] = 0.6f;
		_coefficients[5] = 1.0f;
		break;
	default:
		break;
	}
}

void MatrixReverb::computeDelayLengths() {
	static const PrimeTable primes;
	const float lengthScale = (float)(_coefficients[3] * 0.2 * _sampleRate);
	const float lengthOffset = (float)((_coefficients[2] * 0.1 + 0.003) * _sampleRate);
	const float exponent = _coefficients[4] + _coefficients[4];

	for (int32 line = 0; line < _lineCount; line++) {
		const double position = pow((double)line / (double)_lineCount, exponent);
		const int32 length = primes.nearestPrime((int32)(int64)(position * lengthScale + lengthOffset));

		_delayLengths[line] = length;
		_readPositions[line] = _lineMask & (_lineLength + _writePosition - length);
	}
}

double MatrixReverb::decayTime() const {
	return (5.0 - 0.05) * _coefficients[1] + 0.05;
}

double MatrixReverb::lineGain(int32 delayLength) const {
	return pow(10.0, (double)delayLength / _sampleRate * -3.0 / decayTime());
}

void MatrixReverb::process(const float *input, float *output, uint32 frames) {
	const int32 lines = _lineCount;
	if (lines != 4 && lines != 8 && lines != 12)
		return;

	const float outputScale = (float)(2.0 / (double)lines * 0.7);
	const float feedbackScale = (float)(-2.0 / (double)lines);
	const float groupScale = lines == 4 ? outputScale + outputScale : outputScale;
	const int32 half = lines / 2;

	float gains[kMaxLines];
	float *buffers[kMaxLines];
	int32 positions[kMaxLines];
	float lineOutput[kMaxLines];

	for (int32 line = 0; line < lines; line++) {
		gains[line] = (float)lineGain(_delayLengths[line]);
		buffers[line] = _lineBuffers[line].data();
		positions[line] = _readPositions[line];
	}

	for (uint32 frame = 0; frame < frames; frame++) {
		// The last line is added in double precision and the others as floats
		const double lastProduct =
				(double)gains[lines - 1] * buffers[lines - 1][positions[lines - 1]];
		for (int32 line = 0; line < lines - 1; line++)
			lineOutput[line] = gains[line] * buffers[line][positions[line]];

		lineOutput[lines - 1] = (float)lastProduct;

		double sum = lastProduct;
		for (int32 line = lines - 2; line >= 0; line--)
			sum += lineOutput[line];

		const double feedbackExact = sum * feedbackScale;
		const float feedback = (float)feedbackExact;
		const double leftInput = input[0] + feedbackExact;
		const float rightInput = feedback + input[1];

		for (int32 line = 0; line < lines; line++) {
			const bool left = (line % 2) == 0 && line < 8;
			const double lineInput = left ? leftInput : (double)rightInput;
			buffers[line][_writePosition] = (float)(lineInput + lineOutput[line]);
		}

		for (int32 line = 0; line < lines; line++)
			positions[line] = _lineMask & (positions[line] + 1);

		_writePosition = _lineMask & (_writePosition + 1);

		// The even lines add to an output and the odd ones subtract
		double leftOutput = lineOutput[0];
		double rightOutput = lineOutput[half];
		for (int32 line = 1; line < half; line++)
			leftOutput += (line % 2) == 0 ? lineOutput[line] : -lineOutput[line];

		for (int32 line = half + 1; line < lines; line++)
			rightOutput += (line % 2) == 0 ? lineOutput[line] : -lineOutput[line];

		output[0] = (float)(leftOutput * groupScale + output[0]);
		output[1] = (float)(rightOutput * groupScale + output[1]);
		input += 2;
		output += 2;
	}

	for (int32 line = 0; line < lines; line++)
		_readPositions[line] = positions[line];
}

AudioMatrixReverb::AudioMatrixReverb() : AudioEffectUnit(kInitialSampleRate),
		_reverb(new MatrixReverb(kInitialSampleRate, kUnitLines)) {
}

AudioMatrixReverb::~AudioMatrixReverb() {
	delete _reverb;
}

int32 AudioMatrixReverb::convertInput(const float *input, float *output, uint32 frames,
		uint32 channels) {
	if (channels != kChannels)
		return kAudioUnitFormatNotSupported;

	for (uint32 i = 0; i < frames * kChannels; i++)
		output[i] = 0.0f;

	_reverb->process(input, output, frames);
	return kAudioUnitOk;
}

} // End of namespace QuickTimeModern
