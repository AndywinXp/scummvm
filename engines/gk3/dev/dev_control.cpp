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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/camera_angle_gizmo.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/dev_indicator.h"
#include "gk3/dev/gizmo.h"
#include "gk3/dev/global_light_gizmo.h"
#include "gk3/dev/position_gizmo.h"
#include "gk3/dev/primitive_mgr.h"
#include "gk3/dev/text_indicator.h"
#include "gk3/dev/viewport_indicator.h"
#include "gk3/dev/walker_boundary_gizmo.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/interface/menu.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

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
}

DevControl::~DevControl() {
	removeAllGizmos();
	removeAllIndicators();
	delete _menu;
	_menu = nullptr;
	_cameraAngles.clear();
	_positions.clear();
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

} // End of namespace Gk3
