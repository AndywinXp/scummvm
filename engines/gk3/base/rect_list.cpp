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

#include "common/util.h"

#include "gk3/base/rect_list.h"

namespace Gk3 {

RectList::RectList() {
	_rects.reserve(32);
}

RectList::~RectList() {
	clear();
}

void RectList::clear() {
	_rects.clear();
}

void RectList::removeAll() {
	clear();
}

void RectList::add(const Rect *value) {
	if (!(value->left < value->right))
		return;

	if (!(value->top < value->bottom))
		return;

	uint32 index = 0;
	while (index < _rects.size()) {
		Rect &rect = _rects[index];
		if (value->left >= rect.left) {
			if (rect.top <= value->top && value->right <= rect.right && value->bottom <= rect.bottom)
				return;
		}

		if (value->left <= rect.left) {
			if (value->top <= rect.top && rect.right <= value->right && rect.bottom <= value->bottom) {
				rect = _rects.back();
				_rects.pop_back();
				continue;
			}
		}

		if (rect.left < value->right && rect.right > value->left && rect.top < value->bottom && rect.bottom > value->top) {
			int32 bandTop = MAX(rect.top, value->top);
			int32 bandBottom = MIN(rect.bottom, value->bottom);
			Rect band(MIN(rect.left, value->left), bandTop, MAX(rect.right, value->right), bandBottom);

			if (rect.top >= bandTop) {
				Rect upper(value->left, value->top, value->right, bandTop);

				if (rect.bottom <= bandBottom) {
					rect = _rects.back();
					_rects.pop_back();

					Rect lower(value->left, bandBottom, value->right, value->bottom);

					add(&upper);
					add(&band);
					add(&lower);
					return;
				}

				rect.top = bandBottom;
				add(&upper);
				add(&band);
				return;
			}

			Rect lower;

			if (value->bottom <= bandBottom)
				lower = Rect(rect.left, bandBottom, rect.right, rect.bottom);
			else
				lower = Rect(value->left, bandBottom, value->right, value->bottom);

			rect.bottom = bandTop;
			add(&lower);
			add(&band);
			return;
		}

		if (rect.left == value->left && rect.right == value->right) {
			if (rect.bottom == value->top) {
				Rect merged(value->left, rect.top, value->right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}

			if (rect.top == value->bottom) {
				Rect merged(value->left, value->top, value->right, rect.bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}
		}

		if (rect.top == value->top && rect.bottom == value->bottom) {
			if (rect.right == value->left) {
				Rect merged(rect.left, value->top, value->right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}

			if (rect.left == value->right) {
				Rect merged(value->left, value->top, rect.right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}
		}

		index++;
	}

	_rects.push_back(*value);
}

void RectList::addAll(const RectList *other) {
	for (uint32 i = 0; i < other->_rects.size(); i++)
		add(&other->_rects[i]);
}

bool RectList::intersects(const Rect *rect) const {
	for (uint32 i = 0; i < _rects.size(); i++) {
		const Rect &stored = _rects[i];
		if (stored.left < rect->right && stored.right > rect->left && stored.top < rect->bottom && stored.bottom > rect->top)
			return true;
	}

	return false;
}

Rect *RectList::getBounds(Rect *out) const {
	Rect bounds = Rect::zero;

	if (!_rects.empty()) {
		bounds = _rects[0];

		for (uint32 i = 1; i < _rects.size(); i++) {
			bounds.left = MIN(bounds.left, _rects[i].left);
			bounds.top = MIN(bounds.top, _rects[i].top);
			bounds.right = MAX(bounds.right, _rects[i].right);
			bounds.bottom = MAX(bounds.bottom, _rects[i].bottom);
		}
	}

	*out = bounds;
	return out;
}

bool RectList::clip(const Rect *region, RectList *out) const {
	out->clear();

	for (uint32 i = 0; i < _rects.size(); i++) {
		const Rect &rect = _rects[i];
		if (rect.left < region->right && rect.right > region->left && rect.top < region->bottom && rect.bottom > region->top) {
			Rect clipped(MAX(rect.left, region->left), MAX(rect.top, region->top), MIN(rect.right, region->right), MIN(rect.bottom, region->bottom));
			if (clipped.left >= clipped.right || clipped.top >= clipped.bottom)
				clipped = Rect(0, 0, 0, 0);

			out->_rects.push_back(clipped);
		}
	}

	return !out->_rects.empty();
}

} // End of namespace Gk3
