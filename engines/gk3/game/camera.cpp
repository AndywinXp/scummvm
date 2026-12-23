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
#include "gk3/events/action_event.h"
#include "gk3/events/event1029.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/camera_controller_popper.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/user_scene_controller.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

void Camera::BoundaryMeshArray::deleteItem(void *item) {
	delete static_cast<BoundaryMesh *>(item);
}

Camera::Camera() : StackedHookControl(g_engine->getScreenRectCopy()), _smoothMotion(true), _useBoundaries(true), _defaultDialogueAngle(nullptr), _front(0.0f), _back(0.0f), _viewRect(Rect::zero), _cinematicsEnabled(g_engine->getRegistry()->getCinematics()), _forceCameraCuts(false), _lastInspectCut(false), _cinematicsController(nullptr), _lastObject(nullptr), _cameraOnlyController(nullptr) {
	_boundaryModels.setOwnsItems(true);

	pushController(new UserSceneController(), true);
	setVisible(true);
}

Camera::Camera(int dynamicCtor) : StackedHookControl(dynamicCtor), _smoothMotion(false), _useBoundaries(false), _currentAngle(dynamicCtor), _targetAngle(dynamicCtor), _sceneAngle(dynamicCtor), _dialogueAngle(dynamicCtor), _defaultDialogueAngle(nullptr), _front(0.0f), _back(0.0f), _viewRect(Rect::zero), _cinematicsEnabled(false), _forceCameraCuts(false), _lastInspectCut(false), _cinematicsController(nullptr), _lastObject(nullptr), _preInspectAngle(dynamicCtor), _cameraOnlyController(nullptr) {
	_boundaryModels.setOwnsItems(true);
}

Camera::~Camera() {
	delete _cinematicsController;

	if (_boundaryModels.getOwnsItems())
		_boundaryModels.deleteAll();
}

Camera *Camera::createInstance() {
	return new Camera(0);
}

void Camera::serializeFieldsCallback(Camera *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Camera::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;

	persist->persistBoolDeque("mOwnedStack", &_ownedStack, 1);
	Persist::persistBool(persist, "mUseBoundaries", &_useBoundaries, &defaultFalse);
	persist->persistModelHandleArray("mExtraBoundaryModels", &_extraBoundaryModels, 1);
	persist->persistBoolDeque("mExtraIsStatics", &_extraIsStatics, 1);

	if (Gk3Engine::isDeveloperMode()) {
		ClassInfo *cameraClass = ClassInfo::findByName("Camera");
		ClassInfo *angleClass = ClassInfo::findByName("CameraAngle");

		persist->logMember(this, cameraClass, &_currentAngle, angleClass);
		persist->logMember(this, cameraClass, &_targetAngle, angleClass);
		persist->logMember(this, cameraClass, &_sceneAngle, angleClass);
		persist->logMember(this, cameraClass, &_dialogueAngle, angleClass);
	}

	persist->persistInstanceReference("mDefaultDialogueAngle", (void **)&_defaultDialogueAngle, ClassInfo::findByName("CameraAngle"));
	Persist::persistValue(persist, "mFront", &_front, &defaultZeroFloat);
	Persist::persistValue(persist, "mBack", &_back, &defaultZeroFloat);
	Persist::serializeRect(persist, "mViewRect", &_viewRect.left, &Rect::zero.left);

	if (!persist->isSaving())
		_cinematicsEnabled = g_engine->getRegistry()->getCinematics();

	Persist::persistBool(persist, "mbForceCameraCuts", &_forceCameraCuts, &defaultFalse);
	Persist::persistBool(persist, "mbLastInspectCut", &_lastInspectCut, &defaultFalse);
	persist->persistPointer("pCinematicsController", &_cinematicsController);
	persist->persistInstanceReference("mLastObject", (void **)&_lastObject, ClassInfo::findByName("ModelObject"));

	if (Gk3Engine::isDeveloperMode())
		persist->logMember(this, ClassInfo::findByName("Camera"), &_preInspectAngle, ClassInfo::findByName("CameraAngle"));

	persist->persistInstanceReference("mCameraOnlyController", (void **)&_cameraOnlyController, ClassInfo::findByName("CameraController"));
	persist->persistPointerDeque("mControllerPoppers", &_controllerPoppers, false, "CameraControllerPopper");

	if (!persist->isSaving()) {
		_boundaryModels.deleteAll();

		for (int32 i = 0; i < _extraBoundaryModels.getCount(); i++) {
			int handle = (int)(intptr)*_extraBoundaryModels.elementAt(i);
			bool isStatic = false;

			if ((uint32)i < _extraIsStatics.size())
				isStatic = _extraIsStatics[i];
			else
				warning("Camera::serializeFields(): no static flag for the extra boundary model %d", i);

			BoundaryMesh *mesh = g_engine->createBoundaryMesh((uint16)handle, 0);

			mesh->setUserValue(!isStatic);
			_boundaryModels.add(mesh);
		}

		_smoothMotion = g_engine->getRegistry()->getCameraGlide();
	}
}

void Camera::invalidate() {
	if (_hook)
		HookControl::invalidate();
}

void Camera::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);

	for (int32 i = (int32)_hookStack.size() - 1; i >= 0; i--)
		_hookStack[i]->setRect(newRect);
}

void Camera::captureCurrentView() {
	float pitch = g_engine->getCameraPitch();
	float heading = g_engine->getCameraHeading();
	float fov;

	_targetAngle.spec.horizAngle = heading;
	_targetAngle.spec.vertAngle = pitch;
	_targetAngle.spec.target = *g_engine->getCameraTarget();
	_targetAngle.spec.distance = g_engine->getCameraDistance();
	g_engine->getViewport(&_viewRect, &_front, &_back, &fov);
	_targetAngle.spec.fov = fov;
	_targetAngle.notifyObservers();
	_currentAngle.copySpecFrom(&_targetAngle);
}

void Camera::setFov(float fov) {
	_targetAngle.spec.fov = fov;
	_targetAngle.notifyObservers();
	applyAngle(false, false);
}

void Camera::setFront(float front) {
	_front = front;
	g_engine->setViewport(&_viewRect, _front, _back, _targetAngle.spec.getEffectiveFov(), 1);
	syncAndRefresh();
}

void Camera::setBack(float back) {
	_back = back;
	g_engine->setViewport(&_viewRect, _front, _back, _targetAngle.spec.getEffectiveFov(), 1);
	syncAndRefresh();
}

void Camera::syncAndRefresh() {
	Scene *scene = g_engine->getCurrentScene();

	captureCurrentView();

	if (scene)
		scene->onCameraChanged();
	else
		warning("Camera::syncAndRefresh(): no scene is loaded");
}

void Camera::setViewRect(const Rect *rect, bool force) {
	if (_viewRect != *rect || force) {
		_viewRect = *rect;
		setRect(&_viewRect);
		g_engine->setViewport(&_viewRect, _front, _back, _currentAngle.spec.getEffectiveFov(), 1);

		if (g_engine->getCurrentScene())
			syncAndRefresh();
	}
}

void Camera::setDefaultDialogueAngle(const char *name) {
	_defaultDialogueAngle = g_engine->getApp()->getCameraAngleMgr()->getAngle(name);
}

void Camera::setCinematicsEnabled(bool value, bool sendEvent) {
	App *app = g_engine->getApp();

	_cinematicsEnabled = value;
	g_engine->getRegistry()->setCinematics(value);

	if (_cinematicsEnabled) {
		bool hasAction = !app->getActionMgr()->getCurrentAction()->hasNoNoun();
		CameraAngle angle;
		CameraAngle *source = nullptr;

		if (g_engine->hasCurrentConversation() && app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() > 0)
			source = &_dialogueAngle;
		else if (hasAction)
			source = &_sceneAngle;

		if (source) {
			angle.copySpecFrom(source);
			cutTo(&angle, false, true);
		}
	} else {
		if (g_engine->hasCurrentConversation() && app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() > 0) {
			if (_defaultDialogueAngle)
				cutTo(_defaultDialogueAngle, false, true);
		}

		setFov(0.0f);
	}

	if (sendEvent)
		Gk3Engine::sendEventToInterface(Event1029::makeTag0(1, value));
}

void Camera::pushController(CameraController *controller, bool owned) {
	if (_ownedStack.size()) {
		while (true) {
			if (_hookStack.empty()) {
				warning("Camera::pushController(): the controller stack is empty");
				break;
			}

			CameraController *top = (CameraController *)_hookStack.back();
			if (!top->getCanAbort())
				break;

			top->onAborted();
			detachPoppersOf(top);
			popController();
		}
	}

	Rect rect = _rect;

	controller->applyRect(&rect);
	controller->setVisible(true);
	pushHook(controller);
	_ownedStack.push_back(owned);
}

void Camera::popControllersThrough(CameraController *controller) {
	bool found = false;

	for (uint32 i = 0; i < _hookStack.size(); i++) {
		if ((CameraController *)_hookStack[i] == controller) {
			found = true;
			break;
		}
	}

	if (!found) {
		warning("Camera::popControllersThrough(): the controller is not on the stack");
		return;
	}

	while ((CameraController *)_hookStack.back() != controller)
		popController();

	popController();
}

void Camera::popAllControllers() {
	while (!_ownedStack.empty()) {
		if (_hookStack.empty()) {
			warning("Camera::popAllControllers(): the controller stack is empty while the ownership stack is not");
			return;
		}

		popControllersThrough((CameraController *)_hookStack.back());
	}
}

void Camera::popToBaseController() {
	while (_ownedStack.size() > 1) {
		uint32 hookCount = _hookStack.size();

		popController();

		if (_hookStack.size() == hookCount)
			break;
	}

	_cameraOnlyController = nullptr;
}

void Camera::addControllerPopper(CameraControllerPopper *popper) {
	_controllerPoppers.push_back(popper);
}

void Camera::detachPoppersOf(CameraController *controller) {
	for (uint32 i = 0; i < _controllerPoppers.size(); i++) {
		if (_controllerPoppers[i]->_controller == controller) {
			_controllerPoppers[i]->_controller = nullptr;
			_controllerPoppers.remove_at(i);
			return;
		}
	}
}

void Camera::removePopper(CameraControllerPopper *popper) {
	for (uint32 i = 0; i < _controllerPoppers.size(); i++) {
		if (_controllerPoppers[i] == popper) {
			_controllerPoppers.remove_at(i);
			return;
		}
	}
}

void Camera::popController() {
	if (_hookStack.empty()) {
		warning("Camera::popController(): the controller stack is empty");
		return;
	}

	CameraController *top = (CameraController *)_hookStack.back();

	popHook();

	if (_ownedStack.empty()) {
		warning("Camera::popController(): no ownership flag for the controller");
		return;
	}

	bool owned = _ownedStack.back();
	if (owned && top)
		delete top;

	_ownedStack.pop_back();
}

void Camera::setForceCameraCuts(bool force) {
	if (force != _forceCameraCuts) {
		_forceCameraCuts = force;
		Gk3Engine::sendEventToInterface(ActionEvent::create(force ? 12 : 13));
	}
}

} // End of namespace Gk3
