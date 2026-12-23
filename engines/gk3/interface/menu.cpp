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
#include "gk3/base/notify.h"
#include "gk3/base/rect_list.h"
#include "gk3/graphics/font.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/menu.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

Menu::Menu(const Point *position, const MenuSpec *spec, Menu *popupParent, bool isPopup) : ParentControl(pointerTo(Rect(position->x, position->y, position->x, position->y))), _spec(spec), _background(pointerTo(Rect(position->x, position->y, position->x, position->y))), _selection(-1), _needsRecalc(false), _lastMouseMove(-1, -1), _popupParent(popupParent), _isPopup(isPopup || popupParent != nullptr), _refCount(0) {
	Point backgroundOffset(_spec.backgroundBorders.left, _spec.backgroundBorders.top);

	_background.setBackground(spec->backgroundSprite, &backgroundOffset, spec->backgroundColor, 0x7FFFFFFF, 0x7FFFFFFF);
	_background._extraRight = _spec.backgroundBorders.right;
	_background._extraBottom = _spec.backgroundBorders.bottom;
	_background.recalcTiling();
	addChildLast(&_background, true);
	_background.setVisible(true);
	_spec.loadFonts();
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	setToolTipText("");
	_sparseRects = true;
}

Menu::Menu(const Menu &other, Menu *popupParent) : ParentControl(other), _spec(other._spec), _background(other._background), _items(other._items), _selection(-1), _needsRecalc(true), _lastMouseMove(-1, -1), _popupParent(popupParent), _isPopup(other._isPopup), _refCount(0) {
	for (uint32 i = 0; i < _items.size(); i++) {
		MenuItemData &itemData = _items[i].data;

		if (itemData.type == MenuItemData::kTypePopup && itemData.popup) {
			Menu *copy = new Menu(*itemData.popup, this);

			itemData.type = MenuItemData::kTypeNone;
			itemData.popup = copy;
			++copy->_refCount;
		}
	}
}

Menu::Menu(int dynamicCtor) : ParentControl(dynamicCtor), _background(dynamicCtor), _selection(0), _needsRecalc(false), _lastMouseMove(0, 0), _popupParent(nullptr), _isPopup(false), _refCount(0) {
}

Menu::~Menu() {
	_items.clear();
}

Menu *Menu::createInstance() {
	return new Menu(0);
}

void Menu::serializeFieldsCallback(Menu *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Menu::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const bool defaultFalse = false;
	const int32 defaultOrigin[2] = { 0, 0 };

	_spec.persist(persist, "mSpec");
	persist->comment("member: type=%s, owner type=%s", "BackgroundControl", "Menu");
	persist->persistDeque("mItems", &_items, 3);
	Persist::persistValue(persist, "mSelection", &_selection, &defaultZeroInt);
	Persist::persistBool(persist, "mNeedsRecalc", &_needsRecalc, &defaultFalse);
	Persist::persistPointOrBytes(persist, "mLastMouseMove", &_lastMouseMove.x, defaultOrigin);
	persist->persistInstanceReference("mPopupParent", (void **)&_popupParent, ClassInfo::findByName("Menu"));
	Persist::persistBool(persist, "mIsPopup", &_isPopup, &defaultFalse);
	Persist::persistValue(persist, "mRefCount", &_refCount, &defaultZeroInt);
}

int Menu::addNotifyItem(const char *text, int target, int code, int index) {
	MenuItemData itemData;

	itemData.setType(MenuItemData::kTypeNotify);
	itemData.notify.setTarget(target);
	itemData.notify.setCode(code);
	itemData.text = text;
	return insertItem(itemData, index);
}

int Menu::addTitleItem(const char *text, int index) {
	Common::String title = Common::String("- ") + text + " -";
	return addNotifyItem(title.c_str(), 0, 0, index);
}

int Menu::addSeparator(int index) {
	MenuItemData itemData;

	itemData.setType(MenuItemData::kTypeSeparator);
	return insertItem(itemData, index);
}

int Menu::addSubMenu(const char *text, int index) {
	MenuSpec subSpec(_spec);
	Point origin(0, 0);

	subSpec.orient = 1;

	Menu *menu = new Menu(&origin, &subSpec, this, false);
	return addSubMenuItem(text, menu, index);
}

int Menu::addSubMenuItem(const char *text, Menu *menu, int index) {
	addChildLast(menu, true);
	menu->_isPopup = true;
	menu->_popupParent = this;

	MenuItemData itemData;
	const Common::String &indicator = _spec.orient == 0 ? _spec.horizSubMenuString : _spec.vertSubMenuString;
	Common::String label = Common::String(text) + indicator;

	itemData.setPopupCommand(label.c_str(), menu);
	return insertItem(itemData, index);
}

void Menu::removeSubmenuControl(const MenuItem &item) {
	if (item.data.type == MenuItemData::kTypePopup && item.data.popup)
		removeChild(item.data.popup);
}

void Menu::clearItems() {
	for (uint32 i = 0; i < _items.size(); i++)
		removeSubmenuControl(_items[i]);

	_items.clear();
	requestLayout();
}

Menu *Menu::getSubMenu(int index) {
	if (index < 0 || index >= (int)_items.size()) {
		warning("Menu::getSubMenu(): item index %d outside 0..%d", index, (int)_items.size() - 1);
		return nullptr;
	}

	return _items[index].data.popup;
}

void Menu::activateItem(int index) {
	int itemIndex = index;
	if (itemIndex == -1)
		itemIndex = _selection;

	if (itemIndex < 0 || itemIndex >= (int)_items.size()) {
		warning("Menu::activateItem(): item index %d outside 0..%d", itemIndex, (int)_items.size() - 1);
		return;
	}

	MenuItemData &itemData = _items[itemIndex].data;

	switch (itemData.type) {
	case MenuItemData::kTypeNotify:
		if (!itemData.notify.getTarget())
			return;

		g_engine->postNotify(&itemData.notify);
		close(true, false);
		break;
	case MenuItemData::kTypeSheep:
		if (itemData.sheep.empty())
			return;

		g_engine->getApp()->getSheepEngine()->runCommand("Menu Item Sheep", itemData.sheep.c_str(), nullptr, nullptr);
		close(true, false);
		break;
	case MenuItemData::kTypePopup:
		openSubMenu(itemIndex, false);
		break;
	default:
		break;
	}
}

void Menu::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	RectList clipped;

	if (clip->clip(&_rect, &clipped)) {
		_background.draw(surface, &clipped);

		bool subMenuOpen = isSubMenuOpen();

		for (uint32 itemIndex = 0; itemIndex < _items.size(); itemIndex++) {
			const MenuItem &item = _items[itemIndex];
			bool isSelected = (int)itemIndex == _selection;

			for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++) {
				const Rect &clipRect = clipped.getRect(clipIndex);
				Rect visibleRect;

				if (isSelected) {
					Rect highlight = item.fullRect;

					highlight.offset(_rect.left, _rect.top);
					expandRectToColumnWidth(&highlight);

					if (visibleRect.intersect(&clipRect, &highlight)) {
						if (subMenuOpen)
							g_engine->fillSpriteRectFactor(surface, _spec.lockedColor, &visibleRect, _spec.lockedOpacity);
						else
							g_engine->fillSpriteRectFactor(surface, _spec.selectedColor, &visibleRect, _spec.selectedOpacity);
					}
				}

				Rect textRect = item.exactRect;

				textRect.offset(_rect.left, _rect.top);

				if (item.data.type == MenuItemData::kTypeSeparator) {
					if (_spec.orient) {
						textRect.left = _rect.left + _spec.outerBorders.left - _spec.selectionBorders.left;
						textRect.right = _rect.right + _spec.selectionBorders.right - _spec.outerBorders.right;
					} else {
						textRect.top = _rect.top + _spec.outerBorders.top - _spec.selectionBorders.top;
						textRect.bottom = _rect.bottom + _spec.selectionBorders.bottom - _spec.outerBorders.bottom;
					}
				}

				if (visibleRect.intersect(&clipRect, &textRect)) {
					if (item.data.type == MenuItemData::kTypeSeparator) {
						g_engine->fillRects(_spec.separatorColor, &visibleRect, 1);
					} else {
						Font *font;

						if (isSelected) {
							if (isSubMenuOpen())
								font = _spec.lockedFont;
							else
								font = _spec.selectedFont;
						} else {
							font = _spec.normalFont;
						}

						Point textPosition(textRect.left, textRect.top);

						font->drawString(surface, &textPosition, 4, item.data.text.c_str(), item.data.text.size(), &visibleRect, nullptr);
					}
				}
			}
		}

		if (_spec.fullLockedOpacity != 0.0f && subMenuOpen) {
			for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++)
				g_engine->fillSpriteRectFactor(surface, _spec.fullLockedColor, &clipped.getRect(clipIndex), _spec.fullLockedOpacity);
		}
	}

	drawSubMenu(surface, clip);
	clipped.clear();
}

int Menu::insertItem(const MenuItemData &itemData, int index) {
	MenuItem item(itemData);
	if (item.data.type == MenuItemData::kTypeSeparator) {
		int32 halfSpace = _spec.separatorSpace / 2;
		int32 halfThickness = _spec.separatorThickness / 2;
		int32 start = halfSpace - halfThickness;
		int32 end = start + _spec.separatorThickness;

		if (_spec.orient) {
			item.exactRect = Rect(0, start, 0, end);
			item.fullRect = Rect(0, _spec.selectionBorders.bottom, 0, _spec.separatorSpace - _spec.selectionBorders.top);
		} else {
			item.exactRect = Rect(start, 0, end, 0);
			item.fullRect = Rect(_spec.selectionBorders.right, 0, _spec.separatorSpace - _spec.selectionBorders.left, 0);
		}
	} else {
		Point size;

		_spec.normalFont->measureString(&size, item.data.text.c_str(), item.data.text.size());

		int32 width = size.x;

		if (!_spec.sameDimensions) {
			_spec.selectedFont->measureString(&size, item.data.text.c_str(), item.data.text.size());

			if (size.x > width)
				width = size.x;

			_spec.lockedFont->measureString(&size, item.data.text.c_str(), item.data.text.size());

			if (size.x > width)
				width = size.x;
		}

		item.exactRect = Rect(0, 0, width, _spec.lineHeight);
		item.fullRect = Rect(-_spec.selectionBorders.left, -_spec.selectionBorders.top, _spec.selectionBorders.right + width, _spec.selectionBorders.bottom + _spec.lineHeight);
	}

	int result;

	if (index == -1) {
		_items.push_back(item);
		result = _items.size() - 1;
	} else if (index < 0 || index > (int)_items.size()) {
		warning("Menu::insertItem(): insertion index %d outside 0..%d", index, (int)_items.size());
		_items.push_back(item);
		result = _items.size() - 1;
	} else {
		_items.insert_at(index, item);
		result = index;
	}

	requestLayout();
	return result;
}

void Menu::requestLayout() {
	_needsRecalc = true;

	if (_visible) {
		recalcLayout();
		_needsRecalc = false;
	}
}

void Menu::clampToScreen() {
	Rect rect = _rect;
	Rect bounds = *g_engine->getScreenRect();

	bounds.deflate(5, 5);

	if (rect.moveInside(&bounds)) {
		if (_popupParent) {
			if (rect.left < _rect.left)
				rect.left = _popupParent->_rect.left - _rect.right + _rect.left + 2;
		}

		Point position(rect.left, rect.top);

		moveTo(&position);
	}
}

void Menu::recalcLayout() {
	_spec.maxSize.x = 0;
	_spec.maxSize.y = _spec.lineHeight;

	if (_spec.orient == 1) {
		if (_spec.separatorSpace > _spec.maxSize.y)
			_spec.maxSize.y = _spec.separatorSpace;
	}

	int32 offsetX;
	int32 offsetY;
	int32 firstDeltaX = 0;
	int32 firstDeltaY = 0;

	if (_items.empty()) {
		warning("Menu::recalcLayout(): menu without items");
	} else {
		firstDeltaX = _items[0].fullRect.left - _items[0].exactRect.left;
		firstDeltaY = _items[0].fullRect.top - _items[0].exactRect.top;
	}

	if (_spec.orient == 0) {
		offsetX = firstDeltaX;
		offsetY = -_spec.selectionBorders.top;
	} else {
		offsetX = -_spec.selectionBorders.left;
		offsetY = firstDeltaY;
	}

	for (uint32 i = 0; i < _items.size(); i++) {
		MenuItem &item = _items[i];
		int32 width = item.exactRect.right - item.exactRect.left;

		if (width > _spec.maxSize.x)
			_spec.maxSize.x = width;

		Point position(offsetX + _spec.outerBorders.left, offsetY + _spec.outerBorders.top);

		item.moveTo(&position);

		if (_spec.orient)
			offsetY += item.fullRect.bottom - item.fullRect.top;
		else
			offsetX += item.fullRect.right - item.fullRect.left;
	}

	int32 lastDeltaX = 0;
	int32 lastDeltaY = 0;

	if (!_items.empty()) {
		const MenuItem &last = _items[_items.size() - 1];

		lastDeltaX = last.exactRect.right - last.fullRect.right;
		lastDeltaY = last.exactRect.bottom - last.fullRect.bottom;
	}

	Point size;

	if (_spec.orient) {
		size.x = _spec.maxSize.x + _spec.outerBorders.left + _spec.outerBorders.right;
		size.y = offsetY + _spec.outerBorders.top + _spec.outerBorders.bottom + lastDeltaY;
	} else {
		size.x = offsetX + _spec.outerBorders.left + _spec.outerBorders.right + lastDeltaX;
		size.y = _spec.maxSize.y + _spec.outerBorders.top + _spec.outerBorders.bottom;
	}

	setSize(&size);

	if (_selection < -1 || _selection > (int)_items.size() - 1)
		_selection = -1;

	clampToScreen();
}

void Menu::invalidateItem(int index, bool fullRect) {
	if (index < 0 || index >= (int)_items.size()) {
		warning("Menu::invalidateItem(): item index %d outside 0..%d", index, (int)_items.size() - 1);
		return;
	}

	const MenuItem &item = _items[index];
	const Rect &source = fullRect ? item.fullRect : item.exactRect;
	Point origin(_rect.left, _rect.top);
	Rect shifted;

	source.offsetBy(&shifted, &origin);
	expandRectToColumnWidth(&shifted);
	g_engine->addDirtyRect(&shifted);
}

void Menu::expandRectToColumnWidth(Rect *rect) {
	if (_spec.orient == 1)
		rect->right = rect->left + _spec.selectionBorders.left + _spec.selectionBorders.right + _spec.maxSize.x;
}

} // End of namespace Gk3
