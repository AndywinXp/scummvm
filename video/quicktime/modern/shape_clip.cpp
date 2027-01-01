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

#include "video/quicktime/modern/shape_clip.h"

#include "common/util.h"

#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace SmpteWipes;

namespace ShapeClip {

namespace {

// The rectangle is the middle cell of a grid of nine, numbered by row from the top left
enum Region {
	kTopLeft = 0,
	kTop = 1,
	kTopRight = 2,
	kLeft = 3,
	kInside = 4,
	kRight = 5,
	kBottomLeft = 6,
	kBottom = 7,
	kBottomRight = 8
};

// The arithmetic of the clipping wraps around at 32 bits
int32 add(int32 a, int32 b) {
	return (int32)((uint32)a + (uint32)b);
}

int32 sub(int32 a, int32 b) {
	return (int32)((uint32)a - (uint32)b);
}

int16 regionCode(const int32 point[2], const int32 clip[4]) {
	int16 code = kInside;
	const int32 x = point[0];
	const int32 y = point[1];

	if (clip[1] <= y) {
		if (clip[3] < y)
			code = kBottom;
	} else {
		code = kTop;
	}

	if (clip[0] <= x) {
		if (clip[2] < x)
			++code;
	} else {
		--code;
	}

	return code;
}

bool containsPoint(const int32 clip[4], const int32 point[2]) {
	return clip[0] <= point[0] && clip[1] <= point[1] && clip[2] >= point[0] && clip[3] >= point[1];
}

// A box that has its edges the wrong way round (a shape that lies outside the clip makes one) is not an error: a number below the first
// edge takes the first, any other above the second takes the second
int32 clampWithin(int32 value, int32 low, int32 high) {
	if (value < low)
		return low;

	return value > high ? high : value;
}

void clampPoint(const int32 clip[4], const int32 point[2], int32 clamped[2]) {
	clamped[0] = clampWithin(point[0], clip[0], clip[2]);
	clamped[1] = clampWithin(point[1], clip[1], clip[3]);
}

int16 finishClippedLine(const int32 *output, int32 *out, int32 lastX, int32 lastY) {
	*out++ = lastX;
	*out++ = lastY;
	return (int16)(((out - output) / 2) - 1);
}

} // End of anonymous namespace

int clipLine(const int32 line[4], int32 *output, const int32 clip[4]) {
	int32 *out = output;
	int32 start[2];
	int32 end[2];
	int16 startCode;
	int16 endCode;
	int32 x;
	int32 y;
	int32 dx;
	int32 dy;

	start[0] = line[0];
	start[1] = line[1];
	end[0] = line[2];
	end[1] = line[3];
	startCode = regionCode(start, clip);
	endCode = regionCode(end, clip);
	x = start[0];
	y = start[1];
	dx = sub(end[0], start[0]);
	dy = sub(end[1], start[1]);

	// A difference that overflows is taken from the halves of the points
	if (((start[0] ^ end[0]) & (dx ^ end[0])) < 0 || ((start[1] ^ end[1]) & (dy ^ end[1])) < 0) {
		dx = (end[0] >> 1) - (start[0] >> 1);
		dy = (end[1] >> 1) - (start[1] >> 1);
	}

	for (;;) {
		switch (startCode) {
		case kTopLeft:
			*out++ = clip[0];
			*out++ = clip[1];
			switch (endCode) {
			case kTopLeft:
				return 0;
			case kTop:
				return finishClippedLine(output, out, end[0], clip[1]);
			case kTopRight:
				return finishClippedLine(output, out, clip[2], clip[1]);
			case kLeft:
				return finishClippedLine(output, out, clip[0], end[1]);
			case kBottomLeft:
				return finishClippedLine(output, out, clip[0], clip[3]);
			default:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
				y = clip[1];
				if (clip[0] < x) {
					startCode = kRight;
					if (clip[2] > x)
						startCode = kInside;
				} else {
					startCode = kLeft;
					out -= 2;
				}

				continue;
			}
		case kTop:
			*out++ = x;
			*out++ = clip[1];
			switch (endCode) {
			case kTopLeft:
				return finishClippedLine(output, out, clip[0], clip[1]);
			case kTop:
				return finishClippedLine(output, out, end[0], clip[1]);
			case kTopRight:
				return finishClippedLine(output, out, clip[2], clip[1]);
			default:
				break;
			}

			x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
			y = clip[1];
			if (clip[0] <= x) {
				startCode = kRight;
				if (clip[2] >= x)
					startCode = kInside;
			} else {
				startCode = kLeft;
			}

			continue;
		case kTopRight:
			*out++ = clip[2];
			*out++ = clip[1];
			switch (endCode) {
			case kTopLeft:
				return finishClippedLine(output, out, clip[0], clip[1]);
			case kTop:
				return finishClippedLine(output, out, end[0], clip[1]);
			case kTopRight:
				return 0;
			case kRight:
				return finishClippedLine(output, out, clip[2], end[1]);
			case kBottomRight:
				return finishClippedLine(output, out, clip[2], clip[3]);
			default:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
				y = clip[1];
				if (clip[0] < x) {
					if (clip[2] > x) {
						startCode = kInside;
					} else {
						startCode = kRight;
						out -= 2;
					}
				} else {
					startCode = kLeft;
				}

				continue;
			}
		case kLeft:
			*out++ = clip[0];
			*out++ = y;
			if (endCode == kTopLeft)
				return finishClippedLine(output, out, clip[0], clip[1]);

			if (endCode == kLeft)
				return finishClippedLine(output, out, clip[0], end[1]);

			if (endCode == kBottomLeft)
				return finishClippedLine(output, out, clip[0], clip[3]);

			y = add(y, SmpteWipes::multiplyDivide(sub(clip[0], x), dy, dx));
			x = clip[0];
			if (clip[1] <= y) {
				startCode = kBottom;
				if (clip[3] >= y)
					startCode = kInside;
			} else {
				startCode = kTop;
			}

			continue;
		case kInside:
			*out++ = x;
			*out++ = y;
			switch (endCode) {
			case kTopLeft:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
				y = clip[1];
				if (clip[0] > x) {
					y = add(y, SmpteWipes::multiplyDivide(sub(clip[0], x), dy, dx));
					startCode = kLeft;
					x = clip[0];
				} else {
					startCode = kTop;
				}

				break;
			case kTop:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
				startCode = kTop;
				y = clip[1];

				continue;
			case kTopRight:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[1], y), dx, dy));
				y = clip[1];
				if (clip[2] < x) {
					y = add(y, SmpteWipes::multiplyDivide(sub(clip[2], x), dy, dx));
					startCode = kRight;
					x = clip[2];
				} else {
					startCode = kTop;
				}

				break;
			case kLeft:
				y = add(y, SmpteWipes::multiplyDivide(sub(clip[0], x), dy, dx));
				startCode = kLeft;
				x = clip[0];

				continue;
			case kInside:
				*out++ = end[0];
				*out++ = end[1];
				return (int16)(((out - output) / 2) - 1);
			case kRight:
				y = add(y, SmpteWipes::multiplyDivide(sub(clip[2], x), dy, dx));
				startCode = kRight;
				x = clip[2];

				continue;
			case kBottomLeft:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
				y = clip[3];
				if (clip[0] > x) {
					y = add(y, SmpteWipes::multiplyDivide(sub(clip[0], x), dy, dx));
					startCode = kLeft;
					x = clip[0];
				} else {
					startCode = kBottom;
				}

				break;
			case kBottom:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
				startCode = kBottom;
				y = clip[3];

				continue;
			case kBottomRight:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
				y = clip[3];
				if (clip[2] < x) {
					y = add(y, SmpteWipes::multiplyDivide(sub(clip[2], x), dy, dx));
					startCode = kRight;
					x = clip[2];
				} else {
					startCode = kBottom;
				}

				break;
			default:
				continue;
			}

			continue;
		case kRight:
			*out++ = clip[2];
			*out++ = y;
			switch (endCode) {
			case kTopRight:
				return finishClippedLine(output, out, clip[2], clip[1]);
			case kRight:
				return finishClippedLine(output, out, clip[2], end[1]);
			case kBottomRight:
				return finishClippedLine(output, out, clip[2], clip[3]);
			default:
				break;
			}

			y = add(y, SmpteWipes::multiplyDivide(sub(clip[2], x), dy, dx));
			x = clip[2];
			if (clip[1] <= y) {
				startCode = kBottom;
				if (clip[3] >= y)
					startCode = kInside;
			} else {
				startCode = kTop;
			}

			continue;
		case kBottomLeft:
			*out++ = clip[0];
			*out++ = clip[3];
			switch (endCode) {
			case kTopLeft:
				return finishClippedLine(output, out, clip[0], clip[1]);
			case kLeft:
				return finishClippedLine(output, out, clip[0], end[1]);
			case kBottomLeft:
				return 0;
			case kBottom:
				return finishClippedLine(output, out, end[0], clip[3]);
			case kBottomRight:
				return finishClippedLine(output, out, clip[2], clip[3]);
			default:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
				y = clip[3];
				if (clip[0] < x) {
					startCode = kRight;
					if (clip[2] > x)
						startCode = kInside;
				} else {
					startCode = kLeft;
					out -= 2;
				}

				continue;
			}
		case kBottom:
			*out++ = x;
			*out++ = clip[3];
			switch (endCode) {
			case kBottomLeft:
				return finishClippedLine(output, out, clip[0], clip[3]);
			case kBottom:
				return finishClippedLine(output, out, end[0], clip[3]);
			case kBottomRight:
				return finishClippedLine(output, out, clip[2], clip[3]);
			default:
				break;
			}

			x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
			y = clip[3];
			if (clip[0] <= x) {
				startCode = kRight;
				if (clip[2] >= x)
					startCode = kInside;
			} else {
				startCode = kLeft;
			}

			continue;
		case kBottomRight:
			*out++ = clip[2];
			*out++ = clip[3];
			switch (endCode) {
			case kTopRight:
				return finishClippedLine(output, out, clip[2], clip[1]);
			case kRight:
				return finishClippedLine(output, out, clip[2], end[1]);
			case kBottomLeft:
				return finishClippedLine(output, out, clip[0], clip[3]);
			case kBottom:
				return finishClippedLine(output, out, end[0], clip[3]);
			case kBottomRight:
				return 0;
			default:
				x = add(x, SmpteWipes::multiplyDivide(sub(clip[3], y), dx, dy));
				y = clip[3];
				if (clip[0] < x) {
					if (clip[2] > x) {
						startCode = kInside;
					} else {
						startCode = kRight;
						out -= 2;
					}
				} else {
					startCode = kLeft;
				}

				continue;
			}
		default:
			continue;
		}
	}
}

namespace {

// The extreme value of a coordinate along a curve whose control point is beyond the end points
int32 extremeValue(int32 p0, int32 p1, int32 p2) {
	const int32 firstDifference = sub(p0, p1);
	const int32 secondDifference = sub(p2, p1);
	const int32 total = add(firstDifference, secondDifference);

	if (((p1 ^ p0) & (firstDifference ^ p0)) < 0 || ((p2 ^ p1) & (secondDifference ^ p2)) < 0 ||
			((firstDifference ^ total) & (secondDifference ^ total)) < 0) {
		const int32 base = add(p1, 2) >> 2;
		const int32 first = (add(p0, 2) >> 2) - base;
		const int32 second = (add(p2, 2) >> 2) - base;
		return add(p1, 4 * multiplyDivide(first, second, first + second));
	}

	return add(multiplyDivide(firstDifference, secondDifference, total), p1);
}

// The box that a curve is inside
void curveBounds(const int32 points[6], int32 bounds[4]) {
	int32 left = points[0];
	int32 top = points[1];
	int32 right = points[4];
	int32 bottom = points[5];

	if (right < left)
		SWAP(left, right);

	if (bottom < top)
		SWAP(top, bottom);

	const int32 controlX = points[2];
	if (controlX < left)
		left = extremeValue(left, controlX, right);
	else if (controlX > right)
		right = extremeValue(left, controlX, right);

	const int32 controlY = points[3];
	if (controlY < top)
		top = extremeValue(top, controlY, bottom);
	else if (controlY > bottom)
		bottom = extremeValue(top, controlY, bottom);

	bounds[0] = left;
	bounds[1] = top;
	bounds[2] = right;
	bounds[3] = bottom;
}

// A coordinate at a parameter of the curve (0x40000000 is the end)
int32 evaluateCoordinate(int32 p0, int32 p1, int32 p2, int32 t) {
	const int32 firstDifference = sub(p1, p0);
	const int32 secondDifference = sub(p2, p1);
	const int32 doubled = add(firstDifference, firstDifference);
	const int32 curvature = sub(secondDifference, firstDifference);

	if (t == 0)
		return p0;

	if (t == 0x40000000)
		return p2;

	if (((p1 ^ firstDifference) & (p0 ^ p1)) < 0 || ((p2 ^ secondDifference) & (p1 ^ p2)) < 0 ||
			((firstDifference ^ secondDifference) & (secondDifference ^ curvature)) < 0 ||
		(doubled ^ firstDifference) < 0 || ((p2 ^ sub(p2, p0)) & (p0 ^ p2)) < 0) {
		const int32 middle = add(p1, 2) >> 2;
		const int32 startToMiddle = middle - (add(p0, 2) >> 2);
		const int32 scaled = fractMultiply(t, (add(p2, 2) >> 2) - middle - startToMiddle);
		return add(p0, 4 * fractMultiply(t, add(scaled, 2 * startToMiddle)));
	}

	return add(p0, fractMultiply(t, add(doubled, fractMultiply(t, curvature))));
}

// The square root that tells where a curve crosses zero, or 0xFFFFFFFF when it does not
uint32 rootDiscriminant(int32 p0, int32 p1, int32 p2) {
	const int64 difference = (int64)p1 * p1 - (int64)p0 * p2;
	if (difference >= 0)
		return compSquareRoot((uint64)difference);

	return 0xFFFFFFFFu;
}

// A curve that ends on zero adds the parameter 1.0 without moving on
int finishZeroParameters(int32 endValue, int count, int32 *out) {
	if (endValue == 0) {
		count++;
		*out = 0x40000000;
	}

	return count;
}

// The parameters (0x40000000 is 1.0) where a coordinate of a curve is zero; -1 when it is zero all along
int findZeroParameters(int32 p0, int32 p1, int32 p2, int32 *parameters) {
	int count = 0;

	if (p0 == 0 && p1 == 0 && p2 == 0)
		return -1;

	const int32 first = sub(p0, p1);
	const int32 second = sub(p1, p2);
	int32 curvature = sub(first, second);

	if (((p2 ^ p0) & (sub(p0, p2) ^ p0)) < 0 || ((first ^ p0) & (p1 ^ p0)) < 0 || ((second ^ p1) & (p2 ^ p1)) < 0 ||
			((second ^ first) & (first ^ curvature)) < 0) {
		p0 = add(p0, 2) >> 2;
		p1 = add(p1, 2) >> 2;
		p2 = add(p2, 2) >> 2;
		curvature = add(sub(p2, 2 * p1), p0);
	}

	int32 *out = parameters;
	if (p0 == 0) {
		*out++ = 0;
		count = 1;
	}

	if (curvature == 0) {
		if ((p0 > 0 && p2 < 0) || (p0 < 0 && p2 > 0)) {
			*out++ = fractDivide(p0, sub(p0, p2));
			++count;
		}

		return finishZeroParameters(p2, count, out);
	}

	const bool signChange = ((p0 > 0 || (p0 == 0 && p1 > 0)) && (p2 < 0 || (p2 == 0 && p1 < 0))) ||
			((p0 < 0 || (p0 == 0 && p1 < 0)) && (p2 > 0 || (p2 == 0 && p1 > 0)));
	if (!signChange) {
		// There is no crossing between the ends: two crossings only when both ends are on one side and the control point on the other
		if (!((p0 > 0 && p2 > 0 && p1 < 0) || (p0 < 0 && p2 < 0 && p1 > 0)))
			return finishZeroParameters(p2, count, out);
	}

	int32 root = (int32)rootDiscriminant(p0, p1, p2);
	if (root == 0) {
		*out++ = fractDivide(sub(p0, p1), curvature);
		++count;
		return finishZeroParameters(p2, count, out);
	}

	if (root == -1)
		return finishZeroParameters(p2, count, out);

	if (root < 0)
		root = 0x7FFFFFFF;

	if (p1 > p0 || (p1 == p0 && p0 < 0))
		root = sub(0, root);

	const int32 sum = add(sub(root, p1), p0);
	if (((root ^ sum) & (sub(p0, p1) ^ sum)) < 0) {
		curvature >>= 1;
		p0 >>= 1;
		p1 >>= 1;
		p2 >>= 1;
		root >>= 1;
	}

	if (!signChange) {
		const int32 middle = add(sub(root, p1), p0);
		*out++ = fractDivide(p0, middle);
		*out++ = fractDivide(middle, curvature);
		count += 2;
		return finishZeroParameters(p2, count, out);
	}

	bool secondForm;
	if (p1 > p0)
		secondForm = p0 < 0;
	else if (p1 == p0)
		secondForm = true;
	else
		secondForm = p0 > 0;

	if (secondForm)
		*out++ = fractDivide(p0, add(sub(root, p1), p0));
	else
		*out++ = fractDivide(add(sub(root, p1), p0), curvature);

	count++;
	return finishZeroParameters(p2, count, out);
}

int findCurveCrossings(int32 p0, int32 p1, int32 p2, int32 edge, int32 *parameters) {
	int32 a = p0;
	int32 b = p1;
	int32 c = p2;
	int32 e = edge;

	if (((p0 ^ sub(p0, edge)) & (p0 ^ edge)) < 0 || ((p1 ^ sub(p1, edge)) & (p1 ^ edge)) < 0 || ((p2 ^ sub(p2, edge)) & (p2 ^ edge)) < 0) {
		a = p0 >> 1;
		b = p1 >> 1;
		c = p2 >> 1;
		e = edge >> 1;
	}

	return findZeroParameters(sub(a, e), sub(b, e), sub(c, e), parameters);
}

// Put the crossings in the order of their parameters
void sortCrossings(int count, int32 *points, int32 *parameters) {
	for (int remaining = count - 1; remaining > 0; --remaining, points += 2, ++parameters) {
		int best = 0;
		int32 smallest = parameters[0];
		for (int index = remaining; index > 0; --index) {
			if (smallest > parameters[index]) {
				best = index;
				smallest = parameters[index];
			}
		}

		if (best) {
			SWAP(points[0], points[2 * best]);
			SWAP(points[1], points[2 * best + 1]);
			parameters[best] = parameters[0];
			parameters[0] = smallest;
		}
	}
}

// Where the curve crosses the sides of the rectangle, as parameters and points on the sides, in the order of the curve; the first and the last
// are the ends of the curve kept inside the rectangle
int splitCurveAtEdges(const int32 curve[6], const int32 clip[4], const int32 bounds[4], int32 *parameters, int32 *points) {
	int32 *parameterCursor = parameters + 1;
	int32 *pointCursor = points + 2;
	int count = 2;

	*parameters = 0;
	clampPoint(clip, curve, points);
	for (int edge = 0; edge < 2; ++edge) {
		const int32 edgeX = clip[2 * edge];
		const int32 edgeY = clip[2 * edge + 1];

		if (bounds[1] < edgeY && bounds[3] > edgeY) {
			const int found = findCurveCrossings(curve[1], curve[3], curve[5], edgeY, parameterCursor);
			for (int i = 0; i < found; i++) {
				pointCursor[1] = edgeY;
				const int32 x = evaluateCoordinate(curve[0], curve[2], curve[4], *parameterCursor++);
				pointCursor[0] = clampWithin(x, clip[0], clip[2]);
				pointCursor += 2;
			}

			if (found > 0)
				count += found;
		}

		if (bounds[0] < edgeX && bounds[2] > edgeX) {
			const int found = findCurveCrossings(curve[0], curve[2], curve[4], edgeX, parameterCursor);
			for (int i = 0; i < found; i++) {
				pointCursor[0] = edgeX;
				const int32 y = evaluateCoordinate(curve[1], curve[3], curve[5], *parameterCursor++);
				pointCursor[1] = clampWithin(y, clip[1], clip[3]);
				pointCursor += 2;
			}

			if (found > 0)
				count += found;
		}
	}

	*parameterCursor = 0x40000000;
	clampPoint(clip, curve + 4, pointCursor);
	sortCrossings(count - 2, points + 2, parameters + 1);
	return count;
}

} // End of anonymous namespace

int32 curveExtreme(int32 p0, int32 p1, int32 p2) {
	return extremeValue(p0, p1, p2);
}

int clipCurve(const int32 curve[6], const int32 clip[4], int32 *mask, int32 *output) {
	int32 parameters[10];
	int32 splitPoints[20];
	int32 bounds[4];

	if (containsPoint(clip, curve) && containsPoint(clip, curve + 2) && containsPoint(clip, curve + 4)) {
		memcpy(output, curve, 6 * sizeof(int32));
		*mask = 0x40000000;
		return 3;
	}

	curveBounds(curve, bounds);
	if (bounds[1] >= clip[1] && clip[0] <= bounds[0] && clip[3] >= bounds[3] && clip[2] >= bounds[2]) {
		memcpy(output, curve, 6 * sizeof(int32));
		*mask = 0x40000000;
		return 3;
	}

	if (clip[1] >= bounds[3] || clip[3] <= bounds[1] || clip[2] <= bounds[0] || clip[0] >= bounds[2]) {
		clampPoint(clip, curve, output);
		clampPoint(clip, curve + 4, output + 2);
		*mask = 0;
		return 2;
	}

	const int pieces = splitCurveAtEdges(curve, clip, bounds, parameters, splitPoints);
	const int32 *cursorPoints = splitPoints + 2;
	const int32 *parameter = parameters;
	int32 *out = output + 2;
	int32 bits = 0;
	int produced = 1;

	output[0] = splitPoints[0];
	output[1] = splitPoints[1];
	for (int piece = 1; piece < pieces; piece++) {
		const int32 first = *parameter++;
		const int32 middle = (int32)((uint32)*parameter + (uint32)first) >> 1;
		const int32 pointX = evaluateCoordinate(curve[0], curve[2], curve[4], middle);
		const int32 pointY = evaluateCoordinate(curve[1], curve[3], curve[5], middle);
		const int32 pieceEnd[2] = {pointX, pointY};

		// A piece of the curve that is inside the rectangle stays a curve, with the control point that goes through its middle
		if (containsPoint(clip, pieceEnd)) {
			++produced;
			out += 2;
			bits = (int32)(((uint32)bits * 2u) | 1u);
			*(out - 2) = (int32)(2u * (uint32)pointX - (uint32)(*(cursorPoints - 2) >> 1) - (uint32)(*cursorPoints >> 1));
			*(out - 1) = (int32)(2u * (uint32)pointY - (uint32)(*(cursorPoints - 1) >> 1) - (uint32)(cursorPoints[1] >> 1));
		}

		++produced;
		out[0] = cursorPoints[0];
		out[1] = cursorPoints[1];
		cursorPoints += 2;
		out += 2;
		bits = (int32)((uint32)bits * 2u);
	}

	*mask = (int32)((uint32)bits << (32 - produced));
	return produced;
}

} // End of namespace ShapeClip

} // End of namespace QuickTimeModern
