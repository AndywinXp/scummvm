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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_VOICE_MATH_H
#define VIDEO_QUICKTIME_MODERN_DLS_VOICE_MATH_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * Truncate a number toward zero to a 32 bit integer the way the original does it:
 * a number that does not fit 64 bits, or is not a number, gives 0.
 */
int32 dlsTruncate(double value);

/** The frequency ratio of an interval in cents. */
double dlsCentsToRatio(double cents);

/** Decibels of a linear gain; a gain of 0 is -1000 decibels. */
double dlsLinearToDecibels(double linear);

double dlsDecibelsToLinear(double decibels);

/** The shapes that a controller value is passed through. */
enum DLSCurve {
	kDLSCurveLinear = 0,
	kDLSCurveConcave = 1,
	kDLSCurveConvex = 2,
	kDLSCurveSwitch = 3
};

/**
 * A controller value between 0 and 1 as a number that a gain or a pitch uses.
 *
 * @param bipolar  The value is mapped to -1..1 before the curve, and the sign is put back after it.
 * @param invert   The value is turned to 1 minus itself first.
 */
double dlsControllerTransform(float value, bool bipolar, bool invert, int curve);

/** A controller that has one byte (the value is scaled by 1/127). */
struct DLSByteController {
	uint8 value;

	DLSByteController() : value(0) {}

	double evaluate(bool bipolar, bool invert, int curve) const;
};

/** A controller of two 7 bit halves (the value is scaled by 1/16384). */
struct DLSWordController {
	uint8 msb;
	uint8 lsb;

	DLSWordController() : msb(0), lsb(0) {}

	bool operator==(const DLSWordController &other) const { return msb == other.msb && lsb == other.lsb; }
	bool operator!=(const DLSWordController &other) const { return !(*this == other); }

	double evaluate(bool bipolar, bool invert, int curve) const;
};

} // End of namespace QuickTimeModern

#endif
