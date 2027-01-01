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

#include "video/quicktime/modern/wired_sprite_matrix.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const Fixed kOne = 0x00010000;
const Fract kFractOne = 0x40000000;

Fixed difference(Fixed left, Fixed right) {
	return (Fixed)((uint32)left - (uint32)right);
}

Fixed sum(Fixed left, Fixed right) {
	return (Fixed)((uint32)left + (uint32)right);
}

// left * right / denominator with the product kept whole, rounded
Fixed multiplyDivide(Fixed left, Fixed right, Fixed denominator) {
	return divideWide((int64)left * right, denominator);
}

// A number of the matrix: the ratio of two 16.16 numbers
Fixed ratio(Fixed numerator, Fixed denominator) {
	return fixDiv(numerator, denominator);
}

void setRow(Matrix &matrix, int row, Fixed first, Fixed second, Fract third) {
	matrix.m[row][0] = first;
	matrix.m[row][1] = second;
	matrix.m[row][2] = third;
}

// Whether the horizontal difference of a vector is the larger one: the perspective is worked out along
// the axis of the larger difference
bool horizontalDominates(Fixed deltaX, Fixed deltaY) {
	return (deltaX > 0 && deltaY > 0 && deltaY < deltaX) || (deltaX > 0 && deltaY <= 0 && difference(0, deltaY) < deltaX) ||
		(deltaX <= 0 && deltaY > 0 && difference(0, deltaX) > deltaY) || (deltaX <= 0 && deltaY <= 0 && deltaY > deltaX);
}

} // End of anonymous namespace

void wiredGeometryScaleFactors(const Fixed *geometry, Fixed factors[2]) {
	Fixed first = kOne;
	Fixed second = kOne;

	if (geometry[0] > 1) {
		const Fixed vector[2] = {difference(geometry[3], geometry[1]), difference(geometry[4], geometry[2])};
		second = (Fixed)hypotenuse(vector[0], vector[1]);

		if (geometry[0] != 2) {
			Fixed perpendicular[2];
			if (geometry[0] == 3) {
				perpendicular[0] = difference(geometry[2], geometry[6]);
				perpendicular[1] = difference(geometry[5], geometry[1]);
			} else {
				perpendicular[0] = difference(geometry[2], geometry[8]);
				perpendicular[1] = difference(geometry[7], geometry[1]);
			}

			// The dot product of the two vectors, divided by the length of the first
			const uint64 product = (uint64)((int64)vector[0] * perpendicular[0]) + (uint64)((int64)vector[1] * perpendicular[1]);
			first = divideWide((int64)product, second);
		}
	}

	factors[0] = first;
	factors[1] = second;
}

void wiredTranslationMatrix(const Fixed point[2], Matrix &matrix) {
	setRow(matrix, 0, kOne, 0, 0);
	setRow(matrix, 1, 0, kOne, 0);
	setRow(matrix, 2, point[0], point[1], kFractOne);
}

void wiredScaleMatrixFromPointPair(const Fixed points[4], Matrix &matrix, Fixed scale) {
	setRow(matrix, 0, ratio(difference(points[3], points[1]), scale), ratio(difference(points[0], points[2]), scale), 0);
	setRow(matrix, 1, ratio(difference(points[2], points[0]), scale), ratio(difference(points[3], points[1]), scale), 0);
	setRow(matrix, 2, points[0], points[1], kFractOne);
}

void wiredAffineMatrixFromThreePoints(const Fixed points[6], Matrix &matrix, Fixed horizontalScale, Fixed verticalScale) {
	setRow(matrix, 0, ratio(difference(points[4], points[0]), horizontalScale), ratio(difference(points[5], points[1]), horizontalScale), 0);
	setRow(matrix, 1, ratio(difference(points[2], points[0]), verticalScale), ratio(difference(points[3], points[1]), verticalScale), 0);
	setRow(matrix, 2, points[0], points[1], kFractOne);
}

void wiredPerspectiveMatrixFromFourPoints(const Fixed points[8], Matrix &matrix, Fixed horizontalScale, Fixed verticalScale) {
	const Fixed deltaX0 = difference(points[4], points[0]);
	const Fixed deltaY0 = difference(points[5], points[1]);
	const Fixed deltaY1 = difference(points[5], points[3]);
	const Fixed deltaY2 = difference(points[5], points[7]);
	const Fixed deltaX1 = difference(points[4], points[2]);
	const Fixed deltaX2 = difference(points[4], points[6]);
	Fixed numerator;
	Fixed divisor;

	if (horizontalDominates(deltaX2, deltaY2)) {
		numerator = difference(multiplyDivide(deltaX1, deltaY2, deltaX2), deltaY1);
		divisor = difference(sum(deltaY1, multiplyDivide(difference(deltaX0, deltaX1), deltaY2, deltaX2)), deltaY0);
	} else {
		numerator = difference(deltaX1, multiplyDivide(deltaY1, deltaX2, deltaY2));
		divisor = difference(difference(deltaX0, multiplyDivide(difference(deltaY0, deltaY1), deltaX2, deltaY2)), deltaX1);
	}

	const Fract firstPerspective = fracDiv(divisor, numerator);

	if (horizontalDominates(deltaX1, deltaY1)) {
		numerator = difference(deltaY2, multiplyDivide(deltaX2, deltaY1, deltaX1));
		divisor = difference(difference(deltaY0, multiplyDivide(difference(deltaX0, deltaX2), deltaY1, deltaX1)), deltaY2);
	} else {
		numerator = difference(multiplyDivide(deltaY2, deltaX1, deltaY1), deltaX2);
		divisor = difference(sum(deltaX2, multiplyDivide(difference(deltaY0, deltaY2), deltaX1, deltaY1)), deltaX0);
	}

	const Fract secondPerspective = fracDiv(divisor, numerator);

	setRow(matrix, 0, ratio(difference(sum(points[6], fracMul(secondPerspective, points[6])), points[0]), horizontalScale),
		ratio(difference(sum(points[7], fracMul(secondPerspective, points[7])), points[1]), horizontalScale), ratio(secondPerspective, horizontalScale));
	setRow(matrix, 1, ratio(difference(sum(points[2], fracMul(firstPerspective, points[2])), points[0]), verticalScale),
		ratio(difference(sum(points[3], fracMul(firstPerspective, points[3])), points[1]), verticalScale), ratio(firstPerspective, verticalScale));
	setRow(matrix, 2, points[0], points[1], kFractOne);
}

void wiredMatrixFromGeometry(const Fixed *source, const Fixed *target, Matrix &matrix) {
	Fixed factors[2];
	Matrix frame;
	wiredGeometryScaleFactors(source, factors);

	switch (source[0]) {
	case 0:
		matrixIdentity(matrix);
		return;

	case 1:
		wiredTranslationMatrix(source + 1, frame);
		matrixInverse(frame, matrix);
		wiredTranslationMatrix(target + 1, frame);
		break;

	case 2:
		wiredScaleMatrixFromPointPair(source + 1, frame, factors[1]);
		matrixInverse(frame, matrix);
		wiredScaleMatrixFromPointPair(target + 1, frame, factors[1]);
		break;

	case 3:
		wiredAffineMatrixFromThreePoints(source + 1, frame, factors[0], factors[1]);
		matrixInverse(frame, matrix);
		wiredAffineMatrixFromThreePoints(target + 1, frame, factors[0], factors[1]);
		break;

	default:
		wiredPerspectiveMatrixFromFourPoints(source + 1, frame, factors[0], factors[1]);
		matrixInverse(frame, matrix);
		wiredPerspectiveMatrixFromFourPoints(target + 1, frame, factors[0], factors[1]);
		break;
	}

	matrixConcat(frame, matrix);
}

void wiredRotateMatrix(Matrix &matrix, Fixed degrees) {
	// The angle is brought into a turn and then made radians: the number of an eighth of a turn is 0xC910 for 45 degrees
	Fixed reduced = degrees;
	if ((uint32)degrees >= 0x1680000u) {
		const int32 remainder = degrees % 0x1680000;
		reduced = remainder < 0 ? (Fixed)((uint32)remainder + 0x1680000u) : remainder;
	}

	const Fixed radians = divideWide((int64)reduced * 0xC910, 0x2D0000);
	const Fract cosine = SmpteWipes::fracCos(radians);
	const Fract sine = SmpteWipes::fracSin(radians);

	for (int row = 0; row < 3; row++) {
		const Fixed first = matrix.m[row][0];
		const Fixed second = matrix.m[row][1];
		matrix.m[row][0] = difference(fracMul(cosine, first), fracMul(sine, second));
		matrix.m[row][1] = sum(fracMul(cosine, second), fracMul(sine, first));
	}
}

} // End of namespace QuickTimeModern
