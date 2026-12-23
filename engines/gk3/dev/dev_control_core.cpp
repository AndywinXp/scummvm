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

#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/callback_mgr.h"
#include "gk3/base/notify.h"
#include "gk3/dev/camera_angle_gizmo.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/dev_indicator.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/global_light_gizmo.h"
#include "gk3/dev/kill_indicator.h"
#include "gk3/dev/position_gizmo.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/dev/viewport_indicator.h"
#include "gk3/dev/walker_boundary_gizmo.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/menu_spec.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

static const char kHorizSubMenuIndicator[] = "\x20\xDA";
static const char kVertSubMenuIndicator[] = "\x20\xD8";

const DevControl::MenuCommandRange DevControl::kMenuCommandRanges[8] = {
	{ 1, 7, &DevControl::menuCmdOptions },
	{ 8, 12, &DevControl::menuCmdSelection },
	{ 13, 15, &DevControl::menuCmdGizmos },
	{ 16, 18, &DevControl::menuCmdIndicators },
	{ 19, 25, &DevControl::menuCmdPositions },
	{ 26, 43, &DevControl::menuCmdCameraAngles },
	{ 44, 47, &DevControl::menuCmdWalkerBoundary },
	{ 48, 52, &DevControl::menuCmdGlobalLight }
};

DevControl::DevControl() : ParentControl(g_engine->getScreenRectCopy3()), _savedHook(nullptr), _isHooked(false), _menu(nullptr), _positionShowSpecific(nullptr), _positionHideSpecific(nullptr), _cameraAngleShowSpecific(nullptr), _cameraAngleHideSpecific(nullptr) {
	ClassInfo::registerObject("DevControl", this);

	_horiz = g_engine->getSprite("hctor", 0, 0);
	_vert = g_engine->getSprite("vctor", 0, 0);
	_horizFlip = g_engine->getSprite("hctorf", 0, 0);
	_vertFlip = g_engine->getSprite("vctorf", 0, 0);
	_size = *g_engine->getSpriteSize(_vert);
	_gizmos.resize(kGizmoKindCount);
	_instances.resize(kGizmoKindCount);
	setCursorByName("c_construct");
}

DevControl::DevControl(int dynamicCtor) : ParentControl(dynamicCtor), GNotifyTarget(dynamicCtor), _horiz(0), _vert(0), _horizFlip(0), _vertFlip(0), _savedHook(nullptr), _isHooked(false), _size(0, 0), _menu(nullptr), _positionShowSpecific(nullptr), _positionHideSpecific(nullptr), _cameraAngleShowSpecific(nullptr), _cameraAngleHideSpecific(nullptr) {
	ClassInfo::registerObject("DevControl", this);
}

DevControl::~DevControl() {
	ClassInfo::unregisterObject("DevControl", this);

	removeAllGizmos();
	removeAllIndicators();
	delete _menu;
	_menu = nullptr;
	_cameraAngles.clear();
	_positions.clear();
}

ClassInfo *DevControl::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "GNotifyTarget"};

	return new ClassInfo("DevControl", 2, 436, 200, reinterpret_cast<CreateInstanceFunction>(&DevControl::createInstance), reinterpret_cast<PersistCallbackFunction>(&DevControl::serializeFieldsCallback), nullptr, 2, parents);
}

void *DevControl::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DevControl", kInstanceKindHeap);
}

DevControl *DevControl::createInstance() {
	return new DevControl(0);
}

void DevControl::serializeFieldsCallback(DevControl *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DevControl::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;
	const bool defaultFalse = false;
	const int32 defaultPoint[2] = { 0, 0 };

	persist->persistSpriteHandle("mHoriz", &_horiz, &defaultSpriteHandle);
	persist->persistSpriteHandle("mVert", &_vert, &defaultSpriteHandle);
	persist->persistSpriteHandle("mHorizFlip", &_horizFlip, &defaultSpriteHandle);
	persist->persistSpriteHandle("mVertFlip", &_vertFlip, &defaultSpriteHandle);
	persist->persistInstanceReference("mSavedHook", (void **)&_savedHook, ClassInfo::findByName("Control"));
	Persist::persistBool(persist, "mIsHooked", &_isHooked, &defaultFalse);
	Persist::persistPointOrBytes(persist, "mSize", &_size.x, defaultPoint);
	persistGizmoVector(persist, "mGizmos", kScopePrefix);
	persist->persistIntVector("mInstances", &_instances, kScopeMember);
	persist->persistPointerDeque("mIndicators", &_indicators, false, "DevIndicator");
	persist->persistInstanceReference("mMenu", (void **)&_menu, ClassInfo::findByName("Menu"));
	persist->persistInstanceReference("mPositionShowSpecific", (void **)&_positionShowSpecific, ClassInfo::findByName("Menu"));
	persist->persistInstanceReference("mPositionHideSpecific", (void **)&_positionHideSpecific, ClassInfo::findByName("Menu"));
	persist->persistInstanceReference("mCameraAngleShowSpecific", (void **)&_cameraAngleShowSpecific, ClassInfo::findByName("Menu"));
	persist->persistInstanceReference("mCameraAngleHideSpecific", (void **)&_cameraAngleHideSpecific, ClassInfo::findByName("Menu"));
	persist->serializeStringVector("mPositions", &_positions, kScopeMember);
	persist->serializeStringVector("mCameraAngles", &_cameraAngles, kScopeMember);
}

bool DevControl::persistGizmoVector(Persist *persist, const char *name, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = _gizmos.size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("DevControl::persistGizmoVector(): negative count %d", count);
		count = 0;
	}

	_gizmos.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persist->persistPointerDeque(key.c_str(), &_gizmos[index], false, "Gizmo"))
			result = false;
	}

	return result;
}

void DevControl::onSceneChanged() {
	if (_isHooked)
		enterConstructionMode();

	rebuildGizmoMenus();
}

void DevControl::rebuildGizmoMenus() {
	_positionShowSpecific->clearItems();
	_positionHideSpecific->clearItems();
	rebuildPositionMenus();
	_cameraAngleShowSpecific->clearItems();
	_cameraAngleHideSpecific->clearItems();
	rebuildCameraAngleMenus();
}

void DevControl::enterConstructionMode() {
	Scene *scene = g_engine->getCurrentScene();

	_isHooked = true;

	if (!scene) {
		warning("DevControl::enterConstructionMode(): there is no current scene");
		return;
	}

	if (scene->getHook() != this) {
		if (_savedHook)
			removeChild(_savedHook);

		_savedHook = scene->getHook();
		scene->setHook(this, true);
		g_engine->getApp()->getPrimitiveMgr()->setAllVisible(true);

		if (_savedHook)
			addChildLast(_savedHook, true);
	}
}

void DevControl::exitConstructionMode() {
	Scene *scene = g_engine->getCurrentScene();

	_isHooked = false;

	if (!scene) {
		warning("DevControl::exitConstructionMode(): there is no current scene");
		return;
	}

	if (scene->getHook() == this)
		scene->clearHook();

	if (_savedHook) {
		removeChild(_savedHook);
		scene->setHook(_savedHook, true);
		g_engine->getApp()->getPrimitiveMgr()->setAllVisible(false);
		_savedHook = nullptr;
	}
}

bool DevControl::isConstructionModeActive() {
	if (!_isHooked)
		return false;

	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("DevControl::isConstructionModeActive(): there is no current scene");
		return false;
	}

	return scene->getHook() == this;
}

void DevControl::toggleConstructionMode() {
	if (isConstructionModeActive())
		exitConstructionMode();
	else
		enterConstructionMode();
}

void DevControl::setMenuSpec(MenuSpec *spec) const {
	if (_menu)
		*spec = _menu->getSpec();
}

void DevControl::getClientRect(Rect *result) const {
	*result = _rect;
	result->deflate(_size.x + 4, _size.x + 4);
}

Gizmo *DevControl::showPositionGizmo(const char *name) {
	Gizmo *gizmo = findGizmo(name, kGizmoPosition);
	if (!gizmo) {
		gizmo = new PositionGizmo(name);
		addGizmo(gizmo, kGizmoPosition);
	}

	return gizmo;
}

void DevControl::hidePositionGizmo(const char *name) {
	removeGizmoByName(name, kGizmoPosition);
}

Common::String DevControl::createPositionGizmo() {
	PositionGizmo *gizmo = new PositionGizmo();
	Common::String name = gizmo->getNameString();

	addGizmo(gizmo, kGizmoPosition);
	return name;
}

Gizmo *DevControl::findPositionGizmo(const char *name) {
	return findGizmo(name, kGizmoPosition);
}

Gizmo *DevControl::showCameraAngleGizmo(const char *name) {
	Gizmo *gizmo = findGizmo(name, kGizmoCameraAngle);
	if (!gizmo) {
		gizmo = new CameraAngleGizmo(name);
		addGizmo(gizmo, kGizmoCameraAngle);
	}

	return gizmo;
}

void DevControl::hideCameraAngleGizmo(const char *name) {
	removeGizmoByName(name, kGizmoCameraAngle);
}

Common::String DevControl::createCameraAngleGizmo(int cameraAngleType) {
	CameraAngleGizmo *gizmo = new CameraAngleGizmo(cameraAngleType);
	Common::String name = gizmo->getNameString();

	addGizmo(gizmo, kGizmoCameraAngle);
	return name;
}

Gizmo *DevControl::findCameraAngleGizmo(const char *name) {
	return findGizmo(name, kGizmoCameraAngle);
}

void DevControl::showWalkerBoundaryGizmo() {
	if (findGizmo(WalkerBoundaryGizmo::getDefaultName(), kGizmoWalkerBoundary))
		return;

	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("DevControl::showWalkerBoundaryGizmo(): there is no current scene");
		return;
	}

	if (scene->hasCollision())
		addGizmo(new WalkerBoundaryGizmo(), kGizmoWalkerBoundary);
}

void DevControl::hideWalkerBoundaryGizmo() {
	removeGizmoByName(WalkerBoundaryGizmo::getDefaultName(), kGizmoWalkerBoundary);
}

Gizmo *DevControl::findWalkerBoundaryGizmo() {
	return findGizmo(WalkerBoundaryGizmo::getDefaultName(), kGizmoWalkerBoundary);
}

void DevControl::showGlobalLightGizmo() {
	if (findGizmo(GlobalLightGizmo::getDefaultName(), kGizmoGlobalLight))
		return;

	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("DevControl::showGlobalLightGizmo(): there is no current scene");
		return;
	}

	if (scene->hasCollision())
		addGizmo(new GlobalLightGizmo(), kGizmoGlobalLight);
}

void DevControl::hideGlobalLightGizmo() {
	removeGizmoByName(GlobalLightGizmo::getDefaultName(), kGizmoGlobalLight);
}

Gizmo *DevControl::findGlobalLightGizmo() {
	return findGizmo(GlobalLightGizmo::getDefaultName(), kGizmoGlobalLight);
}

void DevControl::addGizmo(Gizmo *gizmo, int kind) {
	if ((uint32)kind >= _gizmos.size()) {
		warning("DevControl::addGizmo(): gizmo kind %d is out of range", kind);
		return;
	}

	_gizmos[kind].appendReportingDuplicate(gizmo, true);
	addBroadcastTargetLast(gizmo, true);
}

void DevControl::removeGizmoByName(const char *name, int kind) {
	Gizmo *gizmo = findGizmo(name, kind);
	if (gizmo)
		removeGizmo(gizmo);
}

void DevControl::removeGizmo(Gizmo *gizmo) {
	int kind = gizmo->getType();
	if ((uint32)kind >= _gizmos.size()) {
		warning("DevControl::removeGizmo(): gizmo kind %d is out of range", kind);
		return;
	}

	StdDeque<Gizmo *> *deque = &_gizmos[kind];
	uint32 index = 0;
	while (index < deque->size() && (*deque)[index] != gizmo)
		index++;

	if (index >= deque->size()) {
		warning("DevControl::removeGizmo(): the gizmo is not in the list of kind %d", kind);
		return;
	}

	releaseGizmo(gizmo);
	deque->remove_at(index);
}

void DevControl::releaseGizmo(Gizmo *gizmo) {
	removeBroadcastTarget(gizmo);
	delete gizmo;
}

void DevControl::removeAllGizmos() {
	WaitCursor waitCursor;

	for (uint32 kind = 0; kind < _gizmos.size(); kind++) {
		StdDeque<Gizmo *> *deque = &_gizmos[kind];
		for (uint32 index = 0; index < deque->size(); index++)
			releaseGizmo((*deque)[index]);

		deque->clear();
	}
}

Gizmo *DevControl::findGizmo(const char *name, int kind) {
	if ((uint32)kind >= _gizmos.size()) {
		warning("DevControl::findGizmo(): gizmo kind %d is out of range", kind);
		return nullptr;
	}

	StdDeque<Gizmo *> *deque = &_gizmos[kind];
	for (uint32 index = 0; index < deque->size(); index++) {
		if (Gk3Engine::stringsEqualIgnoreCase((*deque)[index]->getNameString().c_str(), name))
			return (*deque)[index];
	}

	return nullptr;
}

void DevControl::removeGizmoPtr(PrimitiveOwner *owner) {
	for (uint32 kind = 0; kind < _gizmos.size(); kind++) {
		StdDeque<Gizmo *> *deque = &_gizmos[kind];
		for (uint32 index = 0; index < deque->size(); index++) {
			if (static_cast<PrimitiveOwner *>((*deque)[index]) == owner) {
				removeGizmo((*deque)[index]);
				break;
			}
		}
	}
}

ViewportIndicator *DevControl::createViewportIndicator(Gizmo *gizmo) {
	if (!gizmo) {
		warning("DevControl::createViewportIndicator(): there is no gizmo to inspect");
		return nullptr;
	}

	ViewportIndicator *indicator = new ViewportIndicator(static_cast<CameraAngleGizmo *>(gizmo));

	addIndicator(indicator);
	return indicator;
}

TextIndicator *DevControl::createTextIndicator(Gizmo *gizmo) {
	if (!gizmo) {
		warning("DevControl::createTextIndicator(): there is no gizmo to inspect");
		return nullptr;
	}

	TextIndicator *indicator = new TextIndicator(gizmo);

	addIndicator(indicator);
	return indicator;
}

void DevControl::addIndicator(DevIndicator *indicator) {
	_indicators.push_back(indicator);

	Point position(_menu->getRect().left, _menu->getRect().bottom + 3);

	indicator->moveTo(&position);

	if (!indicator->isVisible())
		indicator->setVisible(true);

	addChildBefore(g_engine->getApp()->getPrimitiveMgr(), indicator, true);
}

void DevControl::removeIndicator(DevIndicator *indicator) {
	uint32 index = 0;
	while (index < _indicators.size() && _indicators[index] != indicator)
		index++;

	if (index >= _indicators.size()) {
		warning("DevControl::removeIndicator(): the indicator is not in the list");
		return;
	}

	releaseIndicator(indicator);
	_indicators.remove_at(index);
}

void DevControl::releaseIndicator(DevIndicator *indicator) {
	removeChild(indicator);
	delete indicator;
}

void DevControl::removeAllIndicators() {
	WaitCursor waitCursor;

	for (uint32 index = 0; index < _indicators.size(); index++)
		releaseIndicator(_indicators[index]);

	_indicators.clear();
}

void DevControl::onNotifyTarget(int code) {
	int cmd = code & 0xFFFF;
	int arg = (uint32)code >> 16;

	for (int i = 0; i < 8; i++) {
		if (cmd >= kMenuCommandRanges[i].lowExclusive + 1 && cmd <= kMenuCommandRanges[i].highExclusive - 1) {
			(this->*kMenuCommandRanges[i].function)(cmd, arg);
			return;
		}
	}

	if (cmd) {
		if (cmd == 53 && isConstructionModeActive())
			exitConstructionMode();
	} else {
		warning("DevControl::onNotifyTarget(): this feature is not yet implemented");
	}
}

void DevControl::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	Rect rect = _rect;

	rect.deflate(2, 2);

	Point position(rect.left, rect.top);

	g_engine->blitSpriteClipped(surface, _vert, &position, nullptr, clip, nullptr);
	position.x = _size.x + position.x;
	g_engine->blitSpriteClipped(surface, _horiz, &position, nullptr, clip, nullptr);
	position.x = rect.right - _size.x;
	g_engine->blitSpriteClipped(surface, _vertFlip, &position, nullptr, clip, nullptr);
	position.x = position.x - _size.y;
	g_engine->blitSpriteClipped(surface, _horizFlip, &position, nullptr, clip, nullptr);
	position.x = rect.right - _size.x;
	position.y = rect.bottom - _size.y;
	g_engine->blitSpriteClipped(surface, _vert, &position, nullptr, clip, nullptr);
	position.x = position.x - _size.y;
	position.y = rect.bottom - _size.x;
	g_engine->blitSpriteClipped(surface, _horiz, &position, nullptr, clip, nullptr);
	position.x = rect.left;
	position.y = rect.bottom - _size.y;
	g_engine->blitSpriteClipped(surface, _vertFlip, &position, nullptr, clip, nullptr);
	position.x = _size.x + position.x;
	position.y = rect.bottom - _size.x;
	g_engine->blitSpriteClipped(surface, _horizFlip, &position, nullptr, clip, nullptr);
	ParentControl::draw(surface, clip);
}

int DevControl::onLeftClick(const Point *point, int buttons) {
	int result = forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	if (result || (buttons & 0x38) == 0)
		return 1;

	return result;
}

int DevControl::onRightClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
	return 1;
}

void DevControl::onEvent(int id) {
	if (id == 1125)
		removeAllGizmos();
}

void DevControl::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	setRect(g_engine->getScreenRect());
}

void DevControl::menuCmdOptions(int cmd, int arg) {
	switch (cmd) {
	case 2:
		g_engine->setIncrementalRendering(arg != 0, true);
		break;
	case 3:
		g_engine->getApp()->getCamera()->setCinematicsEnabled(arg != 0, true);
		break;
	case 4:
		g_engine->getApp()->getCamera()->setSmoothMotion(arg != 0);
		break;
	case 5:
		g_engine->getApp()->getDebugMgr()->setFlag((uint8)arg, ((arg >> 8) & 0xFF) != 0);
		break;
	case 6: {
		uint32 mask;
		bool refresh;

		if ((uint8)arg == 255)
			mask = 0xFFFF;
		else
			mask = Gk3Engine::flagMask(arg);

		if ((arg >> 8) & 0xFF)
			g_engine->setEngineFlags(g_engine->getEngineFlags() | mask);
		else
			g_engine->setEngineFlags(g_engine->getEngineFlags() & ~mask);

		if (Gk3Engine::classifyGEngineDebugFlag(mask, &refresh))
			GSceneSW::flushSurfaceCache();

		if (refresh)
			g_engine->onSceneChanged(0);

		break;
	}
	default:
		break;
	}
}

void DevControl::menuCmdSelection(int cmd, int arg) {
	if (cmd == 9)
		g_engine->getApp()->getPrimitiveMgr()->selectAll();
	else if (cmd == 10)
		g_engine->getApp()->getPrimitiveMgr()->deselectAll();
	else if (cmd == 11)
		g_engine->getApp()->getPrimitiveMgr()->invertSelection();
}

void DevControl::menuCmdGizmos(int cmd, int arg) {
	if (cmd == 14)
		removeAllGizmos();
}

void DevControl::menuCmdIndicators(int cmd, int arg) {
	if (cmd == 17)
		removeAllIndicators();
}

void DevControl::menuCmdPositions(int cmd, int arg) {
	if (cmd == 20) {
		showAllPositions(true);
	} else if (cmd == 21) {
		if ((uint32)arg >= _positions.size()) {
			warning("DevControl::menuCmdPositions(): position index %d is out of range", arg);
			return;
		}

		showPositionGizmo(_positions[arg].c_str());
	} else if (cmd == 22) {
		showAllPositions(false);
	} else if (cmd == 23) {
		if ((uint32)arg >= _positions.size()) {
			warning("DevControl::menuCmdPositions(): position index %d is out of range", arg);
			return;
		}

		hidePositionGizmo(_positions[arg].c_str());
	} else if (cmd == 24) {
		createPositionGizmo();
	}
}

void DevControl::menuCmdCameraAngles(int cmd, int arg) {
	switch (cmd) {
	case 27:
		showCameraAnglesOfType(-1, true);
		break;
	case 28:
		showCameraAnglesOfType(2, true);
		break;
	case 29:
		showCameraAnglesOfType(3, true);
		break;
	case 30:
		showCameraAnglesOfType(0, true);
		break;
	case 31:
		showCameraAnglesOfType(1, true);
		break;
	case 32:
		if ((uint32)arg >= _cameraAngles.size()) {
			warning("DevControl::menuCmdCameraAngles(): camera angle index %d is out of range", arg);
			return;
		}

		showCameraAngleGizmo(_cameraAngles[arg].c_str());
		break;
	case 33:
		showCameraAnglesOfType(-1, false);
		break;
	case 34:
		showCameraAnglesOfType(2, false);
		break;
	case 35:
		showCameraAnglesOfType(3, false);
		break;
	case 36:
		showCameraAnglesOfType(0, false);
		break;
	case 37:
		showCameraAnglesOfType(1, false);
		break;
	case 38:
		if ((uint32)arg >= _cameraAngles.size()) {
			warning("DevControl::menuCmdCameraAngles(): camera angle index %d is out of range", arg);
			return;
		}

		hideCameraAngleGizmo(_cameraAngles[arg].c_str());
		break;
	case 39:
		createCameraAngleGizmo(2);
		break;
	case 40:
		createCameraAngleGizmo(3);
		break;
	case 41:
		createCameraAngleGizmo(0);
		break;
	case 42:
		createCameraAngleGizmo(1);
		break;
	default:
		break;
	}
}

void DevControl::menuCmdWalkerBoundary(int cmd, int arg) {
	if (cmd == 45)
		showWalkerBoundaryGizmo();
	else if (cmd == 46)
		hideWalkerBoundaryGizmo();
}

void DevControl::menuCmdGlobalLight(int cmd, int arg) {
	if (cmd == 49) {
		showGlobalLightGizmo();
	} else if (cmd == 50) {
		hideGlobalLightGizmo();
	} else if (cmd == 51) {
		float out[3];

		g_engine->getApp()->getCamera()->getCurrentAngle().spec.getPosition(out);

		Vec3 position = { out[0], out[1], out[2] };

		g_engine->setGlobalLight(&position);
	}
}

void DevControl::showAllPositions(bool show) {
	Scene *scene = g_engine->getCurrentScene();

	for (uint32 i = 0; i < _positions.size(); i++) {
		if (!scene) {
			warning("DevControl::showAllPositions(): there is no current scene");
			return;
		}

		scene->findPosition(_positions[i].c_str());

		if (show)
			showPositionGizmo(_positions[i].c_str());
		else
			hidePositionGizmo(_positions[i].c_str());
	}
}

void DevControl::showCameraAnglesOfType(int type, bool show) {
	for (uint32 i = 0; i < _cameraAngles.size(); i++) {
		CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(_cameraAngles[i].c_str());
		if (!angle) {
			warning("DevControl::showCameraAnglesOfType(): camera angle '%s' does not exist", _cameraAngles[i].c_str());
			continue;
		}

		if (type == -1 || type == angle->spec.type) {
			if (show)
				showCameraAngleGizmo(_cameraAngles[i].c_str());
			else
				hideCameraAngleGizmo(_cameraAngles[i].c_str());
		}
	}
}

void DevControl::createMenu() {
	const Rect *screenRect = g_engine->getScreenRectCopy3();
	Point position(_size.x + screenRect->left + 4, _size.x + screenRect->top + 4);
	MenuSpec spec;

	spec.horizSubMenuString = kHorizSubMenuIndicator;
	spec.vertSubMenuString = kVertSubMenuIndicator;
	spec.backgroundSprite = g_engine->getSprite("menubackground", 0, 0);

	_menu = new Menu(&position, &spec, nullptr, false);
	addChildLast(_menu, true);

	int constructIndex = _menu->addSubMenu("Construct", -1);
	Menu *constructMenu = _menu->getSubMenu(constructIndex);
	int commandsIndex = constructMenu->addSubMenu("Commands", -1);
	Menu *commandsMenu = constructMenu->getSubMenu(commandsIndex);

	commandsMenu->addNotifyItem("Enable Incremental Rendering", getHandle(), 65538, -1);
	commandsMenu->addNotifyItem("Disable Incremental Rendering", getHandle(), 2, -1);
	commandsMenu->addNotifyItem("Enable Cinematics", getHandle(), 65539, -1);
	commandsMenu->addNotifyItem("Disable Cinematics", getHandle(), 3, -1);
	commandsMenu->addNotifyItem("Enable Camera Glide", getHandle(), 65540, -1);
	commandsMenu->addNotifyItem("Disable Camera Glide", getHandle(), 4, -1);

	int setFlagIndex = commandsMenu->addSubMenu("Set Debug Flag", -1);
	Menu *setFlagMenu = commandsMenu->getSubMenu(setFlagIndex);

	for (int flag = 0; flag <= 32; flag++)
		setFlagMenu->addNotifyItem(Gk3Engine::debugFlagToString(flag), getHandle(), ((uint8)flag << 16) | 0x1000005, -1);

	int clearFlagIndex = commandsMenu->addSubMenu("Clear Debug Flag", -1);
	Menu *clearFlagMenu = commandsMenu->getSubMenu(clearFlagIndex);

	for (int flag = 0; flag <= 32; flag++)
		clearFlagMenu->addNotifyItem(Gk3Engine::debugFlagToString(flag), getHandle(), ((uint8)flag << 16) | 5, -1);

	int setEngineFlagIndex = commandsMenu->addSubMenu("Set GEngine Debug Flag", -1);
	Menu *setEngineFlagMenu = commandsMenu->getSubMenu(setEngineFlagIndex);
	int flagCount = Gk3Engine::getDebugFlagCount();
	for (int flag = 0; flag < flagCount; flag++)
		setEngineFlagMenu->addNotifyItem(Gk3Engine::debugFlagsToString(Gk3Engine::flagMask(flag)).c_str(), getHandle(), ((uint8)flag << 16) | 0x1000006, -1);

	setEngineFlagMenu->addSeparator(-1);
	setEngineFlagMenu->addNotifyItem("Set All", getHandle(), 33488902, -1);

	int clearEngineFlagIndex = commandsMenu->addSubMenu("Clear GEngine Debug Flag", -1);
	Menu *clearEngineFlagMenu = commandsMenu->getSubMenu(clearEngineFlagIndex);

	flagCount = Gk3Engine::getDebugFlagCount();
	for (int flag = 0; flag < flagCount; flag++)
		clearEngineFlagMenu->addNotifyItem(Gk3Engine::debugFlagsToString(Gk3Engine::flagMask(flag)).c_str(), getHandle(), ((uint8)flag << 16) | 6, -1);

	clearEngineFlagMenu->addSeparator(-1);
	clearEngineFlagMenu->addNotifyItem("Clear All", getHandle(), 16711686, -1);

	constructMenu->addSeparator(-1);

	int selectionIndex = constructMenu->addSubMenu("Selection", -1);
	Menu *selectionMenu = constructMenu->getSubMenu(selectionIndex);

	selectionMenu->addNotifyItem("Select All", getHandle(), 9, -1);
	selectionMenu->addNotifyItem("Select None", getHandle(), 10, -1);
	selectionMenu->addNotifyItem("Invert Selection", getHandle(), 11, -1);

	int gizmosIndex = constructMenu->addSubMenu("Gizmos", -1);
	Menu *gizmosMenu = constructMenu->getSubMenu(gizmosIndex);

	gizmosMenu->addNotifyItem("Remove All", getHandle(), 14, -1);

	int indicatorsIndex = constructMenu->addSubMenu("Indicators", -1);
	Menu *indicatorsMenu = constructMenu->getSubMenu(indicatorsIndex);

	indicatorsMenu->addNotifyItem("Remove All", getHandle(), 17, -1);
	constructMenu->addSeparator(-1);

	int positionsIndex = constructMenu->addSubMenu("Positions", -1);
	Menu *positionsMenu = constructMenu->getSubMenu(positionsIndex);

	positionsMenu->addNotifyItem("Show All", getHandle(), 20, -1);

	int showSpecificIndex = positionsMenu->addSubMenu("Show Specific", -1);

	_positionShowSpecific = positionsMenu->getSubMenu(showSpecificIndex);
	positionsMenu->addSeparator(-1);
	positionsMenu->addNotifyItem("Hide All", getHandle(), 22, -1);

	int hideSpecificIndex = positionsMenu->addSubMenu("Hide Specific", -1);

	_positionHideSpecific = positionsMenu->getSubMenu(hideSpecificIndex);
	positionsMenu->addSeparator(-1);
	positionsMenu->addNotifyItem("Create", getHandle(), 24, -1);

	int cameraAnglesIndex = constructMenu->addSubMenu("Camera Angles", -1);
	Menu *cameraAnglesMenu = constructMenu->getSubMenu(cameraAnglesIndex);

	cameraAnglesMenu->addNotifyItem("Show All", getHandle(), 27, -1);

	int showSomeIndex = cameraAnglesMenu->addSubMenu("Show Some", -1);
	Menu *showSomeMenu = cameraAnglesMenu->getSubMenu(showSomeIndex);

	showSomeMenu->addNotifyItem("Show Cinematic Camera Angles", getHandle(), 28, -1);
	showSomeMenu->addNotifyItem("Show Dialogue Camera Angles", getHandle(), 29, -1);
	showSomeMenu->addNotifyItem("Show Inspect Camera Angles", getHandle(), 30, -1);
	showSomeMenu->addNotifyItem("Show Room Camera Angles", getHandle(), 31, -1);

	int showSpecificAngleIndex = cameraAnglesMenu->addSubMenu("Show Specific", -1);

	_cameraAngleShowSpecific = cameraAnglesMenu->getSubMenu(showSpecificAngleIndex);
	cameraAnglesMenu->addSeparator(-1);
	cameraAnglesMenu->addNotifyItem("Hide All", getHandle(), 33, -1);

	int hideSomeIndex = cameraAnglesMenu->addSubMenu("Hide Some", -1);
	Menu *hideSomeMenu = cameraAnglesMenu->getSubMenu(hideSomeIndex);

	hideSomeMenu->addNotifyItem("Hide Cinematic Camera Angles", getHandle(), 34, -1);
	hideSomeMenu->addNotifyItem("Hide Dialogue Camera Angles", getHandle(), 35, -1);
	hideSomeMenu->addNotifyItem("Hide Inspect Camera Angles", getHandle(), 36, -1);
	hideSomeMenu->addNotifyItem("Hide Room Camera Angles", getHandle(), 37, -1);

	int hideSpecificAngleIndex = cameraAnglesMenu->addSubMenu("Hide Specific", -1);

	_cameraAngleHideSpecific = cameraAnglesMenu->getSubMenu(hideSpecificAngleIndex);
	cameraAnglesMenu->addSeparator(-1);

	int createIndex = cameraAnglesMenu->addSubMenu("Create", -1);
	Menu *createAngleMenu = cameraAnglesMenu->getSubMenu(createIndex);

	createAngleMenu->addNotifyItem("Cinematic", getHandle(), 39, -1);
	createAngleMenu->addNotifyItem("Dialogue", getHandle(), 40, -1);
	createAngleMenu->addNotifyItem("Inspect", getHandle(), 41, -1);
	createAngleMenu->addNotifyItem("Room", getHandle(), 42, -1);

	int specialsIndex = constructMenu->addSubMenu("Specials", -1);
	Menu *specialsMenu = constructMenu->getSubMenu(specialsIndex);
	int walkerIndex = specialsMenu->addSubMenu("Walker Boundary", -1);
	Menu *walkerMenu = specialsMenu->getSubMenu(walkerIndex);

	walkerMenu->addNotifyItem("Show", getHandle(), 45, -1);
	walkerMenu->addNotifyItem("Hide", getHandle(), 46, -1);

	int lightIndex = specialsMenu->addSubMenu("Global Light", -1);
	Menu *lightMenu = specialsMenu->getSubMenu(lightIndex);

	lightMenu->addNotifyItem("Show", getHandle(), 49, -1);
	lightMenu->addNotifyItem("Hide", getHandle(), 50, -1);
	lightMenu->addSeparator(-1);
	lightMenu->addNotifyItem("Copy From Camera", getHandle(), 51, -1);
	constructMenu->addSeparator(-1);
	constructMenu->addNotifyItem("Exit Construction Mode", getHandle(), 53, -1);
	_menu->setVisible(true);
}

void DevControl::addEngineControl() {
	PrimitiveMgr *primitiveMgr = g_engine->getApp()->getPrimitiveMgr();

	addChildLast(primitiveMgr, true);

	if (!primitiveMgr->isVisible())
		primitiveMgr->setVisible(true);
}

void DevControl::rebuildPositionMenus() {
	Scene *scene = g_engine->getCurrentScene();

	_positions.clear();

	if (!scene) {
		warning("DevControl::rebuildPositionMenus(): there is no current scene");
		return;
	}

	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = scene->getSceneData()->getPositions();

	for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = positions.begin(); it != positions.end(); ++it)
		_positions.push_back(it->first);

	int32 count = _positions.size();
	if (count) {
		for (int32 i = 0; i < count; i++) {
			_positionShowSpecific->addNotifyItem(_positions[i].c_str(), getHandle(), ((uint16)i << 16) | 21, -1);
			_positionHideSpecific->addNotifyItem(_positions[i].c_str(), getHandle(), ((uint16)i << 16) | 23, -1);
		}
	} else {
		_positionShowSpecific->addTitleItem("<No Camera Angles>", -1);
		_positionHideSpecific->addTitleItem("<No Camera Angles>", -1);
	}
}

void DevControl::rebuildCameraAngleMenus() {
	static const int kAngleTypes[4] = { 2, 3, 0, 1 };
	static const char *const kAngleMenuNames[4] = {
		"Cinematic Camera Angles", "Dialogue Camera Angles", "Inspect Camera Angles", "Room Camera Angles"
	};
	int32 counts[4];

	_cameraAngles.clear();

	for (int i = 0; i < 4; i++)
		counts[i] = g_engine->getApp()->getCameraAngleMgr()->getAngleNamesByType(&_cameraAngles, kAngleTypes[i], true);

	if (_cameraAngles.size()) {
		int32 base = 0;

		for (int type = 0; type < 4; type++) {
			if (counts[type] <= 0)
				continue;

			int showIndex = _cameraAngleShowSpecific->addSubMenu(kAngleMenuNames[type], -1);
			Menu *showMenu = _cameraAngleShowSpecific->getSubMenu(showIndex);
			int hideIndex = _cameraAngleHideSpecific->addSubMenu(kAngleMenuNames[type], -1);
			Menu *hideMenu = _cameraAngleHideSpecific->getSubMenu(hideIndex);

			for (int32 i = base; i < base + counts[type]; i++) {
				showMenu->addNotifyItem(_cameraAngles[i].c_str(), getHandle(), ((uint16)i << 16) | 32, -1);
				hideMenu->addNotifyItem(_cameraAngles[i].c_str(), getHandle(), ((uint16)i << 16) | 0x26, -1);
			}

			base += counts[type];
		}
	} else {
		_cameraAngleShowSpecific->addTitleItem("<No Camera Angles>", -1);
		_cameraAngleHideSpecific->addTitleItem("<No Camera Angles>", -1);
	}
}

DevIndicator::DevIndicator(int modes, int options) : _moveResizeUtil(0xFFFF, 0xFFFF) {
	ClassInfo::registerObject("DevIndicator", this);

	initMoveResize(modes, options);
}

DevIndicator::DevIndicator(const Point &size, int modes, int options) : _moveResizeUtil(0xFFFF, 0xFFFF) {
	ClassInfo::registerObject("DevIndicator", this);

	_rect = Rect(0, 0, size.x, size.y);
	initMoveResize(modes, options);
}

DevIndicator::DevIndicator(int dynamicCtor) : ParentControl(dynamicCtor), Observer(dynamicCtor), GNotifyTarget(dynamicCtor), _moveResizeUtil(dynamicCtor), _contextMenu(nullptr) {
	ClassInfo::registerObject("DevIndicator", this);
}

DevIndicator::~DevIndicator() {
	ClassInfo::unregisterObject("DevIndicator", this);

	destroyContextMenu();
}

ClassInfo *DevIndicator::initClassInfo() {
	static const char *const parents[] = {"ParentControl", "Observer", "GNotifyTarget"};

	return new ClassInfo("DevIndicator", 1, 356, 500, reinterpret_cast<CreateInstanceFunction>(&DevIndicator::createInstance), reinterpret_cast<PersistCallbackFunction>(&DevIndicator::serializeFieldsCallback), nullptr, 3, parents);
}

void *DevIndicator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "DevIndicator", kInstanceKindHeap);
}

DevIndicator *DevIndicator::createInstance() {
	return new DevIndicator(0);
}

void DevIndicator::serializeFieldsCallback(DevIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DevIndicator::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "MoveResizeUtil", "DevIndicator");
	persist->persistInstanceReference("mContextMenu", (void **)&_contextMenu, ClassInfo::findByName("Menu"));
}

void DevIndicator::onDisable(int value) {
	_isActive = false;
	_moveResizeUtil.onCaptureLost(value);
}

int DevIndicator::onLeftDown(const Point *point) {
	if (forwardPointEvent(point, &EventHandler::onLeftDown))
		return 1;

	int result = _moveResizeUtil.startResize(point);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin))
		return 1;

	int result = _moveResizeUtil.startMove(point, delta, buttons);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDrag(const Point *point, const Point *delta, int buttons) {
	if (forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag))
		return 1;

	int result = _moveResizeUtil.updateDrag(point, delta, buttons);
	if (result)
		return 1;

	return result;
}

int DevIndicator::onDragEnd(const Point *point, int buttons) {
	if (forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd))
		return 1;

	int result = _moveResizeUtil.onMouseUp(point, buttons);
	if (result)
		return 1;

	return result;
}

void DevIndicator::draw(int surface, const RectList *clip) {
	ParentControl::draw(surface, clip);
	_moveResizeUtil.drawStats(surface, clip);
}

void DevIndicator::setRect(const Rect *rect) {
	Rect constrained;

	_moveResizeUtil.getConstrainedRect(&constrained, rect);
	Control::setRect(&constrained);
}

void DevIndicator::onGizmoChanged(Subject *gizmo) {
}

Menu *DevIndicator::buildMenu(MenuSpec *spec) {
	return nullptr;
}

void DevIndicator::requestRemoval() {
	KillIndicator *kill = new KillIndicator(this);
	CallbackMgr *callbackMgr = g_engine->getApp()->getCallbackMgr();
	Notify notify(callbackMgr->getHandle(), callbackMgr->addCallback(kill));

	g_engine->postNotify(&notify);
}

int DevIndicator::onRightClick(const Point *point, int buttons) {
	MenuSpec spec;

	g_engine->getApp()->getDevControl()->setMenuSpec(&spec);
	spec.orient = 1;
	destroyContextMenu();

	Menu *menu = buildMenu(&spec);
	if (!menu) {
		const Point origin(0, 0);

		menu = new Menu(&origin, &spec, nullptr, true);
	}

	_contextMenu = menu;
	menu->addTitleItem("Inspector", 0);
	menu->addSeparator(1);
	menu->addNotifyItem("Remove", GNotifyTarget::getHandle(), 1, -1);
	menu->moveTo(point);
	g_engine->getApp()->getDevControl()->addChildFirst(menu, true);

	if (!menu->isVisible())
		menu->setVisible(true);

	return 1;
}

CursorSpec *DevIndicator::getCursorAt(const Point *point) {
	CursorSpec *result = ParentControl::getCursorAt(point);
	if (!result)
		return _moveResizeUtil.getCursorAt(point);

	return result;
}

void DevIndicator::onNotifyTarget(int code) {
	if (code == 1)
		requestRemoval();
}

void DevIndicator::onSubjectDestroyed(Subject *subject) {
	requestRemoval();
}

void DevIndicator::onSubjectChanged(Subject *subject) {
	onGizmoChanged(subject);
}

void DevIndicator::initMoveResize(int modes, int options) {
	Rect clientRect;

	_moveResizeUtil.setControl(this);
	_moveResizeUtil.setModes(modes);
	_moveResizeUtil.setOptions(options);
	g_engine->getApp()->getDevControl()->getClientRect(&clientRect);
	_moveResizeUtil.setConstrainRect(&clientRect);
	_contextMenu = nullptr;
	_sparseRects = true;
}

void DevIndicator::destroyContextMenu() {
	if (_contextMenu) {
		g_engine->getApp()->getDevControl()->removeChild(_contextMenu);
		delete _contextMenu;
		_contextMenu = nullptr;
	}
}

KillIndicator::KillIndicator(DevIndicator *indicator) : _indicator(indicator) {
	ClassInfo::registerObject("KillIndicator", this);
}

KillIndicator::KillIndicator(int dynamicCtor) : _indicator(nullptr) {
	ClassInfo::registerObject("KillIndicator", this);
}

KillIndicator::~KillIndicator() {
	ClassInfo::unregisterObject("KillIndicator", this);
}

ClassInfo *KillIndicator::initClassInfo() {
	static const char *const parents[] = {"Callback"};

	return new ClassInfo("KillIndicator", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&KillIndicator::createInstance), reinterpret_cast<PersistCallbackFunction>(&KillIndicator::serializeFieldsCallback), nullptr, 1, parents);
}

void *KillIndicator::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "KillIndicator", kInstanceKindHeap);
}

KillIndicator *KillIndicator::createInstance() {
	return new KillIndicator(0);
}

void KillIndicator::serializeFieldsCallback(KillIndicator *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void KillIndicator::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mIndicator", (void **)&_indicator, ClassInfo::findByName("DevIndicator"));
}

void KillIndicator::execute() {
	g_engine->getApp()->getDevControl()->removeIndicator(_indicator);
}

} // End of namespace Gk3
