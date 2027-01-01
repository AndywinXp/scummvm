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

#ifndef VIDEO_QUICKTIME_COMMON_FIXMATH_H
#define VIDEO_QUICKTIME_COMMON_FIXMATH_H

#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTime {

typedef int32 Fract; // 2.30

/*
 * Fixed point arithmetic as the Toolbox of the original did it. The routines
 * round the way the original did and saturate at the ends of the range, so
 * their results are the ones of the original for every input.
 */

/** 16.16 times 16.16, rounded to the nearest. */
Fixed fixMul(Fixed a, Fixed b);

/** The ratio of two integers or two 16.16 numbers, as a 16.16 number. */
Fixed fixDiv(int32 numerator, int32 denominator);

/** The ratio of two 16 bit integers as a 16.16 number. */
Fixed fixRatio(int16 numerator, int16 denominator);

/** 2.30 times 16.16, as a 16.16 number. */
Fixed fracMul(Fract a, Fixed b);

/** The ratio of two numbers of the same kind, as a 2.30 number. */
Fract fracDiv(int32 numerator, int32 denominator);

Fract fix2Frac(Fixed value);
Fixed frac2Fix(Fract value);

/** A 16.16 number as the nearest 16 bit integer, clamped at its upper end. */
int16 fixRound(Fixed value);
int32 fix2Long(Fixed value);
Fixed long2Fix(int32 value);

/**
 * value * multiplier / divisor with a 64 bit product, as the legacy releases
 * computed it.
 *
 * A divisor of 0 or a result that does not fit gives 0x80000000. A negative
 * result is the one's complement of its magnitude. The quotient is rounded
 * half up when @p round is true and truncated otherwise.
 */
int32 mulDiv(int32 value, int32 multiplier, int32 divisor, bool round);

/**
 * A 64 bit numerator divided by a 32 bit denominator, rounded to the nearest, halves up (the
 * remainder is not asked for). A quotient that does not fit, or a denominator of 0, gives the
 * largest or the smallest number according to the signs.
 */
int32 divideWide(int64 numerator, int32 denominator);

/**
 * The square root of an unsigned 64 bit number, rounded to the nearest whole
 * number.
 */
uint32 squareRootWide(uint64 value);

/**
 * The length of the vector (x, y): the root of the sum of the squares, rounded. A vector along an
 * axis has the magnitude of the other component, and the values are not checked for overflow.
 */
uint32 hypotenuse(int32 x, int32 y);

/** (a * b + 0x8000) >> 16 */
Fixed mulFixed16(Fixed a, Fixed b);

/** (a * b + 0x20000000) >> 30 */
Fixed mulFixed30(Fixed a, Fixed b);

/** a * b >> 16, rounded toward zero. */
Fixed mulFixed16TowardZero(Fixed a, Fixed b);

} // End of namespace QuickTime

#endif
