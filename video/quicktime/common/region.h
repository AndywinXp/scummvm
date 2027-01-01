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

#ifndef VIDEO_QUICKTIME_COMMON_REGION_H
#define VIDEO_QUICKTIME_COMMON_REGION_H

#include "common/array.h"
#include "common/rect.h"

namespace QuickTime {

/**
 * A set of pixels, as the clip and the matte of a track need it.
 *
 * It is stored as horizontal bands of equal rows, every band a sorted list of
 * spans. The form is canonical: there is no empty band and no empty span, spans
 * that touch are one span and neighbouring bands never have the same spans. Two
 * regions are equal when they hold the same pixels.
 */
class Region {
public:
	Region();
	explicit Region(const Common::Rect &rect);

	bool isEmpty() const { return _bands.empty(); }
	bool isRect() const { return _bands.size() == 1 && _bands[0].spans.size() == 2; }

	/** The smallest rectangle that holds the region. */
	Common::Rect bounds() const;

	/**
	 * The rectangles that the region is made of, from the top, left to right in a
	 * row of them.
	 */
	void rects(Common::Array<Common::Rect> &list) const;

	void clear() { _bands.clear(); }
	void setRect(const Common::Rect &rect);
	void offset(int dx, int dy);

	/**
	 * Make the region of the pixels that are set in a bitmap.
	 *
	 * @param bits      The rows of the bitmap, the leftmost pixel of a row in the top bit
	 *                  of its first byte.
	 * @param rowBytes  The distance in bytes between two rows.
	 * @param bounds    The area that the bitmap covers, in the coordinates of the region.
	 */
	void setBitmap(const byte *bits, int rowBytes, const Common::Rect &bounds);

	/**
	 * Move and scale the region from one rectangle to the other, as QuickDraw maps a
	 * region.
	 *
	 * A rectangle has its two corners mapped. Another region has the points where its
	 * rows change mapped one by one and is made again from them, so that the mapped
	 * rows are the rows that the mapped points say. Every point goes to the rounded
	 * value of its distance from the corner times the ratio of the sizes.
	 *
	 * @param from  The rectangle that the region is in; it must not be empty.
	 * @param to    The rectangle that it goes to; it must not be empty.
	 */
	void map(const Common::Rect &from, const Common::Rect &to);

	void unionWith(const Region &other);
	void intersectWith(const Region &other);
	void subtract(const Region &other);

	void unionRect(const Common::Rect &rect);
	void intersectRect(const Common::Rect &rect);

	bool contains(int x, int y) const;

	/**
	 * The spans of one row: pairs of left and right edges, from the left, as many numbers as two
	 * for each span. The numbers belong to the region and are valid until it changes.
	 *
	 * @param count  Receives how many numbers there are; none for a row the region does not touch.
	 */
	const int *spansAt(int y, uint &count) const;

	/** True when at least one pixel of the rectangle is in the region. */
	bool intersects(const Common::Rect &rect) const;

	bool operator==(const Region &other) const;
	bool operator!=(const Region &other) const { return !(*this == other); }

	// A point where the rows of a region change: the edge at x starts or ends in the row at y.
	struct Event {
		int y;
		int x;
	};

private:
	struct Band {
		int top;
		int bottom;
		Common::Array<int> spans; // Left and right of every span: the pixels left <= x < right.

		bool operator==(const Band &other) const;
	};

	enum Operation {
		kUnion,
		kIntersect,
		kSubtract
	};

	Common::Array<Band> _bands;

	void combine(const Region &other, Operation operation);
	void append(int top, int bottom, const Common::Array<int> &spans);
	void events(Common::Array<Event> &list) const;
	void setEvents(const Common::Array<Event> &list);
	static bool eventLess(const Event &first, const Event &second);
	const Band *bandAt(int y) const;
	static void combineSpans(const Common::Array<int> *first, const Common::Array<int> *second, Operation operation, Common::Array<int> &result);
};

} // End of namespace QuickTime

#endif
