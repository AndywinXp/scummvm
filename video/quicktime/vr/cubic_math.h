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

#ifndef VIDEO_QUICKTIME_VR_CUBIC_MATH_H
#define VIDEO_QUICKTIME_VR_CUBIC_MATH_H

#include "common/scummsys.h"

/**
 * @file
 * The arithmetic of the cubic panoramas: 3x3 matrices of floats whose products
 * are summed in doubles and stored as floats, and the 32-bit fixed point of the
 * span interpolation. The order of the operations and the places where a double
 * is cut to a float are those of the original; a file that uses them starts with
 * the pragma that keeps the compiler from fusing a product and a sum.
 */

namespace QuickTimeVr {

/**
 * A 3x3 matrix, row by row. A point is a row vector that is multiplied from the
 * left.
 */
struct CubicMatrix {
	float m[9];
};

/**
 * The comparison "a < b" that is also true when one of the numbers is not a
 * number.
 */
inline bool cubicLess(double a, double b) {
	return !(a >= b);
}

/**
 * The comparison "a <= b" that is also true when one of the numbers is not a
 * number.
 */
inline bool cubicLessOrEqual(double a, double b) {
	return !(a > b);
}

void cubicIdentity(CubicMatrix &matrix);

/**
 * result = a x b. Every element is a sum of products taken in a double and
 * stored as a float.
 */
void cubicMultiply(const CubicMatrix &a, const CubicMatrix &b, CubicMatrix &result);

/**
 * Invert a matrix by an LU decomposition with scaled pivoting.
 *
 * @param inverse  Receives the inverse; it is left alone when the matrix is
 *                 singular.
 * @return false when the matrix is singular
 */
bool cubicInvert(const CubicMatrix &matrix, CubicMatrix &inverse);

/** The rotation about the horizontal axis by an angle in radians. */
void cubicRotationX(float angle, CubicMatrix &matrix);

/** The rotation about the vertical axis by an angle in radians. */
void cubicRotationY(float angle, CubicMatrix &matrix);

/**
 * Divide a vector by its length.
 *
 * @param destination  Receives the unit vector; it is not written when the
 *                     vector has no length.
 * @return the length
 */
double cubicNormalize(const float *source, float *destination, int count);

/** Multiply the point (x, y, 1) by a matrix. */
void cubicTransformPoint(const CubicMatrix &matrix, float x, float y, float result[3]);

/** (a * b + 2^23) >> 24 of the 64-bit product, truncated to 32 bits. */
int32 cubicFixMul24(int32 a, int32 b);

/** (a << 16) / b; the quotient of a zero divisor is 0. */
int32 cubicFixDiv16(int32 numerator, int32 denominator);

/** (a << 24) / b; the quotient of a zero divisor is 0. */
int32 cubicFixDiv24(int32 numerator, int32 denominator);

} // End of namespace QuickTimeVr

#endif
