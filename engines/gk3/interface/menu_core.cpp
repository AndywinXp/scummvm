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
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_item.h"
#include "gk3/interface/menu_item_data.h"
#include "gk3/interface/menu_spec.h"
#include "gk3/interface/menu_spec_ex.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

MenuSpec::MenuSpec() : orient(0), normalFont(nullptr), selectedFont(nullptr), selectedColor(0xE0C09E), selectedOpacity(0.4f), lockedFont(nullptr), lockedColor(0x70604F), lockedOpacity(0.4f), fullLockedColor(0), fullLockedOpacity(0.2f), separatorColor(0), separatorThickness(2), backgroundColor(0x7B6A59), backgroundSprite(0), backgroundBorders(4, 4, 4, 4), outerBorders(8, 6, 8, 6), selectionBorders(4, 2, 4, 2), horizSubMenuString(" \\/"), vertSubMenuString(" >") {
	separatorSpace = selectionBorders.bottom + selectionBorders.top + 6;
}

MenuSpec::MenuSpec(const MenuSpec &other) : orient(other.orient), normalFont(other.normalFont), selectedFont(other.selectedFont), selectedColor(other.selectedColor), selectedOpacity(other.selectedOpacity), lockedFont(other.lockedFont), lockedColor(other.lockedColor), lockedOpacity(other.lockedOpacity), fullLockedColor(other.fullLockedColor), fullLockedOpacity(other.fullLockedOpacity), separatorColor(other.separatorColor), separatorThickness(other.separatorThickness), separatorSpace(other.separatorSpace), backgroundColor(other.backgroundColor), backgroundSprite(other.backgroundSprite), backgroundBorders(other.backgroundBorders), outerBorders(other.outerBorders), selectionBorders(other.selectionBorders), horizSubMenuString(other.horizSubMenuString), vertSubMenuString(other.vertSubMenuString) {
}

MenuSpec::~MenuSpec() {
}

MenuSpec &MenuSpec::operator=(const MenuSpec &other) {
	orient = other.orient;
	normalFont = other.normalFont;
	selectedFont = other.selectedFont;
	selectedColor = other.selectedColor;
	selectedOpacity = other.selectedOpacity;
	lockedFont = other.lockedFont;
	lockedColor = other.lockedColor;
	lockedOpacity = other.lockedOpacity;
	fullLockedColor = other.fullLockedColor;
	fullLockedOpacity = other.fullLockedOpacity;
	separatorColor = other.separatorColor;
	separatorThickness = other.separatorThickness;
	separatorSpace = other.separatorSpace;
	backgroundColor = other.backgroundColor;
	backgroundSprite = other.backgroundSprite;
	backgroundBorders = other.backgroundBorders;
	outerBorders = other.outerBorders;
	selectionBorders = other.selectionBorders;
	horizSubMenuString = other.horizSubMenuString;
	vertSubMenuString = other.vertSubMenuString;
	return *this;
}

bool MenuSpec::persistBody(Persist *persist) {
	const uint32 defaultZeroUnsigned = 0;
	const int32 defaultZeroInt = 0;
	const int defaultSpriteHandle = 0;
	bool result = Persist::persistValue(persist, "mOrient", &orient, &defaultZeroUnsigned);

	if (!Gk3Engine::persistFont(persist, "mNormalFont", &normalFont))
		result = false;

	if (!Gk3Engine::persistFont(persist, "mSelectedFont", &selectedFont))
		result = false;

	if (!Persist::persistHexValue(persist, "mSelectedColor", &selectedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mSelectedOpacity", &selectedOpacity))
		result = false;

	if (!Gk3Engine::persistFont(persist, "mLockedFont", &lockedFont))
		result = false;

	if (!Persist::persistHexValue(persist, "mLockedColor", &lockedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mLockedOpacity", &lockedOpacity))
		result = false;

	if (!Persist::persistHexValue(persist, "mFullLockedColor", &fullLockedColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mFullLockedOpacity", &fullLockedOpacity))
		result = false;

	if (!Persist::persistHexValue(persist, "mSeparatorColor", &separatorColor, &defaultZeroUnsigned))
		result = false;

	if (!Persist::persistValue(persist, "mSeparatorThickness", &separatorThickness))
		result = false;

	if (!Persist::persistValue(persist, "mSeparatorSpace", &separatorSpace, &defaultZeroInt))
		result = false;

	if (!Persist::persistHexValue(persist, "mBackgroundColor", &backgroundColor, &defaultZeroUnsigned))
		result = false;

	if (!persist->persistSpriteHandle("mBackgroundSprite", &backgroundSprite, &defaultSpriteHandle))
		result = false;

	if (!Persist::serializeRect(persist, "mBackgroundBorders", &backgroundBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::serializeRect(persist, "mOuterBorders", &outerBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::serializeRect(persist, "mSelectionBorders", &selectionBorders.left, &Rect::zero.left))
		result = false;

	if (!Persist::persistString(persist, "mHorizSubMenuString", &horizSubMenuString))
		result = false;

	if (!Persist::persistString(persist, "mVertSubMenuString", &vertSubMenuString))
		return false;

	return result;
}

MenuSpecEx::MenuSpecEx() : MenuSpec(), sameDimensions(false), lineHeight(0), maxSize(0, 0) {
}

MenuSpecEx::MenuSpecEx(const MenuSpec *spec) : MenuSpec(*spec), sameDimensions(false), lineHeight(0), maxSize(0, 0) {
}

MenuSpecEx::MenuSpecEx(const MenuSpecEx &other) : MenuSpec(other), sameDimensions(other.sameDimensions), lineHeight(other.lineHeight), maxSize(other.maxSize) {
}

void MenuSpecEx::loadFonts() {
	if (!normalFont)
		normalFont = g_engine->getFontMgr()->getFont("f_menu");

	if (!selectedFont)
		selectedFont = g_engine->getFontMgr()->getFont("f_menusel");

	if (!lockedFont)
		lockedFont = g_engine->getFontMgr()->getFont("f_menusellock");

	sameDimensions = *normalFont == *selectedFont && *normalFont == *lockedFont;
	lineHeight = normalFont->getLineHeight();

	if (!sameDimensions) {
		if (selectedFont->getLineHeight() > lineHeight)
			lineHeight = selectedFont->getLineHeight();

		if (lockedFont->getLineHeight() > lineHeight)
			lineHeight = lockedFont->getLineHeight();
	}
}

bool MenuSpecEx::persist(Persist *persist, const char *name) {
	const bool defaultFalse = false;
	const int32 defaultZeroInt = 0;
	const int32 defaultPoint[2] = { 0, 0 };

	persist->enterState4(name);

	bool result = persistBody(persist);

	if (!Persist::persistBool(persist, "mSameDimensions", &sameDimensions, &defaultFalse))
		result = false;

	if (!Persist::persistValue(persist, "mLineHeight", &lineHeight, &defaultZeroInt))
		result = false;

	if (!Persist::persistPointOrBytes(persist, "mMaxSize", &maxSize.x, defaultPoint))
		result = false;

	persist->leaveState4();
	return result;
}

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

Menu::Menu(const Point *position, const MenuSpec *spec, Menu *popupParent, bool isPopup) : ParentControl(pointerTo(Rect(position->x, position->y, position->x, position->y))), _spec(spec), _background(pointerTo(Rect(position->x, position->y, position->x, position->y))), _selection(-1), _needsRecalc(false), _lastMouseMove(-1, -1), _popupParent(popupParent), _isPopup(isPopup || popupParent != nullptr), _refCount(0) {
	ClassInfo::registerObject("Menu", this);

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
	ClassInfo::registerObject("Menu", this);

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
	ClassInfo::registerObject("Menu", this);
}

Menu::~Menu() {
	ClassInfo::unregisterObject("Menu", this);

	_items.clear();
}

ClassInfo *Menu::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("Menu", 1, 616, 500, reinterpret_cast<CreateInstanceFunction>(&Menu::createInstance), reinterpret_cast<PersistCallbackFunction>(&Menu::serializeFieldsCallback), nullptr, 1, parents);
}

void *Menu::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Menu", kInstanceKindHeap);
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

enum {
	kVkReturn = 13,
	kVkEscape = 27,
	kVkEnd = 35,
	kVkHome = 36,
	kVkLeft = 37,
	kVkUp = 38,
	kVkRight = 39,
	kVkDown = 40
};

void Menu::setVisible(bool visible) {
	if (visible) {
		if (_needsRecalc) {
			recalcLayout();
			_needsRecalc = false;
		}

		clampToScreen();
	}

	Control::setVisible(visible);
	refreshHover();
}

void Menu::onEnable(int value) {
	_isActive = true;
	refreshHover();
}

void Menu::onDisable(int value) {
	_isActive = false;
	close(false, false);
}

int Menu::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int Menu::onKeyDown(int key, int modifiers) {
	if (!_visible)
		return 0;

	if (forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown))
		return 1;

	int virtualKey = UITranslator::keyCodeToVirtualKey(key);
	int newSelection = _selection;
	int direction = 3;
	int handled = 1;

	if (virtualKey == kVkReturn) {
		if (newSelection != -1)
			activateItem(newSelection);

		return handled;
	}

	if (virtualKey == kVkEscape) {
		if (!_isPopup && !_popupParent) {
			setSelection(-1, false);
			return handled;
		}

		close(false, false);
	} else if (virtualKey == kVkEnd) {
		newSelection = _items.size() - 1;
	} else if (virtualKey == kVkHome) {
		newSelection = 0;
	} else if (virtualKey == kVkLeft) {
		if (_spec.orient == 0) {
			newSelection--;
			direction = 1;
		} else if (!isSubMenuOpen()) {
			handled = 0;
		} else {
			openSubMenu(_selection, true);
		}
	} else if (virtualKey == kVkUp) {
		if (_spec.orient == 1) {
			newSelection--;
			direction = 1;
		}
	} else if (virtualKey == kVkRight || virtualKey == kVkDown) {
		if (virtualKey == kVkRight && _spec.orient == 0) {
			newSelection++;
		} else if (virtualKey == kVkDown && _spec.orient == 1) {
			newSelection++;
		} else if (hasSubMenuSelected() && !isSubMenuOpen()) {
			openSubMenu(_selection, true);
		}
	} else {
		handled = 0;
	}

	if (!_isPopup && !_popupParent && _selection == -1)
		return 0;

	if (_selection != newSelection && (_isPopup || _popupParent)) {
		if (_selection == -1) {
			newSelection = 0;
		} else if (_items.empty()) {
			warning("Menu::onKeyDown(): menu without items");
			return handled;
		} else {
			uint32 steps = 0;

			while (true) {
				if (newSelection >= 0) {
					if (newSelection >= (int)_items.size())
						newSelection = 0;
				} else {
					newSelection = _items.size() - 1;
				}

				if (_items[newSelection].data.type != MenuItemData::kTypeSeparator)
					break;

				steps++;

				if (steps > _items.size()) {
					warning("Menu::onKeyDown(): menu contains only separators");
					break;
				}

				if (direction == 3)
					newSelection++;
				else
					newSelection--;
			}
		}

		setSelection(newSelection, false);
	}

	return handled;
}

bool Menu::hasSubMenuSelected() {
	if (_selection == -1)
		return false;

	if (_selection >= (int)_items.size()) {
		warning("Menu::hasSubMenuSelected(): selection %d outside 0..%d", _selection, (int)_items.size() - 1);
		return false;
	}

	const MenuItemData &itemData = _items[_selection].data;
	return itemData.type == MenuItemData::kTypePopup && itemData.popup;
}

bool Menu::isSubMenuOpen() {
	if (_selection == -1)
		return false;

	if (_selection >= (int)_items.size()) {
		warning("Menu::isSubMenuOpen(): selection %d outside 0..%d", _selection, (int)_items.size() - 1);
		return false;
	}

	return _items[_selection].data.isOpenPopup();
}

int Menu::onLeftDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onLeftDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::onMiddleDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onMiddleDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::onRightDown(const Point *point) {
	if (!_visible)
		return 0;

	if (forwardPointEvent(point, &EventHandler::onRightDown))
		return 1;

	if (_visible)
		return handleMouseDown(point);

	return 0;
}

int Menu::handleMouseDown(const Point *point) {
	int result = 0;

	if (Control::containsPoint(point))
		return 1;

	if (_isPopup || _popupParent) {
		result = 1;
		close(true, false);
	}

	return result;
}

int Menu::onMouseMove(const Point *point) {
	return _visible && (forwardPointEvent(point, &EventHandler::onMouseMove) || Control::containsPoint(point));
}

int Menu::onLeftUp(const Point *point) {
	return _visible && (forwardPointEvent(point, &EventHandler::onLeftUp) || Control::containsPoint(point));
}

int Menu::onLeftClick(const Point *point, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;

		int index = getItemAt(point);
		if (index != -1)
			activateItem(index);
	}

	return result;
}

int Menu::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return _visible && (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons) || updateHover(point, false));
}

int Menu::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;
		g_engine->getApp()->getInterfaceMgr()->setMouseCapture(this);
	}

	return result;
}

int Menu::onDrag(const Point *point, const Point *delta, int buttons) {
	return _visible && (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag) || updateHover(point, true));
}

int Menu::onDragEnd(const Point *point, int buttons) {
	if (!_visible)
		return 0;

	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd))
		return 1;

	int result = 0;

	if (Control::containsPoint(point)) {
		result = 1;

		if (!isSubMenuOpen()) {
			int index = getItemAt(point);
			if (index != -1)
				activateItem(index);
		}
	}

	if (!_isPopup && !_popupParent)
		g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);

	return result;
}

int Menu::updateHover(const Point *point, bool dragging) {
	bool moved = false;

	if (_lastMouseMove.x != point->x || _lastMouseMove.y != point->y) {
		_lastMouseMove = *point;
		moved = true;
	}

	int result = 0;

	if (moved) {
		if (Control::containsPoint(point)) {
			result = 1;
			g_engine->getApp()->getInterfaceMgr()->setMouseCapture(this);
			selectItemAt(point);
		} else if (!isSubMenuOpen()) {
			setSelection(-1, false);

			if (!_isPopup && !_popupParent && !dragging)
				g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);
		}
	}

	return result;
}

void Menu::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);
	_background.setRect(newRect);
	refreshHover();
}

void Menu::refreshHover() {
	InterfaceMgr *interfaceMgr = g_engine->getApp()->getInterfaceMgr();

	interfaceMgr->releaseMouseCaptureIf(this);

	if (!_visible) {
		setSelection(-1, false);
		return;
	}

	if ((_isPopup || _popupParent) && !isSubMenuOpen())
		interfaceMgr->setMouseCapture(this);

	Point mouse;

	GMouse::instance();
	g_engine->getMousePosition(&mouse);
	if (Control::containsPoint(&mouse)) {
		_lastMouseMove = Point(-1, -1);
		onMouseMove(&mouse);
	} else {
		setSelection(-1, false);
	}
}

void Menu::openSubMenu(int index, bool selectFirst) {
	if (index < 0 || index >= (int)_items.size()) {
		warning("Menu::openSubMenu(): item index %d outside 0..%d", index, (int)_items.size() - 1);
		return;
	}

	const MenuItem &item = _items[index];
	Menu *menu = item.data.popup;
	if (!menu) {
		warning("Menu::openSubMenu(): item %d has no menu", index);
		return;
	}

	if (menu->_visible) {
		menu->hide();
	} else {
		Point position(_rect.left, _rect.top);

		if (_spec.orient) {
			position.x += item.fullRect.right;
			position.y += item.fullRect.top;
		} else {
			position.x += item.fullRect.left;
			position.y += item.fullRect.bottom;
		}

		menu->moveTo(&position);
		menu->setVisible(true);

		if (selectFirst)
			menu->setSelection(0, false);
	}

	Control::invalidate();
}

void Menu::close(bool closeParents, bool keepParents) {
	if (_isPopup || _popupParent) {
		if (_visible)
			hide();

		if (!keepParents && closeParents) {
			if (_popupParent)
				_popupParent->close(closeParents, false);
		}
	} else {
		setSelection(-1, false);
		Control::invalidate();
	}

	closeSubMenu();
}

void Menu::closeSubMenu() {
	if (isSubMenuOpen()) {
		Menu *menu = getSubMenu(_selection);

		menu->close(false, true);
		Control::invalidate();
	}
}

void Menu::drawSubMenu(int surface, const RectList *clip) {
	if (isSubMenuOpen())
		getSubMenu(_selection)->draw(surface, clip);
}

void Menu::setSelection(int index, bool openPopup) {
	if (_selection == index)
		return;

	if (isSubMenuOpen())
		closeSubMenu();

	if (_selection != -1)
		invalidateItem(_selection, true);

	_selection = index;

	if (index != -1) {
		invalidateItem(index, true);

		if (hasSubMenuSelected() && openPopup)
			openSubMenu(_selection, false);
	}
}

int Menu::getItemAt(const Point *point) {
	if (_rect.left > point->x || _rect.top > point->y || point->x >= _rect.right || point->y >= _rect.bottom)
		return -1;

	Point local(point->x - _rect.left, point->y - _rect.top);

	for (uint32 i = 0; i < _items.size(); i++) {
		if (_items[i].data.type == MenuItemData::kTypeSeparator)
			continue;

		Rect itemRect = _items[i].fullRect;

		expandRectToColumnWidth(&itemRect);

		if (itemRect.left <= local.x && itemRect.top <= local.y && local.x < itemRect.right && local.y < itemRect.bottom)
			return i;
	}

	return -1;
}

void Menu::selectItemAt(const Point *point) {
	int index = getItemAt(point);
	if (index != -1 || _selection == -1)
		setSelection(index, true);
}

} // End of namespace Gk3
