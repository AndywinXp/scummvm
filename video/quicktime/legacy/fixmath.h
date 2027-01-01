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

#ifndef VIDEO_QUICKTIME_LEGACY_FIXMATH_H
#define VIDEO_QUICKTIME_LEGACY_FIXMATH_H

#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

using QuickTime::Fixed;

/**
 * The integer and fixed point arithmetic of the legacy releases.
 *
 * Every function answers what the original answered for every input, including
 * its saturation values: a zero divisor or an overflow answers INT32_MIN where
 * the original did, and a negative quotient of mulDiv() is the one's complement
 * of its magnitude. Where the original divided with an instruction that faults
 * (a zero divisor, a quotient that does not fit) the answer here is a saturated
 * one and is written in the comment of the function.
 *
 * There is one object per runtime; the release dependent part (the rounding of
 * mulDiv) is decided by the release once. The functions that common/timemap.h and
 * common/fixmath.h already have are forwarded to them.
 */
class FixMath {
public:
	explicit FixMath(QuickTime::Version version);

	bool mulDivRounds() const { return _mulDivRounds; }

	/**
	 * Return value * multiplier / divisor, computed with a 64 bit product.
	 *
	 * The quotient is rounded half up from 2.01 on and truncated in 1.1. A zero divisor
	 * or a quotient that does not fit answers INT32_MIN.
	 */
	int32 mulDiv(int32 value, int32 multiplier, int32 divisor) const;

	/**
	 * Return the 16.16 factor that takes a number of the source time scale at
	 * @p mediaRate to the destination time scale.
	 */
	Fixed timeScaleFactor(int32 destinationScale, uint32 sourceScale, uint32 mediaRate) const;

	/** Return a * b for two 16.16 numbers, cut toward zero. */
	Fixed fixedMul(Fixed a, Fixed b) const;

	/** Return a * b for two 16.16 numbers, rounded half up. */
	Fixed fixedMulRounded(Fixed a, Fixed b) const;

	/**
	 * Return a * b for a 16.16 number a and a 2.30 number b, rounded half up.
	 *
	 * This is the product of the third column of a matrix.
	 */
	Fixed fixedMul30(Fixed a, Fixed b) const;

	/**
	 * Return multiplicand1 * multiplicand2 / divisor as a 16.16 number.
	 *
	 * The quotient is cut toward zero, then one is added when the cut quotient
	 * is not negative and the division is not exact (so a small negative
	 * product answers 1). A product whose high half exceeds the divisor in
	 * magnitude answers +1, or -1 when multiplicand2 is negative. The original
	 * faults where the divisor is zero or the quotient does not fit 32 bits;
	 * the answer is then the same saturated +1 or -1.
	 */
	Fixed safeMulDiv(int32 divisor, int32 multiplicand1, int32 multiplicand2) const;

	/**
	 * Return value / divisor as a 16.16 number (fromInt16) or as an 8.24 number
	 * (fromInt8_24), cut toward zero.
	 *
	 * The original faults where the divisor is zero or the quotient does not
	 * fit 32 bits; the answer is then 0xFFFFFFFF, the largest quotient.
	 */
	Fixed fromInt16(uint32 value, uint32 divisor) const;
	Fixed fromInt8_24(uint32 value, uint32 divisor) const;

private:
	bool _mulDivRounds;
};

} // End of namespace QuickTimeLegacy

#endif
