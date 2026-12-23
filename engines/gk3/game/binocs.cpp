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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/binocs_controller.h"
#include "gk3/game/binocs_layer.h"
#include "gk3/game/binocs_vo_loc.h"
#include "gk3/game/binocs_zoom_loc.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_spec.h"
#include "gk3/game/generics.h"
#include "gk3/game/model_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/state_lock.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/app.h"
#include "gk3/interface/button_spec.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/mouse_trap.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"
#include "gk3/sheep/sheep_engine.h"

namespace Gk3 {

static const float kTurnStepHoriz = 0.052359879f;
static const float kTurnThresholdHoriz = kTurnStepHoriz * 0.16666667f;
static const float kTurnStepVert = 0.02617994f;
static const float kTurnThresholdVert = kTurnStepVert * 0.16666667f;
static const float kBinocsVerticalLimit = 0.18479957f;
static const int kNoSheepHandle = -1;
static const float kBinocsPickRayLength = 10000.0f;

BinocsVoLoc::BinocsVoLoc() : voRect(0, 0, 0, 0) {
}

bool BinocsVoLoc::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::serializeRect(persist, "voRect", &voRect.left, &Rect::zero.left);

	if (!Persist::persistString(persist, "voLic", &voLic))
		result = false;

	persist->endObject();
	return result;
}

BinocsZoomLoc::BinocsZoomLoc() : locRect(0, 0, 0, 0), camSpec(nullptr) {
}

BinocsZoomLoc::~BinocsZoomLoc() {
	delete camSpec;
	camSpec = nullptr;
}

bool BinocsZoomLoc::persist(Persist *persist, const char *name) {
	persist->beginObject(name);

	bool result = Persist::serializeRect(persist, "locRect", &locRect.left, &Rect::zero.left);

	if (!persist->persistInstanceReference("camSpec", (void **)&camSpec, ClassInfo::findByName("CameraAngleSpec")))
		result = false;

	if (!Persist::persistString(persist, "loc", &loc))
		result = false;

	if (!Persist::persistString(persist, "floor", &floor))
		result = false;

	if (!Persist::persistString(persist, "enterSheep", &enterSheep))
		result = false;

	if (!Persist::persistString(persist, "exitSheep", &exitSheep))
		result = false;

	persist->endObject();
	return result;
}

BinocsLayer::BinocsLayer() : Layer(g_engine->getScreenRect()), _binocsController(nullptr) {
	ClassInfo::registerObject("BinocsLayer", this);

	addBroadcastTargetFirst(g_engine->getApp()->getAnimator(), false);
}

BinocsLayer::BinocsLayer(int dynamicCtor) : Layer(dynamicCtor), _savedCameraAngle(dynamicCtor), _binocsController(nullptr), _waiter(dynamicCtor) {
	ClassInfo::registerObject("BinocsLayer", this);
}

BinocsLayer::~BinocsLayer() {
	ClassInfo::unregisterObject("BinocsLayer", this);

	if (_binocsController) {
		delete _binocsController;
		_binocsController = nullptr;
	}
}

void *BinocsLayer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BinocsLayer", kInstanceKindHeap);
}

ClassInfo *BinocsLayer::initClassInfo() {
	static const char *const parents[] = {"Layer"};

	return new ClassInfo("BinocsLayer", 2, 460, 500, reinterpret_cast<CreateInstanceFunction>(&BinocsLayer::createInstance), reinterpret_cast<PersistCallbackFunction>(&BinocsLayer::serializeFieldsCallback), nullptr, 1, parents);
}

BinocsLayer *BinocsLayer::createInstance() {
	return new BinocsLayer(0);
}

void BinocsLayer::serializeFieldsCallback(BinocsLayer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

const char *BinocsLayer::getClassName() {
	return "BinocsLayer";
}

void BinocsLayer::serializeFields(Persist *persist, int version) {
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "BinocsLayer");
	persist->persistInstanceReference("mBinocsController", (void **)&_binocsController, ClassInfo::findByName("BinocsController"));
	persist->persistPointerDeque("mShowObjectArray", &_showObjects, false, "ModelObject");
	persist->comment("member: type=%s, owner type=%s", "GenericWaiter", "BinocsLayer");
}

bool BinocsLayer::isObjectTypeBelow4(uint32 type) {
	return type < 4;
}

template<class T>
void BinocsLayer::hideSceneObjects(StdDeque<ModelObject *> *stored, const StdDeque<T *> &source, bool store) {
	for (uint32 i = 0; i < source.size(); i++) {
		ModelObject *object = source[i];
		uint32 type = object->getType();

		if (type == 5 || !isObjectTypeBelow4(type)) {
			int graphicsScene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
			GScene *scene = g_engine->getScene(graphicsScene);

			if (scene->isModelVisible(object->getName())) {
				if (store)
					stored->appendReportingDuplicate(object, true);

				g_engine->setSceneModelVisible(graphicsScene, object->getName(), 0);
			}
		} else {
			int handle = object->getHandle();

			if (handle && g_engine->isModelVisible(handle)) {
				if (store)
					stored->appendReportingDuplicate(object, true);

				g_engine->setModelVisible(handle, false);
			}
		}
	}
}

void BinocsLayer::showStoredSceneObjects(StdDeque<ModelObject *> *stored) {
	for (uint32 i = 0; i < stored->size(); i++) {
		ModelObject *object = (*stored)[i];
		uint32 type = object->getType();

		if (type == 5 || !isObjectTypeBelow4(type)) {
			g_engine->setSceneModelVisible(g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), object->getName(), 1);
		} else {
			int handle = object->getHandle();

			if (handle)
				g_engine->setModelVisible(handle, true);
		}
	}

	stored->clear();
}

void BinocsLayer::hideSceneObjects(bool store) {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

	g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), sceneData->getFloorName().c_str(), 0);
	hideSceneObjects<ModelObject>(&_showObjects, sceneData->getModelObjects(), store);
	hideSceneObjects<Actor>(&_showObjects, sceneData->getActors(), store);
	hideSceneObjects<AnimGasProp>(&_showObjects, sceneData->getAnimGasProps(), store);
}

void BinocsLayer::showHiddenObjects() {
	SceneData *sceneData = g_engine->getCurrentScene()->getSceneData();

	g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), sceneData->getFloorName().c_str(), 1);
	showStoredSceneObjects(&_showObjects);
}

void BinocsLayer::onEvent(int id) {
	if (!g_engine->getCurrentScene())
		return;

	Camera *camera = g_engine->getApp()->getCamera();

	if (id == 1037) {
		hideSceneObjects(true);
		_savedCameraAngle.copySpecFrom(&camera->getTargetAngle());

		float position[3];

		_savedCameraAngle.spec.getPosition(position);
		position[1] = position[1] + kBinocsPickRayLength;
		_savedCameraAngle.spec.setTargetFromPosition(position);
		_savedCameraAngle.notifyObservers();
		camera->setUseBoundaries(false);
		camera->cutTo(&_savedCameraAngle, false, true);
		_binocsController = new BinocsController(this);
		camera->pushController(_binocsController, false);
		addChildLast(_binocsController, true);
		setVisible(true);
	} else if (id == 1038) {
		showHiddenObjects();
		camera->setFov(_savedCameraAngle.spec.getEffectiveFov());
		_savedCameraAngle.copySpecFrom(&camera->getTargetAngle());

		float position[3];

		_savedCameraAngle.spec.getPosition(position);
		position[1] = position[1] - kBinocsPickRayLength;
		_savedCameraAngle.spec.setTargetFromPosition(position);
		_savedCameraAngle.notifyObservers();
		camera->cutTo(&_savedCameraAngle, false, true);
		camera->setUseBoundaries(true);
		camera->popControllersThrough(static_cast<CameraController *>(camera->getTopHook()));
		removeChild(_binocsController);
		delete _binocsController;
		_binocsController = nullptr;
		hide();
	}
}

void BinocsLayer::draw(int surface, const RectList *clip) {
	if (_visible) {
		ParentControl::draw(surface, clip);
		g_engine->getCurrentScene()->draw(surface, clip);
		_binocsController->draw(surface, clip);
	}
}

void BinocsLayer::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	Layer::onScreenSizeChanged(size, designRect, screenRect);

	if (_binocsController) {
		_binocsController->updateMaskSprite();
		_binocsController->layoutForScreenSize();
	}
}

BinocsController::BinocsController(BinocsLayer *layer) : CameraController(getClassName()), GNotifyTarget(), _currentViewCenter(0, 0), _trap(nullptr), _zoomed(false), _notify(0, 0), _actionLock(nullptr), _curCamVert(0.0f), _curCamHoriz(0.0f), _initZoomCamVert(0.0f), _initZoomCamHoriz(0.0f), _binocsLayer(layer), _origScene(0) {
	ClassInfo::registerObject("BinocsController", this);

	for (int i = 0; i < 2; i++) {
		_moveHistory[i].x = 0.0f;
		_moveHistory[i].y = 0.0f;
	}

	int maskHandle = g_engine->getSprite("BinocMask", 0, 0);

	g_engine->addSpriteRef(maskHandle);
	g_engine->setSpriteTransparent(maskHandle, 1);

	Point maskPosition(0, 0);

	_maskSprite.setSprite(&maskPosition, maskHandle);
	_maskSprite.setVisible(true);

	int areaHandle = g_engine->getSprite("BinocBtnArea", 0, 0);
	Point areaPosition(259, 345);

	_buttonAreaSprite.setSprite(&areaPosition, areaHandle);
	_buttonAreaSprite.setVisible(true);

	ButtonSpec upSpec(303, 349, "BinocBtnUpU", "BinocBtnUpD", "BinocBtnUpU", "BinocBtnUpD", nullptr, nullptr, 0, true, true, 1);
	ButtonSpec downSpec(303, 413, "BinocBtnDownU", "BinocBtnDownD", "BinocBtnDownU", "BinocBtnDownD", nullptr, nullptr, 0, true, true, 2);
	ButtonSpec leftSpec(261, 390, "BinocBtnLeftU", "BinocBtnLeftD", "BinocBtnLeftU", "BinocBtnLeftD", nullptr, nullptr, 0, true, true, 3);
	ButtonSpec rightSpec(324, 390, "BinocBtnRightU", "BinocBtnRightD", "BinocBtnRightU", "BinocBtnRightD", nullptr, nullptr, 0, true, true, 4);
	ButtonSpec zoomInSpec(399, 389, "BinocBtnZoomInU", "BinocBtnZoomInD", "BinocBtnZoomInHov", "BinocBtnZoomInDis", nullptr, nullptr, 0, true, true, 5);
	ButtonSpec zoomOutSpec(399, 389, "BinocBtnZoomOutU", "BinocBtnZoomOutD", "BinocBtnZoomOutHov", "BinocBtnZoomOutDis", nullptr, nullptr, 0, true, true, 6);
	ButtonSpec exitSpec(95, 389, "BinocBtnExitU", "BinocBtnExitD", "BinocBtnExitHov", "BinocBtnExitDis", nullptr, nullptr, 0, true, true, 7);

	_buttons[0].initFromSpecNames(&upSpec, this);
	addChildLast(&_buttons[0], true);
	_buttons[1].initFromSpecNames(&downSpec, this);
	addChildLast(&_buttons[1], true);
	_buttons[2].initFromSpecNames(&leftSpec, this);
	addChildLast(&_buttons[2], true);
	_buttons[3].initFromSpecNames(&rightSpec, this);
	addChildLast(&_buttons[3], true);
	_buttons[4].initFromSpecNames(&zoomInSpec, this);
	addChildLast(&_buttons[4], true);
	_buttons[5].initFromSpecNames(&zoomOutSpec, this);
	addChildLast(&_buttons[5], true);
	_buttons[6].initFromSpecNames(&exitSpec, this);
	addChildLast(&_buttons[6], true);

	updateMaskSprite();
	layoutForScreenSize();
	addChildLast(&_buttonAreaSprite, false);
	addChildLast(&_maskSprite, false);

	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();

	addChildFirst(layerMgr->getCaptionMgr(), false);

	Point origin(0, 0);
	Point size = *g_engine->getScreenSize();

	_trap = new MouseTrap(this, &origin, &size, nullptr, 1);
	addChildLast(_trap, true);
	_trap->setVisible(true);

	_origFloorName = g_engine->getCurrentScene()->getSceneData()->getFloorName();
	_zoomed = false;

	loadLocations();

	_buttons[4].setActive(false);
	_buttons[5].setActive(false);
	_buttons[5].hide();

	updateCurrentLoc();

	Camera *camera = g_engine->getApp()->getCamera();

	_curAngle.copySpecFrom(&camera->getTargetAngle());
	camera->setFov(70.0f);

	_curCamVert = 0.0f;
	_curAngle.spec.vertAngle = 0.0f;
	_curAngle.notifyObservers();
	_curCamHoriz = _curAngle.spec.horizAngle;

	g_engine->getCurrentScene()->onCameraMotionBegin();
}

BinocsController::BinocsController(int dynamicCtor) : CameraController(dynamicCtor), GNotifyTarget(dynamicCtor), _maskSprite(dynamicCtor), _buttonAreaSprite(dynamicCtor), _buttons{ Button(dynamicCtor), Button(dynamicCtor), Button(dynamicCtor), Button(dynamicCtor), Button(dynamicCtor), Button(dynamicCtor), Button(dynamicCtor) }, _currentViewCenter(0, 0), _trap(nullptr), _zoomed(false), _notify(0, 0), _actionLock(nullptr), _curAngle(dynamicCtor), _savedAngle(dynamicCtor), _curCamVert(0.0f), _curCamHoriz(0.0f), _initZoomCamVert(0.0f), _initZoomCamHoriz(0.0f), _binocsLayer(nullptr), _origScene(0) {
	ClassInfo::registerObject("BinocsController", this);

	for (int i = 0; i < 2; i++) {
		_moveHistory[i].x = 0.0f;
		_moveHistory[i].y = 0.0f;
	}
}

BinocsController::~BinocsController() {
	ClassInfo::unregisterObject("BinocsController", this);

	Scene *scene = g_engine->getCurrentScene();

	if (scene)
		scene->onCameraMotionEnd();

	g_engine->releaseSpriteRef(_maskSprite.getSpriteHandle());

	for (int i = 0; i < 7; i++)
		removeChild(&_buttons[i]);

	removeChild(_trap);
	removeChild(&_maskSprite);
	removeChild(&_buttonAreaSprite);

	LayerMgr *layerMgr = g_engine->getApp()->getLayerMgr();

	if (layerMgr->hasCaptionMgr())
		removeChild(layerMgr->getCaptionMgr());

	delete _trap;
	_trap = nullptr;

	delete _actionLock;
	_actionLock = nullptr;
}

void *BinocsController::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "BinocsController", kInstanceKindHeap);
}

ClassInfo *BinocsController::initClassInfo() {
	static const char *const parents[] = {"CameraController", "GNotifyTarget"};

	return new ClassInfo("BinocsController", 4, 1728, 500, reinterpret_cast<CreateInstanceFunction>(&BinocsController::createInstance), reinterpret_cast<PersistCallbackFunction>(&BinocsController::serializeFieldsCallback), nullptr, 2, parents);
}

BinocsController *BinocsController::createInstance() {
	return new BinocsController(0);
}

void BinocsController::serializeFieldsCallback(BinocsController *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

const char *BinocsController::getClassName() {
	return "BinocsController";
}

void BinocsController::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;
	const uint32 defaultSceneHandle = 0;

	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "BinocsController");
	persist->comment("member: type=%s, owner type=%s", "SpriteControl", "BinocsController");

	for (int i = 0; i < 7; i++)
		persist->comment("member: type=%s, owner type=%s", "Button", "BinocsController");

	Persist::persistPointWithDefault(persist, "mCurrentViewCenter", &_currentViewCenter.x);
	persist->persistInstanceReference("mTrap", (void **)&_trap, ClassInfo::findByName("MouseTrap"));
	Persist::persistBool(persist, "mbZoomed", &_zoomed, &defaultFalse);
	persist->persistVec2Range("mMoveHistory", &_moveHistory[0], &_moveHistory[2], 1);
	_notify.persistWithoutAutoSend(persist, "mNotify");
	Persist::persistOwnedPtr(persist, "mpActionLock", &_actionLock);
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "BinocsController");
	persist->comment("member: type=%s, owner type=%s", "CameraAngle", "BinocsController");
	Persist::persistValue(persist, "mCurCamVert", &_curCamVert, &defaultZeroFloat);
	Persist::persistValue(persist, "mCurCamHoriz", &_curCamHoriz, &defaultZeroFloat);
	Persist::persistValue(persist, "mInitZoomCamVert", &_initZoomCamVert);
	Persist::persistValue(persist, "mInitZoomCamHoriz", &_initZoomCamHoriz);
	persist->persistInstanceReference("mBinocsLayer", (void **)&_binocsLayer, ClassInfo::findByName("BinocsLayer"));
	persist->persistZoomLocMap("mZoomLocMap", &_zoomLocMap, 3);
	Persist::persistString(persist, "mCurLoc", &_curLoc);

	uint32 sceneHandle = _origScene;

	persist->persistSceneHandle("mhOrigLoc", &sceneHandle, &defaultSceneHandle);
	_origScene = sceneHandle;
	persist->persistVoLocMap("mVoMap", &_voMap, 3);
	Persist::persistString(persist, "mOrigFloorName", &_origFloorName);
	Persist::persistString(persist, "mZoomFloorName", &_zoomFloorName);
}

void BinocsController::loadLocations() {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	Common::String header = Common::String(Gk3Engine::locationToCode(stageMgr->getCurrentLocation())) + Gk3Engine::timeblockToCode(stageMgr->getCurrentTime());
	ConfigFile file("binocs.txt", "binocs");

	if (!file.load(true)) {
		if (Gk3Engine::isDeveloperMode())
			warning("Unable to find/load/read binocular config file 'binocs.txt'.");

		return;
	}

	file.setSection(header.c_str());

	Common::String locList = file.getString("LOC", "");
	Common::Array<char> buffer(locList.size() + 1);
	Common::Array<Common::String> locNames;

	for (uint32 i = 0; i < locList.size(); i++)
		buffer[i] = locList[i];

	buffer[locList.size()] = '\0';

	char *token = g_engine->splitTokens(&buffer[0], ",");

	if (!token) {
		if (Gk3Engine::isDeveloperMode())
			warning("Binoc.txt missing LOC section.");

		return;
	}

	while (token) {
		locNames.push_back(Common::String(token));
		token = g_engine->splitTokens(nullptr, ",");
	}

	for (uint32 i = 0; i < locNames.size(); i++) {
		Common::String key = header + locNames[i];
		Rect zoomRect;
		Rect voRect;
		float cameraAngle[2];
		float cameraPosition[3];
		const float defaultAngle[2] = { 0.0f, 0.0f };
		const float defaultPosition[3] = { 0.0f, 0.0f, 0.0f };

		file.setSection(key.c_str());
		file.getRect(&zoomRect, "ZOOMRECT", &Rect::zero);

		if (zoomRect.left >= zoomRect.right || zoomRect.top >= zoomRect.bottom) {
			if (Gk3Engine::isDeveloperMode())
				warning("Binoculars.txt has an empty ZOOMRECT entry. Skipping. Will check for VO only.");
		} else {
			BinocsZoomLoc &zoom = _zoomLocMap[key];

			zoom.loc = locNames[i];
			zoom.locRect = zoomRect;
			file.getPointF(cameraAngle, "CAMANGLE", defaultAngle);

			delete zoom.camSpec;
			zoom.camSpec = new CameraAngleSpec();
			zoom.camSpec->horizAngle = cameraAngle[0] * 0.017453292f;
			zoom.camSpec->vertAngle = cameraAngle[1] * 0.017453292f;
			file.getVector3(cameraPosition, "CAMPOS", defaultPosition);
			zoom.camSpec->target.x = cameraPosition[0];
			zoom.camSpec->target.y = cameraPosition[1];
			zoom.camSpec->target.z = cameraPosition[2];
			zoom.camSpec->fov = 30.0f;
			zoom.floor = file.getString("FLOOR", "");
			zoom.enterSheep = file.getString("ENTERSHEEP", "");
			zoom.exitSheep = file.getString("EXITSHEEP", "");
		}

		file.getRect(&voRect, "VORECT", &Rect::zero);

		Common::String voLic = file.getString("LIC#", "");

		if (voRect.left < voRect.right && voRect.top < voRect.bottom && !voLic.empty()) {
			BinocsVoLoc &vo = _voMap[key];

			vo.voRect = voRect;
			vo.voLic = voLic;
		}
	}
}

void BinocsController::zoomIn() {
	if (!_curLoc.empty()) {
		enterZoomLocation();
		_zoomed = true;
		_buttons[4].hide();
		_buttons[5].setVisible(true);
		_buttons[5].setActive(true);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("No location for Zoom.");
	}
}

void BinocsController::enterZoomLocation() {
	App *app = g_engine->getApp();
	BinocsZoomLoc &zoom = _zoomLocMap[_curLoc];
	Scene *scene = g_engine->getCurrentScene();

	_origScene = scene->getSceneData()->getGraphicsScene();
	app->getGenerics()->setScene(0, zoom.loc.c_str(), true);
	_savedAngle.copySpecFrom(&app->getCamera()->getTargetAngle());

	CameraAngle zoomAngle(*zoom.camSpec);

	_curAngle.copySpecFrom(&zoomAngle);
	_curCamVert = _curAngle.spec.vertAngle;
	_initZoomCamVert = _curAngle.spec.vertAngle;
	_curCamHoriz = _curAngle.spec.horizAngle;
	_initZoomCamHoriz = _curAngle.spec.horizAngle;
	_curAngle.spec.fov = 0.52359879f;
	_curAngle.notifyObservers();
	app->getGenerics()->disableCameraBoundaries();
	app->getCamera()->cutTo(&_curAngle, false, true);
	_zoomFloorName = zoom.floor;

	SceneData *sceneData = scene->getSceneData();

	sceneData->setFloorName(_zoomFloorName);

	const StdDeque<ModelObject *> &modelObjects = sceneData->getModelObjects();

	for (uint32 i = 0; i < modelObjects.size(); i++) {
		if (modelObjects[i]->getType() == 5)
			g_engine->setSceneModelVisible(sceneData->getGraphicsScene(), modelObjects[i]->getName(), 0);
	}

	const StdDeque<Actor *> &actors = sceneData->getActors();

	for (uint32 i = 0; i < actors.size(); i++)
		actors[i]->getWalker()->setUseBoundary(false);

	SheepEngine *sheepEngine = app->getSheepEngine();
	int sheep = sheepEngine->loadSheep("binocs", true, nullptr);

	if (sheep != kNoSheepHandle) {
		Common::String functionName = zoom.enterSheep + "$";

		if (sheepEngine->hasFunction((uint16)sheep, functionName.c_str())) {
			_notify.setTarget(GNotifyTarget::getHandle());
			_notify.setCode(998);
			sheepEngine->runFunction(sheep, functionName.c_str(), &_notify, nullptr);
			_buttons[5].setActive(false);
		}
	}
}

void BinocsController::zoomOut() {
	SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
	int sheep = sheepEngine->loadSheep("binocs", true, nullptr);
	bool ran = false;

	if (sheep != kNoSheepHandle) {
		BinocsZoomLoc &zoom = _zoomLocMap[_curLoc];
		Common::String functionName = zoom.exitSheep + "$";

		if (sheepEngine->hasFunction((uint16)sheep, functionName.c_str())) {
			delete _actionLock;
			_actionLock = new StateLock(1);
			_notify.setTarget(GNotifyTarget::getHandle());
			_notify.setCode(999);
			sheepEngine->runFunction(sheep, functionName.c_str(), &_notify, nullptr);
			ran = true;
		}
	}

	if (!ran)
		finishZoomOut();
}

void BinocsController::finishZoomOut() {
	App *app = g_engine->getApp();
	Scene *scene = g_engine->getCurrentScene();

	scene->setGraphicsScene(_origScene, true);

	if (_actionLock) {
		delete _actionLock;
		_actionLock = nullptr;
	}

	_curAngle.copySpecFrom(&_savedAngle);
	app->getCamera()->cutTo(&_curAngle, false, true);
	_curCamVert = _curAngle.spec.vertAngle;
	_curCamHoriz = _curAngle.spec.horizAngle;

	SceneData *sceneData = scene->getSceneData();

	sceneData->setFloorName(_origFloorName);

	const StdDeque<Actor *> &actors = sceneData->getActors();

	for (uint32 i = 0; i < actors.size(); i++)
		actors[i]->getWalker()->setUseBoundary(true);

	_binocsLayer->hideSceneObjects(false);
	_zoomed = false;
	_buttons[6].setActive(true);
	_buttons[4].setVisible(true);
	_buttons[4].setActive(true);
	_buttons[5].hide();
}

void BinocsController::updateCurrentLoc() {
	Common::StableMap<Common::String, BinocsZoomLoc, StringLessNoCase>::iterator it = _zoomLocMap.begin();

	while (it != _zoomLocMap.end()) {
		const Rect &rect = it->second.locRect;

		if (rect.left <= _currentViewCenter.x && rect.top <= _currentViewCenter.y && _currentViewCenter.x < rect.right && _currentViewCenter.y < rect.bottom) {
			_curLoc = it->first;
			_buttons[4].setActive(true);
			return;
		}

		++it;
	}

	_curLoc = "";
	_buttons[4].setActive(false);
}

void BinocsController::updateCamera() {
	float horizStep = 0.0f;
	float vertStep = 0.0f;
	uint32 mode = _buttons[2].getMode();

	if (mode == 2 || mode == 3)
		horizStep = -kTurnStepHoriz;

	mode = _buttons[3].getMode();

	if (mode == 2 || mode == 3)
		horizStep = kTurnStepHoriz + horizStep;

	mode = _buttons[0].getMode();

	if (mode == 2 || mode == 3)
		vertStep = -kTurnStepVert;

	mode = _buttons[1].getMode();

	if (mode == 2 || mode == 3)
		vertStep = vertStep + kTurnStepVert;

	float horizSum = horizStep + _moveHistory[0].x;

	horizSum = horizSum + _moveHistory[1].x;

	float vertSum = vertStep + _moveHistory[0].y + _moveHistory[1].y;
	float horizMove = horizSum * 0.33333334f;

	vertSum = vertSum * 0.33333334f;

	float vertMove = vertSum;

	if (kTurnThresholdHoriz > ABS(horizMove))
		horizMove = 0.0f;

	if (kTurnThresholdVert > ABS(vertMove))
		vertMove = 0.0f;

	float horiz = horizMove + _curCamHoriz;

	_curCamHoriz = horiz;

	if (!_zoomed) {
		if (horiz >= 0.0f) {
			if (horiz >= 6.2831855f)
				_curCamHoriz = horiz - 6.2831855f;
		} else {
			_curCamHoriz = horiz + 6.2831855f;
		}
	} else {
		float low = _initZoomCamHoriz - 0.52359879f;
		float high = _initZoomCamHoriz + 0.52359879f;
		float value = _curCamHoriz;

		if (low >= value)
			value = low;

		if (value >= high)
			value = high;

		_curCamHoriz = value;
	}

	_curAngle.spec.horizAngle = _curCamHoriz;
	_curAngle.notifyObservers();

	_curCamVert = vertMove + _curCamVert;

	float vertValue;

	if (!_zoomed) {
		float low = -kBinocsVerticalLimit;

		vertValue = _curCamVert;

		if (low >= vertValue)
			vertValue = low;

		if (vertValue >= kBinocsVerticalLimit)
			vertValue = kBinocsVerticalLimit;
	} else {
		float low = _initZoomCamVert - kBinocsVerticalLimit;
		float high = _initZoomCamVert + kBinocsVerticalLimit;

		vertValue = _curCamVert;

		if (low >= vertValue)
			vertValue = low;

		if (vertValue >= high)
			vertValue = high;
	}

	_curCamVert = vertValue;
	_curAngle.spec.vertAngle = _curCamVert;
	_curAngle.notifyObservers();
	g_engine->getApp()->getCamera()->cutTo(&_curAngle, false, true);

	if (!_zoomed) {
		float vertDegrees = _curCamVert * 57.295776f;

		_currentViewCenter.x = (int32)(_curCamHoriz * 57.295776f);
		_currentViewCenter.y = (int32)vertDegrees;
		updateCurrentLoc();
	}

	_moveHistory[0].x = _moveHistory[1].x;
	_moveHistory[0].y = _moveHistory[1].y;
	_moveHistory[1].x = horizMove;
	_moveHistory[1].y = vertMove;
}

void BinocsController::onNotifyTarget(int code) {
	if (code > 0) {
		if (code <= 4) {
			updateCamera();
		} else {
			switch (code) {
			case 5:
				_buttons[6].setActive(false);
				_buttons[4].setActive(false);
				zoomIn();
				break;
			case 6:
				_buttons[5].setActive(false);
				zoomOut();
				break;
			case 7:
				if (!_zoomed) {
					App *app = g_engine->getApp();

					app->getLayerMgr()->popIfTopMode1(0);
					app->getActionMgr()->playSheepFunction("glb_all", "PutAwayBinocs$", false, nullptr);
				}

				break;
			case 998:
				_buttons[5].setActive(true);
				break;
			case 999:
				finishZoomOut();
				break;
			default:
				break;
			}
		}
	}
}

void BinocsController::update(uint32 now) {
	updateCamera();
}

void BinocsController::layoutForScreenSize() {
	const Point *screenSize = g_engine->getScreenSize();

	if (screenSize->x != Gk3Engine::kDesignScreenWidth || screenSize->y != Gk3Engine::kDesignScreenHeight) {
		Rect rect = _buttonAreaSprite.getRect();
		Rect scaled = _buttonAreaSprite.getRect();
		int32 oldLeft = _buttonAreaSprite.getRect().left;
		int32 oldTop = _buttonAreaSprite.getRect().top;

		Gk3Engine::scaleRectToDisplay(&scaled);
		rect.centerOn(&scaled);
		_buttonAreaSprite.setRect(&rect);

		int32 deltaX = _buttonAreaSprite.getRect().left - oldLeft;
		int32 deltaY = _buttonAreaSprite.getRect().top - oldTop;

		for (int i = 0; i < 4; i++) {
			Point position(_buttons[i].getRect().left + deltaX, _buttons[i].getRect().top + deltaY);

			_buttons[i].setPosition(&position);
		}

		recenterControl(&_buttons[4]);
		recenterControl(&_buttons[5]);
		recenterControl(&_buttons[6]);
	}
}

void BinocsController::updateMaskSprite() {
	int handle = g_engine->getSprite("BinocMask", 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);
	bool force = false;

	if (sprite->isLoaded()) {
		sprite->touch();

		const Point *spriteSize = sprite->getSurface()->getSize();
		const Point *screenSize = g_engine->getScreenSize();

		if (spriteSize->x != screenSize->x || spriteSize->y != screenSize->y) {
			sprite->touch();

			if (spriteSize->x != Gk3Engine::kDesignScreenWidth || spriteSize->y != Gk3Engine::kDesignScreenHeight)
				force = true;
		}
	}

	sprite->resize(g_engine->getScreenSize(), force);
	g_engine->setSpriteTransparent(handle, 1);

	Point position(_maskSprite.getRect().left, _maskSprite.getRect().top);

	_maskSprite.setSprite(&position, handle);
}

void BinocsController::recenterControl(Control *control) {
	const Point *screenSize = g_engine->getScreenSize();

	if (screenSize->x != Gk3Engine::kDesignScreenWidth || screenSize->y != Gk3Engine::kDesignScreenHeight) {
		Rect rect = control->getRect();
		Rect scaled = control->getRect();

		Gk3Engine::scaleRectToDisplay(&scaled);
		rect.centerOn(&scaled);
		control->setRect(&rect);
	}
}

} // End of namespace Gk3
