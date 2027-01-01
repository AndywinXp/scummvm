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

	void clear() { _bands.clear(); }
	void setRect(const Common::Rect &rect);
	void offset(int dx, int dy);

	void unionWith(const Region &other);
	void intersectWith(const Region &other);
	void subtract(const Region &other);

	void unionRect(const Common::Rect &rect);
	void intersectRect(const Common::Rect &rect);

	bool contains(int x, int y) const;

	/** True when at least one pixel of the rectangle is in the region. */
	bool intersects(const Common::Rect &rect) const;

	bool operator==(const Region &other) const;
	bool operator!=(const Region &other) const { return !(*this == other); }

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
	const Band *bandAt(int y) const;
	static void combineSpans(const Common::Array<int> *first, const Common::Array<int> *second, Operation operation, Common::Array<int> &result);
};

} // End of namespace QuickTime

#endif
