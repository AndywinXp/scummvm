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
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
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
#include "gk3/game/position.h"
#include "gk3/game/region_coll.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/sif_data.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/graphics/boundary_mesh.h"
#include "gk3/interface/app.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_deque.h"

namespace Gk3 {

static const float kDefaultCameraRadius = 16.0f;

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
	_curScene = 0;
	_defaultFov = 0.0f;
	_collision = nullptr;
	_useSkybox = false;
	_cameraRadius = 0.0f;
	_triggers = nullptr;
	_regions = nullptr;
}

SceneData::~SceneData() {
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
