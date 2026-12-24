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

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/interface/control.h"
#include "gk3/interface/list_controls.h"
#include "gk3/interface/plates.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/interface/text_controls.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const int32 kListBoxDefaultLeftMargin = 3;
static const int32 kListBoxDefaultTopMargin = 9;
static const int32 kListBoxTitleBarHeight = 18;
static const int32 kListBoxScrollBarWidth = 6;
static const int32 kListBoxScrollBarButtonHeight = 6;
static const uint32 kListBoxScrollBarThumbColor = 0x808080;

ListItemData::ListItemData() {
	ClassInfo::registerObject("ListItemData", this);
}

ListItemData::ListItemData(int dynamicCtor) {
	ClassInfo::registerObject("ListItemData", this);
}

ListItemData::~ListItemData() {
	ClassInfo::unregisterObject("ListItemData", this);
}

ClassInfo *ListItemData::initClassInfo() {
	return new ClassInfo("ListItemData", 1, 1, 500, reinterpret_cast<CreateInstanceFunction>(&ListItemData::createInstance), reinterpret_cast<PersistCallbackFunction>(&ListItemData::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ListItemData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ListItemData", kInstanceKindHeap);
}

void ListItemData::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ListItemData *ListItemData::createInstance() {
	return new ListItemData(0);
}

void ListItemData::serializeFieldsCallback(ListItemData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ListItemData::serializeFields(Persist *persist, int version) {
}

ListItem::ListItem() : _control(nullptr), _extraData(nullptr), _id(0) {
	ClassInfo::registerObject("ListItem", this);
}

ListItem::ListItem(int dynamicCtor) : _control(nullptr), _extraData(nullptr), _id(0) {
	ClassInfo::registerObject("ListItem", this);
}

ListItem::~ListItem() {
	ClassInfo::unregisterObject("ListItem", this);

	delete _control;
}

ClassInfo *ListItem::initClassInfo() {
	return new ClassInfo("ListItem", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&ListItem::createInstance), reinterpret_cast<PersistCallbackFunction>(&ListItem::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ListItem::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ListItem", kInstanceKindHeap);
}

void ListItem::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ListItem *ListItem::createInstance() {
	return new ListItem(0);
}

void ListItem::serializeFieldsCallback(ListItem *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ListItem::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	persist->persistInstanceReference("pControl", (void **)&_control, ClassInfo::findByName("Control"));
	persist->persistInstanceReference("extraData", (void **)&_extraData, ClassInfo::findByName("ListItemData"));
	Persist::persistValue(persist, "mID", &_id, &defaultZero);
}

ListBox::ListBox(const Rect *rect) : ParentControl(), GNotifyTarget(), ScrollTarget(), _target(nullptr), _scrollBar(nullptr), _titleName("List Box"), _hasTitleBar(false), _titleBar(nullptr), _titleFont("sid_text_18"), _selectedItem(nullptr), _font("sid_text_14"), _boldFont("sid_text_14_grn"), _disabledFont("sid_text_14_ul"), _thumbPosition(0), _listBoxId(0), _leftMargin(kListBoxDefaultLeftMargin), _topMargin(kListBoxDefaultTopMargin), _border(0), _selectionEnabled(true) {
	ClassInfo::registerObject("ListBox", this);

	setRect(rect);

	ScrollBarSkin skin;

	skin.position = Point(rect->right - kListBoxScrollBarWidth, rect->top);
	skin.size = Point(kListBoxScrollBarWidth, rect->bottom - rect->top);
	skin.buttonSize = Point(kListBoxScrollBarWidth, kListBoxScrollBarButtonHeight);

	for (int i = 0; i < 4; i++) {
		skin.upButtonSprites[i] = "s_slider_uparrow";
		skin.downButtonSprites[i] = "s_slider_dwnarrow";
	}

	skin.thumbColor = kListBoxScrollBarThumbColor;
	skin.backgroundSprite = nullptr;
	skin.maxPosition = 0;
	skin.viewArea = rect->bottom - rect->top;
	_scrollBar = new ScrollBar(&skin, static_cast<ScrollTarget *>(this));
	_scrollBar->setVisible(true);
	addChildFirst(_scrollBar, true);
	addChildLast(&_background, true);
}

ListBox::ListBox(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), ScrollTarget(dynamicCtor), _target(nullptr), _scrollBar(nullptr), _hasTitleBar(false), _titleBar(nullptr), _background(dynamicCtor), _selectedItem(nullptr), _thumbPosition(0), _listBoxId(0), _leftMargin(0), _topMargin(0), _border(0), _selectionEnabled(false) {
	ClassInfo::registerObject("ListBox", this);
}

ListBox::~ListBox() {
	ClassInfo::unregisterObject("ListBox", this);

	for (uint32 i = 0; i < _itemList.size(); i++)
		delete _itemList[i];

	_itemList.clear();
	delete _scrollBar;

	if (_hasTitleBar) {
		removeChild(_titleBar);
		delete _titleBar;
	}
}

ClassInfo *ListBox::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget", "ScrollTarget"};

	return new ClassInfo("ListBox", 1, 460, 500, reinterpret_cast<CreateInstanceFunction>(&ListBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&ListBox::serializeFieldsCallback), nullptr, 3, parents);
}

void *ListBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ListBox", kInstanceKindHeap);
}

void ListBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ListBox *ListBox::createInstance() {
	return new ListBox(0);
}

void ListBox::serializeFieldsCallback(ListBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ListBox::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("target", (void **)&_target, ClassInfo::findByName("GNotifyTarget"));
	persist->persistInstanceReference("mScrollBar", (void **)&_scrollBar, ClassInfo::findByName("ScrollBar"));
	persist->persistInstanceReference("mTitleBar", (void **)&_titleBar, ClassInfo::findByName("TitleBar"));

	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "SpriteControl", "ListBox");

	persist->persistInstanceReference("pSelectedItem", (void **)&_selectedItem, ClassInfo::findByName("ListItem"));
	persist->persistPointerDeque("itemList", &_itemList, false, "ListItem");
	Persist::persistString(persist, "mTitleFontStr", &_titleFont);
	Persist::persistString(persist, "mFontStr", &_font);
	Persist::persistString(persist, "mBoldFontStr", &_boldFont);
	Persist::persistString(persist, "mDisabledFontStr", &_disabledFont);
	Persist::persistString(persist, "mTitleName", &_titleName);
	Persist::persistValue(persist, "thumbPosition", &_thumbPosition);
	Persist::persistValue(persist, "listBoxId", &_listBoxId, &defaultZero);
	Persist::persistValue(persist, "mLeftMargin", &_leftMargin, &defaultZero);
	Persist::persistValue(persist, "mTopMargin", &_topMargin, &defaultZero);
	Persist::persistValue(persist, "mBorder", &_border, &defaultZero);
	Persist::persistBool(persist, "mSelectionEnabled", &_selectionEnabled, &defaultFalse);
	Persist::persistBool(persist, "fTitleBar", &_hasTitleBar, &defaultFalse);
}

void ListBox::onNotifyTarget(int code) {
}

void ListBox::draw(int surface, const RectList *clip) {
	RectList clipped;
	Rect inner;

	getInnerRect(&inner);

	if (clip->clip(&inner, &clipped)) {
		ParentControl::draw(surface, &clipped);

		if (_selectedItem) {
			if (_selectionEnabled && _selectedItem->getControl()->isVisible()) {
				Rect outline = _selectedItem->getControl()->getRect();

				g_engine->drawRectOutline(g_engine->getPrimarySprite(), 0xFFFFFF, &outline);
			}
		}
	}

	clipped.clear();
}

int32 ListBox::getItemTop(int32 index) {
	int32 result = _topMargin;

	for (int32 i = 1; i <= index; i++) {
		Control *control = _itemList[i - 1]->getControl();

		result += control->getRect().bottom - control->getRect().top;
	}

	if (_hasTitleBar)
		return result + _rect.top + kListBoxTitleBarHeight - _thumbPosition;

	return result + _rect.top - _thumbPosition;
}

void ListBox::setScrollPosition(int32 position) {
	_scrollBar->setThumbPosition(position, true);
}

void ListBox::onScroll(int position) {
	_thumbPosition = position;
	layoutItems();
}

void ListBox::setFont(const Common::String &name) {
	_font = name;
}

void ListBox::setBoldFont(const Common::String &name) {
	_boldFont = name;
}

void ListBox::setLeftMargin(int32 value) {
	_leftMargin = value;
}

void ListBox::setTopMargin(int32 value) {
	_topMargin = value;
}

void ListBox::setBorder(int32 value) {
	_border = value;
}

void ListBox::layoutItems() {
	Rect bounds = _rect;

	for (uint32 index = 0; index < _itemList.size(); index++) {
		Control *control = _itemList[index]->getControl();
		if (control) {
			int32 itemTop = getItemTop(index);
			int32 height = control->getRect().bottom - control->getRect().top;
			int32 limit = bounds.top - height;

			if (_hasTitleBar)
				limit = bounds.top + 2 * kListBoxTitleBarHeight - height;

			if (control->isVisible()) {
				if (itemTop < limit || itemTop > bounds.bottom)
					control->hide();
			} else if (itemTop >= limit && itemTop <= bounds.bottom) {
				control->setVisible(true);
			}

			Point position(_rect.left + _leftMargin, getItemTop(index));

			control->moveTo(&position);
			control->invalidate();
		}
	}

	invalidate();
}

void ListBox::addItem(ListItem *item) {
	_itemList.push_back(item);

	Control *control = item->getControl();
	int32 height = control->getRect().bottom - control->getRect().top;
	if (_itemList.size() > 1 || height >= _rect.bottom - _rect.top)
		_scrollBar->setMaxPosition(height + _scrollBar->_maxPosition);
}

void ListBox::removeItem(uint32 index) {
	ListItem *item = _itemList[index];
	Control *control = item->getControl();
	int32 height = control->getRect().bottom - control->getRect().top;
	if (_itemList.size() > 1 || height >= _rect.bottom - _rect.top)
		_scrollBar->setMaxPosition(_scrollBar->_maxPosition - height);

	delete item;
	_itemList.remove_at(index);
}

void ListBox::addTextItem(const char *text, ListItemData *extraData, int fontKind) {
	ListItem *item = new ListItem();
	TextControl *textControl = new TextControl();

	if (fontKind == 0)
		textControl->setFontByName(_font.c_str());
	else if (fontKind == 1)
		textControl->setFontByName(_boldFont.c_str());
	else if (fontKind == 2)
		textControl->setFontByName(_disabledFont.c_str());

	textControl->setText(text);
	textControl->setVisible(true);
	item->setControl(textControl);
	item->setExtraData(extraData);
	addItem(item);
	addChildFirst(textControl, true);
	layoutItems();
}

void ListBox::removeItemByText(const char *text) {
	for (uint32 index = 0; index < _itemList.size(); index++) {
		TextControl *control = static_cast<TextControl *>(_itemList[index]->getControl());
		if (scumm_stricmp(text, control->getText().c_str()) == 0) {
			_selectedItem = nullptr;
			removeChild(control);
			removeItem(index);
			layoutItems();
			return;
		}
	}
}

void ListBox::addControlItem(Control *control, ListItemData *extraData) {
	ListItem *item = new ListItem();

	control->setVisible(true);
	item->setControl(control);
	item->setExtraData(extraData);
	addItem(item);
	addChildFirst(control, true);
	layoutItems();
}

void ListBox::addSpriteItem(const char *spriteName, int id) {
	ListItem *item = new ListItem();
	SpriteControl *sprite = new SpriteControl();
	Point origin(0, 0);

	sprite->setSprite(&origin, g_engine->getSprite(spriteName, 0, 0));
	sprite->setVisible(true);
	item->setControl(sprite);
	item->setId(id);
	addItem(item);
	addChildFirst(sprite, true);
	layoutItems();
}

void ListBox::clear(int32 scrollPosition) {
	_selectedItem = nullptr;

	for (uint32 i = 0; i < _itemList.size(); i++) {
		removeChild(_itemList[i]->getControl());
		delete _itemList[i];
	}

	_itemList.clear();
	_scrollBar->reset(scrollPosition);
}

void ListBox::setSelectionEnabled(bool enabled) {
	_selectionEnabled = enabled;
}

Control *ListBox::getSelectedControl() {
	return _selectedItem->getControl();
}

int32 ListBox::indexOfControl(Control *control) {
	for (uint32 index = 0; index < _itemList.size(); index++) {
		if (_itemList[index]->getControl() == control)
			return index;
	}

	return -1;
}

ListItem *ListBox::getItemByControl(Control *control) {
	for (uint32 index = 0; index < _itemList.size(); index++) {
		if (_itemList[index]->getControl() == control)
			return _itemList[index];
	}

	return nullptr;
}

int ListBox::onLeftClick(const Point *point, int buttons) {
	Control *control = getControlAt(point);
	if (control) {
		if (control != _scrollBar && control != &_scrollBar->_upButton && control != &_scrollBar->_downButton && control != this && control != _scrollBar->_thumb) {
			if (_target) {
				Notify notify(_target, _listBoxId + indexOfControl(control));

				g_engine->postNotify(&notify);
			}

			_selectedItem = getItemByControl(control);
			invalidate();
		}
	}

	return forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
}

Rect *ListBox::getInnerRect(Rect *out) {
	out->left = _rect.left + _border;
	out->top = _rect.top + _border;
	out->right = _rect.right - _border;
	out->bottom = _rect.bottom - _border;
	return out;
}

} // End of namespace Gk3
