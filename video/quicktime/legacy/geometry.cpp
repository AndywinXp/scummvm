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

#include "video/quicktime/legacy/geometry.h"

#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

using QuickTime::Fixed;
using QuickTime::Matrix;

const Fixed kOne = 0x10000;
const Fixed kOne30 = 0x40000000;

bool isEmpty(const Common::Rect &rect) {
	return rect.right <= rect.left || rect.bottom <= rect.top;
}

Common::Rect makeRect(int32 left, int32 top, int32 right, int32 bottom) {
	Common::Rect rect;
	rect.left = (int16)left;
	rect.top = (int16)top;
	rect.right = (int16)right;
	rect.bottom = (int16)bottom;
	return rect;
}

// Sums wrap at 32 bits like the arithmetic of the original
int32 sum(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 difference(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

// A 16.16 number rounded to an integer, half up
int32 roundedInteger(Fixed value) {
	return (int32)(((int64)value + 0x8000) >> 16);
}

} // End of anonymous namespace

bool fractionsOf(RectFractions &out, const Common::Rect &base, const Common::Rect &rect, const FixMath &math) {
	if (isEmpty(rect))
		return false;

	int32 width = base.right - base.left;
	int32 height = base.bottom - base.top;

	if (width <= 0) {
		out.left = 0;
		out.right = 0;
	} else {
		out.left = math.mulDiv(rect.left - base.left, kOne, width);
		out.right = math.mulDiv(rect.right - base.left, kOne, width);
	}

	if (height <= 0) {
		out.top = 0;
		out.bottom = 0;
	} else {
		out.top = math.mulDiv(rect.top - base.top, kOne, height);
		out.bottom = math.mulDiv(rect.bottom - base.top, kOne, height);
	}

	return true;
}

Common::Rect rectOfFractions(const Common::Rect &base, const RectFractions &fractions, const FixMath &math) {
	int32 width = base.right - base.left;
	int32 height = base.bottom - base.top;

	return makeRect(sum(base.left, math.fixedMulRounded(width, fractions.left)), sum(base.top, math.fixedMulRounded(height, fractions.top)),
			sum(base.left, math.fixedMulRounded(width, fractions.right)), sum(base.top, math.fixedMulRounded(height, fractions.bottom)));
}

void concatMatrix(Matrix &out, const Matrix &first, const Matrix &second, const FixMath &math) {
	Matrix result;

	// The two upper rows are points (and the weight of the third column); each of their cells
	// is the row of the first matrix taken through the column of the second
	for (int row = 0; row < 2; row++) {
		for (int column = 0; column < 3; column++) {
			int32 x = math.fixedMulRounded(first.m[row][0], second.m[0][column]);
			int32 y = math.fixedMulRounded(first.m[row][1], second.m[1][column]);
			int32 w = math.fixedMul30(first.m[row][2], second.m[2][column]);
			result.m[row][column] = sum(sum(x, y), w);
		}
	}

	// The translation row adds the second matrix's own translation and has no weight
	for (int column = 0; column < 2; column++) {
		int32 x = math.fixedMulRounded(first.m[2][0], second.m[0][column]);
		int32 y = math.fixedMulRounded(first.m[2][1], second.m[1][column]);
		result.m[2][column] = sum(sum(second.m[2][column], x), y);
	}

	result.m[2][2] = first.m[2][2];
	out = result;
}

void trackCornersMatrix(Matrix &out, Fixed width, Fixed height, const Matrix &trackMatrix, const FixMath &math) {
	Matrix corners;
	for (int row = 0; row < 3; row++) {
		for (int column = 0; column < 3; column++)
			corners.m[row][column] = 0;
	}

	corners.m[0][2] = kOne30;
	corners.m[1][0] = width;
	corners.m[1][1] = height;
	corners.m[1][2] = kOne30;
	corners.m[2][2] = kOne30;
	concatMatrix(out, corners, trackMatrix, math);
}

Common::Rect transformedBox(const Matrix &trackCorners, const Matrix &movieMatrix, const FixMath &math) {
	Matrix placed;
	concatMatrix(placed, trackCorners, movieMatrix, math);

	int32 left = roundedInteger(placed.m[0][0]);
	int32 top = roundedInteger(placed.m[0][1]);
	int32 width = roundedInteger(difference(placed.m[1][0], placed.m[0][0]));
	int32 height = roundedInteger(difference(placed.m[1][1], placed.m[0][1]));

	return makeRect(left, top, sum(left, width), sum(top, height));
}

Common::Rect trackBox(Fixed width, Fixed height, const Matrix &trackMatrix, const Matrix &movieMatrix, const FixMath &math) {
	Matrix corners;
	trackCornersMatrix(corners, width, height, trackMatrix, math);
	return transformedBox(corners, movieMatrix, math);
}

Common::Rect unionOfBoxes(const Common::Rect &first, const Common::Rect &second) {
	if (isEmpty(first))
		return isEmpty(second) ? Common::Rect() : second;

	if (isEmpty(second))
		return first;

	return makeRect(MIN(first.left, second.left), MIN(first.top, second.top), MAX(first.right, second.right), MAX(first.bottom, second.bottom));
}

Common::Rect boxIncludingPoint(const Common::Rect &box, int x, int y) {
	Common::Rect result = box;

	if (result.left > x)
		result.left = (int16)x;
	else if (result.right < x)
		result.right = (int16)x;

	if (result.top > y)
		result.top = (int16)y;
	else if (result.bottom < y)
		result.bottom = (int16)y;

	return result;
}

} // End of namespace QuickTimeLegacy
