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

#include <cxxtest/TestSuite.h>

#include "common/util.h"

#include "video/quicktime/vr/cubic_math.h"

// The arithmetic of the cubic panoramas: matrices, and the fixed point of the spans.
class QuickTimeVrCubicMathTestSuite : public CxxTest::TestSuite {
	static QuickTimeVr::CubicMatrix matrixOf(float a, float b, float c, float d, float e, float f, float g, float h, float i) {
		QuickTimeVr::CubicMatrix matrix;
		const float values[9] = {a, b, c, d, e, f, g, h, i};

		for (int k = 0; k < 9; k++)
			matrix.m[k] = values[k];

		return matrix;
	}

public:
	void testIdentityProduct() {
		QuickTimeVr::CubicMatrix identity;
		QuickTimeVr::CubicMatrix other;
		QuickTimeVr::CubicMatrix product;

		QuickTimeVr::cubicIdentity(identity);
		for (int i = 0; i < 9; i++)
			other.m[i] = (float)(i * 3 - 7);

		QuickTimeVr::cubicMultiply(identity, other, product);
		for (int i = 0; i < 9; i++)
			TS_ASSERT_EQUALS(product.m[i], other.m[i]);

		// the product is stored when it is made over one of its factors
		QuickTimeVr::cubicMultiply(other, other, other);
		TS_ASSERT_EQUALS(other.m[0], 30.0f);
	}

	// Rows times columns: a point (a row) goes through the first matrix, then the second.
	void testProductOfTwoMatrices() {
		QuickTimeVr::CubicMatrix first = matrixOf(1, 2, 3, 4, 5, 6, 7, 8, 9);
		QuickTimeVr::CubicMatrix second = matrixOf(9, 8, 7, 6, 5, 4, 3, 2, 1);
		QuickTimeVr::CubicMatrix product;

		QuickTimeVr::cubicMultiply(first, second, product);

		static const float expected[9] = {30, 24, 18, 84, 69, 54, 138, 114, 90};

		for (int i = 0; i < 9; i++)
			TS_ASSERT_EQUALS(product.m[i], expected[i]);
	}

	void testInverseOfAMatrix() {
		QuickTimeVr::CubicMatrix diagonal = matrixOf(2, 0, 0, 0, 4, 0, 0, 0, 8);
		QuickTimeVr::CubicMatrix inverse;
		QuickTimeVr::CubicMatrix product;

		TS_ASSERT(QuickTimeVr::cubicInvert(diagonal, inverse));
		TS_ASSERT_EQUALS(inverse.m[0], 0.5f);
		TS_ASSERT_EQUALS(inverse.m[4], 0.25f);
		TS_ASSERT_EQUALS(inverse.m[8], 0.125f);
		TS_ASSERT_EQUALS(inverse.m[1], 0.0f);
		TS_ASSERT_EQUALS(inverse.m[5], 0.0f);

		// a matrix that needs the pivot to be found among the rows
		QuickTimeVr::CubicMatrix general = matrixOf(0, 2, 1, 4, 1, 0, 1, 3, 5);

		TS_ASSERT(QuickTimeVr::cubicInvert(general, inverse));
		QuickTimeVr::cubicMultiply(general, inverse, product);

		static const float identity[9] = {1, 0, 0, 0, 1, 0, 0, 0, 1};

		for (int i = 0; i < 9; i++)
			TS_ASSERT_DELTA(product.m[i], identity[i], 1e-5f);
	}

	void testASingularMatrixHasNoInverse() {
		QuickTimeVr::CubicMatrix zeroRow = matrixOf(1, 2, 3, 0, 0, 0, 7, 8, 9);
		QuickTimeVr::CubicMatrix dependent = matrixOf(1, 2, 3, 2, 4, 6, 7, 8, 9);
		QuickTimeVr::CubicMatrix inverse = matrixOf(5, 5, 5, 5, 5, 5, 5, 5, 5);

		TS_ASSERT(!QuickTimeVr::cubicInvert(zeroRow, inverse));
		TS_ASSERT(!QuickTimeVr::cubicInvert(dependent, inverse));

		// the answer is left as it was
		for (int i = 0; i < 9; i++)
			TS_ASSERT_EQUALS(inverse.m[i], 5.0f);
	}

	void testRotations() {
		QuickTimeVr::CubicMatrix x;
		QuickTimeVr::CubicMatrix y;
		float quarterTurn = 1.5707964f;

		QuickTimeVr::cubicRotationX(quarterTurn, x);
		QuickTimeVr::cubicRotationY(quarterTurn, y);

		static const float rotationX[9] = {1, 0, 0, 0, 0, 1, 0, -1, 0};
		static const float rotationY[9] = {0, 0, -1, 0, 1, 0, 1, 0, 0};

		for (int i = 0; i < 9; i++) {
			TS_ASSERT_DELTA(x.m[i], rotationX[i], 1e-6f);
			TS_ASSERT_DELTA(y.m[i], rotationY[i], 1e-6f);
		}

		// a turn and the same turn the other way give the identity
		QuickTimeVr::CubicMatrix back;
		QuickTimeVr::CubicMatrix product;

		QuickTimeVr::cubicRotationY(-0.7f, back);
		QuickTimeVr::cubicRotationY(0.7f, y);
		QuickTimeVr::cubicMultiply(y, back, product);
		TS_ASSERT_DELTA(product.m[0], 1.0f, 1e-6f);
		TS_ASSERT_DELTA(product.m[2], 0.0f, 1e-6f);
		TS_ASSERT_DELTA(product.m[8], 1.0f, 1e-6f);
	}

	void testVectorsAndPoints() {
		float source[4] = {3.0f, 4.0f, 0.0f, 0.0f};
		float unit[4] = {9.0f, 9.0f, 9.0f, 9.0f};

		TS_ASSERT_EQUALS(QuickTimeVr::cubicNormalize(source, unit, 4), 5.0);
		TS_ASSERT_DELTA(unit[0], 0.6f, 1e-7f);
		TS_ASSERT_DELTA(unit[1], 0.8f, 1e-7f);
		TS_ASSERT_EQUALS(unit[2], 0.0f);

		// a vector without length is left alone
		float none[2] = {0.0f, 0.0f};
		float untouched[2] = {7.0f, 7.0f};

		TS_ASSERT_EQUALS(QuickTimeVr::cubicNormalize(none, untouched, 2), 0.0);
		TS_ASSERT_EQUALS(untouched[0], 7.0f);

		// (x, y, 1) times a matrix: the third row moves the point
		QuickTimeVr::CubicMatrix matrix = matrixOf(1, 0, 0, 0, 2, 0, 10, 20, 1);
		float result[3];

		QuickTimeVr::cubicTransformPoint(matrix, 3.0f, 4.0f, result);
		TS_ASSERT_EQUALS(result[0], 13.0f);
		TS_ASSERT_EQUALS(result[1], 28.0f);
		TS_ASSERT_EQUALS(result[2], 1.0f);
	}

	void testFixedPoint() {
		using namespace QuickTimeVr;

		// products are rounded half up, and a negative product shifts as a whole number of bits
		TS_ASSERT_EQUALS(cubicFixMul24(0x1000000, 0x1000000), 0x1000000);
		TS_ASSERT_EQUALS(cubicFixMul24(3, 0x800000), 2);
		TS_ASSERT_EQUALS(cubicFixMul24(-3, 0x800000), -1);
		TS_ASSERT_EQUALS(cubicFixMul24(-0x2000000, 0x1000000), -0x2000000);

		// quotients are cut toward zero, and a zero divisor gives nothing
		TS_ASSERT_EQUALS(cubicFixDiv24(0x1000000, 0x1000000), 0x1000000);
		TS_ASSERT_EQUALS(cubicFixDiv24(1, 3), 5592405);
		TS_ASSERT_EQUALS(cubicFixDiv24(-1, 3), -5592405);
		TS_ASSERT_EQUALS(cubicFixDiv16(3, 2), 0x18000);
		TS_ASSERT_EQUALS(cubicFixDiv16(-0x10000, 0x40000), -0x4000);
		TS_ASSERT_EQUALS(cubicFixDiv24(5, 0), 0);
		TS_ASSERT_EQUALS(cubicFixDiv16(5, 0), 0);
	}

	// The comparisons of the original answer yes for a number that is not a number, and that is
	// what the limits rely on.
	void testComparisonsWithNotANumber() {
		volatile double zero = 0.0;
		double notANumber = zero / zero;

		TS_ASSERT(QuickTimeVr::cubicLess(notANumber, 1.0));
		TS_ASSERT(QuickTimeVr::cubicLess(1.0, notANumber));
		TS_ASSERT(QuickTimeVr::cubicLessOrEqual(notANumber, 1.0));
		TS_ASSERT(QuickTimeVr::cubicLess(1.0, 2.0));
		TS_ASSERT(!QuickTimeVr::cubicLess(2.0, 2.0));
		TS_ASSERT(QuickTimeVr::cubicLessOrEqual(2.0, 2.0));
		TS_ASSERT(!QuickTimeVr::cubicLessOrEqual(3.0, 2.0));
	}
};
