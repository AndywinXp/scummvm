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

#include "video/quicktime/modern/shape_raster.h"

#include "common/util.h"

#include "video/quicktime/modern/shape_clip.h"
#include "video/quicktime/modern/shape_math.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

using namespace ShapeMath;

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

} // End of anonymous namespace

// The weight of the colour is a part of 0x10000. The four channels are worked out one after the other in the places of the pixel, and a weight
// outside 0 to 1 (a fade that goes on past the end of its span) carries into the channels above and is not cut to a byte
uint32 PathFiller::blend(uint32 destination, uint32 color, int32 alpha) const {
	if (alpha == 0x10000)
		return color;

	const int32 weight = (int16)((int32)((uint32)alpha + 128u) >> 8);
	const int32 db = (int32)(destination & 0xFF), dg = (int32)((destination >> 8) & 0xFF);
	const int32 dr = (int32)((destination >> 16) & 0xFF), da = (int32)(destination >> 24);
	const int32 blue = (int32)((db << 8) + weight * ((int32)(color & 0xFF) - db)) >> 8;
	const uint32 green = (uint32)(weight * ((int32)((color >> 8) & 0xFF) - dg) + (dg << 8)) & 0xFFFFFF00u;
	const uint32 red = ((uint32)(weight * ((int32)((color >> 16) & 0xFF) - dr) + (dr << 8)) << 8) & 0xFFFF0000u;
	const uint32 alphaChannel = ((uint32)(weight * ((int32)(color >> 24) - da) + (da << 8)) & 0xFFFFFF00u) << 16;
	return (uint32)blue | green | red | alphaChannel;
}

bool PathFiller::addEdge(const int32 *points, bool isLine, int16 direction) {
	PathEdge edge;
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
				PathEdge &previous = _edges.back();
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

void PathFiller::clearEdges() {
	_edges.clear();
	_haveBounds = false;
}

void PathFiller::addLineEdge(int32 x0, int32 y0, int32 x1, int32 y1) {
	const int32 line[4] = {x0, y0, x1, y1};
	addEdge(line, true, 0);
}

// Cut a curve where it turns back in y, so that each part goes one way; the first part is left in the curve
bool PathFiller::splitAtVerticalExtremum(int32 curve[6], int32 secondHalf[6]) {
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

void PathFiller::addCurveEdges(const int32 *points) {
	int32 curve[6];
	int32 second[6];
	for (int i = 0; i < 6; i++)
		curve[i] = points[i];

	int16 winding = curve[5] >= curve[1] ? 1 : -1;
	const bool split = splitAtVerticalExtremum(curve, second);
	addEdge(curve, false, winding);
	if (split)
		addEdge(second, false, (int16)-winding);
}

// A line is clipped to the rectangle first: what is outside it is replaced by lines along its border
void PathFiller::addLine(int32 x0, int32 y0, int32 x1, int32 y1) {
	const int32 line[4] = {x0, y0, x1, y1};
	const int32 clip[4] = {_clip.left << 16, _clip.top << 16, _clip.right << 16, _clip.bottom << 16};
	int32 points[10];
	const int count = ShapeClip::clipLine(line, points, clip);
	for (int i = 0; i < count; i++)
		addLineEdge(points[2 * i], points[2 * i + 1], points[2 * i + 2], points[2 * i + 3]);
}

// A curve is clipped to the rectangle into lines and curves
void PathFiller::addCurve(const int32 *points) {
	const int32 clip[4] = {_clip.left << 16, _clip.top << 16, _clip.right << 16, _clip.bottom << 16};
	int32 mask = 0;
	int32 pieces[2 * ShapeClip::kCurvePoints];
	int remaining = ShapeClip::clipCurve(points, clip, &mask, pieces) - 1;
	const int32 *piece = pieces;

	// The first point of the pieces is on the curve; the bit of each point after it says whether it is a control point
	mask = (int32)((uint32)mask * 2u);
	while (remaining > 0) {
		if (mask >= 0) {
			addLineEdge(piece[0], piece[1], piece[2], piece[3]);
			mask = (int32)((uint32)mask * 2u);
			piece += 2;
			remaining--;
		} else {
			addCurveEdges(piece);
			mask = (int32)((uint32)mask * 4u);
			piece += 4;
			remaining -= 2;
		}
	}
}

// The box that the outline fills a part of, as far as the points and curves of the contours reach
void PathFiller::grow(int32 x, int32 y) {
	if (!_haveBounds) {
		_bounds[0] = _bounds[2] = x;
		_bounds[1] = _bounds[3] = y;
		_haveBounds = true;
		return;
	}

	_bounds[0] = MIN(_bounds[0], x);
	_bounds[1] = MIN(_bounds[1], y);
	_bounds[2] = MAX(_bounds[2], x);
	_bounds[3] = MAX(_bounds[3], y);
}

void PathFiller::growCurve(const int32 *curve) {
	grow(curve[4], curve[5]);
	if (_bounds[0] > curve[2] || _bounds[2] < curve[2]) {
		const int32 extreme = ShapeClip::curveExtreme(curve[0], curve[2], curve[4]);
		_bounds[0] = MIN(_bounds[0], extreme);
		_bounds[2] = MAX(_bounds[2], extreme);
	}

	if (_bounds[1] > curve[3] || _bounds[3] < curve[3]) {
		const int32 extreme = ShapeClip::curveExtreme(curve[1], curve[3], curve[5]);
		_bounds[1] = MIN(_bounds[1], extreme);
		_bounds[3] = MAX(_bounds[3], extreme);
	}
}

ContourWalker::ContourWalker(const PathContour &contour) : _contour(contour), _count((int32)contour.x.size()), _index(0), _closeIt(true), _closed(false) {
	_current[0] = _current[1] = 0;
	if (_count <= 2) {
		_closed = true;
		_closeIt = false;
	} else if (!contour.off[0]) {
		_current[0] = contour.x[0];
		_current[1] = contour.y[0];
		_index = 1;
		_closeIt = !contour.off[_count - 1];
	} else if (!contour.off[_count - 1]) {
		_current[0] = contour.x[_count - 1];
		_current[1] = contour.y[_count - 1];
		_closeIt = false;
	} else {
		_current[0] = midpoint(contour.x[_count - 1], contour.x[0]);
		_current[1] = midpoint(contour.y[_count - 1], contour.y[0]);
		_closeIt = false;
	}

	_start[0] = _current[0];
	_start[1] = _current[1];
}

bool ContourWalker::next(PathSegment &segment) {
	if (_closed)
		return false;

	segment.closing = false;
	segment.curve = false;
	if (_index < _count) {
		const int32 x1 = _contour.x[_index];
		const int32 y1 = _contour.y[_index];
		const bool off = _contour.off[_index];
		_index++;
		segment.p[0] = _current[0];
		segment.p[1] = _current[1];
		segment.p[2] = x1;
		segment.p[3] = y1;
		if (!off) {
			_current[0] = x1;
			_current[1] = y1;
			return true;
		}

		segment.curve = true;
		if (_index < _count) {
			const int32 x2 = _contour.x[_index];
			const int32 y2 = _contour.y[_index];
			if (!_contour.off[_index]) {
				segment.p[4] = x2;
				segment.p[5] = y2;
				_index++;
			} else {
				segment.p[4] = midpoint(x2, x1);
				segment.p[5] = midpoint(y2, y1);
			}
		} else {
			segment.p[4] = _start[0];
			segment.p[5] = _start[1];
		}

		_current[0] = segment.p[4];
		_current[1] = segment.p[5];
		return true;
	}

	_closed = true;
	if (!_closeIt)
		return false;

	segment.closing = true;
	segment.p[0] = _current[0];
	segment.p[1] = _current[1];
	segment.p[2] = _start[0];
	segment.p[3] = _start[1];
	return true;
}

bool readPathContours(const int32 *path, uint32 words, Common::Array<PathContour> &contours) {
	contours.clear();
	if (words < 1)
		return false;

	uint32 offset = 0;
	const int32 count = path[offset++];
	for (int32 c = 0; c < count; c++) {
		if (offset >= words)
			return false;

		const int32 points = path[offset++];
		if (points < 0 || (uint32)points > words)
			return false;

		const uint32 flagWords = ((uint32)points + 31) / 32;
		if (offset + flagWords + (uint32)points * 2 > words)
			return false;

		const int32 *flags = path + offset;
		offset += flagWords;

		PathContour contour;
		for (int32 i = 0; i < points; i++) {
			contour.x.push_back(path[offset++]);
			contour.y.push_back(path[offset++]);
			contour.off.push_back((((uint32)flags[i / 32]) & (0x80000000u >> (i % 32))) != 0);
		}

		contours.push_back(contour);
	}

	return true;
}

// The segments of a closed contour become edges, and the box that the outline reaches is kept
void PathFiller::addSegments(const PathContour &contour) {
	if (contour.x.size() <= 2)
		return;

	ContourWalker walker(contour);
	grow(walker.start()[0], walker.start()[1]);

	PathSegment segment;
	while (walker.next(segment)) {
		if (segment.closing) {
			addLine(segment.p[0], segment.p[1], segment.p[2], segment.p[3]);
		} else if (!segment.curve) {
			grow(segment.p[2], segment.p[3]);
			addLine(segment.p[0], segment.p[1], segment.p[2], segment.p[3]);
		} else {
			growCurve(segment.p);
			addCurve(segment.p);
		}
	}
}

// The edges in the order of the top, then the left; the curves get the differences that follow them row by row
void PathFiller::sortEdges(Common::Array<PathEdge *> &order) {
	for (uint i = 0; i < _edges.size(); i++) {
		PathEdge &edge = _edges[i];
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
		PathEdge *item = order[i];
		uint j = i;
		while (j > 0) {
			const PathEdge *before = order[j - 1];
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
PathEdge *PathFiller::reinsert(PathEdge *edge, PathEdge **head) {
	const int32 position = columnOf(edge);
	PathEdge *cursor = *head;
	PathEdge *following = edge->next;
	PathEdge *previous = nullptr;

	if (columnOf(cursor) < position) {
		do {
			previous = cursor;
			cursor = cursor->next;
		} while (columnOf(cursor) < position);
	}

	if (cursor == *head)
		*head = edge;
	else
		previous->next = edge;

	PathEdge *result = edge;
	edge->next = cursor;
	for (; cursor != edge; cursor = cursor->next)
		result = cursor;

	result->next = following;
	return result;
}

int32 crossedPixels(const PathEdge *edge) {
	int32 distance = (int16)((uint32)(edge->previousScanX - edge->scanX + 0x8000) >> 16);
	return distance < 0 ? -distance : distance;
}

int32 slopePixels(const PathEdge *edge) {
	int32 slope = edge->slope;
	if (slope < 0)
		slope = -slope;

	return (int32)((slope >> 1) + 0x8000) >> 16;
}

// One row of one span, from the pixel start to the pixel end, with the pixels that fade in on the left and out on the right
void PathFiller::blendRow(int32 y, int32 start, int32 end, uint32 pattern, bool antialias, int32 leftPixels, int32 leftCoverage, int32 rightPixels,
		int32 rightCoverage) {
	if ((_skipEvenRows && (y & 1) == 0) || (_skipOddRows && (y & 1) == 1))
		return;

	// A span of no width is not drawn from 5.02 on
	if (_version >= kVersion5_02 && end == start)
		return;

	SpanRow span;
	span.row = y;
	span.start = start;
	span.end = end;
	span.leftPixels = leftPixels;
	span.leftCoverage = leftCoverage;
	span.rightPixels = rightPixels;
	span.rightCoverage = rightCoverage;
	if (paintSpan(span, pattern, antialias))
		return;

	beginSpan(y, start);
	if (!antialias) {
		for (int32 x = start; x < end; x++)
			paint(x, y, pattern);

		// The first pixel of a span that has no width is asked for the colour all the same
		if (end == start)
			shade(pattern, 0);

		return;
	}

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
		paintBlended(cursor, y, pattern, coverage);
		cursor++;
		coverage += step;
	}

	const int32 width = end - start;
	if (width - 2 >= 0) {
		for (int32 i = 0; i < width - 1; i++)
			paint(cursor + i, y, pattern);

		cursor += width - 1;
	}

	if (rightPixels) {
		int32 fading = rightCoverage;
		const int32 fadeStep = fixedDivide(fading, rightPixels << 16);

		// The count goes down to 0 from where it is, so that a negative one (a span that ends before it starts) runs through the numbers of
		// 16 bits and the fade goes on for tens of thousands of pixels, as far as the pixels reach
		int16 remaining = (int16)rightPixels;
		do {
			paintBlended(cursor, y, pattern, fading);
			cursor++;
			fading -= fadeStep;
			remaining--;
		} while (remaining);
	}

	spanDone(y, count > 0 ? start - leftPixels : start, MAX(cursor - 1, start));
}

// A pixel of the shape: the colour that the filler gives it
void PathFiller::paint(int32 x, int32 y, uint32 pattern) {
	const bool visible = inside(x, y);
	const uint32 color = shade(pattern, visible ? get(x, y) : 0);
	if (visible)
		write(x, y, color);
}

// A pixel at the border, where the shape covers a part of it
void PathFiller::paintBlended(int32 x, int32 y, uint32 pattern, int32 coverage) {
	const bool visible = inside(x, y);
	const uint32 destination = visible ? get(x, y) : 0;
	const uint32 color = shade(pattern, destination);
	if (visible)
		write(x, y, blend(destination, color, coverage));
}

void PathFiller::edgeExtent(int32 box[4]) const {
	int32 minX = 0x7FFFFFFF;
	int32 minY = 0x7FFFFFFF;
	int32 maxX = -0x7FFFFFFF;
	int32 maxY = -0x7FFFFFFF;
	for (uint i = 0; i < _edges.size(); i++) {
		const PathEdge &edge = _edges[i];
		minY = MIN(minY, edge.y0);
		maxY = MAX(maxY, edge.y2);
		minX = MIN(minX, MIN(edge.x0, MIN(edge.controlX, edge.x2)));
		maxX = MAX(maxX, MAX(edge.x0, MAX(edge.controlX, edge.x2)));
	}

	box[0] = (int16)((uint32)minX >> 16);
	box[1] = (int16)((uint32)add(minY, 0x8000) >> 16);
	box[2] = (int16)((uint32)maxX >> 16);
	box[3] = (int16)(add(maxY, 0x8000) >> 16);
}

PathEdge *PathFiller::prepareEdges() {
	if (_edges.empty())
		return nullptr;

	// The edges are in an array whose places do not move now
	Common::Array<PathEdge *> order;
	sortEdges(order);
	for (uint i = 0; i + 1 < order.size(); i++)
		order[i]->next = order[i + 1];

	order.back()->next = nullptr;

	if (_memory) {
		for (uint i = 0; i < _edges.size() && i < _memory->size(); i++)
			_edges[i].previousScanX = (*_memory)[i];
	}

	return order[0];
}

void PathFiller::finishEdges() {
	if (!_memory)
		return;

	if (_memory->size() < _edges.size())
		_memory->resize(_edges.size());

	for (uint i = 0; i < _edges.size(); i++)
		(*_memory)[i] = _edges[i].previousScanX;
}

// The first row of the pixel centre that an edge that starts at y reaches
static int32 firstScanline(int32 y) {
	return (int32)(((uint32)add(y, 0x8000) & 0xFFFF0000u) + 0x8000u);
}

// A shape that fills what its outline leaves out has its pixels in the gaps between the pairs of edges: the first span starts at the left of
// the box, the others at the end of a pair, and a last one runs to the right of the box. A row that no edge reaches is a whole span.
void PathFiller::scan(PathEdge *head, uint32 pattern, bool antialias, bool winding, const ScanLimits &limits) {
	const int32 left = limits.left;
	const int32 right = limits.right;
	const bool inverse = limits.inverse;
	const int32 windingMask = winding ? -1 : 1;
	const int32 leftLimit = _clip.left;
	int32 scanline = firstScanline(head->y0);
	int32 row = inverse ? limits.top : (int16)((uint32)scanline >> 16);

	// What the soft edges of the last span left behind: the fill of the rows that no edge reaches goes on with it
	int32 leftPixels = 0;
	int32 rightPixels = 0;
	int32 nextLeftPixels = 0;
	int32 rightCoverage = 0;
	int32 nextLeftCoverage = 0;

	if (inverse && (uint32)row < (uint32)(int32)(int16)((uint32)scanline >> 16))
		paintBand(row, (int16)((uint32)scanline >> 16) - row, left, right, pattern, antialias, leftPixels, rightPixels);

	while (head) {
		// The edges that cross this row, in the order of x
		PathEdge *edge = head;
		PathEdge **link = &head;
		PathEdge *following = nullptr;
		int32 lastPosition = _clip.left;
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

					int32 position = columnOf(edge);
					if (position < lastPosition) {
						edge = reinsert(edge, &head);
						following = edge->next;
						position = columnOf(edge);
					}

					lastPosition = position;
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

			// A gap with no edges: the rows go by with nothing drawn, or with the whole span of a shape that fills the outside
			scanline = firstScanline(head->y0);
			const int32 topRow = (int16)((uint32)scanline >> 16);
			if (inverse && topRow != row)
				paintBand(row, topRow - row, left, right, pattern, antialias, leftPixels, rightPixels);

			row = topRow;
			continue;
		}

		do {
			PathEdge *pair = head;
			int32 count = activeCount;
			int32 leftCoverage = 0x10000;
			int32 spanStart = left;
			int32 spanEnd = 0;
			int32 nextSpanStart = 0;
			bool morePairs = true;

			while (morePairs) {
				int32 scanX = pair->scanX;
				if (inverse) {
					spanEnd = columnOf(pair);
					if (antialias) {
						rightCoverage = (uint16)scanX;
						rightPixels = (int16)(slopePixels(pair) + 1);
					}
				} else {
					spanStart = columnOf(pair);
					if (antialias) {
						const int32 distance = crossedPixels(pair);
						leftCoverage = 0x10000 - (uint16)scanX;
						leftPixels = (int16)slopePixels(pair);
						if (leftPixels > distance)
							leftPixels = (int16)distance;
					}
				}

				int32 sum = pair->direction;
				do {
					pair = pair->next;
					--count;
					sum += pair->direction;
				} while ((sum & windingMask) != 0);

				scanX = pair->scanX;
				if (inverse) {
					nextSpanStart = columnOf(pair);
					if (antialias) {
						const int32 distance = crossedPixels(pair);
						nextLeftCoverage = 0x10000 - (uint16)scanX;
						nextLeftPixels = (int16)slopePixels(pair);
						if (nextLeftPixels > distance)
							nextLeftPixels = (int16)distance;
					}
				} else {
					spanEnd = columnOf(pair);
					if (antialias) {
						const int32 width = crossedPixels(pair) + 1;
						rightCoverage = (uint16)scanX;
						rightPixels = (int16)(slopePixels(pair) + 1);
						if (rightPixels > width)
							rightPixels = (int16)width;
					}
				}

				for (;;) {
					int32 spanLeftPixels = leftPixels;
					int32 spanLeftCoverage = leftCoverage;
					if (antialias) {
						const int32 width = spanEnd - spanStart;
						if (spanStart - spanLeftPixels < left)
							spanLeftPixels = (int16)(spanStart - left);

						if (spanEnd + rightPixels > right)
							rightPixels = (int16)(right - spanEnd);

						if (spanLeftPixels > width)
							spanLeftPixels = (int16)width;

						if (rightPixels > width)
							rightPixels = (int16)width;

						if (leftLimit >= spanEnd)
							rightPixels = 0;

						if (leftLimit >= spanStart)
							spanLeftPixels = -1;

						if (spanLeftPixels > 1 && spanLeftCoverage < 0x8000)
							spanLeftCoverage += 0x8000;

						if (rightPixels > 1 && rightCoverage < 0x8000)
							rightCoverage += 0x8000;
					}

					blendRow(row, spanStart, spanEnd, pattern, antialias, spanLeftPixels, spanLeftCoverage, rightPixels, rightCoverage);
					spanStart = nextSpanStart;
					leftPixels = nextLeftPixels;
					leftCoverage = nextLeftCoverage;

					if (--count > 0) {
						pair = pair->next;
						break;
					}

					if (!inverse || !nextSpanStart) {
						morePairs = false;
						break;
					}

					spanEnd = right;
					nextSpanStart = 0;
					rightCoverage = 0;
				}
			}

			row++;
			scanline += 0x10000;

			if (!allVertical) {
				PathEdge *advance = head;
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
					int32 sorted = _clip.left;
					PathEdge *check = head;
					for (int32 i = activeCount - 1; i >= 0; --i) {
						int32 position = columnOf(check);
						if (position < sorted) {
							check = reinsert(check, &head);
							position = columnOf(check);
						}

						sorted = position;
						check = check->next;
					}
				}
			}
		} while (scanline <= earliestEnd);
	}
}

// Rows that no edge reaches, in a shape that fills what its outline leaves out: the span of the whole box
void PathFiller::paintBand(int32 &row, int32 rows, int32 left, int32 right, uint32 pattern, bool antialias, int32 &leftPixels, int32 &rightPixels) {
	int32 rightCoverage = 0;
	if (antialias) {
		const int32 width = right - left;
		if (leftPixels > 0)
			leftPixels = 0;

		if (rightPixels > 0)
			rightPixels = 0;

		if (leftPixels > width)
			leftPixels = (int16)width;

		if (rightPixels > width)
			rightPixels = (int16)width;

		if (right <= _clip.left)
			rightPixels = 0;

		if (left <= _clip.left)
			leftPixels = -1;

		if (rightPixels > 1)
			rightCoverage = 0x8000;
	}

	for (int32 i = 0; i < rows; i++, row++)
		blendRow(row, left, right, pattern, antialias, leftPixels, 0x10000, rightPixels, rightCoverage);
}

void PathFiller::fill(const int32 *path, uint32 words, uint32 color, bool antialias, bool winding) {
	clearEdges();

	Common::Array<PathContour> contours;
	if (!readPathContours(path, words, contours))
		return;

	for (uint i = 0; i < contours.size(); i++)
		addSegments(contours[i]);

	PathEdge *head = prepareEdges();
	if (!head)
		return;

	// The pixels that fade at the sides stay inside the box of the edges when the shape reaches out of the rectangle, else inside the rectangle
	ScanLimits limits;
	limits.left = _clip.left;
	limits.right = _clip.right;
	limits.top = 0;
	limits.inverse = false;
	const int32 clipBox[4] = {_clip.left << 16, _clip.top << 16, _clip.right << 16, _clip.bottom << 16};
	if (!(clipBox[0] <= _bounds[0] && clipBox[1] <= _bounds[1] && clipBox[2] >= _bounds[2] && clipBox[3] >= _bounds[3])) {
		int32 extent[4];
		edgeExtent(extent);
		limits.left = extent[0];
		limits.right = extent[2];
	}

	scan(head, color, antialias, winding, limits);
	finishEdges();
}

} // End of namespace QuickTimeModern
