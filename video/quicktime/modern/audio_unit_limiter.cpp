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

#include "video/quicktime/modern/audio_unit_limiter.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

const float kInitialSampleRate = 22050.0f;
const int32 kDelayLineMask = 0xFFF;
const int32 kInitialWriteIndex = 1000;
const float kInitialAttackSamples = 1000.0f;
const double kCeiling = 0.49799999594688416;   // the float 0.498

// The low 32 bits of the truncated value; a value that does not fit gives 0
int32 truncate(double value) {
	if (!(fabs(value) < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)(int64)value;
}

} // End of anonymous namespace

PeakLimiterProcessor::PeakLimiterProcessor() : _readIndex(0), _writeIndex(kInitialWriteIndex),
		_peakLevel(0.0f), _holdSamples(0), _gain(1.0f), _appliedAttackSamples(kInitialAttackSamples),
		_attackSamples(0.0f), _releaseSamples(0.0f), _preGain(1.0f) {
	_delayLine.resize(kDelayLineFrames);
	for (uint i = 0; i < _delayLine.size(); i++)
		_delayLine[i] = 0.0f;

	setControls(0.4f, 0.4f, 0.5f);
}

void PeakLimiterProcessor::setControls(float attack, float decay, float preGainControl) {
	_attackSamples = (float)((double)attack * attack * 500.0 + 5.0);
	_releaseSamples = (float)((double)decay * decay * 1000.0 + 5.0);
	_preGain = (float)pow(10.0, ((double)preGainControl - 0.5) * 4.0);
}

void PeakLimiterProcessor::process(const float *input, float *output, uint32 frames, uint32 channels) {
	float peak = _peakLevel;

	// A new attack length starts the delay line again
	if (_appliedAttackSamples < _attackSamples || _appliedAttackSamples > _attackSamples) {
		_readIndex = 0;
		_appliedAttackSamples = _attackSamples;
		_writeIndex = truncate(_attackSamples);
		for (uint i = 0; i < _delayLine.size(); i++)
			_delayLine[i] = 0.0f;
	}

	const float attackCoefficient = (float)(1.0 - pow(0.9, 1.0 / _attackSamples));
	const float releaseCoefficient = (float)(1.0 - pow(0.9, 1.0 / _releaseSamples));
	const float inversePreGain = (float)(1.0 / _preGain);

	// The gain is kept in double precision from one frame to the next
	double gain = _gain;

	for (uint32 remaining = frames; remaining; --remaining) {
		const double scaled = (double)*input * _preGain;
		double magnitude = scaled;
		bool peakCleared = false;

		input += channels;
		_delayLine[_writeIndex] = (float)scaled;
		const float delayed = _delayLine[_readIndex];

		if (!(magnitude > 0.0))
			magnitude = -magnitude;

		if (magnitude > peak) {
			peak = (float)magnitude;
			_holdSamples = truncate(_attackSamples);
		} else if (_holdSamples) {
			_holdSamples = _holdSamples - 1;
		} else {
			peak = 0.0f;
			peakCleared = true;
		}

		double change;
		if (!peakCleared && peak >= kCeiling)
			change = (kCeiling / peak - gain) * attackCoefficient;
		else
			change = (1.0 - gain) * releaseCoefficient;

		gain = gain + change;
		_writeIndex = (_writeIndex + 1) & kDelayLineMask;
		_readIndex = (_readIndex + 1) & kDelayLineMask;
		*output = (float)((double)delayed * inversePreGain * gain);
		output += channels;
	}

	_gain = (float)gain;
	_peakLevel = peak;
}

AudioPeakLimiter::AudioPeakLimiter() : AudioChannelEffectUnit(kInitialSampleRate) {
}

AudioChannelProcessor *AudioPeakLimiter::createChannelProcessor() {
	return new PeakLimiterProcessor();
}

} // End of namespace QuickTimeModern
