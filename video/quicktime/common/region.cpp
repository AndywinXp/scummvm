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

} // End of namespace QuickTime
