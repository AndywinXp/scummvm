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

#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/actor.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/collision.h"
#include "gk3/dev/dev_control.h"
#include "gk3/interface/game_layer.h"
#include "gk3/game/model_object.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/viewport.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

Scene::Scene() : HookControl(g_engine->getScreenRectCopy3()), _viewport(nullptr), _sceneData(nullptr), _ego(nullptr), _hotSpotInvalid(true), _lastHotSpotUpdate(0), _lastCursorUpdate(0, 0), _boundaryBoxInvalid(true), _selectNoun(0), _firstSelectCursor(false), _lockedDrag(), _moveResize(0xFFFF, 0xFFFF), _isDragMode(false) {
	_leftBorder = Rect::zero;
	_topBorder = Rect::zero;
	_rightBorder = Rect::zero;
	_bottomBorder = Rect::zero;
	_moveResize.setControl(this);
	_moveResize.setConstrainRect(g_engine->getScreenRectCopy3());
	g_engine->setCurrentScene(this);

	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Hacka");
	g_engine->setRedrawFrames(config->getInt("Scene Enter Inc Render Skip", 0));
}

Scene::Scene(int dynamicCtor) : HookControl(dynamicCtor), _viewport(nullptr), _sceneData(nullptr), _ego(nullptr), _hotSpotInvalid(false), _lastHotSpotUpdate(0), _lastCursorUpdate(0, 0), _boundaryBoxInvalid(false), _selectNoun(0), _firstSelectCursor(false), _lockedDrag(dynamicCtor), _moveResize(dynamicCtor), _isDragMode(false) {
	_leftBorder = Rect::zero;
	_topBorder = Rect::zero;
	_rightBorder = Rect::zero;
	_bottomBorder = Rect::zero;
}

Scene::~Scene() {
	App *app = g_engine->getApp();

	app->getCamera()->clearExtraBoundaryModels();
	app->getCamera()->_defaultDialogueAngle = nullptr;
	delete _sceneData;
	_sceneData = nullptr;
	g_engine->getSceneLayer()->setCenter(nullptr);
	delete _viewport;
	_viewport = nullptr;

	if (!g_engine->isHardwareRenderer())
		GSceneSW::shrinkBuffers();

	g_engine->setCurrentScene(nullptr);
}

Scene *Scene::createInstance() {
	return new Scene(0);
}

void Scene::serializeFieldsCallback(Scene *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Scene::serializeStatics(Persist *persist) {
	Scene *currentScene = g_engine->getCurrentScene();

	persist->persistInstanceReference("mpCurrentScene", (void **)&currentScene, ClassInfo::findByName("Scene"));
	g_engine->setCurrentScene(currentScene);
}

void Scene::serializeFields(Persist *persist, int version) {
	const int defaultNoun = 0;
	const bool defaultFalse = false;

	persist->persistInstanceReference("mpViewport", (void **)&_viewport, ClassInfo::findByName("Viewport"));
	persist->persistInstanceReference("mpSceneData", (void **)&_sceneData, ClassInfo::findByName("SceneData"));
	persist->persistInstanceReference("mEgo", (void **)&_ego, ClassInfo::findByName("Actor"));
	Persist::persistBool(persist, "mHotSpotInvalid", &_hotSpotInvalid);
	Persist::persistValue(persist, "mLastHotSpotUpdate", &_lastHotSpotUpdate);
	Persist::persistPointWithDefault(persist, "mLastCursorUpdate", &_lastCursorUpdate.x);

	persist->beginObject("mLastBoundaryBox");
	Persist::persistVec3(persist, "pmin", &_lastBoundaryBox.min, &Vec3::zero);
	Persist::persistVec3(persist, "pmax", &_lastBoundaryBox.max, &Vec3::zero);
	persist->endObject();

	Persist::persistBool(persist, "mBoundaryBoxInvalid", &_boundaryBoxInvalid);
	persist->persistNounText("mSelectNoun", &_selectNoun, &defaultNoun);
	Persist::persistBool(persist, "mFirstSelectCursor", &_firstSelectCursor);
	Persist::serializeRect(persist, "mLeftBorder", &_leftBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mTopBorder", &_topBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mRightBorder", &_rightBorder.left, &Rect::zero.left);
	Persist::serializeRect(persist, "mBottomBorder", &_bottomBorder.left, &Rect::zero.left);

	if (Gk3Engine::getExecutableMode() == kExecutableModeRelease) {
		persist->comment("member: type=%s, owner type=%s", "LockedDragUtil", "Scene");
		persist->comment("member: type=%s, owner type=%s", "MoveResizeUtil", "Scene");
		Persist::persistBool(persist, "mIsDragMode", &_isDragMode, &defaultFalse);
	}
}

void Scene::loadScene(SifData *sif) {
	WaitCursor waitCursor;
	App *app = g_engine->getApp();

	g_engine->getSceneLayer()->setCenter(this);

	SceneData *loaded = new SceneData(sif);

	delete _sceneData;
	_sceneData = loaded;
	g_engine->lockScene(_sceneData->getGraphicsScene());
	applyConfiguredAspectRatio();
	setVisible(true);
	onSceneShown();
	_sceneData->loadBoundaryMap();
	_viewport = createViewport();
	_sceneData->loadFromSif(sif);
	_sceneData->initFromSifData(sif);
	validateModelGroups();
	setupCamera();
	setHook(app->getCamera(), true);
	startSoundTracks();
	applyInitialVisibility();
	initSceneObjects();
	init();

	if (Gk3Engine::getExecutableMode() == kExecutableModeRelease)
		app->getDevControl()->onSceneChanged();
}

void Scene::unloadScene() {
	App *app = g_engine->getApp();

	onSceneUnloading();
	app->getCamera()->popToBaseController();
	shutdown();
	_sceneData->deleteActors();
	app->getAnimator()->clearActors();
	g_engine->unlockScene(_sceneData->getGraphicsScene());
}

void Scene::onSceneShown() {
}

void Scene::onSceneUnloading() {
}

void Scene::shutdown() {
}

void Scene::init() {
}

bool Scene::onModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	return false;
}

bool Scene::onModelHover(const Point *point, const Common::String *modelName) {
	return false;
}

void Scene::setAspectRatio(float aspect) {
	Rect rect = *g_engine->getScreenRectCopy3();

	if (fabs(aspect) >= 0.0000009999999974752427) {
		if (aspect <= 1.0f) {
			int32 width = (int32)((double)(rect.bottom - rect.top) * aspect);
			if (width < 4)
				width = 4;

			int32 half = width / 2;
			int32 center = (rect.right - rect.left) / 2;

			rect.left = center - half;
			rect.right = half + center;
		} else {
			int32 height = (int32)((double)(rect.right - rect.left) / aspect);
			if (height < 4)
				height = 4;

			int32 half = height / 2;
			int32 center = (rect.bottom - rect.top) / 2;

			rect.top = center - half;
			rect.bottom = half + center;
		}
	}

	setRect(&rect);
}

void Scene::applyConfiguredAspectRatio() {
	setAspectRatio(g_engine->getRegistry()->getAspectRatio());
}

void Scene::setIncrementalRendering(bool enabled) {
	if (_viewport)
		_viewport->setIncrementalRendering(enabled);
}

void Scene::onCameraMotionBegin() {
	if (_viewport && _viewport->_incrementalRenderState)
		_viewport->_incrementalRenderState = 1;
}

void Scene::onCameraMotionEnd() {
	if (_viewport && _viewport->_incrementalRenderState)
		_viewport->_incrementalRenderState = 2;
}

void Scene::onCameraChanged() {
	App *app = g_engine->getApp();

	invalidateViewport();
	app->getInterfaceMgr()->_cursorDirty = true;
	_hotSpotInvalid = true;

	if (g_engine->getDebugManagerFlag(23)) {
		ReportScope scope(__FILE__, __LINE__, 8, nullptr);

		app->getCamera()->dumpCurrentAngle(&scope);
		scope.print("\n");
	}
}

void Scene::onGraphicsSceneChanged() {
	_boundaryBoxInvalid = true;

	if (g_engine->getIncrementalRendering())
		invalidateViewport();
}

void Scene::invalidateViewport() {
	if (_viewport)
		_viewport->invalidate();
}

void Scene::setEgo(Actor *actor) {
	_ego = actor;
	g_engine->getApp()->getStageMgr()->refreshEgo();
}

void Scene::setGraphicsScene(int sceneHandle, bool noPreloadTextures) {
	if (_sceneData->getGraphicsScene() != sceneHandle) {
		g_engine->pauseTime();
		g_engine->unlockScene(_sceneData->getGraphicsScene());
		_sceneData->setGraphicsScene(sceneHandle);
		_viewport->setSceneHandle(sceneHandle, false, noPreloadTextures);
		g_engine->lockScene(sceneHandle);
		g_engine->resumeTime();
	}
}

RegionColl *Scene::getRegions() {
	return _sceneData->getRegions();
}

TriggerColl *Scene::getTriggers() {
	return _sceneData->getTriggers();
}

Collision *Scene::getCollision() {
	return _sceneData->getCollision();
}

bool Scene::hasCollision() {
	return _sceneData->getCollision() != nullptr;
}

Position *Scene::findPosition(const char *name) {
	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = _sceneData->getPositions();
	Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator found = positions.find(name);
	if (found == positions.end())
		return nullptr;

	return found->second;
}

Position *Scene::getOrCreatePosition(const char *name) {
	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = _sceneData->getPositions();
	Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator found = positions.find(name);
	if (found != positions.end())
		return found->second;

	Position *position = new Position();

	positions.insert(Common::Pair<Common::String, Position *>(name, position));
	return position;
}

Actor *Scene::getEgoChecked() {
	if (!_ego && Gk3Engine::isDeveloperMode())
		warning("Scene::getEgoChecked(): error: there is no ego for the current scene!");

	return _ego;
}

bool Scene::snapPointToFloor(Vec3 *point, uint32 *colorBytes) {
	const Common::String &floorName = _sceneData->getFloorName();
	if (floorName.empty())
		return false;

	Vec3 start = *point;
	Vec3 end;

	end.x = point->x;
	end.y = -2147483648.0f;
	end.z = point->z;

	bool previousIgnore = g_engine->swapIgnoreSceneChanged(true);
	bool hit;

	{
		SceneFlagScope scope(floorName.c_str(), 1, 0);

		hit = g_engine->traceSceneRay(_sceneData->getGraphicsScene(), &start, &end, nullptr, 0, point, floorName.c_str(), nullptr, (int32 *)colorBytes, nullptr) != 0;
	}

	g_engine->swapIgnoreSceneChanged(previousIgnore);
	return hit;
}

void Scene::applyObjectVisibility(ModelObject *object, int graphicsScene) {
	if (object->getType() == 5) {
		g_engine->setSceneModelVisible(graphicsScene, object->getName(), 0);
	} else {
		bool visible = !object->isInitHidden();

		if (object->getType() < 4) {
			if (object->getHandle())
				g_engine->setModelVisible(object->getHandle(), visible);
		} else {
			g_engine->setSceneModelVisible(graphicsScene, object->getName(), visible);
		}
	}
}

void Scene::applyInitialVisibility() {
	int graphicsScene = _sceneData->getGraphicsScene();

	for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++)
		applyObjectVisibility(_sceneData->_modelObjects[i], graphicsScene);

	for (uint32 i = 0; i < _sceneData->_actors.size(); i++)
		applyObjectVisibility(_sceneData->_actors[i], graphicsScene);

	for (uint32 i = 0; i < _sceneData->_animGasProps.size(); i++)
		applyObjectVisibility(_sceneData->_animGasProps[i], graphicsScene);
}

bool Scene::setModelGroupVisible(const char *group, bool visible) {
	const Common::StableMap<Common::String, ModelGroup, StringLessNoCase> &groups = _sceneData->getGroups();
	Common::StableMap<Common::String, ModelGroup, StringLessNoCase>::const_iterator found = groups.find(group);
	if (found == groups.end())
		return false;

	int graphicsScene = _sceneData->getGraphicsScene();
	const Common::Array<Common::String> &names = found->second.modelNames;
	for (uint32 i = 0; i < names.size(); i++) {
		ModelObject *object = _sceneData->getModelFromName(names[i].c_str());
		if (object) {
			if (object->getType() < 4) {
				g_engine->setModelVisible(object->getHandle(), visible);
				continue;
			}
		} else if (Gk3Engine::isDeveloperMode() && !g_engine->hasSceneModel(graphicsScene, names[i].c_str())) {
			warning("Scene::setModelGroupVisible(): error: scene model '%s' does not exist in current scene '%s' for group '%s'", names[i].c_str(), g_engine->getScene(graphicsScene)->getName(), group);
		}

		g_engine->setSceneModelVisible(graphicsScene, names[i].c_str(), visible);
	}

	return true;
}

void Scene::validateModelGroups() {
	const Common::StableMap<Common::String, ModelGroup, StringLessNoCase> &groups = _sceneData->getGroups();
	for (Common::StableMap<Common::String, ModelGroup, StringLessNoCase>::const_iterator it = groups.begin(); it != groups.end(); ++it) {
		const Common::Array<Common::String> &names = it->second.modelNames;
		for (uint32 i = 0; i < names.size(); i++) {
			if (Gk3Engine::isDeveloperMode() && !_sceneData->getModelFromName(names[i].c_str()) && !g_engine->hasSceneModel(_sceneData->getGraphicsScene(), names[i].c_str()))
				warning("Scene::validateModelGroups(): error: model '%s' from group '%s' does not exist", names[i].c_str(), it->first.c_str());
		}
	}
}

Viewport *Scene::createViewport() {
	return new Viewport(_sceneData, &_rect);
}

void Scene::setupCamera() {
	App *app = g_engine->getApp();

	app->getCamera()->setUseBoundaries(_sceneData->getCameraBoundModels()->getCount() != 0);

	if (!_sceneData->getDefaultCam().empty())
		app->getCameraAngleMgr()->cutTo(_sceneData->getDefaultCam().c_str(), false, true);

	app->getCamera()->setFov(_sceneData->getDefaultFov());
	app->getCamera()->setForceCameraCuts(false);
	app->getCamera()->setRect(g_engine->getScreenRectCopy3());
}

void Scene::startSoundTracks() {
	SoundTrackMgr *soundTrackMgr = g_engine->getApp()->getSoundTrackMgr();

	soundTrackMgr->destroyAllTracks();

	for (uint32 i = 0; i < _sceneData->getSoundTracks().size(); i++)
		soundTrackMgr->playTrack(_sceneData->getSoundTracks()[i].c_str(), 0);
}

void Scene::initSceneObjects() {
	for (uint32 i = 0; i < _sceneData->_modelObjects.size(); i++)
		initModelObject(_sceneData->_modelObjects[i]);

	for (uint32 i = 0; i < _sceneData->_actors.size(); i++)
		startActorInScene(_sceneData->_actors[i]);

	for (uint32 i = 0; i < _sceneData->_animGasProps.size(); i++)
		initModelObject(_sceneData->_animGasProps[i]);
}

bool Scene::initModelObject(ModelObject *object) {
	bool played = false;

	if (!object->getInitAnim().empty()) {
		int anim = g_engine->loadAnimHandle(object->getInitAnim().c_str(), -1, 0);

		g_engine->initAnimModel(anim, object->getHandle());
		g_engine->unloadAnimIfUnlocked(anim);
		played = true;
	}

	if (object->getHandle()) {
		GModel *model = g_engine->getModel(object->getHandle());
		if (model) {
			model->touch();

			if (model->getFlags() & 2)
				model->applyCameraYawAboutCenter();

			static_cast<GModelX *>(model)->updateLightFromFloor();
		}
	}

	return played;
}

void Scene::startActorInScene(Actor *actor) {
	if (!initModelObject(actor))
		actor->gotoDefaultPose();

	actor->startClothesAnim();

	Notify empty;

	actor->startFidget(0, &empty);
}

void Scene::refreshBoundaryBox() {
	if (_boundaryBoxInvalid) {
		g_engine->getSceneModelBounds(&_lastBoundaryBox, _sceneData->getGraphicsScene(), nullptr);
		_boundaryBoxInvalid = false;
	}
}

void Scene::callSceneFunction(Notify *notify, const char *name) {
	if (Gk3Engine::isDeveloperMode())
		warning("Scene::callSceneFunction(): error: unknown Scene Function '%s' called", name);

	if (notify && Notify::isValid(notify))
		g_engine->postNotify(notify);
}

} // End of namespace Gk3
