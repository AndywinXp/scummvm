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

#include "video/quicktime/common/region.h"

#include "common/algorithm.h"
#include "common/util.h"

namespace QuickTime {

bool Region::Band::operator==(const Band &other) const {
	if (top != other.top || bottom != other.bottom || spans.size() != other.spans.size())
		return false;

	for (uint i = 0; i < spans.size(); i++) {
		if (spans[i] != other.spans[i])
			return false;
	}

	return true;
}

Region::Region() {
}

Region::Region(const Common::Rect &rect) {
	setRect(rect);
}

void Region::setRect(const Common::Rect &rect) {
	_bands.clear();
	if (rect.isEmpty())
		return;

	Common::Array<int> spans;
	spans.push_back(rect.left);
	spans.push_back(rect.right);
	append(rect.top, rect.bottom, spans);
}

void Region::rects(Common::Array<Common::Rect> &list) const {
	list.clear();
	for (uint b = 0; b < _bands.size(); b++) {
		const Band &band = _bands[b];
		for (uint i = 0; i + 1 < band.spans.size(); i += 2)
			list.push_back(Common::Rect(band.spans[i], band.top, band.spans[i + 1], band.bottom));
	}
}

Common::Rect Region::bounds() const {
	if (_bands.empty())
		return Common::Rect();

	int left = _bands[0].spans[0];
	int right = _bands[0].spans[_bands[0].spans.size() - 1];
	for (uint i = 1; i < _bands.size(); i++) {
		left = MIN(left, _bands[i].spans[0]);
		right = MAX(right, _bands[i].spans[_bands[i].spans.size() - 1]);
	}

	return Common::Rect(left, _bands[0].top, right, _bands[_bands.size() - 1].bottom);
}

void Region::offset(int dx, int dy) {
	for (uint i = 0; i < _bands.size(); i++) {
		_bands[i].top += dy;
		_bands[i].bottom += dy;
		for (uint j = 0; j < _bands[i].spans.size(); j++)
			_bands[i].spans[j] += dx;
	}
}

void Region::setBitmap(const byte *bits, int rowBytes, const Common::Rect &bounds) {
	_bands.clear();
	if (!bits || bounds.isEmpty())
		return;

	Common::Array<int> spans;
	for (int y = 0; y < bounds.height(); y++) {
		const byte *row = bits + y * rowBytes;
		int start = -1;

		spans.clear();
		for (int x = 0; x < bounds.width(); x++) {
			const bool set = (row[x >> 3] & (0x80 >> (x & 7))) != 0;
			if (set && start < 0) {
				start = x;
			} else if (!set && start >= 0) {
				spans.push_back(bounds.left + start);
				spans.push_back(bounds.left + x);
				start = -1;
			}
		}

		if (start >= 0) {
			spans.push_back(bounds.left + start);
			spans.push_back(bounds.right);
		}

		append(bounds.top + y, bounds.top + y + 1, spans);
	}
}

namespace {

// Where a coordinate goes when the range that starts at fromLow and is fromSize long is stretched
// to the one at toLow: the distance from the start is scaled and rounded, a distance before the
// start the same way as one after it.
int mapCoordinate(int value, int fromLow, int fromSize, int toLow, int toSize) {
	const int distance = value - fromLow;
	if (fromSize == toSize)
		return toLow + distance;

	const uint32 magnitude = (uint32)(distance < 0 ? -distance : distance);
	const int mapped = (int)((magnitude * (uint32)toSize + (uint32)(fromSize >> 1)) / (uint32)fromSize);
	return toLow + (distance < 0 ? -mapped : mapped);
}

} // End of anonymous namespace

void Region::map(const Common::Rect &from, const Common::Rect &to) {
	if (_bands.empty() || from == to || from.isEmpty() || to.isEmpty())
		return;

	if (from.width() == to.width() && from.height() == to.height()) {
		offset(to.left - from.left, to.top - from.top);
		return;
	}

	if (isRect()) {
		const Common::Rect rect = bounds();
		setRect(Common::Rect(mapCoordinate(rect.left, from.left, from.width(), to.left, to.width()),
			mapCoordinate(rect.top, from.top, from.height(), to.top, to.height()),
			mapCoordinate(rect.right, from.left, from.width(), to.left, to.width()),
			mapCoordinate(rect.bottom, from.top, from.height(), to.top, to.height())));
		return;
	}

	Common::Array<Event> list;
	events(list);
	for (uint i = 0; i < list.size(); i++) {
		list[i].y = mapCoordinate(list[i].y, from.top, from.height(), to.top, to.height());
		list[i].x = mapCoordinate(list[i].x, from.left, from.width(), to.left, to.width());
	}

	Common::sort(list.begin(), list.end(), eventLess);

	// Two points that fall together cancel, as the changes of two rows that come together do
	Common::Array<Event> kept;
	uint read = 0;
	while (read + 1 < list.size()) {
		if (list[read].y == list[read + 1].y && list[read].x == list[read + 1].x) {
			read += 2;
		} else {
			kept.push_back(list[read]);
			read++;
		}
	}

	if (read + 1 == list.size())
		kept.push_back(list[read]);

	setEvents(kept);
}

const Region::Band *Region::bandAt(int y) const {
	// The bands are sorted: the first one that ends below y is the only one that can hold it
	uint low = 0, high = _bands.size();
	while (low < high) {
		uint middle = (low + high) / 2;
		if (_bands[middle].bottom <= y)
			low = middle + 1;
		else
			high = middle;
	}

	if (low < _bands.size() && _bands[low].top <= y)
		return &_bands[low];

	return nullptr;
}

bool Region::contains(int x, int y) const {
	const Band *band = bandAt(y);
	if (!band)
		return false;

	for (uint i = 0; i < band->spans.size(); i += 2) {
		if (x >= band->spans[i] && x < band->spans[i + 1])
			return true;
	}

	return false;
}

const int *Region::spansAt(int y, uint &count) const {
	const Band *band = bandAt(y);
	if (!band) {
		count = 0;
		return nullptr;
	}

	count = band->spans.size();
	return band->spans.data();
}

bool Region::intersects(const Common::Rect &rect) const {
	if (rect.isEmpty())
		return false;

	for (uint i = 0; i < _bands.size(); i++) {
		const Band &band = _bands[i];
		if (band.bottom <= rect.top || band.top >= rect.bottom)
			continue;

		for (uint j = 0; j < band.spans.size(); j += 2) {
			if (band.spans[j] < rect.right && band.spans[j + 1] > rect.left)
				return true;
		}
	}

	return false;
}

bool Region::operator==(const Region &other) const {
	if (_bands.size() != other._bands.size())
		return false;

	for (uint i = 0; i < _bands.size(); i++) {
		if (!(_bands[i] == other._bands[i]))
			return false;
	}

	return true;
}

void Region::unionWith(const Region &other) {
	combine(other, kUnion);
}

void Region::intersectWith(const Region &other) {
	combine(other, kIntersect);
}

void Region::subtract(const Region &other) {
	combine(other, kSubtract);
}

void Region::unionRect(const Common::Rect &rect) {
	unionWith(Region(rect));
}

void Region::intersectRect(const Common::Rect &rect) {
	intersectWith(Region(rect));
}

void Region::append(int top, int bottom, const Common::Array<int> &spans) {
	if (spans.empty() || top >= bottom)
		return;

	// A band that continues the one above it with the same spans grows it
	if (!_bands.empty()) {
		Band &previous = _bands[_bands.size() - 1];
		if (previous.bottom == top && previous.spans.size() == spans.size()) {
			bool same = true;
			for (uint i = 0; i < spans.size() && same; i++)
				same = previous.spans[i] == spans[i];

			if (same) {
				previous.bottom = bottom;
				return;
			}
		}
	}

	Band band;
	band.top = top;
	band.bottom = bottom;
	band.spans = spans;
	_bands.push_back(band);
}

void Region::combineSpans(const Common::Array<int> *first, const Common::Array<int> *second, Operation operation, Common::Array<int> &result) {
	// Sweep the edges of both lists from left to right, noting which spans cover the position
	uint a = 0, b = 0;
	uint sizeA = first ? first->size() : 0;
	uint sizeB = second ? second->size() : 0;
	bool insideA = false, insideB = false;
	bool inside = false;

	result.clear();
	while (a < sizeA || b < sizeB) {
		int position;
		if (b >= sizeB || (a < sizeA && (*first)[a] <= (*second)[b]))
			position = (*first)[a];
		else
			position = (*second)[b];

		while (a < sizeA && (*first)[a] == position) {
			insideA = !insideA;
			a++;
		}

		while (b < sizeB && (*second)[b] == position) {
			insideB = !insideB;
			b++;
		}

		bool now;
		switch (operation) {
		case kUnion:
			now = insideA || insideB;
			break;
		case kIntersect:
			now = insideA && insideB;
			break;
		default:
			now = insideA && !insideB;
			break;
		}

		if (now != inside) {
			result.push_back(position);
			inside = now;
		}
	}
}

void Region::combine(const Region &other, Operation operation) {
	// Every row where one of the regions starts or ends is the border of a band of the result
	Common::Array<int> borders;
	for (uint i = 0; i < _bands.size(); i++) {
		borders.push_back(_bands[i].top);
		borders.push_back(_bands[i].bottom);
	}

	for (uint i = 0; i < other._bands.size(); i++) {
		borders.push_back(other._bands[i].top);
		borders.push_back(other._bands[i].bottom);
	}

	Common::sort(borders.begin(), borders.end());

	Region result;
	Common::Array<int> spans;
	for (uint i = 0; i + 1 < borders.size(); i++) {
		int top = borders[i];
		int bottom = borders[i + 1];
		if (top == bottom)
			continue;

		const Band *mine = bandAt(top);
		const Band *theirs = other.bandAt(top);
		combineSpans(mine ? &mine->spans : nullptr, theirs ? &theirs->spans : nullptr, operation, spans);
		result.append(top, bottom, spans);
	}

	_bands = result._bands;
}

bool Region::eventLess(const Event &first, const Event &second) {
	return first.y < second.y || (first.y == second.y && first.x < second.x);
}

namespace {

// The places where one list of the edges of a row has an edge and the other has not, in order.
void rowChanges(Common::Array<Region::Event> &list, int y, const Common::Array<int> &above, const Common::Array<int> &row) {
	uint a = 0, b = 0;

	while (a < above.size() || b < row.size()) {
		Region::Event event;
		event.y = y;

		if (b >= row.size() || (a < above.size() && above[a] < row[b])) {
			event.x = above[a++];
		} else if (a >= above.size() || row[b] < above[a]) {
			event.x = row[b++];
		} else {
			a++;
			b++;
			continue;
		}

		list.push_back(event);
	}
}

} // End of anonymous namespace

void Region::events(Common::Array<Event> &list) const {
	const Common::Array<int> nothing;
	list.clear();

	for (uint i = 0; i < _bands.size(); i++) {
		const Band &band = _bands[i];
		const bool touches = i > 0 && _bands[i - 1].bottom == band.top;

		// What the rows above leave at their end, and what this band starts with
		if (i > 0 && !touches)
			rowChanges(list, _bands[i - 1].bottom, _bands[i - 1].spans, nothing);

		rowChanges(list, band.top, touches ? _bands[i - 1].spans : nothing, band.spans);
	}

	if (!_bands.empty())
		rowChanges(list, _bands[_bands.size() - 1].bottom, _bands[_bands.size() - 1].spans, nothing);
}

void Region::setEvents(const Common::Array<Event> &list) {
	Common::Array<int> edges;
	uint i = 0;

	_bands.clear();
	while (i < list.size()) {
		const int y = list[i].y;

		// Every point of a row turns an edge on or off
		for (; i < list.size() && list[i].y == y; i++) {
			uint at = 0;
			while (at < edges.size() && edges[at] < list[i].x)
				at++;

			if (at < edges.size() && edges[at] == list[i].x)
				edges.remove_at(at);
			else
				edges.insert_at(at, list[i].x);
		}

		if (i < list.size()) {
			Common::Array<int> spans;
			for (uint k = 0; k + 1 < edges.size(); k += 2) {
				spans.push_back(edges[k]);
				spans.push_back(edges[k + 1]);
			}

			append(y, list[i].y, spans);
		}
	}
}

} // End of namespace QuickTime
