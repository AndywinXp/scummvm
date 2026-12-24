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
#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/notify.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vector3.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/dev_control.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/collision.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/position.h"
#include "gk3/game/region_coll.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/scene_flag_scope.h"
#include "gk3/game/scene_load.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/snapshot.h"
#include "gk3/game/sound_track_mgr.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/game/verb_chooser.h"
#include "gk3/game/verb_table.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_scene.h"
#include "gk3/graphics/g_scene_sw.h"
#include "gk3/graphics/hw_renderer/g_scene_hw.h"
#include "gk3/graphics/viewport.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/game_layer.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/wait_cursor.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const float kDefaultCameraRadius = 16.0f;
static const uint32 kHotSpotInterval = 100;
static const int kInspectVerb = 108;
static const int kUninspectVerb = 109;
static const int kWalkDone = 5;

Scene::Scene() : HookControl(g_engine->getScreenRectCopy3()), _viewport(nullptr), _sceneData(nullptr), _ego(nullptr), _hotSpotInvalid(true), _lastHotSpotUpdate(0), _lastCursorUpdate(0, 0), _boundaryBoxInvalid(true), _selectNoun(0), _firstSelectCursor(false), _lockedDrag(), _moveResize(0xFFFF, 0xFFFF), _isDragMode(false) {
	ClassInfo::registerObject("Scene", this);

	if (!Gk3Engine::isDeveloperMode()) {
		ClassInfo::unregisterRange(&_lockedDrag, sizeof(LockedDragUtil));
		ClassInfo::unregisterRange(&_moveResize, sizeof(MoveResizeUtil));
	}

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
	ClassInfo::registerObject("Scene", this);

	if (!Gk3Engine::isDeveloperMode()) {
		ClassInfo::unregisterRange(&_lockedDrag, sizeof(LockedDragUtil));
		ClassInfo::unregisterRange(&_moveResize, sizeof(MoveResizeUtil));
	}

	_leftBorder = Rect::zero;
	_topBorder = Rect::zero;
	_rightBorder = Rect::zero;
	_bottomBorder = Rect::zero;
}

Scene::~Scene() {
	ClassInfo::unregisterObject("Scene", this);

	App *app = g_engine->getApp();

	app->getCamera()->clearExtraBoundaryModels();
	app->getCamera()->_defaultDialogueAngle = nullptr;
	delete _sceneData;
	_sceneData = nullptr;
	g_engine->getSceneLayer()->setCenter(nullptr);
	delete _viewport;
	_viewport = nullptr;

	if (g_engine->isHardwareRenderer())
		GSceneHW::shrinkBuffers();
	else
		GSceneSW::shrinkBuffers();

	g_engine->setCurrentScene(nullptr);
}

void *Scene::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Scene", kInstanceKindHeap);
}

ClassInfo *Scene::initClassInfo() {
	static const char *const parents[] = {"HookControl"};

	return new ClassInfo("Scene", 1, 336, 200, reinterpret_cast<CreateInstanceFunction>(&Scene::createInstance), reinterpret_cast<PersistCallbackFunction>(&Scene::serializeFieldsCallback), reinterpret_cast<PersistStaticsFunction>(&Scene::serializeStatics), 1, parents);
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

bool Scene::isViewportDragMode() {
	return _isDragMode && Gk3Engine::getExecutableMode() == kExecutableModeRelease && g_engine->getApp()->getDevControl()->isConstructionModeActive();
}

void Scene::update(uint32 time) {
	Point point;

	g_engine->getMousePosition(&point);

	if ((_hotSpotInvalid || point.x != _lastCursorUpdate.x || point.y != _lastCursorUpdate.y) && _lastHotSpotUpdate < time - kHotSpotInterval) {
		_hotSpotInvalid = false;
		_lastCursorUpdate = point;
		_lastHotSpotUpdate = time;
		updateCursorAtPoint(&point);
	}
}

int Scene::onLeftClick(const Point *point, int buttons) {
	App *app = g_engine->getApp();
	bool developer = Gk3Engine::getExecutableMode() == kExecutableModeRelease;

	if (_hook && _hook->onLeftClick(point, buttons))
		return 1;

	if (developer && buttons == 16 && app->getDevControl()->isConstructionModeActive()) {
		_isDragMode = !_isDragMode;
		app->getInterfaceMgr()->_cursorDirty = true;
		return 1;
	}

	if (isViewportDragMode())
		return 1;

	Common::String modelName;
	Common::String textureName;
	Vec3 hitPosition;
	if (!_viewport->pickObject(point, &modelName, &textureName, &hitPosition))
		return 0;

	if (developer && (g_engine->getDebugManagerFlag(27) || (buttons & 8))) {
		Vector3 offset;
		const char *shownModel = modelName.empty() ? "<no model name>" : modelName.c_str();
		const char *shownTexture = textureName.empty() ? "<unknown texture>" : textureName.c_str();

		Vector3::subtract(&offset.x, &hitPosition.x, &g_engine->getCameraPosition()->x);
		debug("clicked '%s' (noun: %s, tex: %s) at pos=(%.2f,%.2f,%.2f), dist = %.2f", shownModel, Gk3Engine::nounToString(app->getActionMgr()->getTopNounList()->getNounIdByName(modelName.c_str())).c_str(), shownTexture, hitPosition.x, hitPosition.y, hitPosition.z, offset.length());

		if (buttons & 8)
			return 1;
	}

	if (onModelClick(point, buttons, &modelName, &hitPosition) || handleModelClick(point, buttons, &modelName, &hitPosition))
		return 1;

	return 0;
}

bool Scene::handleModelClick(const Point *point, int buttons, const Common::String *modelName, const Vec3 *hitPosition) {
	App *app = g_engine->getApp();
	bool controlOnly = (buttons & 0x38) == 0x10;

	if (modelName->compareToIgnoreCase(_sceneData->getFloorName()) == 0) {
		if (!controlOnly) {
			app->getActionMgr()->startFloorClickAction(hitPosition);
			return true;
		}

		return false;
	}

	NounList *nouns = app->getActionMgr()->getTopNounList();
	int nounId = nouns->getNounIdByName(modelName->c_str());
	if (!nounId)
		return false;

	NounObject *noun = nouns->findNounByName(modelName->c_str());
	int verb = noun->getDefaultVerb();
	if (!controlOnly && verb) {
		app->getActionMgr()->playAction(nounId, verb, noun, 1, 0);
		return true;
	}

	if (!noun->hasActiveAction())
		return false;

	if (!controlOnly) {
		VerbChooser::create(noun, point, false);
		return true;
	}

	Camera *camera = app->getCamera();

	if (!g_engine->isChineseBuild()) {
		bool blockWalking = false;
		Actor *actor = app->getAnimator()->findActorById(nounId);
		if (actor)
			blockWalking = actor->getWalkerMgr()->getCurWalkState() != kWalkDone;

		bool inBounds = true;
		CameraAngle angle;
		ModelObject *model = g_engine->getCurrentScene()->getSceneData()->getModelFromNoun(nounId);
		if (model) {
			Vec3 position;

			model->fillInspectCameraAngle(&angle);
			angle.spec.getPosition(&position.x);
			inBounds = camera->isPathInBounds(&position.x);
		}

		if (camera->_forceCameraCuts || blockWalking || !inBounds)
			return true;
	}

	ModelObject *last = camera->_lastObject;
	if (last && Gk3Engine::stringsEqualIgnoreCase(noun->getName(), last->getName()))
		app->getActionMgr()->playAction(nounId, kUninspectVerb, noun, 1, 0);
	else if (noun->hasAction(kInspectVerb))
		app->getActionMgr()->playAction(nounId, kInspectVerb, noun, 1, 0);

	return true;
}

int Scene::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return 1;

	int handled = 0;

	if (_hook)
		handled = _hook->onMouseMoveWithButtons(point, delta, buttons);

	if (!handled)
		_hotSpotInvalid = true;

	return 0;
}

void Scene::draw(int surface, const RectList *clip) {
	const Rect *screen = g_engine->getScreenRectCopy3();
	if (_rect.left != screen->left || _rect.top != screen->top || _rect.right != screen->right || _rect.bottom != screen->bottom) {
		for (uint32 i = 0; i < clip->getCount(); i++) {
			Rect part;
			if (part.intersect(&clip->getRect(i), &_leftBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_topBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_rightBorder))
				g_engine->fillRects(0, &part, 1);

			if (part.intersect(&clip->getRect(i), &_bottomBorder))
				g_engine->fillRects(0, &part, 1);
		}
	}

	_viewport->draw(surface, clip);
	_moveResize.drawStats(surface, clip);
	HookControl::draw(surface, clip);
}

void Scene::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	Control::onRectChanged(oldRect, newRect);

	if (_viewport)
		_viewport->setRect(newRect);

	Rect screen = *g_engine->getScreenRectCopy3();

	screen.getBorderRects(newRect, &_leftBorder, &_topBorder, &_rightBorder, &_bottomBorder);
	g_engine->getApp()->getCamera()->setRect(g_engine->getScreenRectCopy3());
}

void Scene::onGameProgressEvent(int eventId) {
	if (eventId == 2)
		g_engine->updateAllModelLights();
}

void Scene::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	applyConfiguredAspectRatio();
}

void Scene::onDisable(int time) {
	_isActive = false;

	if (isViewportDragMode())
		_moveResize.onCaptureLost(time);
}

int Scene::onLeftDown(const Point *point) {
	if (isViewportDragMode())
		return _moveResize.startResize(point);

	return HookControl::onLeftDown(point);
}

int Scene::onMouseMove(const Point *point) {
	if (isViewportDragMode())
		return 1;

	return HookControl::onMouseMove(point);
}

int Scene::onLeftUp(const Point *point) {
	if (isViewportDragMode())
		return 1;

	return HookControl::onLeftUp(point);
}

int Scene::onDragBegin(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return _moveResize.startMove(point, delta, buttons);

	if (_hook)
		return _hook->onDragBegin(point, delta, buttons);

	return 0;
}

int Scene::onDrag(const Point *point, const Point *delta, int buttons) {
	if (isViewportDragMode())
		return _moveResize.updateDrag(point, delta, buttons);

	if (_hook)
		return _hook->onDrag(point, delta, buttons);

	return 0;
}

int Scene::onDragEnd(const Point *point, int buttons) {
	if (isViewportDragMode())
		return _moveResize.onMouseUp(point, buttons);

	if (_hook)
		return _hook->onDragEnd(point, buttons);

	return 0;
}

CursorSpec *Scene::getCursorAt(const Point *point) {
	if (isViewportDragMode())
		return _moveResize.getCursorAt(point);

	return HookControl::getCursorAt(point);
}

void Scene::updateCursorAtPoint(const Point *point) {
	Common::String modelName;
	if (_viewport->pickObject(point, &modelName, nullptr, nullptr)) {
		if (onModelHover(point, &modelName)) {
			_selectNoun = 0;
			_firstSelectCursor = false;
			return;
		}

		if (setCursorForModel(point, &modelName))
			return;
	}

	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	_selectNoun = 0;
	_firstSelectCursor = false;
}

bool Scene::setCursorForModel(const Point *point, const Common::String *modelName) {
	App *app = g_engine->getApp();
	NounList *nouns = app->getActionMgr()->getTopNounList();
	if (!nouns->getNounIdByName(modelName->c_str()))
		return false;

	NounObject *noun = nouns->findNounByName(modelName->c_str());
	int verb = noun->getDefaultVerb();
	if (verb) {
		setCursor(app->getCursorMgr()->getSpec(VerbTable::getCursor(verb), 0));
		_selectNoun = 0;
		_firstSelectCursor = false;
		return true;
	}

	if (noun->hasMyScript()) {
		if (noun->getId() != _selectNoun) {
			if (!_firstSelectCursor) {
				setCursor(app->getCursorMgr()->getSpec("c_zoom", 0));
				_firstSelectCursor = true;
			} else {
				setCursor(app->getCursorMgr()->getSpec("c_zoom_2", 0));
				_firstSelectCursor = false;
			}

			_selectNoun = noun->getId();
		}

		return true;
	}

	return false;
}

SceneFlagScope::SceneFlagScope() {
	_sceneHandle = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
}

SceneFlagScope::SceneFlagScope(const char *name, int visible, int force) {
	_sceneHandle = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();
	set(name, visible, force);
}

SceneFlagScope::~SceneFlagScope() {
	for (uint32 i = 0; i < _savedVisibility.size(); i++)
		g_engine->setSceneModelVisible(_sceneHandle, _savedVisibility[i].first.c_str(), _savedVisibility[i].second);
}

void SceneFlagScope::set(const char *name, int visible, int force) {
	int old = g_engine->isSceneModelVisible(_sceneHandle, name);
	if (force || old != (uint8)visible) {
		g_engine->setSceneModelVisible(_sceneHandle, name, (uint8)visible);
		_savedVisibility.push_back(Common::Pair<Common::String, int>(name, old));
	}
}

SceneLoad::SceneLoad() {
	ClassInfo::registerObject("SceneLoad", this);

	location = 0;
	firstFrame = 0;
	lastFrame = 0;
}

SceneLoad::SceneLoad(int dynamicCtor) {
	ClassInfo::registerObject("SceneLoad", this);

	location = 0;
	firstFrame = 0;
	lastFrame = 0;
}

SceneLoad::~SceneLoad() {
	ClassInfo::unregisterObject("SceneLoad", this);
}

void *SceneLoad::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SceneLoad", kInstanceKindHeap);
}

ClassInfo *SceneLoad::initClassInfo() {
	return new ClassInfo("SceneLoad", 1, 12, 500, reinterpret_cast<CreateInstanceFunction>(&SceneLoad::createInstance), reinterpret_cast<PersistCallbackFunction>(&SceneLoad::serializeFieldsCallback), nullptr, 0, nullptr);
}

SceneLoad *SceneLoad::createInstance() {
	return new SceneLoad(0);
}

void SceneLoad::serializeFieldsCallback(SceneLoad *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SceneLoad::serializeFields(Persist *persist, int version) {
	const int defaultLocation = 0;
	const uint32 defaultZero = 0;

	persist->persistLocationName("location", &location, &defaultLocation);
	Persist::persistValue(persist, "firstFrame", &firstFrame, &defaultZero);
	Persist::persistValue(persist, "lastFrame", &lastFrame, &defaultZero);
}

Snapshot::Snapshot() {
	cameraFov = 0.0f;
}

bool Snapshot::persist(Persist *persist, const char *name) {
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = Persist::persistValue(persist, "CameraFOV", &cameraFov, &defaultZeroFloat);

	persist->endObject();
	return result;
}

bool StdDequeCompare<ModelObject *>::same(ModelObject *const &first, ModelObject *const &second) {
	return first->hasSameName(second);
}

bool StdDequeCompare<AnimGasProp *>::same(AnimGasProp *const &first, AnimGasProp *const &second) {
	return first->hasSameName(second);
}

bool StdDequeCompare<Trigger *>::same(Trigger *const &first, Trigger *const &second) {
	return first->hasSameNoun(second);
}

void SceneData::BoundaryMeshArray::deleteItem(void *item) {
	delete static_cast<BoundaryMesh *>(item);
}

SceneData::SceneData(const SifData *sif) {
	ClassInfo::registerObject("SceneData", this);

	_curScene = 0;
	_defaultFov = 0.0f;
	_collision = nullptr;
	_useSkybox = false;
	_cameraRadius = 0.0f;
	_triggers = nullptr;
	_regions = nullptr;

	g_engine->addDirectoryIfNetPathAllowed(sif->_netPath.c_str());

	_triggers = new TriggerColl();
	_regions = new RegionColl();
	_curScene = g_engine->loadScene(sif->_sceneModel.c_str(), nullptr, 1);
	_boundaryMapName = sif->_boundary.name;
	_boundWorldSize = sif->_boundary.size;
	_boundWorldOffset = sif->_boundary.offset;
	_useSkybox = sif->_useSkybox;
	if (_useSkybox) {
		for (int32 i = 0; i < 6; i++)
			_skyNames[i] = sif->_skyNames[i];
	}

	_gblLightPos = sif->_globalLight.pos;
	_floorName = sif->_floorName;

	if (Gk3Engine::isDeveloperMode()) {
		if (_floorName.empty())
			warning("SceneData::SceneData(): scene %s does not have a floor model specified", sif->_sceneModel.c_str());
		else if (!g_engine->hasSceneModel(_curScene, _floorName.c_str()))
			warning("SceneData::SceneData(): scene %s does not have a scene model named %s for the floor", sif->_sceneModel.c_str(), _floorName.c_str());
	}
}

SceneData::SceneData(int dynamicCtor) {
	ClassInfo::registerObject("SceneData", this);

	_curScene = 0;
	_defaultFov = 0.0f;
	_collision = nullptr;
	_useSkybox = false;
	_cameraRadius = 0.0f;
	_triggers = nullptr;
	_regions = nullptr;
}

SceneData::~SceneData() {
	ClassInfo::unregisterObject("SceneData", this);

	for (uint32 i = 0; i < _modelObjects.size(); i++)
		delete _modelObjects[i];

	for (uint32 i = 0; i < _actors.size(); i++)
		delete _actors[i];

	for (uint32 i = 0; i < _animGasProps.size(); i++)
		delete _animGasProps[i];

	if (_triggers) {
		StdDeque<Trigger *> &triggers = _triggers->getTriggers();
		for (uint32 i = 0; i < triggers.size(); i++)
			delete triggers[i];
	}

	for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = _positions.begin(); it != _positions.end(); ++it)
		delete it->second;

	delete _regions;
	delete _triggers;

	if (_cameraBoundOwned.getOwnsItems())
		_cameraBoundOwned.deleteAll();

	delete _collision;
}

void *SceneData::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SceneData", kInstanceKindHeap);
}

ClassInfo *SceneData::initClassInfo() {
	return new ClassInfo("SceneData", 5, 520, 501, reinterpret_cast<CreateInstanceFunction>(&SceneData::createInstance), reinterpret_cast<PersistCallbackFunction>(&SceneData::serializeFieldsCallback), nullptr, 0, nullptr);
}

SceneData *SceneData::createInstance() {
	return new SceneData(0);
}

void SceneData::serializeFieldsCallback(SceneData *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SceneData::serializeFields(Persist *persist, int version) {
	const uint32 defaultSceneHandle = 0;
	const bool defaultFalse = false;
	const float defaultZeroFloat = 0.0f;
	uint32 sceneHandle = _curScene;

	persist->persistSceneHandle("mCurScene", &sceneHandle, &defaultSceneHandle);
	_curScene = sceneHandle;
	Persist::persistString(persist, "mFloorName", &_floorName);
	Persist::persistString(persist, "mDefaultCam", &_defaultCam);
	Persist::persistValue(persist, "mDefaultFOV", &_defaultFov);
	Persist::persistString(persist, "mBoundaryMapName", &_boundaryMapName);
	Persist::persistVec2(persist, "mBoundWorldSize", &_boundWorldSize, &Vec2::zero);
	Persist::persistVec2(persist, "mBoundWorldOffset", &_boundWorldOffset, &Vec2::zero);
	persist->persistInstanceReference("mCollision", (void **)&_collision, ClassInfo::findByName("Collision"));
	Persist::persistVec3(persist, "mGblLightPos", &_gblLightPos, &Vec3::zero);
	Persist::persistBool(persist, "mUseSkybox", &_useSkybox, &defaultFalse);
	persist->persistStringRange("mSkyNames", _skyNames, _skyNames + 6, 1);
	persist->persistPointerDeque("mModelObjects", &_modelObjects, false, "ModelObject");
	persist->persistPointerDeque("mAnimGasProps", &_animGasProps, false, "AnimGasProp");
	persist->persistPointerDeque("mActors", &_actors, false, "Actor");
	persist->persistMapStringModelGroup("mGroups", &_groups, 3);
	Persist::persistValue(persist, "mCameraRadius", &_cameraRadius, &defaultZeroFloat);
	persist->persistIntDeque("mCameraBoundTypes", &_cameraBoundTypes, 1);
	persist->persistModelHandleArray("mCameraBoundModels", &_cameraBoundModels, 1);
	persist->persistInstanceReference("mTriggers", (void **)&_triggers, ClassInfo::findByName("TriggerColl"));
	persist->persistInstanceReference("mRegions", (void **)&_regions, ClassInfo::findByName("RegionColl"));
	persist->serializeStringVector("mSoundTracks", &_soundTracks, 1);
	persist->persistMapStringPosition("mPositions", &_positions, 1);

	if (!persist->isSaving())
		buildCameraBounds();
}

void SceneData::loadFromSif(const SifData *sif) {
	App *app = g_engine->getApp();

	_cameraRadius = kDefaultCameraRadius;

	if (sif->_camBounds.names.size() != 0) {
		for (uint32 i = 0; i < sif->_camBounds.isDynamics.size(); i++)
			_cameraBoundTypes.push_back(sif->_camBounds.isDynamics[i] != 0);

		for (uint32 i = 0; i < sif->_camBounds.names.size(); i++) {
			int handle = g_engine->findOrCreateModel(sif->_camBounds.names[i].c_str(), -1, 0);

			_cameraBoundModels.add((void *)(intptr)handle);
		}

		buildCameraBounds();
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("SceneData::loadFromSif(): scene %s does not have any camera boundaries defined", sif->_sceneModel.c_str());
	}

	_defaultFov = sif->_defaultFov;

	if (sif->_frontClip > 0.0f)
		app->getCamera()->setFront(sif->_frontClip);

	if (sif->_backClip > 0.0f)
		app->getCamera()->setBack(sif->_backClip);

	app->getCameraAngleMgr()->clear();

	for (uint32 i = 0; i < sif->_roomCams.size(); i++) {
		const CameraSpec &camera = sif->_roomCams[i];
		CameraAngle angle(camera.angle.x, camera.angle.y, &camera.position.x, 1.0f, 0.0f, -1);

		angle.spec.type = 1;
		angle.notifyObservers();
		app->getCameraAngleMgr()->addAngle(camera.label.c_str(), &angle);
	}

	_defaultCam = sif->_defaultCam;

	for (uint32 i = 0; i < sif->_inspectCams.size(); i++) {
		const CameraSpec &camera = sif->_inspectCams[i].spec;
		CameraAngle angle(camera.angle.x, camera.angle.y, &camera.position.x, 1.0f, 0.0f, -1);

		angle.spec.type = 0;
		angle.notifyObservers();
		app->getCameraAngleMgr()->addAngle(camera.label.c_str(), &angle);
	}

	for (uint32 i = 0; i < sif->_dlgCams.size(); i++) {
		const CameraSpec &camera = sif->_dlgCams[i].spec;
		CameraAngle angle(camera.angle.x, camera.angle.y, &camera.position.x, 1.0f, camera.fov, 3);

		app->getCameraAngleMgr()->addAngle(camera.label.c_str(), &angle);
	}

	for (uint32 i = 0; i < sif->_cineCams.size(); i++) {
		const CameraSpec &camera = sif->_cineCams[i];
		CameraAngle angle(camera.angle.x, camera.angle.y, &camera.position.x, 1.0f, camera.fov, 2);

		app->getCameraAngleMgr()->addAngle(camera.label.c_str(), &angle);
	}

	for (uint32 i = 0; i < sif->_soundTracks.size(); i++) {
		if (!_soundTracks.appendReportingDuplicate(sif->_soundTracks[i], true) && Gk3Engine::isDeveloperMode())
			warning("SceneData::loadFromSif(): attempt to insert duplicate sound track %s", sif->_soundTracks[i].c_str());
	}

	for (uint32 i = 0; i < sif->_positions.size(); i++)
		addPosition(&sif->_positions[i]);

	for (uint32 i = 0; i < sif->_regions.size(); i++)
		_regions->setRegion(sif->_regions[i].label.c_str(), &sif->_regions[i].rect);

	for (uint32 i = 0; i < sif->_triggers.size(); i++) {
		Trigger *trigger = new Trigger(sif->_triggers[i].noun, sif->_triggers[i].rect, true);

		_triggers->getTriggers().appendReportingDuplicate(trigger, true);
	}

	for (uint32 i = 0; i < sif->_models.size(); i++)
		addModel(&sif->_models[i]);

	_groups = sif->_groups;
}

void SceneData::initFromSifData(SifData *sif) {
	App *app = g_engine->getApp();

	app->getAnimator()->clearActors();

	Collision *collision = g_engine->getCurrentScene()->getCollision();
	if (collision && Gk3Engine::isDeveloperMode()) {
		for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = _positions.begin(); it != _positions.end(); ++it) {
			const Vec3 &position = it->second->getPosition();
			if (collision->getBoundCellAt(&position.x) == 0xFF && collision->isAreaBlocked(&position.x))
				warning("SceneData::initFromSifData(): position %s is 2 pixels into a black region of the Walker Boundary Map", it->first.c_str());
		}
	}

	for (uint32 i = 0; i < sif->_actors.size(); i++)
		addActor(&sif->_actors[i]);

	if (!sif->_ego.model.empty()) {
		Actor *ego = addActor(&sif->_ego);

		g_engine->getCurrentScene()->setEgo(ego);
	}

	for (uint32 i = 0; i < _animGasProps.size(); i++)
		_animGasProps[i]->play();

	ActorFace::purgeUnusedEyeSprites();

	for (uint32 i = 0; i < sif->_inspectCams.size(); i++) {
		InspectCamSpec inspect = sif->_inspectCams[i];
		CameraAngleSpec angle(inspect.spec.angle.x, inspect.spec.angle.y, &inspect.spec.position.x, 1.0f, 0.0f, -1);
		int noun = inspect.noun;

		angle.type = 0;

		if (noun) {
			for (uint32 j = 0; j < _modelObjects.size(); j++) {
				if (_modelObjects[j]->getNoun() == noun)
					_modelObjects[j]->setInspectCamera(&angle);
			}

			for (uint32 j = 0; j < _animGasProps.size(); j++) {
				if (_animGasProps[j]->getNoun() == noun)
					_animGasProps[j]->setInspectCamera(&angle);
			}

			for (uint32 j = 0; j < _actors.size(); j++) {
				if (_actors[j]->getNoun() == noun)
					_actors[j]->setInspectCamera(&angle);
			}
		} else {
			ModelObject *model = getModelFromName(inspect.model.c_str());
			if (model)
				model->setInspectCamera(&angle);
		}
	}
}

bool SceneData::addModel(const ModelSpec *spec) {
	if (spec->type == 3) {
		for (uint32 i = 0; i < _animGasProps.size(); i++) {
			if (_animGasProps[i]->getType() == spec->type && scumm_stricmp(_animGasProps[i]->getName(), spec->model.c_str()) == 0) {
				if (Gk3Engine::isDeveloperMode())
					warning("SceneData::addModel(): attempt to insert duplicate Anim Gas Prop %s", spec->model.c_str());

				return false;
			}
		}

		AnimGasProp *prop = new AnimGasProp(spec, _curScene);
		return _animGasProps.appendReportingDuplicate(prop, true);
	}

	for (uint32 i = 0; i < _modelObjects.size(); i++) {
		if (_modelObjects[i]->getType() == spec->type && scumm_stricmp(_modelObjects[i]->getName(), spec->model.c_str()) == 0) {
			if (Gk3Engine::isDeveloperMode())
				warning("SceneData::addModel(): attempt to insert duplicate model %s", spec->model.c_str());

			return false;
		}
	}

	ModelObject *object = new ModelObject(spec, _curScene, false);
	return _modelObjects.appendReportingDuplicate(object, true);
}

void SceneData::addPosition(const PositionSpec *spec) {
	if (_positions.find(spec->label) == _positions.end()) {
		Position *position = new Position(*spec);

		_positions.insert(Common::Pair<Common::String, Position *>(spec->label, position));
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("SceneData::addPosition(): attempt to insert duplicate position %s", spec->label.c_str());
	}
}

Actor *SceneData::addActor(const ActorSpec *spec) {
	for (uint32 i = 0; i < _actors.size(); i++) {
		if (_actors[i]->getNoun() == spec->noun) {
			if (Gk3Engine::isDeveloperMode())
				warning("SceneData::addActor(): attempt to insert duplicate actor %s", spec->model.c_str());

			return nullptr;
		}
	}

	Actor *actor = new Actor(spec);

	_actors.appendReportingDuplicate(actor, true);
	g_engine->getApp()->getAnimator()->addActor(actor);
	actor->init();

	Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator found = _positions.find(spec->posLabel);
	if (found != _positions.end())
		actor->getWalkerMgr()->setPositionAndHeading(&found->second->getPosition().x, found->second->getHeading());

	return actor;
}

void SceneData::deleteActors() {
	for (uint32 i = 0; i < _actors.size(); i++)
		_actors[i]->stopAllActivity();

	while (_actors.size()) {
		delete _actors[0];
		_actors.remove_at(0);
	}
}

ModelObject *SceneData::getModelFromNoun(int noun) {
	ModelObject *result = nullptr;

	for (uint32 i = 0; i < _modelObjects.size(); i++) {
		if (_modelObjects[i]->getNoun() == noun) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromNoun(): a(n) model '%s' with a duplicate noun '%s' was found", _modelObjects[i]->getName(), Gk3Engine::nounToString(noun).c_str());

			result = _modelObjects[i];
		}
	}

	for (uint32 i = 0; i < _animGasProps.size(); i++) {
		if (_animGasProps[i]->getNoun() == noun) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromNoun(): a(n) gassed model '%s' with a duplicate noun '%s' was found", _animGasProps[i]->getName(), Gk3Engine::nounToString(noun).c_str());

			result = _animGasProps[i];
		}
	}

	for (uint32 i = 0; i < _actors.size(); i++) {
		if (_actors[i]->getNoun() == noun) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromNoun(): a(n) actor '%s' with a duplicate noun '%s' was found", _actors[i]->getName(), Gk3Engine::nounToString(noun).c_str());

			result = _actors[i];
		}
	}

	return result;
}

ModelObject *SceneData::getModelFromName(const char *name) {
	ModelObject *result = nullptr;

	for (uint32 i = 0; i < _modelObjects.size(); i++) {
		if (scumm_stricmp(_modelObjects[i]->getName(), name) == 0) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromName(): a(n) model '%s' with a duplicate name '%s' was found", _modelObjects[i]->getName(), name);

			result = _modelObjects[i];
		}
	}

	for (uint32 i = 0; i < _animGasProps.size(); i++) {
		if (scumm_stricmp(_animGasProps[i]->getName(), name) == 0) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromName(): a(n) gassed model '%s' with a duplicate name '%s' was found", _animGasProps[i]->getName(), name);

			result = _animGasProps[i];
		}
	}

	for (uint32 i = 0; i < _actors.size(); i++) {
		if (scumm_stricmp(_actors[i]->getName(), name) == 0) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getModelFromName(): a(n) actor '%s' with a duplicate name '%s' was found", _actors[i]->getName(), name);

			result = _actors[i];
		}
	}

	return result;
}

AnimGasProp *SceneData::getAnimGasPropFromNoun(int noun) {
	AnimGasProp *result = nullptr;

	for (uint32 i = 0; i < _animGasProps.size(); i++) {
		if (_animGasProps[i]->getNoun() == noun) {
			if (result && Gk3Engine::isDeveloperMode())
				warning("SceneData::getAnimGasPropFromNoun(): a(n) gassed model '%s' with a duplicate noun '%s' was found", _animGasProps[i]->getName(), Gk3Engine::nounToString(noun).c_str());

			result = _animGasProps[i];
		}
	}

	return result;
}

bool SceneData::hasBoundaryMapName() const {
	return !_boundaryMapName.empty();
}

bool SceneData::loadBoundaryMap() {
	delete _collision;
	_collision = nullptr;

	if (!hasBoundaryMapName())
		return false;

	_collision = new Collision();
	return _collision->loadBoundMap(_boundaryMapName.c_str(), &_boundWorldSize.x, &_boundWorldOffset.x);
}

void SceneData::buildCameraBounds() {
	_cameraBoundOwned.setOwnsItems(true);
	_cameraBoundOwned.deleteAll();

	for (int32 i = 0; i < _cameraBoundModels.getCount(); i++) {
		int handle = (int)(intptr)*_cameraBoundModels.elementAt(i);
		BoundaryMesh *mesh = g_engine->createBoundaryMesh((uint16)handle, 0);

		if ((uint32)i >= _cameraBoundTypes.size())
			warning("SceneData::buildCameraBounds(): no boundary type for the camera boundary %d", i);
		else
			mesh->setUserValue(_cameraBoundTypes[i]);

		_cameraBoundOwned.add(mesh);
	}
}

} // End of namespace Gk3
