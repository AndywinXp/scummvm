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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_item_data.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MenuItemData::MenuItemData() : type(kTypeNone), popup(nullptr) {
	notify.setAutoSend(false);
}

MenuItemData::MenuItemData(const MenuItemData &other) : type(kTypeNone), popup(nullptr) {
	notify.setAutoSend(false);
	*this = other;
}

MenuItemData::~MenuItemData() {
	releaseCommand();
}

MenuItemData &MenuItemData::operator=(const MenuItemData &other) {
	releaseCommand();
	type = kTypeNone;
	text = other.text;

	switch (other.type) {
	case kTypeNone:
	case kTypeSeparator:
		type = other.type;
		break;
	case kTypeNotify: {
		int target = other.notify.getTarget();
		int code = other.notify.getCode();

		setType(kTypeNotify);
		notify.setTarget(target);
		notify.setCode(code);
		break;
	}
	case kTypeSheep:
		setSheepCommand(other.sheep.c_str());
		break;
	case kTypePopup: {
		Menu *menu = other.popup;

		setType(kTypePopup);
		popup = menu;

		if (menu)
			++menu->_refCount;
		else
			warning("MenuItemData::operator=(): popup item without a menu");

		break;
	}
	default:
		break;
	}

	return *this;
}

bool MenuItemData::persistBody(Persist *persist) {
	const int32 defaultZero = 0;
	bool result = Persist::persistString(persist, "mText", &text);
	bool part = true;

	if (!Persist::persistValue(persist, "mType", &type, &defaultZero))
		result = false;

	switch (type) {
	case kTypeNotify:
		part = notify.persistWithoutAutoSend(persist, "mCmd.mNotify");
		break;
	case kTypeSheep:
		part = Persist::persistString(persist, "mCmd.mSheep", &sheep);
		break;
	case kTypePopup:
		part = persist->persistInstanceReference("mCmd.mPopup", (void **)&popup, ClassInfo::findByName("Menu"));
		break;
	default:
		return result;
	}

	if (!part)
		return false;

	return result;
}

void MenuItemData::setType(int newType) {
	type = newType;
	resetCommand();
}

void MenuItemData::resetCommand() {
	if (type < 0)
		return;

	if (type == kTypeSheep) {
		sheep.clear();
		return;
	}

	if (type > kTypePopup)
		return;

	notify.setTarget(0);
	notify.setCode(0);
	notify.setAutoSend(false);
	popup = nullptr;
}

void MenuItemData::releaseCommand() {
	if (type == kTypeSheep) {
		sheep.clear();
	} else if (type == kTypePopup) {
		if (!popup) {
			warning("MenuItemData::releaseCommand(): popup item without a menu");
			return;
		}

		--popup->_refCount;
		if (popup->_refCount <= 0)
			delete popup;
	}
}

void MenuItemData::setSheepCommand(const char *command) {
	setType(kTypeSheep);
	sheep = command;
}

void MenuItemData::setPopupCommand(const char *itemText, Menu *menu) {
	setType(kTypePopup);
	popup = menu;
	++menu->_refCount;
	text = itemText;
}

bool MenuItemData::isOpenPopup() const {
	if (type != kTypePopup || !popup)
		return false;

	return popup->isVisible();
}

} // End of namespace Gk3
