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

#ifndef VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_LIMITER_H
#define VIDEO_QUICKTIME_MODERN_AUDIO_UNIT_LIMITER_H

#include "common/array.h"

#include "video/quicktime/modern/audio_unit.h"

namespace QuickTimeModern {

/**
 * A limiter that looks ahead. The input goes into a delay line and comes out `attack` samples
 * later, multiplied by a gain that has already followed the peak that was coming: the gain moves
 * towards 0.498 / peak while a peak above 0.498 is held and back towards 1 otherwise.
 */
class PeakLimiterProcessor : public AudioChannelProcessor {
public:
	enum {
		kDelayLineFrames = 4096
	};

	PeakLimiterProcessor();

	/**
	 * The attack and the decay are between 0 and 1 and are squared and scaled to samples; the
	 * pre gain is in decibels / 40 around 0.5.
	 */
	void setControls(float attack, float decay, float preGainControl);

	void process(const float *input, float *output, uint32 frames, uint32 channels) override;

private:
	Common::Array<float> _delayLine;
	int32 _readIndex;
	int32 _writeIndex;
	float _peakLevel;
	int32 _holdSamples;
	float _gain;
	float _appliedAttackSamples;   // The attack that the delay line was set up for.
	float _attackSamples;
	float _releaseSamples;
	float _preGain;
};

class AudioPeakLimiter : public AudioChannelEffectUnit {
public:
	AudioPeakLimiter();

protected:
	AudioChannelProcessor *createChannelProcessor() override;
};

} // End of namespace QuickTimeModern

#endif
