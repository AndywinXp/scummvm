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

#include "video/quicktime/modern/tween_types.h"

#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The data atom holds three polygons of nine big endian numbers: the number of points that count
// and four points of two 16.16 numbers
const uint32 kPolygonNumbers = 9;
const uint32 kPolygonDataSize = 3 * kPolygonNumbers * 4;

struct Polygon {
	int32 count;
	Fixed points[8];
};

Fixed subtractWrapped(Fixed left, Fixed right) {
	return (Fixed)((uint32)left - (uint32)right);
}

Fixed addWrapped(Fixed left, Fixed right) {
	return (Fixed)((uint32)left + (uint32)right);
}

Fixed negateWrapped(Fixed value) {
	return (Fixed)(0u - (uint32)value);
}

// The matrices of a polygon of the points that count, from the unit square; they are the ones of
// the quadrilateral mapping, but for the perspective one
void translationMatrix(const Fixed *points, Matrix &matrix) {
	matrixIdentity(matrix);
	matrix.m[2][0] = points[0];
	matrix.m[2][1] = points[1];
}

void similarityMatrix(const Fixed *points, Matrix &matrix, Fixed scale) {
	matrix.m[0][0] = fixDiv(subtractWrapped(points[3], points[1]), scale);
	matrix.m[0][1] = fixDiv(subtractWrapped(points[0], points[2]), scale);
	matrix.m[0][2] = 0;
	matrix.m[1][0] = fixDiv(subtractWrapped(points[2], points[0]), scale);
	matrix.m[1][1] = fixDiv(subtractWrapped(points[3], points[1]), scale);
	matrix.m[1][2] = 0;
	matrix.m[2][0] = points[0];
	matrix.m[2][1] = points[1];
	matrix.m[2][2] = 0x40000000;
}

void affineMatrix(const Fixed *points, Matrix &matrix, Fixed horizontalScale, Fixed verticalScale) {
	matrix.m[0][0] = fixDiv(subtractWrapped(points[4], points[0]), horizontalScale);
	matrix.m[0][1] = fixDiv(subtractWrapped(points[5], points[1]), horizontalScale);
	matrix.m[0][2] = 0;
	matrix.m[1][0] = fixDiv(subtractWrapped(points[2], points[0]), verticalScale);
	matrix.m[1][1] = fixDiv(subtractWrapped(points[3], points[1]), verticalScale);
	matrix.m[1][2] = 0;
	matrix.m[2][0] = points[0];
	matrix.m[2][1] = points[1];
	matrix.m[2][2] = 0x40000000;
}

int32 wideMulDiv(int32 left, int32 right, int32 divisor) {
	return divideWide((int64)left * right, divisor);
}

// Whether the vector (x, y) is longer along y than along x, the magnitudes being taken as the
// 32 bit numbers wrap
bool shorterAlongY(Fixed x, Fixed y) {
	if (x <= 0) {
		if (y <= 0)
			return y > x;

		return negateWrapped(x) > y;
	}

	if (y <= 0)
		return negateWrapped(y) < x;

	return y < x;
}

// The mapping of the unit square onto four points: the perspective terms are chosen so that the
// fourth corner lands where it should. Unlike the one of the quadrilateral mapping, it divides
// without looking at the divisor.
void projectiveMatrix(const Fixed *points, Matrix &matrix, Fixed horizontalScale, Fixed verticalScale) {
	const Fixed x2 = points[4];
	const Fixed y2 = points[5];
	const int32 dx20 = subtractWrapped(x2, points[0]);
	const int32 dy20 = subtractWrapped(y2, points[1]);
	const int32 dy21 = subtractWrapped(y2, points[3]);
	const int32 dy23 = subtractWrapped(y2, points[7]);
	const int32 dx21 = subtractWrapped(x2, points[2]);
	const int32 dx23 = subtractWrapped(x2, points[6]);

	int32 numerator;
	int32 denominator;
	if (shorterAlongY(dx23, dy23)) {
		denominator = subtractWrapped(wideMulDiv(dx21, dy23, dx23), dy21);
		numerator = subtractWrapped(addWrapped(dy21, wideMulDiv(subtractWrapped(dx20, dx21), dy23, dx23)), dy20);
	} else {
		denominator = subtractWrapped(dx21, wideMulDiv(dy21, dx23, dy23));
		numerator = subtractWrapped(subtractWrapped(dx20, wideMulDiv(subtractWrapped(dy20, dy21), dx23, dy23)), dx21);
	}

	const Fract perspectiveY = fracDiv(numerator, denominator);

	if (shorterAlongY(dx21, dy21)) {
		denominator = subtractWrapped(dy23, wideMulDiv(dx23, dy21, dx21));
		numerator = subtractWrapped(subtractWrapped(dy20, wideMulDiv(subtractWrapped(dx20, dx23), dy21, dx21)), dy23);
	} else {
		denominator = subtractWrapped(wideMulDiv(dy23, dx21, dy21), dx23);
		numerator = subtractWrapped(addWrapped(dx23, wideMulDiv(subtractWrapped(dy20, dy23), dx21, dy21)), dx20);
	}

	const Fract perspectiveX = fracDiv(numerator, denominator);

	const Fixed x3 = points[6];
	const Fixed y3 = points[7];
	const Fixed x1 = points[2];
	const Fixed y1 = points[3];
	matrix.m[0][0] = fixDiv(subtractWrapped(addWrapped(x3, fracMul(perspectiveX, x3)), points[0]), horizontalScale);
	matrix.m[0][1] = fixDiv(subtractWrapped(addWrapped(y3, fracMul(perspectiveX, y3)), points[1]), horizontalScale);
	matrix.m[0][2] = fixDiv(perspectiveX, horizontalScale);
	matrix.m[1][0] = fixDiv(subtractWrapped(addWrapped(x1, fracMul(perspectiveY, x1)), points[0]), verticalScale);
	matrix.m[1][1] = fixDiv(subtractWrapped(addWrapped(y1, fracMul(perspectiveY, y1)), points[1]), verticalScale);
	matrix.m[1][2] = fixDiv(perspectiveY, verticalScale);
	matrix.m[2][0] = points[0];
	matrix.m[2][1] = points[1];
	matrix.m[2][2] = 0x40000000;
}

/**
 * The 'poly' tween: a polygon that moves from one place to another, made as the matrix that takes
 * a base polygon to the polygon at that moment. QuickTime 3 builds the matrix from the number of
 * points that the base polygon has; the later releases map the four corners.
 */
class PolygonTweener : public Tweener {
public:
	explicit PolygonTweener(Version version) : _version(version), _ready(false) {
		memset(&_base, 0, sizeof(_base));
		memset(&_start, 0, sizeof(_start));
		memset(&_end, 0, sizeof(_end));
		matrixIdentity(_matrix);
	}

	ComponentResult initialize(const QuickTime::AtomContainer &container, QuickTime::AtomContainer::Atom tweenAtom,
			QuickTime::AtomContainer::Atom dataAtom) override {
		byte raw[kPolygonDataSize];
		if (container.copyData(dataAtom, raw, kPolygonDataSize) < 0)
			return kParamErr;

		Polygon *polygons[3] = {&_base, &_start, &_end};
		for (uint i = 0; i < 3 * kPolygonNumbers; i++) {
			const uint32 value = READ_BE_UINT32(raw + 4 * i);
			Polygon &polygon = *polygons[i / kPolygonNumbers];
			if (i % kPolygonNumbers == 0)
				polygon.count = (int32)value;
			else
				polygon.points[i % kPolygonNumbers - 1] = (Fixed)value;
		}

		matrixIdentity(_matrix);
		_ready = true;
		return kNoErr;
	}

	ComponentResult doTween(Fixed percent, TweenOutput &output) override {
		// A tween whose data was not read makes no value
		if (!_ready)
			return kNoErr;

		Fixed points[8];
		for (uint i = 0; i < 8; i++) {
			const Fixed difference = subtractWrapped(_end.points[i], _start.points[i]);
			points[i] = addWrapped(fixMul(difference, percent), _start.points[i]);
		}

		if (_version >= kVersion4_12) {
			// A polygon that has collapsed to a point is the unit square
			bool collapsed = true;
			for (uint i = 2; i < 8; i++)
				collapsed = collapsed && points[i] == points[i & 1];

			if (collapsed) {
				static const Fixed kUnitSquare[8] = {0, 0, 1, 0, 1, 1, 0, 1};
				memcpy(points, kUnitSquare, sizeof(points));
			}

			matrixFromQuads(_matrix, _base.points, points);
		} else {
			Polygon current;
			current.count = 4;
			memcpy(current.points, points, sizeof(points));
			computeMatrix(_base, current, _matrix);
		}

		output.set(_matrix.m, sizeof(_matrix.m));
		return kNoErr;
	}

private:
	Version _version;
	bool _ready;
	Polygon _base;
	Polygon _start;
	Polygon _end;
	Matrix _matrix;

	// The edges of the base polygon: how far the third corner is from the first edge, and the
	// length of that edge
	static void measureBase(const Polygon &polygon, Fixed &width, Fixed &length) {
		width = 0x10000;
		length = 0x10000;
		if (polygon.count <= 1)
			return;

		const int32 edge[2] = {subtractWrapped(polygon.points[2], polygon.points[0]), subtractWrapped(polygon.points[3], polygon.points[1])};
		length = (Fixed)hypotenuse(edge[0], edge[1]);
		if (polygon.count == 2)
			return;

		int32 perpendicular[2];
		if (polygon.count == 3) {
			perpendicular[0] = subtractWrapped(polygon.points[1], polygon.points[5]);
			perpendicular[1] = subtractWrapped(polygon.points[4], polygon.points[0]);
		} else {
			perpendicular[0] = subtractWrapped(polygon.points[1], polygon.points[7]);
			perpendicular[1] = subtractWrapped(polygon.points[6], polygon.points[0]);
		}

		width = divideWide((int64)edge[0] * perpendicular[0] + (int64)edge[1] * perpendicular[1], length);
	}

	// The matrix that takes the base polygon to the current one; the kind of matrix follows the
	// number of points of the base: none give the identity, one a move, two a move with a turn and
	// a scale, three an affine map, any other number a perspective one
	static void computeMatrix(const Polygon &base, const Polygon &current, Matrix &matrix) {
		Fixed width;
		Fixed length;
		measureBase(base, width, length);

		Matrix target;
		switch (base.count) {
		case 0:
			matrixIdentity(matrix);
			return;
		case 1:
			translationMatrix(base.points, target);
			matrixInverse(target, matrix);
			translationMatrix(current.points, target);
			break;
		case 2:
			similarityMatrix(base.points, target, length);
			matrixInverse(target, matrix);
			similarityMatrix(current.points, target, length);
			break;
		case 3:
			affineMatrix(base.points, target, width, length);
			matrixInverse(target, matrix);
			affineMatrix(current.points, target, width, length);
			break;
		default:
			projectiveMatrix(base.points, target, width, length);
			matrixInverse(target, matrix);
			projectiveMatrix(current.points, target, width, length);
			break;
		}

		matrixConcat(target, matrix);
	}
};

} // End of anonymous namespace

Tweener *createPolygonTweener(Version version) {
	return new PolygonTweener(version);
}

} // End of namespace QuickTimeModern
