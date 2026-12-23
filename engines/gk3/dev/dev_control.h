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

#ifndef GK3_DEV_DEV_CONTROL_H
#define GK3_DEV_DEV_CONTROL_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/g_notify_target.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class DevIndicator;
class Gizmo;
class Menu;
class MenuSpec;
class Persist;
class PrimitiveOwner;
class TextIndicator;
class ViewportIndicator;

class DevControl : public ParentControl, public GNotifyTarget {
public:
	enum GizmoKind {
		kGizmoPosition = 0,
		kGizmoCameraAngle = 1,
		kGizmoWalkerBoundary = 2,
		kGizmoGlobalLight = 3,
		kGizmoKindCount = 4
	};

	DevControl();
	explicit DevControl(int dynamicCtor);
	~DevControl() override;

	void onNotifyTarget(int code) override;
	void draw(int surface, const RectList *clip) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	void onEvent(int id) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;

	void onSceneChanged();
	void rebuildGizmoMenus();
	void enterConstructionMode();
	void exitConstructionMode();
	bool isConstructionModeActive();
	void toggleConstructionMode();
	void setMenuSpec(MenuSpec *spec) const;
	void getClientRect(Rect *result) const;

	Gizmo *showPositionGizmo(const char *name);
	void hidePositionGizmo(const char *name);
	Common::String createPositionGizmo();
	Gizmo *findPositionGizmo(const char *name);
	Gizmo *showCameraAngleGizmo(const char *name);
	void hideCameraAngleGizmo(const char *name);
	Common::String createCameraAngleGizmo(int cameraAngleType);
	Gizmo *findCameraAngleGizmo(const char *name);
	void showWalkerBoundaryGizmo();
	void hideWalkerBoundaryGizmo();
	Gizmo *findWalkerBoundaryGizmo();
	void showGlobalLightGizmo();
	void hideGlobalLightGizmo();
	Gizmo *findGlobalLightGizmo();

	void addGizmo(Gizmo *gizmo, int kind);
	void removeGizmoByName(const char *name, int kind);
	void removeGizmo(Gizmo *gizmo);
	void removeAllGizmos();
	Gizmo *findGizmo(const char *name, int kind);
	void removeGizmoPtr(PrimitiveOwner *owner);

	ViewportIndicator *createViewportIndicator(Gizmo *gizmo);
	TextIndicator *createTextIndicator(Gizmo *gizmo);
	void addIndicator(DevIndicator *indicator);
	void removeIndicator(DevIndicator *indicator);
	void removeAllIndicators();

	void menuCmdOptions(int cmd, int arg);
	void menuCmdSelection(int cmd, int arg);
	void menuCmdGizmos(int cmd, int arg);
	void menuCmdIndicators(int cmd, int arg);
	void menuCmdPositions(int cmd, int arg);
	void menuCmdCameraAngles(int cmd, int arg);
	void menuCmdWalkerBoundary(int cmd, int arg);
	void menuCmdGlobalLight(int cmd, int arg);
	void showAllPositions(bool show);
	void showCameraAnglesOfType(int type, bool show);

	void createMenu();
	void addEngineControl();
	void rebuildPositionMenus();
	void rebuildCameraAngleMenus();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DevControl *object, Persist *persist, int version);
	static DevControl *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	typedef void (DevControl::*MenuCommandFunction)(int cmd, int arg);

	struct MenuCommandRange {
		int32 lowExclusive;
		int32 highExclusive;
		MenuCommandFunction function;
	};

	static const MenuCommandRange kMenuCommandRanges[8];

	bool persistGizmoVector(Persist *persist, const char *name, int32 kind);
	void releaseGizmo(Gizmo *gizmo);
	void releaseIndicator(DevIndicator *indicator);

	int _horiz;
	int _vert;
	int _horizFlip;
	int _vertFlip;
	Control *_savedHook;
	bool _isHooked;
	Point _size;
	Common::Array<StdDeque<Gizmo *> > _gizmos;
	Common::Array<int32> _instances;
	StdDeque<DevIndicator *> _indicators;
	Menu *_menu;
	Menu *_positionShowSpecific;
	Menu *_positionHideSpecific;
	Menu *_cameraAngleShowSpecific;
	Menu *_cameraAngleHideSpecific;
	StdDeque<Common::String> _positions;
	StdDeque<Common::String> _cameraAngles;
};

} // End of namespace Gk3

#endif // GK3_DEV_DEV_CONTROL_H
