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

#ifndef GK3_DEV_PRIMITIVE_MGR_H
#define GK3_DEV_PRIMITIVE_MGR_H

#include "common/array.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/util.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/base/vec3.h"
#include "gk3/interface/locked_drag_util.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Menu;
class ModelDirtyCollector;
class ModelRectRecorder;
class Persist;
class Point;
class Primitive;
class PrimitiveOwner;

class PrimitiveMgr : public ParentControl, public GNotifyTarget {
public:
	PrimitiveMgr();
	explicit PrimitiveMgr(int dynamicCtor);
	~PrimitiveMgr() override;

	void addPrimitive(Primitive *primitive, bool owned);
	void removePrimitive(Primitive *primitive);
	void selectAll();
	void deselectAll();
	void invertSelection();
	void setAllVisible(bool visible);
	Primitive *findPrimitiveAt(const Point *point, Vec3 *hit);
	void addModelsToViewport(ModelDirtyCollector *collector);
	void removeModelsFromViewport(ModelRectRecorder *recorder);
	bool getModelHandles(Common::Array<int> *handles);
	bool getSelectedPrimitives(Common::Array<Primitive *> *primitives);
	PrimitiveOwner *getOwnerAt(const Point *point, Primitive **primitive);
	bool hasSelection();
	void updateToolTipAndCursor();
	void closeContextMenu();

	void setVisible(bool visible) override;
	void onNotifyTarget(int code) override;
	void onDisable(int value) override;
	void update(uint32 now) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onLeftDown(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	virtual int updateHover(const Point *point, int buttons);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(PrimitiveMgr *object, Persist *persist, int version);
	static PrimitiveMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	typedef Common::List<Common::Pair<Primitive *, bool> > PrimitiveList;

	static bool isMoveDragModifiers(int flags);
	static void setSelection(Primitive *primitive, int mode);
	static void addUniqueOwner(Common::Array<PrimitiveOwner *> *owners, Primitive *primitive);

	PrimitiveList _primitives;
	Primitive *_hovered;
	Primitive *_dragTarget;
	Vec3 _dragOffset;
	Menu *_contextMenu;
	Primitive *_lastHit;
	LockedDragUtil _lockedDragUtil;
};

} // End of namespace Gk3

#endif // GK3_DEV_PRIMITIVE_MGR_H
