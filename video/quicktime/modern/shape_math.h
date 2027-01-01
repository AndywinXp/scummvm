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

#ifndef VIDEO_QUICKTIME_MODERN_SHAPE_MATH_H
#define VIDEO_QUICKTIME_MODERN_SHAPE_MATH_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The arithmetic of the shape code: 16.16 numbers that round to the nearest, and quotients that
 * add the half of the divisor and saturate at the ends of the range.
 */
namespace ShapeMath {

inline int32 wideDivide(int64 dividend, int32 divisor) {
	const bool negative = (dividend < 0) != (divisor < 0);
	const uint64 magnitude = dividend < 0 ? (uint64)(-dividend) : (uint64)dividend;
	const uint64 by = divisor < 0 ? (uint64)(-(int64)divisor) : (uint64)divisor;
	if (by == 0)
		return negative ? (int32)0x80000000u : 0x7FFFFFFF;

	const uint64 quotient = (magnitude + (by >> 1)) / by;
	if (quotient > 0x7FFFFFFFu)
		return negative ? (int32)0x80000000u : 0x7FFFFFFF;

	return negative ? -(int32)quotient : (int32)quotient;
}

/** 16.16 times 16.16, rounded to the nearest. */
inline int32 fixedMultiply(int32 first, int32 second) {
	return (int32)(((int64)first * second + 0x8000) >> 16);
}

inline int32 fixedDivide(int32 dividend, int32 divisor) {
	return wideDivide((int64)dividend << 16, divisor);
}

inline int32 multiplyDivide(int32 first, int32 second, int32 divisor) {
	return wideDivide((int64)first * second, divisor);
}

/** 2.30 times 2.30. */
inline int32 fractMultiply(int32 first, int32 second) {
	return (int32)(((int64)first * second + 0x20000000) >> 30);
}

inline int32 fractDivide(int32 dividend, int32 divisor) {
	return wideDivide(((int64)dividend << 30), divisor);
}

/** The sum of two products of 16.16 numbers, rounded once. */
inline int32 fixedDotProduct(int32 a, int32 b, int32 c, int32 d) {
	return (int32)(((int64)a * b + (int64)c * d + 0x8000) >> 16);
}

/**
 * Half the sum of two numbers, the way that the shape code makes the middle of
 * two points.
 */
inline int32 midpoint(int32 first, int32 second) {
	return (first >> 1) + (int32)(first & second & 1) + (second >> 1);
}

/** The arithmetic of a 32 bit register: a sum or a difference wraps around. */
inline int32 add(int32 first, int32 second) {
	return (int32)((uint32)first + (uint32)second);
}

inline int32 sub(int32 first, int32 second) {
	return (int32)((uint32)first - (uint32)second);
}

} // End of namespace ShapeMath

} // End of namespace QuickTimeModern

#endif
