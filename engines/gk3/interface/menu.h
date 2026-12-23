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

#ifndef GK3_INTERFACE_MENU_H
#define GK3_INTERFACE_MENU_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/background_control.h"
#include "gk3/interface/menu_item.h"
#include "gk3/interface/menu_item_data.h"
#include "gk3/interface/menu_spec_ex.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class RectList;

class Menu : public ParentControl {
public:
	Menu(const Point *position, const MenuSpec *spec, Menu *popupParent, bool isPopup);
	Menu(const Menu &other, Menu *popupParent);
	explicit Menu(int dynamicCtor);
	~Menu() override;

	void draw(int surface, const RectList *clip) override;
	void setVisible(bool visible) override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	int addNotifyItem(const char *text, int target, int code, int index);
	int addTitleItem(const char *text, int index);
	int addSeparator(int index);
	int addSubMenu(const char *text, int index);
	int addSubMenuItem(const char *text, Menu *menu, int index);
	void clearItems();
	Menu *getSubMenu(int index);
	void activateItem(int index);
	bool isSubMenuOpen();
	bool hasSubMenuSelected();
	int handleMouseDown(const Point *point);
	int updateHover(const Point *point, bool dragging);
	int insertItem(const MenuItemData &itemData, int index);
	void requestLayout();
	void clampToScreen();
	void recalcLayout();
	void refreshHover();
	void openSubMenu(int index, bool selectFirst);
	void close(bool closeParents, bool keepParents);
	void closeSubMenu();
	void drawSubMenu(int surface, const RectList *clip);
	void setSelection(int index, bool openPopup);
	int getItemAt(const Point *point);
	void selectItemAt(const Point *point);
	void invalidateItem(int index, bool fullRect);
	void expandRectToColumnWidth(Rect *rect);

	const MenuSpecEx &getSpec() const { return _spec; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Menu *object, Persist *persist, int version);
	static Menu *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	friend class MenuItemData;

	static const Rect *pointerTo(const Rect &rect) { return &rect; }

	void removeSubmenuControl(const MenuItem &item);

	MenuSpecEx _spec;
	BackgroundControl _background;
	StdDeque<MenuItem> _items;
	int _selection;
	bool _needsRecalc;
	Point _lastMouseMove;
	Menu *_popupParent;
	bool _isPopup;
	int _refCount;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_MENU_H
