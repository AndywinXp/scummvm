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
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/animator.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/collision.h"
#include "gk3/game/generics.h"
#include "gk3/game/inset.h"
#include "gk3/game/model_object.h"
#include "gk3/game/noun_list.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/graphics/g_model.h"
#include "gk3/interface/app.h"
#include "gk3/interface/layer_mgr.h"
#include "gk3/interface/plate.h"

namespace Gk3 {

Actor *Gk3Engine::getActorByName(const char *name, bool *isEgo, bool mustBeCharacter) {
	if (isEgo)
		*isEgo = false;

	if (!getCharacterIndexByName(name) && mustBeCharacter) {
		if (isDeveloperMode())
			warning("Error: who the hell is '%s'?", name);

		return nullptr;
	}

	Actor *actor = nullptr;
	int noun = getNounByName(name);
	if (noun && hasAnimator()) {
		actor = g_engine->getApp()->getAnimator()->findActorById(noun);
		if (actor) {
			if (isEgo) {
				Scene *scene = g_engine->getCurrentScene();
				if (!scene)
					warning("Gk3Engine::getActorByName(): there is no current scene");
				else if (actor == scene->getEgo())
					*isEgo = true;
			}
		} else if (mustBeCharacter && isDeveloperMode()) {
			warning("Error: who the hell is '%s'?", name);
		}
	}

	return actor;
}

bool Gk3Engine::hasValidSceneData() {
	Scene *scene = g_engine->getCurrentScene();
	return scene && scene->getSceneData();
}

Collision *Gk3Engine::getSceneCollisionMap() {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		if (isDeveloperMode())
			warning("Error: no current scene.");

		return nullptr;
	}

	if (scene->hasCollision())
		return scene->getCollision();

	if (isDeveloperMode())
		warning("Error: current scene has no collision map.");

	return nullptr;
}

Actor *Gk3Engine::getEgo() {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		if (isDeveloperMode())
			warning("Error: no current scene.");

		return nullptr;
	}

	Actor *ego = scene->getEgo();
	if (!ego && isDeveloperMode())
		warning("Error: current scene has no ego.");

	return ego;
}

Actor *Gk3Engine::getEgoQuiet() {
	Scene *scene = g_engine->getCurrentScene();
	if (scene)
		return scene->getEgo();

	return nullptr;
}

ActorFace *Gk3Engine::getActorFaceByName(const char *name) {
	Actor *actor = getActorByName(name, nullptr, true);
	if (actor)
		return getActorFace(actor);

	return nullptr;
}

ActorFace *Gk3Engine::getActorFace(Actor *actor) {
	ActorFace *face = actor->getFace();
	if (!face && isDeveloperMode())
		warning("Warning: '%s' does not have a properly set up face.", actor->getName());

	return face;
}

HeadTurn *Gk3Engine::getActorHeadByName(const char *name) {
	HeadTurn *head = nullptr;
	Actor *actor = getActorByName(name, nullptr, true);
	if (actor) {
		head = actor->getHead();
		if (!head && isDeveloperMode())
			warning("Warning: '%s' does not have a properly set up head.", name);
	}

	return head;
}

AnimGasProp *Gk3Engine::getGasPropByName(const char *name) {
	AnimGasProp *prop = nullptr;
	int noun = getNounByName(name);
	if (noun) {
		SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getGasPropByName");
		if (!sceneData)
			return nullptr;

		prop = sceneData->getAnimGasPropFromNoun(noun);
		if (!prop && isDeveloperMode())
			warning("Error: '%s' is not a valid GAS prop name.", name);
	}

	return prop;
}

ModelObject *Gk3Engine::getModelObjectByNoun(const char *name) {
	ModelObject *object = nullptr;
	int noun = getNounByName(name);
	if (noun) {
		SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getModelObjectByNoun");
		if (!sceneData)
			return nullptr;

		object = sceneData->getModelFromNoun(noun);
		if (!object && isDeveloperMode())
			warning("Error: '%s' is not a valid model name.", name);
	}

	return object;
}

ModelObject *Gk3Engine::getModelObjectByName(const char *name) {
	SceneData *sceneData = Generics::getCurrentSceneData("Gk3Engine::getModelObjectByName");
	if (!sceneData)
		return nullptr;

	ModelObject *object = sceneData->getModelFromName(name);
	if (!object && isDeveloperMode())
		warning("Error: '%s' is not a valid model name.", name);

	return object;
}

CameraAngle *Gk3Engine::getCameraAngleByName(const char *name) {
	if (!hasCameraAngleMgr()) {
		warning("Gk3Engine::getCameraAngleByName(): there is no camera angle manager");
		return nullptr;
	}

	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(name);
	if (!angle && isDeveloperMode())
		warning("Error: '%s' is not a valid camera angle (not found in SIF). Call DumpCameraAngles() to see valid camera angles.", name);

	return angle;
}

Position *Gk3Engine::getPositionByName(const char *name) {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Gk3Engine::getPositionByName(): there is no current scene");
		return nullptr;
	}

	Position *position = scene->findPosition(name);
	if (!position && isDeveloperMode())
		warning("Error: '%s' is not a valid position. Call DumpPositions() to see valid positions.", name);

	return position;
}

Plate *Gk3Engine::getInsetPlateByName(const char *name) {
	Inset *inset = Inset::getCurrentInset();
	if (!inset) {
		warning("Gk3Engine::getInsetPlateByName(): there is no current inset");
		return nullptr;
	}

	Plate *plate = inset->findPlateByName(name);
	if (!plate && isDeveloperMode())
		warning("Error: '%s' is not a valid inset plate name.", name);

	return plate;
}

CaptionMgr *Gk3Engine::getCaptionMgr() {
	return g_engine->getApp()->getLayerMgr()->getCaptionMgr();
}

int Gk3Engine::getSceneModelHandleByName(const char *name) {
	int handle = 0;
	ModelObject *object = getModelObjectByName(name);
	if (object) {
		handle = object->getHandle();
		if (!handle || stringsEqualIgnoreCase(objectNameOrEmpty(g_engine->getModel(handle)), "default")) {
			if (isDeveloperMode())
				warning("Error: model '%s' does not exist in scene.", name);
		}
	}

	return handle;
}

bool Gk3Engine::nounHasTopicsLeft(int noun) {
	NounList *nounList = g_engine->getApp()->getActionMgr()->getTopNounList();
	NounObject *object = nounList ? nounList->findNounById(noun) : nullptr;
	if (!object) {
		warning("Gk3Engine::nounHasTopicsLeft(): there is no noun object for the noun %d", noun);
		return false;
	}

	return object->hasActiveTopicAction();
}

void Gk3Engine::preloadGenericsFile(const char *name, const char *context) {
	getApp()->getGenerics()->preloadFile(name, context);
}

} // End of namespace Gk3
