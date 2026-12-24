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

#ifndef GK3_INTERFACE_LIST_CONTROLS_H
#define GK3_INTERFACE_LIST_CONTROLS_H

#include "common/str.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/scroll_controls.h"
#include "gk3/interface/specs.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class ClassInfo;
class Control;
class Font;
class MouseTrap;
class Persist;
class ScrollBar;
class TextControl;
class TitleBar;

class ListItemData {
public:
	ListItemData();
	explicit ListItemData(int dynamicCtor);
	~ListItemData();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ListItemData *object, Persist *persist, int version);
	static ListItemData *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
};

class ListItem {
public:
	ListItem();
	explicit ListItem(int dynamicCtor);
	~ListItem();

	Control *getControl() const { return _control; }
	ListItemData *getExtraData() const { return _extraData; }
	int getId() const { return _id; }
	void setControl(Control *control) { _control = control; }
	void setExtraData(ListItemData *extraData) { _extraData = extraData; }
	void setId(int id) { _id = id; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ListItem *object, Persist *persist, int version);
	static ListItem *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Control *_control;
	ListItemData *_extraData;
	int _id;
};

class ListBox : public ParentControl, public GNotifyTarget, public ScrollTarget {
public:
	explicit ListBox(const Rect *rect);
	explicit ListBox(int dynamicCtor);
	~ListBox() override;

	void draw(int surface, const RectList *clip) override;
	int onLeftClick(const Point *point, int buttons) override;
	void onNotifyTarget(int code) override;
	void onScroll(int position) override;

	int32 getItemTop(int32 index);
	void setScrollPosition(int32 position);
	void setFont(const Common::String &name);
	void setBoldFont(const Common::String &name);
	void setLeftMargin(int32 value);
	void setTopMargin(int32 value);
	void setBorder(int32 value);
	void layoutItems();
	void addItem(ListItem *item);
	void removeItem(uint32 index);
	void addTextItem(const char *text, ListItemData *extraData, int fontKind);
	void removeItemByText(const char *text);
	void addControlItem(Control *control, ListItemData *extraData);
	void addSpriteItem(const char *spriteName, int id);
	void clear(int32 scrollPosition);
	void setSelectionEnabled(bool enabled);
	ListItem *getSelectedItem() const { return _selectedItem; }
	Control *getSelectedControl();
	int32 indexOfControl(Control *control);
	ListItem *getItemByControl(Control *control);
	Rect *getInnerRect(Rect *out);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ListBox *object, Persist *persist, int version);
	static ListBox *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	GNotifyTarget *_target;
	ScrollBar *_scrollBar;
	Common::String _titleName;
	bool _hasTitleBar;
	TitleBar *_titleBar;
	Common::String _titleFont;
	SpriteControl _background;
	ListItem *_selectedItem;
	StdDeque<ListItem *> _itemList;
	Common::String _font;
	Common::String _boldFont;
	Common::String _disabledFont;
	int32 _thumbPosition;
	int32 _listBoxId;
	int32 _leftMargin;
	int32 _topMargin;
	int32 _border;
	bool _selectionEnabled;
};

class SelectionDisplayBox : public ParentControl, public GNotifyTarget {
public:
	SelectionDisplayBox(int32 x, int32 y, int32 width, int32 height, const Notify *abortNotify);
	explicit SelectionDisplayBox(int dynamicCtor);
	~SelectionDisplayBox() override;

	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;
	void draw(int surface, const RectList *clip) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	void onNotifyTarget(int code) override;

	void addItem(const TextNotifyEntry &entry);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SelectionDisplayBox *object, Persist *persist, int version);
	static SelectionDisplayBox *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	StdDeque<TextNotifyEntry> _items;
	StdDeque<TextControl *> _text;
	ColorControl _selectionBar;
	Notify _abortNotify;
	AppearanceUtil _appearance;
	MouseTrap *_trap;
	Font *_font;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_LIST_CONTROLS_H
