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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MP3_SYNTH_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MP3_SYNTH_H

#include "video/quicktime/modern/sound_mp3_tables.h"

namespace QuickTimeModern {

/**
 * The polyphase filter of the decoder: every time slot of 32 subband samples
 * of a channel goes through a 32 point transform into a ring of the vectors of
 * the last 16 slots, and 32 output samples are the sums of the vectors with the
 * coefficients of the window.
 */
class Mp3Synthesis {
public:
	Mp3Synthesis();

	void setFrameParameters(const Mp3FrameParameters *params) { _params = params; }

	void reset();

	/**
	 * Make the 18 time slots of a granule.
	 *
	 * @param subbandSamples  The samples of the slots of every channel, 576 per channel, 32 for
	 *                        each slot one after the other.
	 * @param output          Receives 32 samples of every channel for each of the 18 slots, the
	 *                        channels one after the other for every frame.
	 * @return where the samples end
	 */
	int16 *synthesizeGranule(const float *subbandSamples, int16 *output);

private:
	int _ringPosition;
	float _ring[2][512];
	const Mp3FrameParameters *_params;

	void window(int channelCount, int *results) const;
};

} // End of namespace QuickTimeModern

#endif
