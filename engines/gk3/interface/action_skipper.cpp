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
#include "gk3/game/camera.h"
#include "gk3/game/game_state.h"
#include "gk3/interface/action_skipper.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ActionSkipper::ActionSkipper() : HookControl(g_engine->getScreenRect()) {
	ClassInfo::registerObject("ActionSkipper", this);

	setVisible(true);
	enable();
	setRect(g_engine->getScreenRect());

	_owner = InterfaceMgr::getTopOrPendingLayer();
	_owner->addChildFirst(this, true);

	App *app = g_engine->getApp();
	if (!app->getCamera()->isCinematicsEnabled() && (g_engine->isChineseBuild() || app->getLayerMgr()->getTopLayerIndex() == 15))
		setHook(g_engine->getApp()->getCamera(), true);

	setCursorByName("c_playaction");
}

ActionSkipper::ActionSkipper(int dynamicCtor) : HookControl(dynamicCtor), _owner(nullptr) {
	ClassInfo::registerObject("ActionSkipper", this);
}

ActionSkipper::~ActionSkipper() {
	ClassInfo::unregisterObject("ActionSkipper", this);

	Control::setVisible(false);

	if (_owner)
		_owner->removeChild(this);
	else
		warning("ActionSkipper::~ActionSkipper(): no owner layer");
}

ClassInfo *ActionSkipper::initClassInfo() {
	static const char *const parents[] = {"HookControl"};

	return new ClassInfo("ActionSkipper", 1, 84, 500, reinterpret_cast<CreateInstanceFunction>(&ActionSkipper::createInstance), reinterpret_cast<PersistCallbackFunction>(&ActionSkipper::serializeFieldsCallback), nullptr, 1, parents);
}

void *ActionSkipper::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ActionSkipper", kInstanceKindHeap);
}

void ActionSkipper::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ActionSkipper *ActionSkipper::createInstance() {
	return new ActionSkipper(0);
}

void ActionSkipper::serializeFieldsCallback(ActionSkipper *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActionSkipper::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mOwner", (void **)&_owner, ClassInfo::findByName("Layer"));
}

int ActionSkipper::onLeftDown(const Point *point) {
	HookControl::onLeftDown(point);
	return 1;
}

int ActionSkipper::onMiddleDown(const Point *point) {
	HookControl::onMiddleDown(point);
	return 1;
}

int ActionSkipper::onRightDown(const Point *point) {
	HookControl::onRightDown(point);
	return 1;
}

int ActionSkipper::onMouseMove(const Point *point) {
	HookControl::onMouseMove(point);
	return 1;
}

int ActionSkipper::onLeftUp(const Point *point) {
	HookControl::onLeftUp(point);
	return 1;
}

int ActionSkipper::onMiddleUp(const Point *point) {
	HookControl::onMiddleUp(point);
	return 1;
}

int ActionSkipper::onRightUp(const Point *point) {
	HookControl::onRightUp(point);
	return 1;
}

int ActionSkipper::pollKeys() {
	HookControl::pollKeys();
	return 1;
}

int ActionSkipper::onKeyUp(int key, int modifiers) {
	if (_hook)
		_hook->onKeyUp(key, modifiers);

	return 1;
}

int ActionSkipper::onChar(int key, int modifiers) {
	if (_hook)
		_hook->onChar(key, modifiers);

	return 1;
}

int ActionSkipper::onLeftClick(const Point *point, int buttons) {
	if (_hook)
		_hook->onLeftClick(point, buttons);

	return 1;
}

int ActionSkipper::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onMouseMoveWithButtons(point, delta, buttons);

	return 1;
}

int ActionSkipper::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onDragBegin(point, delta, buttons);

	return 1;
}

int ActionSkipper::onDrag(const Point *point, const Point *delta, int buttons) {
	if (_hook)
		_hook->onDrag(point, delta, buttons);

	return 1;
}

int ActionSkipper::onDragEnd(const Point *point, int buttons) {
	if (_hook)
		_hook->onDragEnd(point, buttons);

	return 1;
}

void ActionSkipper::invalidate() {
	if (_hook)
		HookControl::invalidate();
}

int ActionSkipper::onKeyDown(int key, int modifiers) {
	App *app = g_engine->getApp();
	if (key == app->getInterfaceMgr()->getUITranslator()->getKeyBinding(12) && !app->getGameState()->isStateTwo() && !g_engine->isTimePaused()) {
		GameState::skipCurrentAction();
		return 1;
	}

	return 0;
}

void ActionSkipper::onSettingChangedEvent(int kind, void *data) {
	if (kind == 1) {
		if (*(uint8 *)data)
			clearHook();
		else
			setHook(g_engine->getApp()->getCamera(), true);
	}
}

} // End of namespace Gk3
