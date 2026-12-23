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

#ifndef GK3_INTERFACE_MENU_SPEC_H
#define GK3_INTERFACE_MENU_SPEC_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/rect.h"

namespace Gk3 {

class Font;
class Persist;

class MenuSpec {
public:
	MenuSpec();
	MenuSpec(const MenuSpec &other);
	~MenuSpec();

	MenuSpec &operator=(const MenuSpec &other);

	bool persistBody(Persist *persist);

	uint32 orient;
	Font *normalFont;
	Font *selectedFont;
	uint32 selectedColor;
	float selectedOpacity;
	Font *lockedFont;
	uint32 lockedColor;
	float lockedOpacity;
	uint32 fullLockedColor;
	float fullLockedOpacity;
	uint32 separatorColor;
	int32 separatorThickness;
	int32 separatorSpace;
	uint32 backgroundColor;
	int backgroundSprite;
	Rect backgroundBorders;
	Rect outerBorders;
	Rect selectionBorders;
	Common::String horizSubMenuString;
	Common::String vertSubMenuString;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MENU_SPEC_H
