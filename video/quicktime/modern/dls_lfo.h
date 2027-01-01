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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_LFO_H
#define VIDEO_QUICKTIME_MODERN_DLS_LFO_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The shape of a low frequency oscillator, its frequency in Hz and its delay in
 * seconds.
 */
struct DLSLfoParams {
	enum Shape {
		kSine = 0,
		kSaw = 1,
		kTriangle = 2,
		kSquare = 3
	};

	int32 shape;
	float frequency;
	float delay;

	/**
	 * The oscillator of every layer: a sine of 5 Hz that starts after 10 ms.
	 */
	static const DLSLfoParams &standard();
};

/** A low frequency oscillator whose output is a number from 0 to 1. */
class DLSLfo {
public:
	const DLSLfoParams *params;
	float delayRemaining; // The delay counts up from its negative to 0.
	float phase;
	float output;

	DLSLfo();

	/** Start again from the beginning. */
	void reset();

	/**
	 * Make the output for the end of a block, and move the phase by its time.
	 */
	void advance(float seconds);

	/** The output as a controller value. */
	double evaluate(bool bipolar, bool invert, int curve) const;
};

} // End of namespace QuickTimeModern

#endif
