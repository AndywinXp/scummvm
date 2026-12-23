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

#include "gk3/gk3.h"
#include "gk3/game/camera.h"
#include "gk3/game/user_scene_controller.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int kLevelCameraKey = 25;

UserSceneController::UserSceneController() : UserCameraController("UserSceneController"), _lockedDrag() {
	_lockedDrag.setControl(this);
}

UserSceneController::UserSceneController(int dynamicCtor) : UserCameraController(dynamicCtor), _lockedDrag(dynamicCtor) {
}

UserSceneController::~UserSceneController() {
}

UserSceneController *UserSceneController::createInstance() {
	return new UserSceneController(0);
}

void UserSceneController::serializeFieldsCallback(UserSceneController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void UserSceneController::serializeFields(Persist *persist, int version) {
	if (Gk3Engine::isDeveloperMode())
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "UserSceneController");
}

void UserSceneController::invalidate() {
}

int UserSceneController::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (!g_engine->getApp()->getCamera()->_forceCameraCuts) {
		_lockedDrag.start();
		beginMouseMotion();
		return 1;
	}

	return 0;
}

int UserSceneController::onDrag(const Point *point, const Point *delta, int buttons) {
	if (_lockedDrag.hasCapture()) {
		if (delta->x != 0 || delta->y != 0)
			applyInputMotion(delta->x, -delta->y, buttons);

		return 1;
	}

	return 0;
}

int UserSceneController::onDragEnd(const Point *point, int buttons) {
	_lockedDrag.stop(false);
	endMouseMotion();
	return 1;
}

void UserSceneController::onEvent(int id) {
	_lockedDrag.onCaptureLost(id);

	if (id >= 1026 && id <= 1027) {
		endMouseMotion();
		endKeyMotion();
	}
}

void UserSceneController::onGameEvent(int value) {
	if (value == 12) {
		if (_lockedDrag.hasCapture())
			_lockedDrag.stop(false);

		endMouseMotion();
		endKeyMotion();
	}
}

void UserSceneController::onDisable(int value) {
	UserCameraController::onDisable(value);
	_lockedDrag.stop(false);
}

void UserSceneController::update(uint32 now) {
	_lockedDrag.recenterMouse(now);
}

int UserSceneController::onChar(int key, int modifiers) {
	UITranslator *translator = g_engine->getApp()->getInterfaceMgr()->getUITranslator();
	if (key == translator->getKeyBinding(kLevelCameraKey)) {
		g_engine->getApp()->getCamera()->resetPitchAndClampHeight();
		return 1;
	}

	return 0;
}

} // End of namespace Gk3
