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

#ifndef GK3_DEV_DEV_INDICATOR_H
#define GK3_DEV_DEV_INDICATOR_H

#include "common/scummsys.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/observer.h"
#include "gk3/interface/move_resize_util.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Menu;
class MenuSpec;
class Persist;
class Subject;

class DevIndicator : public ParentControl, public Observer, public GNotifyTarget {
public:
	static const int32 kDefaultMoveResizeOptions = 0xFFF7;

	DevIndicator(int modes, int options);
	DevIndicator(const Point &size, int modes, int options);
	explicit DevIndicator(int dynamicCtor);
	~DevIndicator() override;

	void onDisable(int value) override;
	int onLeftDown(const Point *point) override;
	int onRightClick(const Point *point, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;
	void setRect(const Rect *rect) override;
	CursorSpec *getCursorAt(const Point *point) override;
	void onNotifyTarget(int code) override;
	void onSubjectDestroyed(Subject *subject) override;
	void onSubjectChanged(Subject *subject) override;

	virtual void onGizmoChanged(Subject *gizmo);
	virtual Menu *buildMenu(MenuSpec *spec);

	void requestRemoval();
	void initMoveResize(int modes, int options);
	void destroyContextMenu();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DevIndicator *object, Persist *persist, int version);
	static DevIndicator *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	MoveResizeUtil _moveResizeUtil;
	Menu *_contextMenu;
};

} // End of namespace Gk3

#endif // GK3_DEV_DEV_INDICATOR_H
