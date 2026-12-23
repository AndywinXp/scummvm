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

#ifndef GK3_INTERFACE_SELECTION_DISPLAY_BOX_H
#define GK3_INTERFACE_SELECTION_DISPLAY_BOX_H

#include "gk3/base/g_notify_target.h"
#include "gk3/base/notify.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/appearance_util.h"
#include "gk3/interface/color_control.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_notify_entry.h"

namespace Gk3 {

class ClassInfo;
class Font;
class MouseTrap;
class Persist;
class TextControl;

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

#endif // GK3_INTERFACE_SELECTION_DISPLAY_BOX_H
