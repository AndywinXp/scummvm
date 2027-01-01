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

#include "video/quicktime/modern/effects.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The format of the vector pictures ('path' video tracks, the curve codec): a stream of chunks, each a size, a tag and data, all big endian and
// padded to four bytes, ended by a size of 0. The chunks set the colour ('argb'), the anti-aliasing ('anti') and the kind of fill ('fill') for the
// shapes ('path') that follow. A path is a count of contours; a contour is a count of points, bits that say which points are off the curve (one
// word for each 32 points, the first point being the top bit) and the points as pairs of 16.16 numbers. Three kinds of fill are made: the shape
// filled with the even-odd rule (3, the default) and with the non-zero rule (4).
const OSType kTagColor = MKTAG('a', 'r', 'g', 'b');
const OSType kTagAntialias = MKTAG('a', 'n', 't', 'i');
const OSType kTagFill = MKTAG('f', 'i', 'l', 'l');
const OSType kTagPath = MKTAG('p', 'a', 't', 'h');

const int32 kFillEvenOdd = 3;
const int32 kFillWinding = 4;

// The arithmetic of the shape code: 16.16 numbers that round to the nearest and divide with the half of the divisor added
int32 fixedMultiply(int32 first, int32 second) {
	return (int32)(((int64)first * second + 0x8000) >> 16);
}

int32 wideDivide(int64 dividend, int32 divisor) {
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

int32 fixedDivide(int32 dividend, int32 divisor) {
	return wideDivide((int64)dividend << 16, divisor);
}

int32 multiplyDivide(int32 first, int32 second, int32 divisor) {
	return wideDivide((int64)first * second, divisor);
}

int32 fractMultiply(int32 first, int32 second) {
	return (int32)(((int64)first * second + 0x20000000) >> 30);
}

int32 fractDivide(int32 dividend, int32 divisor) {
	return wideDivide(((int64)dividend << 30), divisor);
}

int32 midpoint(int32 first, int32 second) {
	return (first >> 1) + (int32)(first & second & 1) + (second >> 1);
}

int32 evaluateCurve(int32 p0, int32 p1, int32 p2, int32 t) {
	const int32 first = (int32)((uint32)p1 - (uint32)p0);
	const int32 second = (int32)((uint32)p2 - (uint32)p1);
	const int32 doubled = (int32)((uint32)first + (uint32)first);
	const int32 curvature = (int32)((uint32)second - (uint32)first);

	if (t == 0)
		return p0;

	if (t == 0x40000000)
		return p2;

	return p0 + fractMultiply(t, doubled + fractMultiply(t, curvature));
}

// A line, or a curve with a control point, going down the picture, with what the scan needs to follow it from row to row
struct Edge {
	Edge *next;
	int16 direction;      // 1 when the original went down, -1 when it went up
	int16 shift;          // the shift of the differences of a curve
	int32 x0, y0, controlX, controlY, x2, y2;
	int32 slope;          // The change of x from a row to the next
	int32 scanX;          // x at the row that is being made
	int32 previousScanX;
	int32 secondDeltaX, secondDeltaY, doubleSecondX, doubleSecondY;
	int32 forwardX, forwardY, deltaX, deltaY;
	bool isLine;

	Edge() : next(nullptr), direction(0), shift(0), x0(0), y0(0), controlX(0), controlY(0), x2(0), y2(0), slope(0), scanX(0), previousScanX(0),
		secondDeltaX(0), secondDeltaY(0), doubleSecondX(0), doubleSecondY(0), forwardX(0), forwardY(0), deltaX(0), deltaY(0), isLine(false) {}
};

class ShapeFiller {
public:
	ShapeFiller(Graphics::Surface &surface, Version version) : _surface(surface), _version(version) {}

	// Fill a path (the data of a 'path' chunk) with a colour
	void fill(const byte *path, uint32 size, uint32 pattern, bool antialias, int32 kind, int32 scaleX, int32 scaleY);

private:
	Graphics::Surface &_surface;
	Version _version;
	Common::Array<Edge> _edges;
	bool _allLines;

	struct Cursor {
		uint32 offset;
		uint32 size;
		const byte *data;

		bool read(int32 &value) {
			if (offset + 4 > size)
				return false;

			value = (int32)READ_BE_UINT32(data + offset);
			offset += 4;
			return true;
		}
	};

	struct Contour {
		Common::Array<int32> x;
		Common::Array<int32> y;
		Common::Array<bool> off;
	};

	struct Segment {
		bool curve;
		int32 p[6];   // the start, the control point and the end; a line has the start and the end in the first four
	};

	bool addEdge(const int32 *points, bool isLine, int16 direction);
	void addLine(int32 x0, int32 y0, int32 x1, int32 y1, int32 scaleX, int32 scaleY);
	void addCurve(const int32 *points, int32 scaleX, int32 scaleY);
	void addSegments(const Contour &contour, int32 scaleX, int32 scaleY);
	static bool splitAtVerticalExtremum(int32 curve[6], int32 secondHalf[6]);
	void sortEdges(Common::Array<Edge *> &order);
	static Edge *reinsert(Edge *edge, Edge **head);
	void scan(Edge *head, uint32 pattern, bool antialias, bool winding, int32 left, int32 right);
	void blendRow(int32 y, int32 start, int32 end, uint32 pattern, bool antialias, int32 leftPixels, int32 leftCoverage, int32 rightPixels,
		int32 rightCoverage);
	uint32 blendPixel(uint32 destination, uint32 color, int32 alpha) const;
	void put(int32 x, int32 y, uint32 value);
	uint32 get(int32 x, int32 y) const;
};

uint32 ShapeFiller::get(int32 x, int32 y) const {
	return *static_cast<const uint32 *>(_surface.getBasePtr(x, y));
}

void ShapeFiller::put(int32 x, int32 y, uint32 value) {
	if (x < 0 || y < 0 || x >= _surface.w || y >= _surface.h)
		return;

	*static_cast<uint32 *>(_surface.getBasePtr(x, y)) = value;
}

// The weight of the colour is a part of 0x10000; each of the four bytes goes from the destination to the colour by it
uint32 ShapeFiller::blendPixel(uint32 destination, uint32 color, int32 alpha) const {
	if (alpha == 0x10000)
		return color;

	const int32 weight = (int16)((int32)((uint32)alpha + 128u) >> 8);
	uint32 result = 0;
	for (int shift = 0; shift < 32; shift += 8) {
		const int32 d = (destination >> shift) & 0xFF;
		const int32 c = (color >> shift) & 0xFF;
		result |= (uint32)((((d << 8) + weight * (c - d)) >> 8) & 0xFF) << shift;
	}

	return result;
}

bool ShapeFiller::addEdge(const int32 *points, bool isLine, int16 direction) {
	Edge edge;
	int32 y0 = points[1];
	int32 x1 = points[2] + 0x8000;
	int32 x0 = points[0] + 0x8000;
	int32 y1 = points[3];
	int32 y2, x2;

	if (isLine) {
		edge.direction = 1;
		if (y1 < y0) {
			SWAP(y0, y1);
			SWAP(x0, x1);
			edge.direction = -1;
		}

		y2 = y1;
		x2 = x1;
	} else {
		edge.direction = direction;
		y2 = points[5];
		x2 = points[4] + 0x8000;
		if (x2 == x1 && y1 == y2) {
			isLine = true;
		} else if ((int16)((uint32)x1 >> 16) == (int16)((uint32)x0 >> 16) && (int16)((uint32)x2 >> 16) == (int16)((uint32)x0 >> 16)) {
			x1 = x2;
			y1 = y2;
			isLine = true;
		} else {
			_allLines = false;
		}
	}

	if (((uint32)(y2 + 0x8000)) >> 16 == ((uint32)(y0 + 0x8000)) >> 16)
		return false;

	edge.x0 = x0;
	edge.y0 = y0;
	edge.controlX = x1;
	edge.controlY = y1;
	edge.x2 = x2;
	edge.y2 = y2;
	edge.isLine = isLine;

	if (isLine) {
		if (x1 != x0) {
			const int32 deltaX = x1 - x0;
			const int32 deltaY = y1 - y0;
			edge.slope = fixedDivide(deltaX, deltaY);
			edge.x0 = multiplyDivide((int32)((uint16)(0x7FFF - y0) + 1u), deltaX, deltaY) + x0;
		} else {
			// A vertical line joins the one before it when that is a vertical line at the same place that touches or overlaps it
			edge.slope = 0;
			if (!_edges.empty()) {
				Edge &previous = _edges.back();
				bool merged = false;
				if (previous.isLine && !previous.slope && previous.x0 == x0) {
					if (previous.direction == edge.direction) {
						if (edge.direction == 1) {
							if (previous.y2 == y0) {
								previous.y2 = y2;
								merged = true;
							}
						} else if (previous.y0 == y2) {
							previous.y0 = y0;
							merged = true;
						}
					} else if (edge.direction == 1) {
						if (previous.y0 == y0) {
							const int32 bottom = previous.y2;
							if (y2 >= bottom) {
								previous.y0 = bottom;
								previous.y2 = y2;
								previous.direction = 1;
							} else {
								previous.y0 = y2;
							}

							merged = true;
						}
					} else if (previous.y2 == y2) {
						const int32 top = previous.y0;
						if (y0 <= top) {
							previous.y2 = top;
							previous.y0 = y0;
							previous.direction = -1;
						} else {
							previous.y2 = y0;
						}

						merged = true;
					}
				}

				if (merged) {
					previous.controlY = previous.y2;
					if (((uint32)(previous.y0 + 0x8000)) >> 16 == ((uint32)(previous.y2 + 0x8000)) >> 16)
						_edges.pop_back();

					return false;
				}
			}
		}
	}

	_edges.push_back(edge);
	return true;
}

void ShapeFiller::addLine(int32 x0, int32 y0, int32 x1, int32 y1, int32 scaleX, int32 scaleY) {
	int32 line[4] = {fixedMultiply(x0, scaleX), fixedMultiply(y0, scaleY), fixedMultiply(x1, scaleX), fixedMultiply(y1, scaleY)};
	addEdge(line, true, 0);
}

// Cut a curve where it turns back in y, so that each part goes one way; the first part is left in the curve
bool ShapeFiller::splitAtVerticalExtremum(int32 curve[6], int32 secondHalf[6]) {
	int32 startY = curve[1];
	int32 endY = curve[5];
	const int32 controlY = curve[3];

	if (endY < startY) {
		SWAP(curve[0], curve[4]);
		curve[1] = endY;
		curve[5] = startY;
		SWAP(startY, endY);
	}

	if (controlY >= startY && endY >= controlY)
		return false;

	const int32 span = (startY + endY) - (controlY + controlY);
	const int32 parameter = fractDivide(startY - controlY, span);
	const int32 extremumX = evaluateCurve(curve[0], curve[2], curve[4], parameter);
	int32 term;
	if (parameter > 0x20000000) {
		term = multiplyDivide(endY - controlY, endY - controlY, span);
	} else {
		endY = startY;
		term = fractMultiply(startY - controlY, parameter);
	}

	const int32 extremumY = endY - term;
	secondHalf[2] = fractMultiply(curve[2] - curve[0], parameter) + curve[0];
	secondHalf[3] = extremumY;
	const int32 control = fractMultiply(curve[2] - curve[4], 0x40000000 - parameter) + curve[4];
	curve[3] = extremumY;
	curve[2] = control;

	if (controlY >= startY) {
		SWAP(secondHalf[2], curve[2]);
		secondHalf[0] = curve[4];
		secondHalf[1] = curve[5];
		secondHalf[4] = extremumX;
		secondHalf[5] = extremumY;
		curve[4] = extremumX;
		curve[5] = extremumY;
	} else {
		secondHalf[0] = extremumX;
		secondHalf[1] = extremumY;
		secondHalf[4] = curve[0];
		secondHalf[5] = curve[1];
		curve[0] = extremumX;
		curve[1] = extremumY;
	}

	return true;
}

void ShapeFiller::addCurve(const int32 *points, int32 scaleX, int32 scaleY) {
	int32 curve[6];
	int32 second[6];
	for (int i = 0; i < 3; i++) {
		curve[i * 2] = fixedMultiply(points[i * 2], scaleX);
		curve[i * 2 + 1] = fixedMultiply(points[i * 2 + 1], scaleY);
	}

	int16 winding = curve[5] >= curve[1] ? 1 : -1;
	const bool split = splitAtVerticalExtremum(curve, second);
	addEdge(curve, false, winding);
	if (split)
		addEdge(second, false, (int16)-winding);
}

// The segments of a closed contour, as the shape code walks them: a contour that starts off the curve starts at the last point or, when that is off the
// curve too, at the middle of the two; two points off the curve in a row have the point on the curve between them
void ShapeFiller::addSegments(const Contour &contour, int32 scaleX, int32 scaleY) {
	const int32 count = (int32)contour.x.size();
	if (count <= 2)
		return;

	int32 current[2];
	int32 start[2];
	int32 index = 0;
	bool closeIt = true;

	if (!contour.off[0]) {
		current[0] = contour.x[0];
		current[1] = contour.y[0];
		index = 1;
		closeIt = !contour.off[count - 1];
	} else if (!contour.off[count - 1]) {
		current[0] = contour.x[count - 1];
		current[1] = contour.y[count - 1];
		closeIt = false;
	} else {
		current[0] = midpoint(contour.x[count - 1], contour.x[0]);
		current[1] = midpoint(contour.y[count - 1], contour.y[0]);
		closeIt = false;
	}

	start[0] = current[0];
	start[1] = current[1];

	while (index < count) {
		const int32 x1 = contour.x[index];
		const int32 y1 = contour.y[index];
		const bool off = contour.off[index];
		index++;
		if (!off) {
			addLine(current[0], current[1], x1, y1, scaleX, scaleY);
			current[0] = x1;
			current[1] = y1;
			continue;
		}

		int32 curve[6] = {current[0], current[1], x1, y1, 0, 0};
		if (index < count) {
			const int32 x2 = contour.x[index];
			const int32 y2 = contour.y[index];
			if (!contour.off[index]) {
				curve[4] = x2;
				curve[5] = y2;
				index++;
			} else {
				curve[4] = midpoint(x2, x1);
				curve[5] = midpoint(y2, y1);
			}
		} else {
			curve[4] = start[0];
			curve[5] = start[1];
		}

		addCurve(curve, scaleX, scaleY);
		current[0] = curve[4];
		current[1] = curve[5];
	}

	if (closeIt)
		addLine(current[0], current[1], start[0], start[1], scaleX, scaleY);
}

// The edges in the order of the top, then the left; the curves get the differences that follow them row by row
void ShapeFiller::sortEdges(Common::Array<Edge *> &order) {
	for (uint i = 0; i < _edges.size(); i++) {
		Edge &edge = _edges[i];
		int32 scanX;
		if (edge.isLine) {
			scanX = edge.x0;
		} else {
			const int32 controlX = edge.controlX >> 12;
			const int32 firstX = (edge.x0 >> 12) - controlX;
			const int32 secondX = (edge.x2 >> 12) - controlX + firstX;
			const int32 controlY = edge.controlY >> 12;
			const int32 firstY = (edge.y0 >> 12) - controlY;
			const int32 secondY = (edge.y2 >> 12) - controlY + firstY;
			const int32 absX = secondX < 0 ? -secondX : secondX;
			const int32 absY = secondY < 0 ? -secondY : secondY;
			const int32 largest = absY <= absX ? absX : absY;
			int32 measure = absY + largest + absX;
			int32 levels;
			for (levels = 1; measure > 85; ++levels)
				measure >>= 2;

			if (levels > 6)
				levels = 6;

			const int32 shift = levels + 1;
			edge.shift = (int16)(2 * levels);
			edge.secondDeltaX = secondX - (firstX << shift);
			edge.doubleSecondX = 2 * secondX;
			edge.secondDeltaY = secondY - (firstY << shift);
			edge.doubleSecondY = 2 * secondY;
			edge.forwardX = (edge.x0 >> 12) << edge.shift;
			edge.forwardY = (edge.y0 >> 12) << edge.shift;
			edge.deltaX = edge.secondDeltaX;
			edge.deltaY = edge.secondDeltaY;
			edge.shift = (int16)(12 - edge.shift);
			const int32 firstScanY = (int32)((((uint32)edge.y0 + 0x8000u) & 0xFFFF0000u) + 0x8000u);

			if (firstScanY > (int32)((uint32)edge.forwardY << edge.shift)) {
				do {
					edge.forwardX += edge.deltaX;
					edge.deltaX += edge.doubleSecondX;
					edge.forwardY += edge.deltaY;
					edge.deltaY += edge.doubleSecondY;
				} while ((int32)((uint32)edge.forwardY << edge.shift) < firstScanY);

				const int32 slopeDivisor = edge.deltaY - edge.doubleSecondY;
				const int32 slopeNumerator = edge.deltaX - edge.doubleSecondX;
				edge.slope = fixedDivide(slopeNumerator, slopeDivisor);
				scanX = (int32)((uint32)(edge.forwardX - slopeNumerator) << edge.shift) +
					multiplyDivide(firstScanY + (int32)((uint32)(slopeDivisor - edge.forwardY) << edge.shift), slopeNumerator, slopeDivisor);
			} else {
				scanX = edge.x0;
			}
		}

		edge.scanX = scanX;
		order.push_back(&edge);
	}

	// By the top, then the start, then the end
	for (uint i = 1; i < order.size(); i++) {
		Edge *item = order[i];
		uint j = i;
		while (j > 0) {
			const Edge *before = order[j - 1];
			const bool sameTop = before->y0 == item->y0;
			const bool later = before->y0 > item->y0 || (sameTop && (before->x0 > item->x0 || (before->x0 == item->x0 && before->x2 > item->x2)));
			if (!later)
				break;

			order[j] = order[j - 1];
			j--;
		}

		order[j] = item;
	}
}

// Put an edge that is out of order back where its place is in the list that is sorted by x
Edge *ShapeFiller::reinsert(Edge *edge, Edge **head) {
	const int32 position = edge->scanX >> 16;
	Edge *cursor = *head;
	Edge *following = edge->next;
	Edge *previous = nullptr;

	if ((uint16)((uint32)cursor->scanX >> 16) < (uint16)position) {
		do {
			previous = cursor;
			cursor = cursor->next;
		} while ((uint16)((uint32)cursor->scanX >> 16) < (uint16)position);
	}

	if (cursor == *head)
		*head = edge;
	else
		previous->next = edge;

	Edge *result = edge;
	edge->next = cursor;
	for (; cursor != edge; cursor = cursor->next)
		result = cursor;

	result->next = following;
	return result;
}

int32 crossedPixels(const Edge *edge) {
	int32 distance = (int16)((uint32)(edge->previousScanX - edge->scanX + 0x8000) >> 16);
	return distance < 0 ? -distance : distance;
}

int32 slopePixels(const Edge *edge) {
	int32 slope = edge->slope;
	if (slope < 0)
		slope = -slope;

	return (int32)((slope >> 1) + 0x8000) >> 16;
}

// One row of one span, from the pixel start to the pixel end, with the pixels that fade in on the left and out on the right
void ShapeFiller::blendRow(int32 y, int32 start, int32 end, uint32 pattern, bool antialias, int32 leftPixels, int32 leftCoverage, int32 rightPixels,
		int32 rightCoverage) {
	if (!antialias) {
		for (int32 x = start; x < end; x++)
			put(x, y, pattern);

		return;
	}

	// A span of no width is not drawn from 5.02 on
	if (_version >= kVersion5_02 && end == start)
		return;

	int32 cursor = start;
	int16 count = (int16)(leftPixels + 1);
	int32 step = 0;
	int32 coverage;
	if (count > 0) {
		cursor -= leftPixels;
		step = fixedDivide(leftCoverage, count << 16);
		coverage = step;
	} else {
		count = 0;
		coverage = 0x10000;
	}

	for (int16 i = 0; i < count; i++) {
		if (cursor >= 0 && cursor < _surface.w && y >= 0 && y < _surface.h)
			put(cursor, y, blendPixel(get(cursor, y), pattern, coverage));

		cursor++;
		coverage += step;
	}

	const int32 width = end - start;
	if (width - 2 >= 0) {
		for (int32 i = 0; i < width - 1; i++)
			put(cursor + i, y, pattern);

		cursor += width - 1;
	}

	if (rightPixels) {
		int32 fading = rightCoverage;
		const int32 fadeStep = fixedDivide(fading, rightPixels << 16);
		for (int16 i = 0; i < rightPixels; i++) {
			if (cursor >= 0 && cursor < _surface.w && y >= 0 && y < _surface.h)
				put(cursor, y, blendPixel(get(cursor, y), pattern, fading));

			cursor++;
			fading -= fadeStep;
		}
	}
}

void ShapeFiller::scan(Edge *head, uint32 pattern, bool antialias, bool winding, int32 left, int32 right) {
	const int32 windingMask = winding ? -1 : 1;
	const int32 leftLimit = left;
	int32 scanline = (int32)(((uint32)(head->y0 + 0x8000) & 0xFFFF0000u) + 0x8000u);
	int32 row = (int16)((uint32)scanline >> 16);

	while (head) {
		// The edges that cross this row, in the order of x
		Edge *edge = head;
		Edge **link = &head;
		Edge *following = nullptr;
		uint16 lastPosition = 0;
		int32 activeCount = 0;
		int32 earliestEnd = 0x7FFFFFFF;
		bool allVertical = true;

		if (edge->y0 < scanline) {
			do {
				following = edge->next;
				const int32 endY = edge->y2;
				if (scanline <= endY) {
					activeCount++;
					if (endY < earliestEnd)
						earliestEnd = endY;

					if (!edge->isLine || edge->slope)
						allVertical = false;

					int32 position = edge->scanX >> 16;
					if ((uint16)position < lastPosition) {
						edge = reinsert(edge, &head);
						following = edge->next;
						position = edge->scanX >> 16;
					}

					lastPosition = (uint16)position;
					link = &edge->next;
				} else {
					*link = following;
				}

				edge = following;
			} while (following && edge->y0 < scanline);
		}

		if (following) {
			const int32 nextStartY = edge->y0;
			if (earliestEnd > nextStartY)
				earliestEnd = nextStartY;
		}

		if (!activeCount) {
			if (!head)
				return;

			// A gap with no edges: the rows go by with nothing drawn
			scanline = (int32)(((uint32)(head->y0 + 0x8000) & 0xFFFF0000u) + 0x8000u);
			row = (int16)((uint32)scanline >> 16);
			continue;
		}

		do {
			Edge *pair = head;
			int32 count = activeCount;
			int32 leftCoverage = 0x10000;
			int32 rightCoverage = 0;
			int32 leftPixels = 0;
			int32 rightPixels = 0;
			bool morePairs = true;

			while (morePairs) {
				int32 scanX = pair->scanX;
				const int32 spanStart = (int16)((uint32)scanX >> 16);
				if (antialias) {
					const int32 distance = crossedPixels(pair);
					leftCoverage = 0x10000 - (uint16)scanX;
					leftPixels = (int16)slopePixels(pair);
					if (leftPixels > distance)
						leftPixels = (int16)distance;
				}

				int32 sum = pair->direction;
				do {
					pair = pair->next;
					--count;
					sum += pair->direction;
				} while ((sum & windingMask) != 0);

				scanX = pair->scanX;
				const int32 spanEnd = (int16)((uint32)scanX >> 16);
				if (antialias) {
					const int32 width = crossedPixels(pair) + 1;
					rightCoverage = (uint16)scanX;
					rightPixels = (int16)(slopePixels(pair) + 1);
					if (rightPixels > width)
						rightPixels = (int16)width;
				}

				if (antialias) {
					const int32 width = spanEnd - spanStart;
					if (spanStart - leftPixels < left)
						leftPixels = (int16)(spanStart - left);

					if (spanEnd + rightPixels > right)
						rightPixels = (int16)(right - spanEnd);

					if (leftPixels > width)
						leftPixels = (int16)width;

					if (rightPixels > width)
						rightPixels = (int16)width;

					if (leftLimit >= spanEnd)
						rightPixels = 0;

					if (leftLimit >= spanStart)
						leftPixels = -1;

					if (leftPixels > 1 && leftCoverage < 0x8000)
						leftCoverage += 0x8000;

					if (rightPixels > 1 && rightCoverage < 0x8000)
						rightCoverage += 0x8000;
				}

				blendRow(row, spanStart, spanEnd, pattern, antialias, leftPixels, leftCoverage, rightPixels, rightCoverage);

				if (--count > 0)
					pair = pair->next;
				else
					morePairs = false;
			}

			row++;
			scanline += 0x10000;

			if (!allVertical) {
				Edge *advance = head;
				for (int32 i = activeCount - 1; i >= 0; --i) {
					if (advance->y2 >= scanline) {
						advance->previousScanX = advance->scanX;
						if (advance->isLine || (int32)((uint32)advance->forwardY << advance->shift) >= scanline) {
							advance->scanX += advance->slope;
						} else {
							int32 forwardX = advance->forwardX;
							int32 forwardY = advance->forwardY;
							int32 deltaX = advance->deltaX;
							int32 deltaY = advance->deltaY;
							const int32 secondX = advance->doubleSecondX;
							const int32 secondY = advance->doubleSecondY;

							do {
								forwardX += deltaX;
								forwardY += deltaY;
								deltaX += secondX;
								deltaY += secondY;
							} while ((int32)((uint32)forwardY << advance->shift) < scanline);

							advance->forwardX = forwardX;
							advance->deltaX = deltaX;
							const int32 slopeNumerator = deltaX - secondX;
							advance->forwardY = forwardY;
							advance->deltaY = deltaY;
							const int32 slopeDenominator = deltaY - secondY;
							advance->slope = fixedDivide(slopeNumerator, slopeDenominator);
							const int32 interpolated = multiplyDivide(scanline + (int32)((uint32)(slopeDenominator - forwardY) << advance->shift),
								slopeNumerator, slopeDenominator);
							advance->scanX = (int32)((uint32)(forwardX - slopeNumerator) << advance->shift) + interpolated;
						}
					}

					advance = advance->next;
				}

				if (scanline <= earliestEnd) {
					uint16 sorted = 0;
					Edge *check = head;
					for (int32 i = activeCount - 1; i >= 0; --i) {
						int32 position = check->scanX >> 16;
						if ((uint16)position < sorted) {
							check = reinsert(check, &head);
							position = check->scanX >> 16;
						}

						sorted = (uint16)position;
						check = check->next;
					}
				}
			}
		} while (scanline <= earliestEnd);
	}
}

void ShapeFiller::fill(const byte *path, uint32 size, uint32 pattern, bool antialias, int32 kind, int32 scaleX, int32 scaleY) {
	_edges.clear();
	_allLines = true;

	Cursor cursor;
	cursor.data = path;
	cursor.size = size;
	cursor.offset = 0;
	int32 contours = 0;
	if (!cursor.read(contours))
		return;

	for (int32 c = 0; c < contours; c++) {
		int32 count = 0;
		if (!cursor.read(count) || count < 0 || (uint32)count > size)
			return;

		const uint32 flagWords = ((uint32)count + 31) / 32;
		Contour contour;
		Common::Array<uint32> flags;
		for (uint32 i = 0; i < flagWords; i++) {
			int32 word = 0;
			if (!cursor.read(word))
				return;

			flags.push_back((uint32)word);
		}

		for (int32 i = 0; i < count; i++) {
			int32 x = 0, y = 0;
			if (!cursor.read(x) || !cursor.read(y))
				return;

			contour.x.push_back(x);
			contour.y.push_back(y);
			contour.off.push_back((flags[i / 32] & (0x80000000u >> (i % 32))) != 0);
		}

		addSegments(contour, scaleX, scaleY);
	}

	if (_edges.empty())
		return;

	// The edges are in an array whose places do not move now
	Common::Array<Edge *> order;
	sortEdges(order);
	for (uint i = 0; i + 1 < order.size(); i++)
		order[i]->next = order[i + 1];

	order.back()->next = nullptr;
	scan(order[0], pattern, antialias, kind == kFillWinding, 0, _surface.w);
}

class CurveCodec : public ImageCodec {
public:
	explicit CurveCodec(Version version) : _version(version) {}

	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override;
	ComponentResult preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) override;
	ComponentResult bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) override;

private:
	Version _version;
};

ComponentResult CurveCodec::getCodecInfo(ComponentInstance *instance, CodecInfo &info) {
	info = CodecInfo();
	info.typeName = "Curve";
	info.vendor = MKTAG('a', 'p', 'p', 'l');
	info.formatFlags = kCodecFormatDrawsOver;
	return kNoErr;
}

ComponentResult CurveCodec::preDecompress(ComponentInstance *instance, const IcmFrame &frame, CodecWants &wants) {
	// The picture is drawn into the destination, at any size that its matrix gives, in 32 bit pixels
	wants = CodecWants();
	wants.extendWidth = 0;
	wants.extendHeight = 0;
	wants.bandMin = 1;
	wants.bandInc = 1;
	wants.flags = kIcmCanScale | kIcmCanTransform | kIcmCanRemapColor | kIcmCanShift | kIcmWantsDestinationPixels;
	if (_version >= kVersion4_12)
		wants.flags |= kIcmCanSrcExtract;

	wants.pixelFormats.push_back(kPixel32BGRA);
	return kNoErr;
}

ComponentResult CurveCodec::bandDecompress(ComponentInstance *instance, const IcmFrame &frame, uint16 &completion) {
	if (!frame.destination || !frame.data || !frame.description)
		return kParamErr;

	Graphics::Surface &surface = *frame.destination;
	const int imageWidth = frame.description->video.width;
	const int imageHeight = frame.description->video.height;

	// The stream is in the space of the image: it is scaled to the picture that the destination holds
	int32 scaleX = 0x10000;
	int32 scaleY = 0x10000;
	if (surface.w != imageWidth || surface.h != imageHeight) {
		scaleX = frame.matrix.m[0][0];
		scaleY = frame.matrix.m[1][1];
	}

	ShapeFiller filler(surface, _version);
	const byte *data = frame.data;
	const uint32 size = frame.size;
	uint32 offset = 0;
	uint32 pattern = 0;
	bool antialias = true;
	int32 kind = kFillEvenOdd;

	Graphics::PixelFormat format;
	pixelFormatOfTag(kPixel32BGRA, format);

	while (offset + 4 <= size) {
		uint32 chunk = READ_BE_UINT32(data + offset);
		offset += 4;
		if (chunk < 8 || offset + 4 > size)
			break;

		const uint32 tag = READ_BE_UINT32(data + offset);
		offset += 4;
		const byte *body = data + offset;
		const uint32 bodySize = chunk - 8;
		if (offset + bodySize > size)
			break;

		switch (tag) {
		case kTagAntialias:
			if (bodySize >= 4)
				antialias = READ_BE_UINT32(body) != 0;

			break;
		case kTagColor:
			if (bodySize >= 8) {
				const uint32 alpha = READ_BE_UINT16(body) >> 8;
				pattern = format.ARGBToColor((byte)alpha, (byte)(READ_BE_UINT16(body + 2) >> 8), (byte)(READ_BE_UINT16(body + 4) >> 8),
					(byte)(READ_BE_UINT16(body + 6) >> 8));
			}

			break;
		case kTagFill:
			if (bodySize >= 4)
				kind = (int32)READ_BE_UINT32(body);

			break;
		case kTagPath:
			// Only the fills of a shape are made: the outlines of a pen are not
			if (kind == kFillEvenOdd || kind == kFillWinding)
				filler.fill(body, bodySize, pattern, antialias, kind, scaleX, scaleY);

			break;
		default:
			break;
		}

		offset += (chunk + 3) & ~3u;
		offset -= 8;
	}

	completion = 3;
	return kNoErr;
}

} // End of anonymous namespace

ImageCodec *createCurveCodec(Version version) {
	return new CurveCodec(version);
}

} // End of namespace QuickTimeModern
