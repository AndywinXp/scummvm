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

#ifndef GK3_INTERFACE_MENU_ITEM_DATA_H
#define GK3_INTERFACE_MENU_ITEM_DATA_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/notify.h"

namespace Gk3 {

class Menu;
class Persist;

class MenuItemData {
public:
	enum {
		kTypeNone = 0,
		kTypeNotify = 1,
		kTypeSheep = 2,
		kTypeSeparator = 3,
		kTypePopup = 4
	};

	MenuItemData();
	MenuItemData(const MenuItemData &other);
	~MenuItemData();

	MenuItemData &operator=(const MenuItemData &other);

	bool persistBody(Persist *persist);
	void setType(int newType);
	void resetCommand();
	void releaseCommand();
	void setSheepCommand(const char *command);
	void setPopupCommand(const char *itemText, Menu *menu);
	bool isOpenPopup() const;

	Common::String text;
	int type;
	Notify notify;
	Common::String sheep;
	Menu *popup;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MENU_ITEM_DATA_H
