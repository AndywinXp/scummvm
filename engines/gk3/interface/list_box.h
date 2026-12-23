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

#ifndef GK3_INTERFACE_LIST_BOX_H
#define GK3_INTERFACE_LIST_BOX_H

#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/scroll_target.h"
#include "gk3/interface/sprite_control.h"

namespace Gk3 {

class ClassInfo;
class ListItem;
class ListItemData;
class Persist;
class ScrollBar;
class TitleBar;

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

} // End of namespace Gk3

#endif // GK3_INTERFACE_LIST_BOX_H
