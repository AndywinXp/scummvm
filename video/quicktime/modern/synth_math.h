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

#ifndef VIDEO_QUICKTIME_MODERN_SYNTH_MATH_H
#define VIDEO_QUICKTIME_MODERN_SYNTH_MATH_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The fixed point routines of the Toolbox that the software synthesizer uses,
 * with the rounding of the original. The products and quotients that the
 * Toolbox computes in double precision are in video/quicktime/common/fixmath.h.
 */

/**
 * log2 of a 16.16 number, 16.16; a value that is not positive gives the most
 * negative number.
 */
QuickTime::Fixed synthFixLog2(QuickTime::Fixed value);

/** 2 to the power of a 16.16 number, saturating at 0x7FFFFFFF. */
QuickTime::Fixed synthFixExp2(QuickTime::Fixed value);

/** base to the power of exponent, both 16.16. */
QuickTime::Fixed synthFixPow(QuickTime::Fixed base, QuickTime::Fixed exponent);

/** The cosine of an angle in radians (16.16) as a 2.30 number. */
int32 synthFracCos(int32 radians);

/**
 * value * multiplier / divisor with a 64 bit product, rounded; the quotient
 * saturates.
 */
int32 synthMulDivRound(int32 value, int32 multiplier, int32 divisor);

/**
 * a * b / divisor of unsigned numbers, 0x7FFFFFFF when the quotient does not
 * fit.
 */
int32 synthUnsignedMulDiv(uint32 a, uint32 b, uint32 divisor);

/** The sum of two 32 bit numbers, clamped at the ends of the range. */
inline int32 synthSaturatingAdd(int32 a, int32 b) {
	int32 sum = (int32)((uint32)a + (uint32)b);
	if ((a >= 0) == (b >= 0) && (sum >= 0) != (a >= 0))
		return sum >= 0 ? (int32)0x80000000 : 0x7FFFFFFF;

	return sum;
}

} // End of namespace QuickTimeModern

#endif
