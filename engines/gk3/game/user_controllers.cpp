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

#include "common/system.h"

#include "gk3/gk3.h"
#include "gk3/game/camera.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kHalfTurn = 3.1415927f;
static const float kBoostFactor = 2.0f;
static const int kKeyMotionSpeed = 12;
static const uint32 kSmoothReferenceStepMs = 33;
static const uint32 kSmoothMaxStepMs = 100;
static const float kSmoothRotateFactor = 1.25f;
static const float kSmoothTranslateFactor = 0.75f;
static const int kPitchCameraModKey = 29;
static const int kLevelCameraModKey = 30;
static const int kFastCameraModKey = 31;
static const int kLevelCameraKey = 25;

UserCameraController::UserCameraController(const char *name) : CameraController(name), _keyMotion(false), _mouseMotion(false), _motionScale(1.0f), _rotateFactor(1.0f), _translateFactor(1.0f), _lastKeyPoll(0) {
	ClassInfo::registerObject("UserCameraController", this);

	_keyHistory[0] = Point(0, 0);
	_keyHistory[1] = Point(0, 0);
}

UserCameraController::UserCameraController(int dynamicCtor) : CameraController(dynamicCtor), _keyMotion(false), _mouseMotion(false), _motionScale(1.0f), _rotateFactor(1.0f), _translateFactor(1.0f), _lastKeyPoll(0) {
	ClassInfo::registerObject("UserCameraController", this);

	_keyHistory[0] = Point(0, 0);
	_keyHistory[1] = Point(0, 0);
}

UserCameraController::~UserCameraController() {
	ClassInfo::unregisterObject("UserCameraController", this);
}

void *UserCameraController::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "UserCameraController", kInstanceKindHeap);
}

void UserCameraController::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *UserCameraController::initClassInfo() {
	static const char *const parents[] = {"CameraController"};

	return new ClassInfo("UserCameraController", 1, 240, 500, reinterpret_cast<CreateInstanceFunction>(&UserCameraController::createInstance), reinterpret_cast<PersistCallbackFunction>(&UserCameraController::serializeFieldsCallback), nullptr, 1, parents);
}

UserCameraController *UserCameraController::createInstance() {
	return new UserCameraController(0);
}

void UserCameraController::serializeFieldsCallback(UserCameraController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void UserCameraController::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistBool(persist, "mKeyMotion", &_keyMotion, &defaultFalse);
	Persist::persistBool(persist, "mMouseMotion", &_mouseMotion, &defaultFalse);
	persist->persistPointRange("mKeyHistory", &_keyHistory[0].x, &_keyHistory[1].x + 2, 1);
}

void UserCameraController::invalidate() {
}

void UserCameraController::onDisable(int value) {
	_isActive = false;
	endMouseMotion();
	endKeyMotion();
}

void UserCameraController::onGameProgressEvent(int value) {
	if (value == 12) {
		endMouseMotion();
		endKeyMotion();
	}
}

int UserCameraController::pollKeys() {
	int keyFlags = g_engine->getCameraKeyFlags();
	int32 x = 0;
	int32 y = 0;

	if (!g_engine->getApp()->getCamera()->_forceCameraCuts) {
		if ((keyFlags & 4) != 0)
			x = kKeyMotionSpeed;

		if ((keyFlags & 8) != 0)
			x -= kKeyMotionSpeed;

		int vertical = keyFlags & 0x30;
		if (vertical == 0x30)
			y = kKeyMotionSpeed;
		else if (vertical == 0x10)
			y = -kKeyMotionSpeed;

		if (x == 0 && y == 0) {
			_keyHistory[0].x /= 2;
			_keyHistory[0].y /= 2;
		}

		x = (x + _keyHistory[0].x + _keyHistory[1].x) / 3;
		y = (y + _keyHistory[0].y + _keyHistory[1].y) / 3;
		if (x != 0 || y != 0) {
			if (g_engine->getSmoothCameraControls()) {
				uint32 now = g_system->getMillis();
				uint32 elapsed = _lastKeyPoll ? now - _lastKeyPoll : kSmoothReferenceStepMs;

				_motionScale = (float)MIN<uint32>(elapsed, kSmoothMaxStepMs) / (float)kSmoothReferenceStepMs;
				_rotateFactor = kSmoothRotateFactor;
				_translateFactor = kSmoothTranslateFactor;
				_lastKeyPoll = now;
			}

			beginKeyMotion();
			applyInputMotion(x, y, g_engine->getAsyncModifierFlags());
			_motionScale = 1.0f;
			_rotateFactor = 1.0f;
			_translateFactor = 1.0f;
		} else {
			_lastKeyPoll = 0;
			endKeyMotion();
		}
	}

	_keyHistory[0].x = _keyHistory[1].x;
	_keyHistory[0].y = _keyHistory[1].y;
	_keyHistory[1].x = x;
	_keyHistory[1].y = y;
	return 0;
}

void UserCameraController::beginMouseMotion() {
	if (!_mouseMotion) {
		if (g_engine->getCurrentScene())
			g_engine->getCurrentScene()->onCameraMotionBegin();

		_mouseMotion = true;
	}
}

void UserCameraController::endMouseMotion() {
	if (_mouseMotion) {
		_mouseMotion = false;

		if (!_keyMotion && g_engine->getCurrentScene())
			g_engine->getCurrentScene()->onCameraMotionEnd();
	}
}

void UserCameraController::beginKeyMotion() {
	if (!_keyMotion) {
		if (g_engine->getCurrentScene())
			g_engine->getCurrentScene()->onCameraMotionBegin();

		_keyMotion = true;
	}
}

void UserCameraController::endKeyMotion() {
	if (_keyMotion) {
		_keyMotion = false;

		if (!_mouseMotion && g_engine->getCurrentScene())
			g_engine->getCurrentScene()->onCameraMotionEnd();
	}
}

void UserCameraController::applyInputMotion(int32 dx, int32 dy, int flags) {
	Camera *camera = g_engine->getApp()->getCamera();
	UITranslator *translator = g_engine->getApp()->getInterfaceMgr()->getUITranslator();
	int mode = 0;

	if (g_engine->isKeyDown(translator->getKeyBinding(kPitchCameraModKey))) {
		mode = 2;
	} else if (g_engine->isKeyDown(translator->getKeyBinding(kLevelCameraModKey))) {
		mode = 3;
	} else if ((flags & 7) != 0) {
		if ((flags & 4) != 0)
			mode = 3;
		else if ((flags & 2) != 0)
			mode = 1;
	}

	float horizontal = (float)dx * _motionScale;
	float vertical = (float)dy * _motionScale;

	if (g_engine->isKeyDown(translator->getKeyBinding(kFastCameraModKey))) {
		horizontal = kBoostFactor * horizontal;
		vertical = kBoostFactor * vertical;
	}

	bool moved = false;

	if (fabs(horizontal) >= kApproxEqualTolerance) {
		moved = true;

		if (mode <= 2) {
			float turn = (float)(kHalfTurn * horizontal * _rotateFactor / (double)g_engine->getScreenWidth());

			camera->rotateView(4, turn, false);
		} else {
			camera->translate(4, horizontal * _translateFactor, false);
		}
	}

	if (fabs(vertical) >= kApproxEqualTolerance) {
		moved = true;

		switch (mode) {
		case 0:
			camera->translate(3, vertical * _translateFactor, false);
			break;
		case 1:
			camera->translateTowardTarget(3, vertical * _translateFactor, false);
			break;
		case 2: {
			float pitch = (float)-(kHalfTurn * vertical / (double)g_engine->getScreenHeight());

			camera->rotateView(0x30, pitch, false);
			break;
		}
		default:
			camera->translate(0x30, vertical * _translateFactor, false);
			break;
		}
	}

	if (moved)
		camera->applyAngle(false, false);
}

UserSceneController::UserSceneController() : UserCameraController("UserSceneController"), _lockedDrag() {
	ClassInfo::registerObject("UserSceneController", this);

	_lockedDrag.setControl(this);
}

UserSceneController::UserSceneController(int dynamicCtor) : UserCameraController(dynamicCtor), _lockedDrag(dynamicCtor) {
	ClassInfo::registerObject("UserSceneController", this);
}

UserSceneController::~UserSceneController() {
	ClassInfo::unregisterObject("UserSceneController", this);
}

void *UserSceneController::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "UserSceneController", kInstanceKindHeap);
}

void UserSceneController::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ClassInfo *UserSceneController::initClassInfo() {
	static const char *const parents[] = {"UserCameraController"};

	return new ClassInfo("UserSceneController", 1, 260, 500, reinterpret_cast<CreateInstanceFunction>(&UserSceneController::createInstance), reinterpret_cast<PersistCallbackFunction>(&UserSceneController::serializeFieldsCallback), nullptr, 1, parents);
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

void UserSceneController::onGameProgressEvent(int value) {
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
