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

#include "gk3/interface/menu_item.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MenuItem::MenuItem() : exactRect(0, 0, 0, 0), fullRect(0, 0, 0, 0) {
}

MenuItem::MenuItem(const MenuItemData &itemData) : data(itemData), exactRect(0, 0, 0, 0), fullRect(0, 0, 0, 0) {
}

MenuItem::MenuItem(const MenuItem &other) : data(other.data), exactRect(other.exactRect), fullRect(other.fullRect) {
}

MenuItem &MenuItem::operator=(const MenuItem &other) {
	data = other.data;
	exactRect = other.exactRect;
	fullRect = other.fullRect;
	return *this;
}

void MenuItem::moveTo(const Point *position) {
	int32 deltaY = exactRect.top - fullRect.top;
	int32 deltaX = exactRect.left - fullRect.left;

	fullRect.moveTo(position);

	Point exactPosition(deltaX + position->x, deltaY + position->y);

	exactRect.moveTo(&exactPosition);
}

bool MenuItem::persist(Persist *persist, const char *name) {
	persist->enterState4(name);

	bool result = data.persistBody(persist);

	if (!Persist::serializeRect(persist, "mExactRect", &exactRect.left, &Rect::zero.left))
		result = false;

	if (!Persist::serializeRect(persist, "mFullRect", &fullRect.left, &Rect::zero.left))
		result = false;

	persist->leaveState4();
	return result;
}

} // End of namespace Gk3
