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

#ifndef VIDEO_QUICKTIME_VR_NUMERICS_H
#define VIDEO_QUICKTIME_VR_NUMERICS_H

#include "common/scummsys.h"

/**
 * @file
 * The arithmetic that every renderer of the original shares.
 *
 * The original worked out its tables with the floating point unit set to 53
 * bits: every intermediate is a double, every store to a 4-byte variable is a
 * float, and a conversion to an integer truncates. The code that follows it
 * does the same, in the same order, and a file that works out such a table
 * starts with the pragma that keeps the compiler from fusing a product and a
 * sum into one rounding.
 */

namespace QuickTimeVr {

/**
 * Convert a double to an integer as the original did.
 *
 * The value is truncated to 64 bits and the low 32 bits are kept, so a value
 * that does not fit wraps; a number that is not finite gives 0.
 */
inline int32 ftol32(double value) {
	if (!(value > -9223372036854775808.0 && value < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)(int64)value;
}

/**
 * Turn an angle given in degrees into the radians that a view keeps.
 *
 * @param folded  True when the release folds the factor into one constant
 *                (5.02); false for the product of the two constants of the
 *                earlier releases.
 * @return the angle as a float, rounded as the original stored it
 */
float degreesToRadians(float degrees, bool folded);

/**
 * Turn an angle in radians into degrees as a host reads it.
 *
 * The result is cut down to a multiple of 1/65536 of a degree, which is why a
 * view set to 5 degrees reads back as 4.99998474.
 *
 * @param folded   As for degreesToRadians().
 */
float radiansToDegrees(float radians, bool folded);

} // End of namespace QuickTimeVr

#endif
