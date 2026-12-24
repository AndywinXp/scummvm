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

#ifndef GK3_DEV_DEBUG_MGR_H
#define GK3_DEV_DEBUG_MGR_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/base/notify_targets.h"
#include "gk3/game/std_deque.h"
#include "gk3/interface/control.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class ClassInfo;
class Console;
class DevIndicator;
class Gizmo;
class Menu;
class MenuSpec;
class Persist;
class PrimitiveOwner;
class TextIndicator;
class ViewportIndicator;

enum DebugFlag {
	kDebugFlagUnknown = -1,
	kDebugFlagCameraFlashlight = 0,
	kDebugFlagCDEnforcer = 1,
	kDebugFlagConsoleAutoHelp = 2,
	kDebugFlagConsoleAutoPopup = 3,
	kDebugFlagDisableActorBlink = 4,
	kDebugFlagDisableBlinkyLights = 5,
	kDebugFlagDisableCaptions = 6,
	kDebugFlagDisableCompressedSaves = 7,
	kDebugFlagDisableDirtyZBuffer = 8,
	kDebugFlagDisableNonBarnResCheck = 9,
	kDebugFlagDisableScreenShotStamp = 10,
	kDebugFlagDisableSheepPreloading = 11,
	kDebugFlagDumpRawSheepOnCompile = 12,
	kDebugFlagEnablePageFileMaps = 13,
	kDebugFlagFakeQA = 14,
	kDebugFlagFastQuitGame = 15,
	kDebugFlagShowCameraBounds = 16,
	kDebugFlagShowDebugToolTips = 17,
	kDebugFlagShowDirtyRects = 18,
	kDebugFlagShowFontDirtyRects = 19,
	kDebugFlagShowHitTests = 20,
	kDebugFlagSkipIntroMovie = 21,
	kDebugFlagSkipTimeblockScreens = 22,
	kDebugFlagTraceCamera = 23,
	kDebugFlagTraceCollision = 24,
	kDebugFlagTraceFrameTicks = 25,
	kDebugFlagTraceLookitFailures = 26,
	kDebugFlagTraceSceneClicks = 27,
	kDebugFlagTraceSheepActivity = 28,
	kDebugFlagTraceSheepOpCodes = 29,
	kDebugFlagTraceSheepStack = 30,
	kDebugFlagTraceSheepStats = 31,
	kDebugFlagTraceSheepSysCalls = 32
};

class DebugMgr : public Control, public GNotifyTarget {
public:
	enum {
		kFlagCount = 34,
		kFlagConsoleAutoHelp = 2,
		kFlagConsoleAutoPopup = 3,
		kFlagFastQuitGame = 15,
		kLastFlag = 32,
		kConsoleKeyIndex = 11
	};

	DebugMgr();
	explicit DebugMgr(int dynamicCtor);
	~DebugMgr() override;

	void initialize();
	bool getFlag(int flag) const;
	void setFlag(int flag, bool value);
	void clearFlag(int flag);
	void setConsoleVisible(bool visible, int arg);
	void hideConsole(int arg);
	bool isConsoleVisible() const;
	void toggleConsole(int arg);
	void printToConsole(const char *text);
	void clearConsole();
	void clearConsoleBuffer();
	void insertConsoleText(const char *text);
	int getConsoleCaretPos();
	void setConsoleCaretPos(int position);
	void insertIntoConsole(const char *text);
	bool addAlias(const char *name, const char *command);
	void removeAlias(const char *name);
	void addTemplate(const char *name, const char *text, bool flag);
	void removeTemplate(const char *name);
	bool bindDebugKey(char key, const char *command);
	void unbindDebugKey(char key);
	void setKeyWaiting(bool waiting);
	Console *ensureConsole();
	Console *getConsole();
	Console *openConsole();
	void placeKeyWaitIndicator();

	void dispatchEvent(const RefPtr<InterfaceEvent> &event) override;
	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	void onDisable(int value) override;
	void onEvent(int id) override;
	int pollKeys() override;
	int onKeyDown(int key, int modifiers) override;
	int onKeyUp(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	void onNotifyTarget(int code) override;

	static bool getDebugFlagForPersist(int flag);
	static void setDebugFlagForPersist(int flag, bool value);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DebugMgr *object, Persist *persist, int version);
	static DebugMgr *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	typedef bool (*FlagGetter)(int flag);
	typedef void (*FlagSetter)(int flag, bool value);

	static bool persistDebugFlag(Persist *persist, const char *name, int *value, const int *defaultValue);
	static void persistFlagRange(Persist *persist, int first, int last, const char *name, const char *flagKey, const char *setKey, FlagGetter getter, FlagSetter setter);

	Console *_console;
	bool _creatingConsole;
	SpriteControl _cain;
	bool _keyWaiting;
	bool _keyUsed;
	Common::StableMap<int32, Common::String> _keyBindings;
	bool _flags[kFlagCount];
};

inline bool DebugMgr::getFlag(int flag) const {
	if (flag < -1 || flag > kLastFlag) {
		warning("DebugMgr::getFlag(): flag %d out of range", flag);
		return false;
	}

	return _flags[flag + 1];
}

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
	static void operator delete(void *block);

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

#endif // GK3_DEV_DEBUG_MGR_H
