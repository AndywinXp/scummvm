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

#ifndef GK3_BASE_RECT_LIST_H
#define GK3_BASE_RECT_LIST_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/base/rect.h"

namespace Gk3 {

class RectList {
public:
	RectList();
	~RectList();

	void clear();
	void removeAll();
	void add(const Rect *rect);
	void addAll(const RectList *other);
	bool intersects(const Rect *rect) const;
	Rect *getBounds(Rect *out) const;
	bool clip(const Rect *region, RectList *out) const;

	uint32 getCount() const { return _rects.size(); }
	const Rect &getRect(uint32 index) const { return _rects[index]; }

private:
	Common::Array<Rect> _rects;
};

} // End of namespace Gk3

#endif // GK3_BASE_RECT_LIST_H
