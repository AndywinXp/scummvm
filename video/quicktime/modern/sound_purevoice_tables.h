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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_PUREVOICE_TABLES_H
#define VIDEO_QUICKTIME_MODERN_SOUND_PUREVOICE_TABLES_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The vectors of the five stages of the line spectrum codebook: a pair of
 * numbers for every index.
 */
extern const float kPureVoiceLspStage0[128];
extern const float kPureVoiceLspStage1[256];
extern const float kPureVoiceLspStage2[256];
extern const float kPureVoiceLspStage3[128];
extern const float kPureVoiceLspStage4[128];

/**
 * The pulses of the fixed codebook of the half and of the full rate, as a ring.
 */
extern const float kPureVoiceCodebookHalf[128];
extern const float kPureVoiceCodebookFull[128];

/** The gain in dB (0 to 66) as a factor. */
extern const float kPureVoiceGainOfDecibel[68];

/** The taps of the filter that shapes the noise of the quarter rate. */
extern const float kPureVoiceNoiseShaping[21];

/** The cosine of an angle of 512 steps to a turn. */
extern const float kPureVoiceCosine[512];

/**
 * What a frame that is lost does to the next ones: the decay of the line
 * spectrum and the largest pitch gain, by the number of frames lost in a row.
 */
extern const float kPureVoiceErasureLspDecay[4];
extern const float kPureVoiceErasurePitchGain[4];

} // End of namespace QuickTimeModern

#endif
