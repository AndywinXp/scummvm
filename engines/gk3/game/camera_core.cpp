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

#include "common/array.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/vector3.h"
#include "gk3/events/game_progress_event.h"
#include "gk3/events/interface_event.h"
#include "gk3/events/setting_changed_event.h"
#include "gk3/game/action_data.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/camera_bounds.h"
#include "gk3/game/camera_controller.h"
#include "gk3/game/camera_controller_popper.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/glide_controller.h"
#include "gk3/game/inspect_glide_controller.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/user_scene_controller.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const float kEnclosureHeightMargin = 50.0f;
static const double kApproxEqualTolerance = 0.0000009999999974752427;
static const float kQuarterTurn = 1.5707964f;
static const float kMinPitch = -1.5533431f;
static const float kMaxPitch = 1.5533431f;
static const float kHeightClamp = 60.0f;
static const float kFocusDistance = 20.0f;
static const float kConstrainDistance = 10.0f;
static const double kHeightTolerance = 6.0;

void Camera::BoundaryMeshArray::deleteItem(void *item) {
	delete static_cast<BoundaryMesh *>(item);
}

Camera::Camera() : StackedHookControl(g_engine->getScreenRectCopy()), _smoothMotion(true), _useBoundaries(true), _defaultDialogueAngle(nullptr), _front(0.0f), _back(0.0f), _viewRect(Rect::zero), _cinematicsEnabled(g_engine->getRegistry()->getCinematics()), _forceCameraCuts(false), _lastInspectCut(false), _cinematicsController(nullptr), _lastObject(nullptr), _cameraOnlyController(nullptr) {
	ClassInfo::registerObject("Camera", this);

	_boundaryModels.setOwnsItems(true);

	pushController(new UserSceneController(), true);
	setVisible(true);
}

Camera::Camera(int dynamicCtor) : StackedHookControl(dynamicCtor), _smoothMotion(false), _useBoundaries(false), _currentAngle(dynamicCtor), _targetAngle(dynamicCtor), _sceneAngle(dynamicCtor), _dialogueAngle(dynamicCtor), _defaultDialogueAngle(nullptr), _front(0.0f), _back(0.0f), _viewRect(Rect::zero), _cinematicsEnabled(false), _forceCameraCuts(false), _lastInspectCut(false), _cinematicsController(nullptr), _lastObject(nullptr), _preInspectAngle(dynamicCtor), _cameraOnlyController(nullptr) {
	ClassInfo::registerObject("Camera", this);

	_boundaryModels.setOwnsItems(true);
}

Camera::~Camera() {
	ClassInfo::unregisterObject("Camera", this);

	delete _cinematicsController;

	if (_boundaryModels.getOwnsItems())
		_boundaryModels.deleteAll();
}

void *Camera::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Camera", kInstanceKindHeap);
}

ClassInfo *Camera::initClassInfo() {
	static const char *const parents[] = {"StackedHookControl"};

	return new ClassInfo("Camera", 6, 652, 500, reinterpret_cast<CreateInstanceFunction>(&Camera::createInstance), reinterpret_cast<PersistCallbackFunction>(&Camera::serializeFieldsCallback), nullptr, 1, parents);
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
		Gk3Engine::sendEventToInterface(SettingChangedEvent::makeTag0(1, value));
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
		Gk3Engine::sendEventToInterface(GameProgressEvent::create(force ? 12 : 13));
	}
}

CameraController::CameraController(const char *name) : ParentControl(), _name(name), _canAbort(false) {
	ClassInfo::registerObject("CameraController", this);
}

CameraController::CameraController(int dynamicCtor) : ParentControl(dynamicCtor), _canAbort(false) {
	ClassInfo::registerObject("CameraController", this);
}

CameraController::~CameraController() {
	ClassInfo::unregisterObject("CameraController", this);
}

ClassInfo *CameraController::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("CameraController", 1, 220, 200, nullptr, reinterpret_cast<PersistCallbackFunction>(&CameraController::serializeFieldsCallback), nullptr, 1, parents);
}

void CameraController::serializeFieldsCallback(CameraController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraController::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;

	Persist::persistString(persist, "mName", &_name);
	Persist::persistBool(persist, "mCanAbort", &_canAbort, &defaultFalse);
}

void CameraController::applyRect(const Rect *rect) {
	setRect(rect);
}

bool CameraController::getCanAbort() const {
	return _canAbort;
}

Common::String CameraController::getName() const {
	return _name;
}

void CameraController::onAborted() {
}

CameraControllerPopper::CameraControllerPopper(CameraController *controller) : Callback(), _controller(controller) {
	ClassInfo::registerObject("CameraControllerPopper", this);
}

CameraControllerPopper::CameraControllerPopper(int dynamicCtor) : Callback(), _controller(nullptr) {
	ClassInfo::registerObject("CameraControllerPopper", this);
}

CameraControllerPopper::~CameraControllerPopper() {
	ClassInfo::unregisterObject("CameraControllerPopper", this);
}

void *CameraControllerPopper::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "CameraControllerPopper", kInstanceKindHeap);
}

ClassInfo *CameraControllerPopper::initClassInfo() {
	static const char *const parents[] = {"Callback"};

	return new ClassInfo("CameraControllerPopper", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&CameraControllerPopper::createInstance), reinterpret_cast<PersistCallbackFunction>(&CameraControllerPopper::serializeFieldsCallback), nullptr, 1, parents);
}

CameraControllerPopper *CameraControllerPopper::createInstance() {
	return new CameraControllerPopper(0);
}

void CameraControllerPopper::serializeFieldsCallback(CameraControllerPopper *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void CameraControllerPopper::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mController", (void **)&_controller, ClassInfo::findByName("CameraController"));
}

void CameraControllerPopper::execute() {
	if (_controller) {
		Camera *camera = g_engine->getApp()->getCamera();

		camera->popControllersThrough(_controller);
		camera->removePopper(this);
	}
}

bool CameraBounds::persist(Persist *persist, const char *name) {
	persist->enterState4(name);

	bool result = persist->serializeStringVector("names", &names, 2);

	if (!persist->persistBoolDeque("bIsDynamics", &isDynamics, 2))
		result = false;

	persist->leaveState4();
	return result;
}

void Camera::setUseBoundaries(bool enable) {
	if (enable && g_engine->getCurrentScene()->getSceneData()->getCameraBoundModels()->getCount() <= 0 && _extraBoundaryModels.getCount() <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Camera::setUseBoundaries(): attempted to enable camera boundaries when no boundaries exist");
	} else {
		_useBoundaries = enable;
	}
}

void Camera::addExtraBoundaryModel(int model, bool isStatic) {
	if (!hasBoundaryModel(model, false)) {
		_extraBoundaryModels.add((void *)(intptr)model);
		_extraIsStatics.push_back(isStatic);

		BoundaryMesh *mesh = g_engine->createBoundaryMesh((uint16)model, 0);

		mesh->setUserValue(!isStatic);
		_boundaryModels.add(mesh);
	}
}

void Camera::removeExtraBoundaryModel(int model) {
	if (hasBoundaryModel(model, true)) {
		int32 index = _extraBoundaryModels.indexOf((void *)(intptr)model);

		_extraBoundaryModels.removeAt(index);

		if ((uint32)index < _extraIsStatics.size())
			_extraIsStatics.remove_at(index);
		else
			warning("Camera::removeExtraBoundaryModel(): no static flag for the extra boundary model %d", index);

		if (index < _boundaryModels.getCount()) {
			BoundaryMesh *mesh = static_cast<BoundaryMesh *>(*_boundaryModels.elementAt(index));

			delete mesh;
			_boundaryModels.removeAt(index);
		} else {
			warning("Camera::removeExtraBoundaryModel(): no boundary mesh for the extra boundary model %d", index);
		}
	}
}

void Camera::clearExtraBoundaryModels() {
	if (_extraBoundaryModels.getCount() > 0) {
		_extraBoundaryModels.removeAll();
		_extraIsStatics.clear();
		_boundaryModels.deleteAll();
	}
}

bool Camera::hasBoundaryModel(int model, bool extraOnly) {
	void *handle = (void *)(intptr)model;
	int32 index = -1;

	if (!extraOnly)
		index = g_engine->getCurrentScene()->getSceneData()->getCameraBoundModels()->indexOf(handle);

	if (extraOnly || index == -1)
		index = _extraBoundaryModels.indexOf(handle);

	return index != -1;
}

void Camera::constrainToBoundaries(float *position, const float *target) {
	const SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	BoundaryMeshArray meshes;
	ModelHandleArray models;

	meshes.appendArray(sceneData->getCameraBoundMeshes());
	meshes.appendArray(&_boundaryModels);
	models.appendArray(sceneData->getCameraBoundModels());
	models.appendArray(&_extraBoundaryModels);
	Gk3Engine::constrainToBoundaries(position, target, sceneData->getCameraRadius(), &meshes, &models);
}

bool Camera::isPositionInBounds(const float *position) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	if (isPointEnclosedByModels(position, &sceneData->_cameraBoundModels) || isPointEnclosedByModels(position, &_extraBoundaryModels)) {
		Vec3 constrained = { position[0], position[1], position[2] };

		constrainToBoundaries(&constrained.x, position);

		Vector3 result(constrained.x, constrained.y, constrained.z);
		if (result.approxEquals(position))
			return true;
	}

	return false;
}

bool Camera::isPathInBounds(const float *end) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	Vec3 start;

	_targetAngle.spec.getPosition(&start.x);
	if (segmentCrossingsMatch(&start.x, end, &sceneData->_cameraBoundModels))
		return true;

	if (segmentCrossingsMatch(&start.x, end, &_extraBoundaryModels))
		return true;

	return false;
}

bool Camera::isPointEnclosedByModels(const float *point, PtrArray *models) {
	int32 count = models->getCount();
	bool enclosed = true;
	BoundingBox box;
	Common::Array<int> handles;
	Common::Array<int> visibility;

	for (int32 i = 0; i < count; i++) {
		int handle = (int)(intptr)*models->elementAt(i);

		handles.push_back(handle);
		visibility.push_back(g_engine->isModelVisible((uint16)handle));
		g_engine->setModelVisible((uint16)handle, true);
		box.unionWith(*g_engine->getModelBoundingBox((uint16)handle));
	}

	float top = box.max.y + kEnclosureHeightMargin;
	Vec3 current;
	Vec3 endPoint;
	Vec3 rayStart;
	int picked;

	current.x = point[0];
	current.y = top;
	current.z = point[2];
	endPoint.x = point[0];
	endPoint.y = box.min.y - kEnclosureHeightMargin;
	endPoint.z = point[2];

	while (true) {
		rayStart = current;
		picked = g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &current);
		if (!picked) {
			enclosed = false;
			break;
		}

		if (current.y <= point[1])
			break;

		if (memcmp(&current, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::isPointEnclosedByModels(): the downward ray does not advance");
			enclosed = false;
			break;
		}
	}

	if (enclosed) {
		endPoint.x = point[0];
		endPoint.y = top;
		endPoint.z = point[2];
		rayStart = current;
		picked = g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &current);
		if (!picked || current.y < point[1])
			enclosed = false;
	}

	for (int32 i = 0; i < count; i++)
		g_engine->setModelVisible((uint16)handles[i], visibility[i] != 0);

	return enclosed;
}

bool Camera::segmentCrossingsMatch(const float *start, const float *end, PtrArray *models) {
	if (!isPointEnclosedByModels(end, models))
		return false;

	int32 count = models->getCount();
	BoundingBox box;
	Common::Array<int> handles;
	Common::Array<int> visibility;

	for (int32 i = 0; i < count; i++) {
		int handle = (int)(intptr)*models->elementAt(i);

		handles.push_back(handle);
		visibility.push_back(g_engine->isModelVisible((uint16)handle));
		g_engine->setModelVisible((uint16)handle, true);
		box.unionWith(*g_engine->getModelBoundingBox((uint16)handle));
	}

	Vec3 startPoint;
	Vec3 endPoint;
	Vec3 forward;
	Vec3 backward;
	Vec3 rayStart;
	int32 forwardCount = 0;
	int32 backwardCount = 0;

	startPoint.x = start[0];
	startPoint.y = start[1];
	startPoint.z = start[2];
	endPoint.x = end[0];
	endPoint.y = end[1];
	endPoint.z = end[2];
	forward = startPoint;
	backward = endPoint;

	while (true) {
		rayStart = forward;
		if (!g_engine->pickModelBySegment(handles.data(), count, &rayStart, &endPoint, &forward))
			break;

		forwardCount++;

		if (memcmp(&forward, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::segmentCrossingsMatch(): the forward ray does not advance");
			break;
		}
	}

	while (true) {
		rayStart = backward;
		if (!g_engine->pickModelBySegment(handles.data(), count, &rayStart, &startPoint, &backward))
			break;

		backwardCount++;

		if (memcmp(&backward, &rayStart, sizeof(Vec3)) == 0) {
			warning("Camera::segmentCrossingsMatch(): the backward ray does not advance");
			break;
		}
	}

	for (int32 i = 0; i < count; i++)
		g_engine->setModelVisible((uint16)handles[i], visibility[i] != 0);

	return forwardCount == backwardCount;
}

void Camera::glideTo(const CameraAngle *angle, const Notify *notify, bool requireCinematics, float steps, bool remember) {
	if (g_engine->isChineseBuild())
		remember = true;

	if (_smoothMotion) {
		App *app = g_engine->getApp();

		if (!requireCinematics || _cinematicsEnabled)
			pushController(new GlideController(angle, notify, steps), true);
		else if (Notify::isValid(notify))
			g_engine->postNotify(notify);

		if (g_engine->hasCurrentConversation()) {
			if (remember) {
				if (app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() > 0)
					_dialogueAngle.copySpecFrom(angle);
				else
					_sceneAngle.copySpecFrom(angle);
			}
		} else if (remember) {
			_sceneAngle.copySpecFrom(angle);
		}
	} else {
		cutTo(angle, requireCinematics, remember);

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	}
}

float *Camera::getFocusPoint(float *out) {
	Vec3 nearPoint;
	Vec3 farPoint;
	Vec3 eye;
	Vector3 direction;
	Vec3 result;

	Gk3Engine::unprojectScreenPoint(g_engine->getScreenCenter(), &nearPoint, &farPoint);
	_targetAngle.spec.getPosition(&eye.x);
	Vector3::subtract(&direction.x, &nearPoint.x, &eye.x);
	direction.normalize();
	direction.x = direction.x * kFocusDistance;
	direction.y = direction.y * kFocusDistance;
	direction.z = direction.z * kFocusDistance;
	Vector3::subtract(&result.x, &nearPoint.x, &direction.x);
	out[0] = result.x;
	out[1] = result.y;
	out[2] = result.z;
	return out;
}

void Camera::inspect(ModelObject *object, const Notify *notify) {
	CameraAngle angle;
	Vec3 position;

	object->fillInspectCameraAngle(&angle);
	_preInspectAngle.copySpecFrom(&_targetAngle);
	_lastInspectCut = false;
	angle.spec.getPosition(&position.x);
	if (isPathInBounds(&position.x)) {
		if (_smoothMotion) {
			pushController(new InspectGlideController(&angle, object, notify), true);
		} else {
			cutTo(&angle, false, false);
			_lastObject = object;

			if (Notify::isValid(notify))
				g_engine->postNotify(notify);
		}
	}
}

void Camera::restoreInspectAngle(const Notify *notify) {
	if (!_smoothMotion || _lastInspectCut) {
		cutTo(&_preInspectAngle, false, false);

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	} else {
		pushController(new GlideController(&_preInspectAngle, notify, 0.0f), true);
	}
}

void Camera::inspectWithAngle(ModelObject *object, const CameraAngle *angle, const Notify *notify) {
	_preInspectAngle.copySpecFrom(&_targetAngle);
	_lastInspectCut = false;

	if (!_smoothMotion) {
		cutTo(angle, false, false);
		_lastObject = object;

		if (Notify::isValid(notify))
			g_engine->postNotify(notify);
	} else {
		pushController(new InspectGlideController(angle, object, notify), true);
	}
}

void Camera::cutTo(const CameraAngle *angle, bool requireCinematics, bool remember) {
	App *app = g_engine->getApp();

	if (g_engine->isChineseBuild())
		remember = true;

	if (!requireCinematics || _cinematicsEnabled) {
		if (_useBoundaries) {
			SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
			Vec3 position;

			angle->spec.getPosition(&position.x);

			bool enclosed = isPointEnclosedByModels(&position.x, &sceneData->_cameraBoundModels);
			if (!enclosed)
				enclosed = isPointEnclosedByModels(&position.x, &_extraBoundaryModels);

			if (enclosed) {
				_targetAngle.copySpecFrom(angle);
				applyAngle(false, true);
			} else if (Gk3Engine::isDeveloperMode()) {
				warning("Camera::cutTo(): attempted to cut to camera out of bounds {%.3f,%.3f,%.3f}", position.x, position.y, position.z);
			}
		} else {
			_targetAngle.copySpecFrom(angle);
			applyAngle(true, true);
		}
	}

	if (!g_engine->hasCurrentConversation()) {
		if (remember)
			_sceneAngle.copySpecFrom(angle);
	} else if (remember) {
		if (app->getStageMgr()->getStage()->getConversationMgr()->getDialogueCameraCount() <= 0)
			_sceneAngle.copySpecFrom(angle);
		else
			_dialogueAngle.copySpecFrom(angle);
	}
}

void Camera::moveToAngle(const CameraAngle *angle) {
	Vec3 oldPosition;
	Vec3 newPosition;
	Vec3 sum;
	Vec3 result;

	_targetAngle.spec.getPosition(&oldPosition.x);
	angle->spec.getPosition(&newPosition.x);

	if (_useBoundaries)
		constrainToBoundaries(&oldPosition.x, &newPosition.x);

	_targetAngle.copySpecFrom(angle);
	Vector3::add(&sum.x, &_targetAngle.spec.target.x, &oldPosition.x);
	Vector3::subtract(&result.x, &sum.x, &newPosition.x);
	_targetAngle.spec.target = result;
	_targetAngle.notifyObservers();
	applyAngle(true, false);
}

void Camera::translate(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	if (isReverseDirection(mask))
		amount = -amount;

	int alongHeading = mask & 3;
	Scene *scene = g_engine->getCurrentScene();

	if (alongHeading == 3 || alongHeading == 1) {
		Vec3 position;
		Vec3 floorPoint;
		float drop = 0.0f;

		_targetAngle.spec.getPosition(&position.x);
		floorPoint = position;
		if (_useBoundaries && scene->snapPointToFloor(&floorPoint, nullptr))
			drop = position.y - floorPoint.y;

		double angle = _targetAngle.spec.horizAngle;

		position.x = (float)(sin(angle) * amount + position.x);
		position.z = (float)(cos(angle) * amount + position.z);

		if (drop != 0.0f) {
			floorPoint = position;
			if (scene->snapPointToFloor(&floorPoint, nullptr))
				position.y = floorPoint.y + drop;
		}

		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	if ((mask & 4) != 0 || (mask & 8) != 0) {
		Vec3 position;
		Vec3 floorPoint;
		float drop = 0.0f;

		_targetAngle.spec.getPosition(&position.x);
		floorPoint = position;
		if (_useBoundaries && scene->snapPointToFloor(&floorPoint, nullptr))
			drop = position.y - floorPoint.y;

		float rotated = _targetAngle.spec.horizAngle + kQuarterTurn;
		double angle = rotated;

		position.x = (float)(sin(angle) * amount + position.x);
		position.z = (float)(cos(angle) * amount + position.z);

		if (drop != 0.0f) {
			floorPoint = position;
			if (scene->snapPointToFloor(&floorPoint, nullptr))
				position.y = floorPoint.y + drop;
		}

		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	int vertical = mask & 0x30;
	if (vertical == 0x30 || vertical == 0x10)
		_targetAngle.spec.target.y = _targetAngle.spec.target.y + amount;

	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

bool Camera::isReverseDirection(int mask) {
	return (mask & 3) == 1 || (mask & 8) != 0 || (mask & 0x30) == 0x10;
}

void Camera::translateTowardTarget(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	if (isReverseDirection(mask))
		amount = -amount;

	int alongHeading = mask & 3;
	if (alongHeading == 3 || alongHeading == 1) {
		Vec3 eye;
		Vector3 direction;
		Vec3 step;
		Vec3 moved;

		_targetAngle.spec.getPosition(&eye.x);
		Vector3::subtract(&direction.x, &_targetAngle.spec.target.x, &eye.x);
		direction.normalize();
		Vector3::multiply(&step.x, &direction.x, amount);
		Vector3::add(&moved.x, &_targetAngle.spec.target.x, &step.x);
		_targetAngle.spec.target = moved;
	}

	if ((mask & 4) != 0 || (mask & 8) != 0) {
		float rotated = _targetAngle.spec.horizAngle + kQuarterTurn;
		double angle = rotated;
		Vec3 moved = _targetAngle.spec.target;

		moved.x = (float)(sin(angle) * amount + moved.x);
		moved.z = (float)(cos(angle) * amount + moved.z);
		_targetAngle.spec.target = moved;
	}

	int vertical = mask & 0x30;
	if (vertical == 0x30 || vertical == 0x10)
		_targetAngle.spec.target.y = _targetAngle.spec.target.y + amount;

	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

void Camera::rotateView(int mask, float amount, bool apply) {
	if (fabs(amount) < kApproxEqualTolerance)
		return;

	int alongHeading = mask & 3;
	if (alongHeading == 3 || (mask & 0x30) == 0x10)
		_targetAngle.spec.vertAngle = _targetAngle.spec.vertAngle - amount;

	if (alongHeading == 1 || (mask & 0x30) == 0x30)
		_targetAngle.spec.vertAngle = _targetAngle.spec.vertAngle + amount;

	if ((mask & 4) != 0)
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle + amount;

	if ((mask & 8) != 0)
		_targetAngle.spec.horizAngle = _targetAngle.spec.horizAngle - amount;

	float vertAngle = _targetAngle.spec.vertAngle;
	if (vertAngle < kMinPitch)
		vertAngle = kMinPitch;
	else if (vertAngle > kMaxPitch)
		vertAngle = kMaxPitch;

	_targetAngle.spec.horizAngle = Gk3Engine::wrapAngleTwoPi(_targetAngle.spec.horizAngle);
	_targetAngle.spec.vertAngle = vertAngle;
	_targetAngle.notifyObservers();

	if (apply)
		applyAngle(false, false);
}

void Camera::resetPitchAndClampHeight() {
	if (_forceCameraCuts)
		return;

	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();
	Vec3 position;
	Vec3 point;
	Vec3 outPoint;
	float desired;
	float ceiling = Vec3::huge.y;
	float floorHeight = -Vec3::huge.y;

	_targetAngle.spec.vertAngle = 0.0f;
	_targetAngle.spec.getPosition(&position.x);
	point = position;
	if (g_engine->getCurrentScene()->snapPointToFloor(&point, nullptr))
		desired = point.y + kHeightClamp;
	else
		desired = kHeightClamp;

	point.y = Vec3::huge.y;
	if (g_engine->traceSceneRay(sceneData->getGraphicsScene(), &position, &point, nullptr, 0, &outPoint, nullptr, nullptr, nullptr, nullptr))
		ceiling = outPoint.y;

	point.y = -Vec3::huge.y;
	if (g_engine->traceSceneRay(sceneData->getGraphicsScene(), &position, &point, nullptr, 0, &outPoint, nullptr, nullptr, nullptr, nullptr))
		floorHeight = outPoint.y;

	if (desired >= floorHeight) {
		if (desired > ceiling)
			desired = ceiling - sceneData->getCameraRadius();
	} else {
		desired = sceneData->getCameraRadius() + floorHeight;
	}

	if (fabs(position.y - desired) > kHeightTolerance) {
		position.y = desired;
		_targetAngle.spec.setTargetFromPosition(&position.x);
	}

	_targetAngle.notifyObservers();
	applyAngle(false, false);
}

void Camera::applyAngle(bool alreadyConstrained, bool isCut) {
	if (memcmp(&_currentAngle.spec, &_targetAngle.spec, sizeof(CameraAngleSpec)) == 0)
		return;

	Vec3 oldEye = *g_engine->getCameraPosition();

	g_engine->setCameraHeading(_targetAngle.spec.horizAngle, 0);
	g_engine->setCameraPitch(_targetAngle.spec.vertAngle, 0);
	g_engine->setCameraTarget(&_targetAngle.spec.target, 0);
	g_engine->setCameraDistance(_targetAngle.spec.distance, 1);

	float currentFov = _currentAngle.spec.getEffectiveFov();
	if (_targetAngle.spec.getEffectiveFov() != currentFov)
		g_engine->setViewport(&_viewRect, _front, _back, _targetAngle.spec.getEffectiveFov(), 1);

	if (_useBoundaries && !alreadyConstrained) {
		Vec3 newEye = *g_engine->getCameraPosition();
		Vector3 previousEye(oldEye.x, oldEye.y, oldEye.z);
		if (!previousEye.approxEquals(&newEye.x)) {
			Vec3 point = newEye;
			Vector3 direction;
			Vec3 sum;
			Vec3 result;

			Vector3::subtract(&direction.x, &_targetAngle.spec.target.x, &newEye.x);
			direction.normalize();
			direction.x = direction.x * kConstrainDistance;
			direction.y = direction.y * kConstrainDistance;
			direction.z = direction.z * kConstrainDistance;
			point.x = point.x + direction.x;
			point.y = point.y + direction.y;
			point.z = point.z + direction.z;

			if (isCut) {
				constrainToBoundaries(&point.x, &newEye.x);
				Vector3::add(&sum.x, &_targetAngle.spec.target.x, &point.x);
			} else {
				constrainToBoundaries(&oldEye.x, &newEye.x);
				Vector3::add(&sum.x, &_targetAngle.spec.target.x, &oldEye.x);
			}

			Vector3::subtract(&result.x, &sum.x, &newEye.x);
			_targetAngle.spec.target = result;
			_targetAngle.notifyObservers();
			g_engine->setCameraTarget(&_targetAngle.spec.target, 1);
		}
	}

	Vec3 focus;

	_currentAngle.copySpecFrom(&_targetAngle);
	getFocusPoint(&focus.x);
	g_engine->setListener(&focus, _targetAngle.spec.horizAngle, _targetAngle.spec.vertAngle);

	Scene *scene = g_engine->getCurrentScene();
	if (scene)
		scene->onCameraChanged();
	else
		warning("Camera::applyAngle(): no scene is loaded");

	_lastObject = nullptr;
}

} // End of namespace Gk3
