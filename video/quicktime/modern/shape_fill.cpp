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

#include "video/quicktime/modern/shape_fill.h"

#include "common/util.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/shape_math.h"
#include "video/quicktime/modern/shape_clip.h"
#include "video/quicktime/modern/shape_stroke.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace ShapeMath;

namespace {

const int32 kEmptyMin = 0x7FFFFFFF;
const int32 kEmptyMax = (int32)0x80000000u;

// Which side of the rectangle a point is on, a bit for each of the left, the right, the top and the bottom
int regionBits(int32 x, int32 y, const int32 clip[4]) {
	int bits = 0;
	if (clip[0] <= x) {
		if (clip[2] < x)
			bits = 2;
	} else {
		bits = 1;
	}

	if (clip[1] > y)
		return bits | 4;

	if (clip[3] < y)
		bits |= 8;

	return bits;
}

bool containsRect(const int32 outer[4], const int32 inner[4]) {
	return outer[0] <= inner[0] && outer[1] <= inner[1] && outer[2] >= inner[2] && outer[3] >= inner[3];
}

// The part that two rectangles share; two that do not touch leave an empty one
void intersectRects(int32 result[4], const int32 first[4], const int32 second[4]) {
	const int32 left = MAX(first[0], second[0]);
	const int32 right = MIN(first[2], second[2]);
	const int32 top = MAX(first[1], second[1]);
	const int32 bottom = MIN(first[3], second[3]);
	if (right >= left && bottom >= top) {
		result[0] = left;
		result[1] = top;
		result[2] = right;
		result[3] = bottom;
	} else {
		result[0] = kEmptyMin;
		result[1] = kEmptyMin;
		result[2] = kEmptyMax;
		result[3] = kEmptyMax;
	}
}

int32 roundToInteger(int32 value) {
	return (int16)((uint32)add(value, 0x8000) >> 16);
}

// A wide number: a sum of products that is rounded once
int32 dotProductDivide3(const int32 *vector, const Matrix &matrix, int column, int32 divisor) {
	const int64 sum = (int64)vector[0] * matrix.m[0][column] + (int64)vector[1] * matrix.m[1][column] + (int64)vector[2] * matrix.m[2][column];
	return wideDivide(sum, divisor);
}

} // End of anonymous namespace

// A contour is left out when all its points are on one side of the rectangle
bool ShapeFiller::mayIntersect(const PathContour &contour, const int32 clip[4]) {
	int common = 15;
	for (uint i = 0; i < contour.x.size(); i++) {
		common &= regionBits(contour.x[i], contour.y[i], clip);
		if (!common)
			return true;
	}

	return false;
}

// The box of the points and of the curves between them
void ShapeFiller::pathBox(const Common::Array<PathContour> &contours, int32 bounds[4]) {
	bounds[0] = bounds[1] = kEmptyMin;
	bounds[2] = bounds[3] = kEmptyMax;

	for (uint c = 0; c < contours.size(); c++) {
		const PathContour &contour = contours[c];
		if (contour.x.empty())
			continue;

		int32 box[4];
		if (contour.x.size() <= 2) {
			box[0] = box[2] = contour.x[0];
			box[1] = box[3] = contour.y[0];
			if (contour.x.size() == 2) {
				box[0] = MIN(box[0], contour.x[1]);
				box[2] = MAX(box[2], contour.x[1]);
				box[1] = MIN(box[1], contour.y[1]);
				box[3] = MAX(box[3], contour.y[1]);
			}
		} else {
			ContourWalker walker(contour);
			box[0] = box[2] = walker.start()[0];
			box[1] = box[3] = walker.start()[1];
			PathSegment segment;
			while (walker.next(segment)) {
				const int end = segment.curve ? 4 : 2;
				for (int axis = 0; axis < 2; axis++) {
					box[axis] = MIN(box[axis], segment.p[end + axis]);
					box[axis + 2] = MAX(box[axis + 2], segment.p[end + axis]);
					if (segment.curve && (box[axis] > segment.p[2 + axis] || box[axis + 2] < segment.p[2 + axis])) {
						const int32 extreme = ShapeClip::curveExtreme(segment.p[axis], segment.p[2 + axis], segment.p[4 + axis]);
						box[axis] = MIN(box[axis], extreme);
						box[axis + 2] = MAX(box[axis + 2], extreme);
					}
				}
			}
		}

		bounds[0] = MIN(bounds[0], box[0]);
		bounds[1] = MIN(bounds[1], box[1]);
		bounds[2] = MAX(bounds[2], box[2]);
		bounds[3] = MAX(bounds[3], box[3]);
	}
}

// The points through the matrix: a sum of products is rounded once, and a number that does not fit stops the work
void ShapeFiller::movePoints(const Matrix &matrix, int type, int32 *points, int count) {
	switch (type) {
	case kMatrixTranslate:
		for (int i = 0; i < count; i++) {
			points[2 * i] = add(points[2 * i], matrix.m[2][0]);
			points[2 * i + 1] = add(points[2 * i + 1], matrix.m[2][1]);
		}

		break;
	case kMatrixScale:
	case kMatrixScaleTranslate:
		for (int i = 0; i < count; i++) {
			points[2 * i] = add(fixedMultiply(points[2 * i], matrix.m[0][0]), type == kMatrixScale ? 0 : matrix.m[2][0]);
			points[2 * i + 1] = add(fixedMultiply(points[2 * i + 1], matrix.m[1][1]), type == kMatrixScale ? 0 : matrix.m[2][1]);
		}

		break;
	case kMatrixRotate:
	case kMatrixRotateTranslate:
		for (int i = 0; i < count; i++) {
			const int32 x = points[2 * i];
			const int32 y = points[2 * i + 1];
			points[2 * i] = add(fixedDotProduct(x, matrix.m[0][0], y, matrix.m[1][0]), matrix.m[2][0]);
			points[2 * i + 1] = add(fixedDotProduct(x, matrix.m[0][1], y, matrix.m[1][1]), matrix.m[2][1]);
		}

		break;
	case kMatrixPerspective: {
		const int32 weight = (int32)(((uint32)matrix.m[2][2] + 0x2000u)) >> 14;
		for (int i = 0; i < count; i++) {
			const int32 divisor = add(add(fractMultiply(matrix.m[0][2], points[2 * i]), fractMultiply(matrix.m[1][2], points[2 * i + 1])), weight);
			if (divisor <= 0)
				return;

			const int32 homogeneous[3] = {points[2 * i], points[2 * i + 1], 0x10000};
			points[2 * i] = dotProductDivide3(homogeneous, matrix, 0, divisor);
			points[2 * i + 1] = dotProductDivide3(homogeneous, matrix, 1, divisor);
		}

		break;
	}
	default:
		break;
	}
}

// The box of a rectangle that the matrix moves: the corners, the first and the last for a matrix that only moves
void ShapeFiller::moveRect(const Matrix &matrix, int32 rect[4]) {
	const int type = matrixType(matrix);
	if (type == kMatrixIdentity)
		return;

	int32 points[8] = {rect[0], rect[1], rect[2], rect[1], rect[2], rect[3], rect[0], rect[3]};
	QuickTime::transformPoints(matrix, points, 4);
	if (type < kMatrixScale) {
		rect[0] = points[0];
		rect[1] = points[1];
		rect[2] = points[4];
		rect[3] = points[5];
		return;
	}

	rect[0] = rect[2] = points[0];
	rect[1] = rect[3] = points[1];
	for (int i = 1; i < 4; i++) {
		rect[0] = MIN(rect[0], points[2 * i]);
		rect[2] = MAX(rect[2], points[2 * i]);
		rect[1] = MIN(rect[1], points[2 * i + 1]);
		rect[3] = MAX(rect[3], points[2 * i + 1]);
	}
}

// A shape that fills what its outline leaves out has two vertical edges that close the box on both sides
void ShapeFiller::addRectangleEdges(const Build &build) {
	int32 line[4];
	line[1] = add(build.offsetY, build.pathBounds[1]);
	line[3] = add(build.offsetY, build.pathBounds[3]);
	line[0] = line[2] = add(build.offsetX, build.pathBounds[0]);
	addEdge(line, true, 0);
	line[0] = line[2] = add(build.offsetX, build.pathBounds[2]);
	addEdge(line, true, 0);
}

// The edges of a line of the path, cut to the rectangle of the path first when the shape reaches out of it
void ShapeFiller::addLineSegment(const int32 *line, const Build &build) {
	int32 clipped[12];
	const int32 *pieces = line;
	int count = 1;
	if (build.needsClipping) {
		count = ShapeClip::clipLine(line, clipped, build.clip);
		pieces = clipped;
	}

	for (int i = 0; i < count; i++)
		addLinePiece(pieces + 2 * i, build);
}

// One line that is not cut any more: it is moved by the matrix, and cut again in the space of the picture when the matrix turns it
void ShapeFiller::addLinePiece(const int32 *line, const Build &build) {
	int32 moved[4];
	if (build.transforms) {
		if (build.transformsPoints) {
			for (int i = 0; i < 4; i++)
				moved[i] = line[i];

			movePoints(*build.matrix, build.matrixType, moved, 2);
			if (build.clipsCurves) {
				int32 clipped[12];
				const int count = ShapeClip::clipLine(moved, clipped, build.pathBounds);
				for (int i = 0; i < count; i++)
					addEdge(clipped + 2 * i, true, 0);

				return;
			}
		} else {
			moved[0] = add(fixedMultiply(line[0], build.scaleX), build.offsetX);
			moved[1] = add(fixedMultiply(line[1], build.scaleY), build.offsetY);
			moved[2] = add(fixedMultiply(line[2], build.scaleX), build.offsetX);
			moved[3] = add(fixedMultiply(line[3], build.scaleY), build.offsetY);
		}
	} else {
		moved[0] = add(build.offsetX, line[0]);
		moved[1] = add(build.offsetY, line[1]);
		moved[2] = add(build.offsetX, line[2]);
		moved[3] = add(build.offsetY, line[3]);
	}

	addEdge(moved, true, 0);
}

// The lines and curves that the clipping of a curve left, each in turn made an edge: the mask has a bit for each point, set where it is a control point
void ShapeFiller::addPieces(const int32 *points, int count, int32 mask) {
	mask = (int32)((uint32)mask * 2u);
	--count;
	while (count > 0) {
		if (mask >= 0) {
			addEdge(points, true, 0);
			mask = (int32)((uint32)mask * 2u);
			points += 2;
			--count;
		} else {
			addCurveEdges(points);
			mask = (int32)((uint32)mask * 4u);
			points += 4;
			count -= 2;
		}
	}
}

void ShapeFiller::addCurvePiece(const int32 *curve, const Build &build) {
	int32 moved[6];
	for (int i = 0; i < 6; i++)
		moved[i] = curve[i];

	if (build.transforms) {
		movePoints(*build.matrix, build.matrixType, moved, 3);
		if (build.transformsPoints && build.clipsCurves) {
			int32 clipped[2 * ShapeClip::kCurvePoints];
			int32 mask = 0;
			const int count = ShapeClip::clipCurve(moved, build.pathBounds, &mask, clipped);
			addPieces(clipped, count, mask);
			return;
		}
	} else {
		for (int i = 0; i < 6; i += 2) {
			moved[i] = add(moved[i], build.offsetX);
			moved[i + 1] = add(moved[i + 1], build.offsetY);
		}
	}

	addCurveEdges(moved);
}

void ShapeFiller::addCurveSegment(const int32 *curve, const Build &build) {
	int32 clipped[2 * ShapeClip::kCurvePoints];
	const int32 *piece = curve;
	int count = 3;
	int32 mask = 0x40000000;
	if (build.needsClipping) {
		count = ShapeClip::clipCurve(curve, build.clip, &mask, clipped);
		piece = clipped;
	}

	mask = (int32)((uint32)mask * 2u);
	--count;
	while (count > 0) {
		if (mask >= 0) {
			addLinePiece(piece, build);
			mask = (int32)((uint32)mask * 2u);
			piece += 2;
			--count;
		} else {
			addCurvePiece(piece, build);
			mask = (int32)((uint32)mask * 4u);
			piece += 4;
			count -= 2;
		}
	}
}

void ShapeFiller::fillShape(const ShapeFill &shape) {
	clearEdges();

	const int32 *path = shape.path;
	uint32 words = shape.words;
	Common::Array<int32> outline;
	int32 detail = shape.kind;
	if (!path)
		return;

	// The pen draws the line along the contours, and the line is a shape that is filled
	if (detail < kShapeEvenOdd) {
		if (!ShapeStroke::strokePath(path, words, detail >= kShapeClosedOutline, shape.penSize, shape.miterLimit, (shape.join & 1) != 0, outline))
			return;

		path = outline.data();
		words = outline.size();
		detail = kShapeWinding;
	}

	Common::Array<PathContour> contours;
	if (!readPathContours(path, words, contours))
		return;

	Matrix identity;
	matrixIdentity(identity);

	Build build;
	build.matrix = shape.matrix ? shape.matrix : &identity;
	build.detail = detail;
	build.matrixType = matrixType(*build.matrix);
	build.transforms = build.matrixType >= kMatrixScale;
	build.transformsPoints = build.matrixType >= kMatrixRotate;
	build.offsetX = build.matrix->m[2][0];
	build.offsetY = build.matrix->m[2][1];
	build.scaleX = build.matrix->m[0][0];
	build.scaleY = build.matrix->m[1][1];
	if (build.matrixType < kMatrixRotate && (build.scaleX < 0 || build.scaleY < 0))
		build.transformsPoints = true;

	int32 clipRect[4];
	if (shape.clip) {
		for (int i = 0; i < 4; i++)
			clipRect[i] = shape.clip[i];
	} else {
		clipRect[0] = (int32)((uint32)shape.picture.left << 16);
		clipRect[1] = (int32)((uint32)shape.picture.top << 16);
		clipRect[2] = (int32)((uint32)shape.picture.right << 16);
		clipRect[3] = (int32)((uint32)shape.picture.bottom << 16);
	}

	const int32 clipCopy[4] = {clipRect[0], clipRect[1], clipRect[2], clipRect[3]};
	int32 rect[4] = {0, 0, 0, 0};
	int32 pathBounds[4];

	// With a matrix that turns the points, the path is cut in the space of the picture, to the rectangle that the shape and the clip share. Else the
	// rectangle is taken back to the space of the path, and the path is cut there.
	if (build.transformsPoints) {
		for (int i = 0; i < 4; i++)
			pathBounds[i] = clipRect[i];

		pathBox(contours, clipRect);
		for (int i = 0; i < 4; i++)
			rect[i] = clipRect[i];
	} else {
		clipRect[2] = fixedDivide(sub(clipRect[2], build.offsetX), build.scaleX);
		clipRect[0] = fixedDivide(sub(clipRect[0], build.offsetX), build.scaleX);
		clipRect[3] = fixedDivide(sub(clipRect[3], build.offsetY), build.scaleY);
		clipRect[1] = fixedDivide(sub(clipRect[1], build.offsetY), build.scaleY);
		for (int i = 0; i < 4; i++)
			pathBounds[i] = clipRect[i];

		pathBox(contours, rect);
	}

	moveRect(*build.matrix, rect);

	// The box that the gradient spreads over, as the release finds it: the box of the shape before it is cut
	GradientPlace place;
	for (int i = 0; i < 4; i++)
		place.bounds[i] = (int16)((uint32)rect[i] >> 16);

	build.clipsCurves = detail >= kShapeInverseEvenOdd || !containsRect(clipCopy, rect);
	if (build.clipsCurves)
		intersectRects(rect, pathBounds, rect);

	for (int i = 0; i < 4; i++) {
		pathBounds[i] = rect[i];
		build.pathBounds[i] = rect[i];
		build.clip[i] = clipRect[i];
	}

	build.needsClipping = build.clipsCurves;
	place.centerX = (int16)((uint32)add(fixedMultiply(shape.centerX, build.scaleX), 0x8000) >> 16);
	place.centerY = (int16)((uint32)add(fixedMultiply(shape.centerY, build.scaleY), 0x8000) >> 16);
	place.radius = shape.gradientValue;
	if (shape.gradientType == 1)
		place.radius = fixedMultiply(MAX(build.scaleX, build.scaleY), place.radius);

	if (detail == kShapeInverseEvenOdd)
		addRectangleEdges(build);

	// What the path makes of the edges: the contours of three points or more, the ones that may reach the rectangle
	for (uint c = 0; c < contours.size(); c++) {
		const PathContour &contour = contours[c];
		if (contour.x.size() <= 2 || !mayIntersect(contour, build.clip))
			continue;

		ContourWalker walker(contour);
		PathSegment segment;
		while (walker.next(segment)) {
			if (segment.curve)
				addCurveSegment(segment.p, build);
			else
				addLineSegment(segment.p, build);
		}
	}

	if (_edges.empty())
		return;

	// The box that the pixels may reach, in whole pixels
	int32 bounds[4];
	if (detail == kShapeInverseEvenOdd || detail == kShapeInverseWinding) {
		const int32 columnOffset = roundToInteger(build.offsetX);
		const int32 rowOffset = roundToInteger(build.offsetY);
		bounds[0] = (int16)(roundToInteger(build.pathBounds[0]) + columnOffset);
		bounds[1] = (int16)(roundToInteger(build.pathBounds[1]) + rowOffset);
		bounds[2] = (int16)(roundToInteger(build.pathBounds[2]) + columnOffset);
		bounds[3] = (int16)(roundToInteger(build.pathBounds[3]) + rowOffset);
	} else if (build.needsClipping || build.transformsPoints || shape.hasGradient) {
		edgeExtent(bounds);
	} else {
		int32 box[4] = {build.clip[0], build.clip[1], build.clip[2], build.clip[3]};
		if (build.transforms) {
			movePoints(*build.matrix, build.matrixType, box, 2);
			for (int i = 0; i < 4; i++)
				box[i] = roundToInteger(box[i]);
		} else {
			box[0] = roundToInteger(add(build.offsetX, box[0]));
			box[1] = roundToInteger(add(build.offsetY, box[1]));
			box[2] = roundToInteger(add(build.offsetX, box[2]));
			box[3] = roundToInteger(add(build.offsetY, box[3]));
		}

		// The corners are put in order
		bounds[0] = MIN(box[0], box[2]);
		bounds[2] = MAX(box[0], box[2]);
		bounds[1] = MIN(box[1], box[3]);
		bounds[3] = MAX(box[1], box[3]);
	}

	if (bounds[0] == bounds[2] || bounds[1] == bounds[3])
		return;

	if (_version < kVersion4_12) {
		for (int i = 0; i < 4; i++)
			place.bounds[i] = bounds[i];
	}

	PathEdge *head = prepareEdges();
	if (shape.hasGradient)
		startShape(place);

	ScanLimits limits;
	limits.left = bounds[0];
	limits.right = bounds[2];
	limits.top = bounds[1];
	limits.inverse = detail == kShapeInverseWinding;
	scan(head, shape.color, shape.antialias, detail == kShapeWinding || detail == kShapeInverseWinding, limits);
	finishEdges();
}

} // End of namespace QuickTimeModern
