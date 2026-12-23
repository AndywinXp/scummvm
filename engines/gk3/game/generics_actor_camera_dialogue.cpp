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
#include "common/stablemap.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/anim/g_anim.h"
#include "gk3/anim/g_anim_events_x.h"
#include "gk3/base/notify.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/base/point.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/anim_base.h"
#include "gk3/game/anim_gas_prop.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/camera.h"
#include "gk3/game/camera_angle.h"
#include "gk3/game/camera_angle_look_target.h"
#include "gk3/game/camera_angle_mgr.h"
#include "gk3/game/collision.h"
#include "gk3/game/conversation_mgr.h"
#include "gk3/game/dialogue_mgr.h"
#include "gk3/game/flag_mgr.h"
#include "gk3/game/game_state.h"
#include "gk3/game/generics.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/model_look_target.h"
#include "gk3/game/model_object.h"
#include "gk3/game/mouse_look_target.h"
#include "gk3/game/noun_object.h"
#include "gk3/game/player_look_target.h"
#include "gk3/game/point_look_target.h"
#include "gk3/game/position.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/host/registry.h"
#include "gk3/interface/app.h"
#include "gk3/interface/caption_mgr.h"
#include "gk3/interface/movie_layer.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

int Generics::blink(int preload, const char *actorName, const char *blinkName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	int animation = 0;

	if (*blinkName)
		animation = Gk3Engine::getAnimationHandleByName(blinkName, -1);

	face->getEyelids()->blink(animation, preload == 1);
	return 0;
}

int Generics::changeShoes(const char *actorName, const char *shoeType) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	actor->setShoeType(Common::String(shoeType));
	return 0;
}

int Generics::clearMood(const char *actorName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	face->setMood(nullptr);
	return 0;
}

int Generics::clearRegion(const Notify *waitHandle, const char *actorName, int regionId, float destAccuracy, const char *exitPosition) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	if (!actor)
		return 1;

	Notify notify(waitHandle);
	actor->walkToClearRegion(regionId, exitPosition, destAccuracy, &notify, true, isEgo, false);
	return 0;
}

int Generics::actionWaitClearRegion(const Notify *waitHandle, const char *actorName, int regionId, float destAccuracy, const char *exitPosition) {
	bool isEgo = false;

	if (!waitHandle && Gk3Engine::isDeveloperMode())
		warning("Generics::actionWaitClearRegion(): you MUST wait for ActionWaitClearRegion to complete");

	if (!Gk3Engine::getActorByName(actorName, &isEgo, true) || !Gk3Engine::getPositionByName(exitPosition))
		return 1;

	const char *prefix = "";

	if (waitHandle)
		prefix = "Wait";

	Common::String text = Common::String::format("%s ClearRegion(\"%s\", %d, %f, \"%s\")", prefix, actorName, regionId, (double)destAccuracy, exitPosition);

	if (g_engine->getApp()->getGameState()->isIdleState())
		g_engine->getApp()->getActionMgr()->playSheepScript(text.c_str(), false, waitHandle);
	else
		clearRegion(waitHandle, actorName, regionId, destAccuracy, exitPosition);

	return 0;
}

int Generics::handsOffWalker(const Notify *waitHandle, const char *actorName) {
	if (!waitHandle && Gk3Engine::isDeveloperMode())
		warning("Generics::handsOffWalker(): you MUST wait for HandsOffWalker to complete");

	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	actor->getWalker()->setHandsOffNotify(waitHandle);
	return 0;
}

int Generics::setClownShoes(const char *actorName, int enable) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	actor->getWalker()->setClownShoes(enable);
	return 0;
}

int Generics::setBoundaryMap(const char *boundaryMapName, float worldX, float worldY, float offsetX, float offsetY) {
	Scene *scene = g_engine->getCurrentScene();
	if (scene) {
		if (Gk3Engine::isDeveloperMode())
			setWalkerBoundaryGizmoShown(0);

		float offset[2];
		float worldSize[2];
		offset[0] = offsetX;
		offset[1] = offsetY;
		worldSize[0] = worldX;
		worldSize[1] = worldY;
		scene->getCollision()->loadBoundMap(boundaryMapName, worldSize, offset);
	}

	return 0;
}

int Generics::disableEyeJitter(const char *actorName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	face->getEyes()->setJitterDisabled(true);
	return 0;
}

int Generics::dumpActor(const char *actorName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("Dumping actor %s...\n\n", actorName);
	actor->dumpWalker(&scope);
	return 0;
}

int Generics::dumpActorPosition(const char *actorName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	ActorWalker *walker = actor->getWalker();
	ReportScope scope(__FILE__, __LINE__, 7, nullptr);
	scope.print("actor '%s' h=%f, pos=(%f,%f,%f)\n", actorName, walker->getHeading() * 57.295776, walker->getPosition().x, walker->getPosition().y, walker->getPosition().z);
	return 0;
}

int Generics::enableEyeJitter(const char *actorName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	face->getEyes()->setJitterDisabled(false);
	return 0;
}

int Generics::expression(int preload, const char *actorName, const char *expressionName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	if (preload)
		face->preloadExpression(expressionName);
	else
		face->playExpression(expressionName);

	return 0;
}

int Generics::eyeJitter(const char *actorName) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	face->getEyes()->jitter(false);
	return 0;
}

int Generics::getEgoCurrentLocationCount(int *result) {
	StageMgr *stageMgr = g_engine->getApp()->getStageMgr();
	*result = g_engine->getApp()->getFlagMgr()->getEgoLocationCount(stageMgr->getCurrentLocation(), stageMgr->getCurrentTime());
	return 0;
}

int Generics::getEgoLocationCount(int *result, const char *locationName) {
	*result = 0;
	int location = Gk3Engine::getLocationByName(locationName, true);
	if (!location)
		return 1;

	*result = g_engine->getApp()->getFlagMgr()->getEgoLocationCount(location, g_engine->getApp()->getStageMgr()->getCurrentTime());
	return 0;
}

int Generics::getEgoName(const char **result) {
	*result = "";
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::getEgoName(): there is no current scene");
		return 1;
	}

	Actor *ego = scene->getEgo();
	if (!ego)
		return 1;

	_resultText = Gk3Engine::nounToString(ego->getNoun());
	*result = _resultText.c_str();
	return 0;
}

int Generics::getIndexedPosition(const char **result, int index) {
	int status = 0;
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::getIndexedPosition(): there is no current scene");
		*result = "";
		return 1;
	}

	Common::StableMap<Common::String, Position *, StringLessNoCase> &positions = scene->getSceneData()->getPositions();
	int count = (int)positions.size();
	if (index < 0 || index > count - 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::getIndexedPosition(): illegal indexed position %d. Must be between 0 and %d", index, count - 1);

		index = 0;
		status = 1;
	}

	Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = positions.begin();
	if (it == positions.end()) {
		warning("Generics::getIndexedPosition(): the scene has no positions");
		*result = "";
		return 1;
	}

	for (int i = 0; i < index; i++)
		++it;

	*result = it->first.c_str();
	return status;
}

int Generics::getPositionCount(int *result) {
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::getPositionCount(): there is no current scene");
		*result = 0;
		return 0;
	}

	*result = (int)scene->getSceneData()->getPositions().size();
	return 0;
}

int Generics::glance(const Notify *waitHandle, const char *actorName, int percentX, int percentY, int durationMs) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	if (percentX < -100 || percentX > 100 || percentY < -100 || percentY > 100 || durationMs <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::glance(): invalid parameter(s) sent to Glance()");

		return 1;
	}

	Point look(percentX, percentY);
	face->getEyes()->glance(&look.x, &look.x, durationMs, 1, waitHandle);
	return 0;
}

int Generics::glanceX(const Notify *waitHandle, const char *actorName, int leftPercentX, int leftPercentY, int rightPercentX, int rightPercentY, int durationMs) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	if (leftPercentX < -100 || leftPercentX > 100 || leftPercentY < -100 || leftPercentY > 100 || rightPercentX < -100 || rightPercentX > 100 || rightPercentY < -100 || rightPercentY > 100 || durationMs <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::glanceX(): invalid parameter(s) sent to GlanceX()");

		return 1;
	}

	Point left(leftPercentX, leftPercentY);
	Point right(rightPercentX, rightPercentY);
	face->getEyes()->glance(&left.x, &right.x, durationMs, 1, waitHandle);
	return 0;
}

int Generics::initEgoPosition(const char *positionName) {
	Actor *ego = Gk3Engine::getEgo();
	Position *position = Gk3Engine::getPositionByName(positionName);
	if (!ego || !position)
		return 1;

	ego->getWalker()->setPositionAndHeading(position->getPosition(), position->getHeading());

	if (!position->getCamera().empty()) {
		cutToCameraAngle(position->getCamera().c_str(), 1);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::initEgoPosition(): no camera information is supplied in position '%s'", positionName);

	return 1;
}

int Generics::isActorAtLocation(int *result, const char *actorName, const char *locationName) {
	int status = 1;
	int actorIndex = Gk3Engine::getCharacterIndexByName(actorName);
	int location = Gk3Engine::getLocationByName(locationName, false);
	*result = 0;

	if (actorIndex && (!*locationName || location)) {
		FlagMgr *flagMgr = g_engine->getApp()->getFlagMgr();
		bool value;

		if (location)
			value = flagMgr->getActorLocation(actorIndex) == location;
		else
			value = flagMgr->getActorLocation(actorIndex) != g_engine->getApp()->getStageMgr()->getCurrentLocation();

		status = 0;
		*result = value;
	}

	return status;
}

int Generics::isActorNear(int preload, int *result, const char *actorName, const char *positionName, float distance, int walkingVariant) {
	if (preload) {
		*result = 1;
		return 0;
	}

	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	Position *position = Gk3Engine::getPositionByName(positionName);
	*result = 0;

	if (!actor || !position)
		return 1;

	if (distance < 0.0f) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::isActorNear(): distance of %f is not valid - must be >= 0", (double)distance);

		return 1;
	}

	float actorPosition[3];
	float referenceHeading;
	ActorWalker *walker = actor->getWalker();
	if (!(uint8)walkingVariant || !walker->getWalkDestination(actorPosition, nullptr))
		walker->getCurrentAnimReferencePoint(actorPosition, &referenceHeading);

	Vec2 actorPoint;
	Vec2 target;
	actorPoint.x = actorPosition[0];
	actorPoint.y = actorPosition[2];
	target.x = position->getPosition().x;
	target.y = position->getPosition().z;

	if (actorPoint.distanceTo(&target) >= distance)
		return 0;

	*result = 1;
	return 0;
}

int Generics::isCurrentEgo(int *result, const char *actorName) {
	bool isEgo = false;

	if (Gk3Engine::getCharacterIndexByName(actorName) == 3)
		return 1;

	*result = 0;

	if (Gk3Engine::getActorByName(actorName, &isEgo, false)) {
		if (isEgo)
			*result = 1;
	}

	return 0;
}

int Generics::lookitActor(const char *actorName, const char *otherActorName, const char *componentsSpec, float durationSec, int highPriority) {
	Actor *other = Gk3Engine::getActorByName(otherActorName, nullptr, true);
	if (!other)
		return 1;

	int anchor = 0;
	int model = other->getHandle();
	int mesh = other->getCharacterData()->headMeshIndex;
	Vec3 offset = Vec3::zero;

	if (mesh == -1) {
		offset.y = -6.0f;
		anchor = 1;
	}

	RefPtr<ModelLookTarget> modelTarget(new ModelLookTarget(model, mesh, anchor, &offset.x));
	RefPtr<LookTarget> target(modelTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitCameraAngle(const char *actorName, const char *cameraAngle, const char *componentsSpec, float durationSec, int highPriority) {
	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(cameraAngle);
	if (!angle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::lookitCameraAngle(): '%s' is not a valid camera angle (not found in SIF). Call DumpCameraAngles() to see valid camera angles", cameraAngle);

		return 1;
	}

	RefPtr<CameraAngleLookTarget> angleTarget(new CameraAngleLookTarget(angle));
	RefPtr<LookTarget> target(angleTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitCancel(const char *actorName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	if (!actor->getLookit() && Gk3Engine::isDeveloperMode())
		warning("Generics::lookitCancel(): actor '%s' is not able to execute lookit commands", actorName);

	actor->cancelLookit();
	return 0;
}

bool Generics::parseLookitComponents(const char *spec, uint8 *eyes, uint8 *head, uint8 *body) {
	*eyes = 0;
	*head = 0;
	*body = 0;
	bool result = true;
	while (*spec && result) {
		char component = *spec;
		if (component == 'a' || component == 'A') {
			*eyes = 1;
			*head = 1;
			*body = 1;
		} else if (component == 'b' || component == 'B') {
			*body = 1;
		} else if (component == 'e' || component == 'E') {
			*eyes = 1;
		} else if (component == 'h' || component == 'H') {
			*head = 1;
		} else {
			if (Gk3Engine::isDeveloperMode())
				warning("Generics::parseLookitComponents(): invalid component spec: '%s'", spec);

			result = false;
		}

		spec++;
	}

	return result;
}

int Generics::lookitLock(const char *actorName, const char *componentsSpec, float durationSec) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	uint8 eyes;
	uint8 head;
	uint8 body;
	parseLookitComponents(componentsSpec, &eyes, &head, &body);

	int eyesCommand = eyes != 0 ? 2 : 0;
	int headCommand = head != 0 ? 2 : 0;
	int bodyCommand = body != 0 ? 2 : 0;
	RefPtr<LookTarget> target;
	actor->lookAt(eyesCommand, headCommand, bodyCommand, target, (int)(int64)(durationSec * 1000.0), 0);
	return 0;
}

int Generics::lookitModel(const char *actorName, const char *modelName, const char *componentsSpec, float durationSec, int highPriority) {
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (!model)
		return 1;

	RefPtr<ModelLookTarget> modelTarget(new ModelLookTarget(model, -1, 0, &Vec3::zero.x));
	RefPtr<LookTarget> target(modelTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitModelX(const char *actorName, const char *modelName, int mesh, const char *boxModifier, float offsetX, float offsetY, float offsetZ, const char *componentsSpec, float durationSec, int highPriority) {
	int status = 1;
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (!model)
		return status;

	int anchor;

	if (Gk3Engine::parseVerticalAnchor(boxModifier, &anchor)) {
		GModel *modelObject = g_engine->getModel(model);
		modelObject->touch();
		int32 meshCount = modelObject->getMeshCount();
		if (mesh < 0 || mesh > meshCount - 1) {
			modelObject = g_engine->getModel(model);
			modelObject->touch();

			if (Gk3Engine::isDeveloperMode())
				warning("Generics::lookitModelX(): illegal 'mesh' value in LookitModelX(): model '%s' does not have a mesh %d - value must be between 0 and %d", modelName, mesh, modelObject->getMeshCount() - 1);
		} else {
			Vec3 offset;
			offset.x = offsetX;
			offset.y = offsetY;
			offset.z = offsetZ;

			RefPtr<ModelLookTarget> modelTarget(new ModelLookTarget(model, mesh, anchor, &offset.x));
			RefPtr<LookTarget> target(modelTarget);
			status = lookit(actorName, target, componentsSpec, durationSec, highPriority);
		}
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::lookitModelX(): illegal 'boxModifier' value in LookitModelX(): '%s' is not valid", boxModifier);
	}

	return status;
}

int Generics::lookitMouse(const char *actorName, const char *componentsSpec, float durationSec, int highPriority) {
	RefPtr<MouseLookTarget> mouseTarget(new MouseLookTarget());
	RefPtr<LookTarget> target(mouseTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitNoun(const char *actorName, const char *nounName, const char *componentsSpec, float durationSec, int highPriority) {
	ModelObject *object = Gk3Engine::getModelObjectByNoun(nounName);
	if (!object)
		return 1;

	if (object->getType() == 4)
		return lookitSceneModel(actorName, object->getName(), componentsSpec, durationSec, highPriority);

	return lookitModel(actorName, object->getName(), componentsSpec, durationSec, highPriority);
}

int Generics::lookitPlayer(const char *actorName, const char *componentsSpec, float durationSec, int highPriority) {
	RefPtr<PlayerLookTarget> playerTarget(new PlayerLookTarget());
	RefPtr<LookTarget> target(playerTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitPoint(const char *actorName, float x, float y, float z, const char *componentsSpec, float durationSec, int highPriority) {
	float point[3];
	point[0] = x;
	point[1] = y;
	point[2] = z;

	RefPtr<PointLookTarget> pointTarget(new PointLookTarget(point));
	RefPtr<LookTarget> target(pointTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookitSceneModel(const char *actorName, const char *modelName, const char *componentsSpec, float durationSec, int highPriority) {
	int exists = 0;
	doesSceneModelExist(&exists, modelName);

	if (!exists) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::lookitSceneModel(): scene model '%s' does not exist in scene", modelName);

		return 1;
	}

	BoundingBox bounds;
	g_engine->getSceneModelBounds(&bounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), modelName);

	float middle[3];
	middle[0] = (bounds.min.x + bounds.max.x) / 2.0f;
	middle[1] = (bounds.min.y + bounds.max.y) / 2.0f;
	middle[2] = (bounds.min.z + bounds.max.z) / 2.0f;

	RefPtr<PointLookTarget> pointTarget(new PointLookTarget(middle));
	RefPtr<LookTarget> target(pointTarget);
	return lookit(actorName, target, componentsSpec, durationSec, highPriority);
}

int Generics::lookit(const char *actorName, const RefPtr<LookTarget> &target, const char *componentsSpec, float durationSec, int highPriority) {
	int status = 1;
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (actor) {
		uint8 eyes;
		uint8 head;
		uint8 body;
		parseLookitComponents(componentsSpec, &eyes, &head, &body);
		actor->lookAt(eyes != 0, head != 0, body != 0, target, (int)(int64)(durationSec * 1000.0), highPriority);
		status = 0;
	}

	return status;
}

int Generics::lookitUnlock(const char *actorName, const char *componentsSpec) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	uint8 eyes;
	uint8 head;
	uint8 body;
	parseLookitComponents(componentsSpec, &eyes, &head, &body);

	int eyesCommand = eyes != 0 ? 4 : 0;
	int headCommand = head != 0 ? 4 : 0;
	int bodyCommand = body != 0 ? 4 : 0;
	RefPtr<LookTarget> target;
	actor->lookAt(eyesCommand, headCommand, bodyCommand, target, 0, 0);
	return 0;
}

int Generics::setFidgetGas(int preload, const Notify *waitHandle, const char *actorName, const char *gasName, int fidgetType) {
	int status = 1;
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return status;

	if (preload) {
		if (*gasName) {
			Common::String file = Common::String(gasName) + ".gas";
			status = preloadFile(file.c_str(), "");
		}

		return status;
	}

	Notify notify(waitHandle);

	if (*gasName) {
		Common::String file = Common::String(gasName) + ".gas";
		actor->setFidget(file.c_str(), fidgetType, &notify);
	} else {
		actor->clearFidget(fidgetType, &notify);
	}

	return 0;
}

int Generics::setActorLocation(const char *actorName, const char *locationName) {
	int actorIndex = Gk3Engine::getCharacterIndexByName(actorName);
	int location = Gk3Engine::getLocationByName(locationName, false);
	if (actorIndex && (!*locationName || location)) {
		g_engine->getApp()->getFlagMgr()->setActorLocation(actorIndex, location);
		return 0;
	}

	return 1;
}

int Generics::setActorOffstage(const char *actorName) {
	setActorLocation(actorName, "");
	return 0;
}

int Generics::isActorOffstage(int *result, const char *actorName) {
	return isActorAtLocation(result, actorName, "");
}

int Generics::setActorOnMap(const char *actorName, int onMap) {
	int actorIndex = Gk3Engine::getCharacterIndexByName(actorName);
	if (!actorIndex)
		return 1;

	g_engine->getApp()->getFlagMgr()->setActorOnMap(actorIndex, onMap != 0);

	if (onMap)
		setActorOffstage(actorName);

	return 0;
}

int Generics::isActorOnMap(int *result, const char *actorName) {
	int actorIndex = Gk3Engine::getCharacterIndexByName(actorName);
	if (!actorIndex)
		return 1;

	*result = g_engine->getApp()->getFlagMgr()->isActorOnMap(actorIndex);
	return 0;
}

int Generics::setActorPosition(const char *actorName, const char *positionName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	Position *position = Gk3Engine::getPositionByName(positionName);
	if (!actor || !position)
		return 1;

	actor->getWalker()->setPositionAndHeading(position->getPosition(), position->getHeading());
	return 0;
}

int Generics::setEgo(const char *actorName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::setEgo(): there is no current scene");
		return 1;
	}

	scene->setEgo(actor);
	return 0;
}

int Generics::setEgoLocationCount(const char *locationName, int count) {
	int status = 1;
	int value = count;

	if (count < 0) {
		value = 0;

		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setEgoLocationCount(): count %d for %s must be >= 0", 0, locationName);
	}

	int location = Gk3Engine::getLocationByName(locationName, true);
	if (location) {
		status = 0;
		g_engine->getApp()->getFlagMgr()->setEgoLocationCount(location, g_engine->getApp()->getStageMgr()->getCurrentTime(), value);
	}

	return status;
}

int Generics::setEyeOffsets(const char *actorName, float leftX, float leftY, float rightX, float rightY) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	Vec2 right;
	Vec2 left;
	right.x = rightX;
	right.y = rightY;
	left.x = leftX;
	left.y = leftY;
	face->getEyes()->setLook(&left, &right, false);
	return 0;
}

int Generics::setIdleGAS(int preload, const Notify *waitHandle, const char *actorName, const char *gasName) {
	return setFidgetGas(preload, waitHandle, actorName, gasName, 0);
}

int Generics::setListenGAS(int preload, const Notify *waitHandle, const char *actorName, const char *gasName) {
	return setFidgetGas(preload, waitHandle, actorName, gasName, 1);
}

int Generics::setMood(int preload, const char *actorName, const char *mood) {
	ActorFace *face = Gk3Engine::getActorFaceByName(actorName);
	if (!face)
		return 1;

	if (preload)
		face->preloadMood(mood);
	else
		face->setMood(mood);

	return 0;
}

int Generics::setNextEgo() {
	Actor *ego = Gk3Engine::getEgo();
	if (!ego)
		return 1;

	Actor *next = g_engine->getApp()->getAnimator()->getNextActor(ego);
	if (!next) {
		warning("Generics::setNextEgo(): there is no next actor");
		return 1;
	}

	if (Gk3Engine::isDeveloperMode())
		debug("Setting to next ego '%s'...", Gk3Engine::nounToString(next->getNoun()).c_str());

	g_engine->getCurrentScene()->setEgo(next);
	return 0;
}

int Generics::setPrevEgo() {
	Actor *ego = Gk3Engine::getEgo();
	if (!ego)
		return 1;

	Actor *previous = g_engine->getApp()->getAnimator()->getPrevActor(ego);
	if (!previous) {
		warning("Generics::setPrevEgo(): there is no previous actor");
		return 1;
	}

	if (Gk3Engine::isDeveloperMode())
		debug("Setting to previous ego '%s'...", Gk3Engine::nounToString(previous->getNoun()).c_str());

	g_engine->getCurrentScene()->setEgo(previous);
	return 0;
}

int Generics::setTalkGAS(int preload, const Notify *waitHandle, const char *actorName, const char *gasName) {
	return setFidgetGas(preload, waitHandle, actorName, gasName, 2);
}

int Generics::setWalkAnim(int preload, const char *actorName, const char *startAnim, const char *continueAnim, const char *startTurnLeftAnim, const char *startTurnRightAnim) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	if (preload) {
		if (*startAnim)
			g_engine->loadAnimHandle(startAnim, -1, 1);

		if (*continueAnim)
			g_engine->loadAnimHandle(continueAnim, -1, 1);

		if (*startTurnLeftAnim)
			g_engine->loadAnimHandle(startTurnLeftAnim, -1, 1);

		if (*startTurnRightAnim)
			g_engine->loadAnimHandle(startTurnRightAnim, -1, 1);

		return 0;
	}

	if (actor->getWalker()->loadWalkAnimations(startAnim, continueAnim, startTurnLeftAnim, startTurnRightAnim))
		return 0;

	return 1;
}

int Generics::startFidget(const Notify *waitHandle, const char *actorName, int fidgetType) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	Notify notify(waitHandle);
	actor->startFidget(fidgetType, &notify);
	return 0;
}

int Generics::startIdleFidget(const Notify *waitHandle, const char *actorName) {
	return startFidget(waitHandle, actorName, 0);
}

int Generics::startListenFidget(const Notify *waitHandle, const char *actorName) {
	return startFidget(waitHandle, actorName, 1);
}

int Generics::startTalkFidget(const Notify *waitHandle, const char *actorName) {
	return startFidget(waitHandle, actorName, 2);
}

int Generics::stopFidget(const Notify *waitHandle, const char *actorName) {
	Actor *actor = Gk3Engine::getActorByName(actorName, nullptr, true);
	if (!actor)
		return 1;

	if (!waitHandle) {
		AutoScript *idleScript = actor->getFidgetMgr()->getIdleScript();
		if (idleScript && idleScript->isComplexScript()) {
			int state = actor->getState();
			if ((!state || state == 2) && Gk3Engine::isDeveloperMode())
				warning("Generics::stopFidget(): the actor '%s' is currently in a complex fidget and you did not wait on this function", Gk3Engine::nounToString(actor->getNoun()).c_str());
		}
	}

	Notify notify(waitHandle);
	actor->stopFidget(false, true, &notify);
	return 0;
}

int Generics::turnHead(const Notify *waitHandle, const char *actorName, int percentX, int percentY, int durationMs) {
	HeadTurn *head = Gk3Engine::getActorHeadByName(actorName);
	if (!head)
		return 1;

	if (percentX < -100 || percentX > 100 || percentY < -100 || percentY > 100 || durationMs <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::turnHead(): invalid parameter(s) sent to HeadTurn()");

		return 1;
	}

	head->turn(percentX, percentY, durationMs, 1, waitHandle);
	return 0;
}

int Generics::turnToModel(const Notify *waitHandle, const char *actorName, const char *modelName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	ModelObject *model = Gk3Engine::getModelObjectByName(modelName);
	if (!actor || !model)
		return 1;

	Notify notify(waitHandle);
	actor->approachTurnToModel(model, &notify, isEgo);
	return 0;
}

int Generics::setWalkerBoundaryModelBlocked(const char *modelName, int blocked) {
	Collision *collision = Gk3Engine::getSceneCollisionMap();
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (!collision || !model)
		return 1;

	if ((uint8)blocked)
		collision->addModelBlock(model);
	else
		collision->removeModelBlock(model);

	return 0;
}

int Generics::setWalkerBoundaryRegionBlocked(int regionIndex, int regionBoundaryIndex, int blocked) {
	Collision *collision = Gk3Engine::getSceneCollisionMap();
	if (collision && regionIndex >= 128 && regionIndex <= 254) {
		if (collision->hasRegionValue(regionIndex)) {
			if ((uint8)blocked)
				collision->blockRegion(regionIndex, regionBoundaryIndex);
			else
				collision->unblockRegion(regionIndex, regionBoundaryIndex);

			return 0;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setWalkerBoundaryRegionBlocked(): boundary map does not have a region of index %d", regionIndex);
	}

	return 1;
}

int Generics::walkNear(const Notify *waitHandle, const char *actorName, const char *positionName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	if (!actor)
		return 1;

	Notify notify(waitHandle);
	return !actor->approachNear(positionName, &notify, true, isEgo, false);
}

int Generics::walkNearModel(const Notify *waitHandle, const char *actorName, const char *modelName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	ModelObject *model = Gk3Engine::getModelObjectByName(modelName);
	if (!actor || !model)
		return 1;

	Notify notify(waitHandle);
	return !actor->approachNearModel(model, &notify, true, isEgo, false);
}

int Generics::walkTo(const Notify *waitHandle, const char *actorName, const char *positionName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	if (!actor)
		return 1;

	Notify notify(waitHandle);
	return !actor->approachWalkTo(positionName, &notify, true, isEgo, false);
}

int Generics::walkToAnimation(int preload, const Notify *waitHandle, const char *actorName, const char *animationName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	if (!actor)
		return 1;

	if (preload) {
		g_engine->loadAnimHandle(animationName, -1, 1);
		return 0;
	}

	Notify notify(waitHandle);
	if (actor->approachAnim(animationName, &notify, true, isEgo, false))
		return 0;

	return 1;
}

int Generics::walkToSeeModel(const Notify *waitHandle, const char *actorName, const char *modelName) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	ModelObject *model = Gk3Engine::getModelObjectByName(modelName);
	if (!actor || !model)
		return 1;

	Notify notify(waitHandle);
	return !actor->approachWalkToSee(model, &notify, true, isEgo, false);
}

int Generics::walkToXZ(const Notify *waitHandle, const char *actorName, float xPos, float zPos) {
	bool isEgo = false;
	Actor *actor = Gk3Engine::getActorByName(actorName, &isEgo, true);
	if (!actor)
		return 1;

	Vec3 position;
	position.x = xPos;
	position.y = actor->getWalker()->getPosition().y;
	position.z = zPos;

	Notify notify(waitHandle);
	return !actor->walkToPosition(&position, &notify, true, isEgo, false);
}

int Generics::wasEgoEverInLocation(int *result, const char *locationName) {
	*result = 0;
	int location = Gk3Engine::getLocationByName(locationName, true);
	if (!location)
		return 1;

	*result = g_engine->getApp()->getFlagMgr()->wasEgoInLocation(location);
	return 0;
}

int Generics::clearPropGAS(const Notify *wait, const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		Notify notify(wait);

		prop->clearPropGas(&notify);
		return 0;
	}

	return 1;
}

int Generics::setPropGAS(int preload, const Notify *wait, const char *modelName, const char *gasName) {
	int result = 1;
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		if (preload) {
			if (*gasName)
				result = preloadFile((Common::String(gasName) + ".gas").c_str(), "");
		} else {
			Notify notify(wait);

			if (*gasName)
				prop->setPropGas((Common::String(gasName) + ".gas").c_str(), &notify, true);
			else
				prop->clearPropGas(&notify);

			return 0;
		}
	}

	return result;
}

int Generics::startPropFidget(const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		prop->play();
		return 0;
	}

	return 1;
}

int Generics::stopPropFidget(const Notify *wait, const char *modelName) {
	AnimGasProp *prop = Gk3Engine::getGasPropByName(modelName);
	if (prop) {
		Notify notify(wait);

		prop->stop(&notify, true);
		return 0;
	}

	return 1;
}

int Generics::setCameraBoundaryModelBlocked(const char *modelName, int blocked) {
	int model = Gk3Engine::getModelHandleByName(modelName);
	if (!model)
		return 1;

	GModel *modelObject = g_engine->getModel(model);
	modelObject->setDirtyFlags(modelObject->getDirtyFlags() | 2);

	if ((uint8)blocked)
		g_engine->getApp()->getCamera()->addExtraBoundaryModel(model, true);
	else
		g_engine->getApp()->getCamera()->removeExtraBoundaryModel(model);

	return 0;
}

int Generics::clearForcedCameraCuts() {
	g_engine->getApp()->getCamera()->setForceCameraCuts(false);
	return 0;
}

int Generics::cutToCameraAngle(const char *cameraName, int force) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	bool forced = (uint8)force || g_engine->getApp()->getCamera()->getForceCameraCuts();
	g_engine->getApp()->getCameraAngleMgr()->cutTo(cameraName, !forced, true);
	return 0;
}

int Generics::cutToCameraAngleX(float horizAngle, float vertAngle, float x, float y, float z) {
	Camera *camera = g_engine->getApp()->getCamera();
	bool useBoundaries = camera->getUseBoundaries();
	camera->setUseBoundaries(false);

	float target[3];
	target[0] = x;
	target[1] = y;
	target[2] = z;

	float vert = (float)(vertAngle * 0.017453292);
	float horiz = (float)(horizAngle * 0.017453292);
	CameraAngle angle(horiz, vert, target, 1.0f, 0.0f, -1);
	camera->cutTo(&angle, false, true);
	camera->setUseBoundaries(useBoundaries);
	return 0;
}

int Generics::defaultInspect(const Notify *waitHandle, const char *noun) {
	ModelObject *object = Gk3Engine::getModelObjectByNoun(noun);
	if (!object)
		return 1;

	CameraAngle angle;
	object->fillInspectCameraAngle(&angle);
	g_engine->getApp()->getCamera()->glideTo(&angle, waitHandle, false, 0.0f, false);
	return 0;
}

int Generics::disableCameraBoundaries() {
	g_engine->getApp()->getCamera()->setUseBoundaries(false);
	return 0;
}

int Generics::dumpCamera() {
	int status = 1;

	if (Gk3Engine::hasCamera()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping camera...\n\n");
		g_engine->getApp()->getCamera()->printReport(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpCamera(): cannot dump camera - camera does not exist");
	}

	return status;
}

int Generics::dumpCameraAngles() {
	int status = 1;

	if (Gk3Engine::hasCameraAngleMgr()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping camera angles...\n\n");
		g_engine->getApp()->getCameraAngleMgr()->dump(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpCameraAngles(): cannot dump camera angles - camera angle mgr does not exist");
	}

	return status;
}

int Generics::enableCameraBoundaries() {
	g_engine->getApp()->getCamera()->setUseBoundaries(true);
	return 0;
}

int Generics::inspectModelUsingAngle(const char *modelName, const char *cameraName) {
	ModelObject *object = Gk3Engine::getModelObjectByNoun(modelName);
	CameraAngle *angle = Gk3Engine::getCameraAngleByName(cameraName);
	if (!object || !angle)
		return 1;

	g_engine->getApp()->getCamera()->inspectWithAngle(object, angle, nullptr);
	return 0;
}

int Generics::getCameraAngleCount(int *result) {
	*result = g_engine->getApp()->getCameraAngleMgr()->getAngleCount();
	return 0;
}

int Generics::setCameraAngleType(const char *cameraName, const char *type) {
	if (!Gk3Engine::hasCameraAngleMgr()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraAngleType(): cannot set camera angle types - camera angle mgr does not exist");

		return 1;
	}

	CameraAngle *angle = g_engine->getApp()->getCameraAngleMgr()->getAngle(cameraName);
	if (!angle) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraAngleType(): named camera angle does not exist in this scene");

		return 1;
	}

	int angleType;
	Gk3Engine::stringToCameraAngleType(type, &angleType);
	angle->spec.type = angleType;
	angle->notifyObservers();
	return 0;
}

int Generics::getCameraClipBack(float *result) {
	*result = g_engine->getApp()->getCamera()->getBack();
	return 0;
}

int Generics::getCameraClipFront(float *result) {
	*result = g_engine->getApp()->getCamera()->getFront();
	return 0;
}

int Generics::getCameraFOV(float *result) {
	*result = (float)(g_engine->getApp()->getCamera()->getTargetAngle().spec.getEffectiveFov() * 57.295776);
	return 0;
}

int Generics::getIndexedCameraAngle(const char **result, int index) {
	int status = 0;
	CameraAngleMgr *mgr = g_engine->getApp()->getCameraAngleMgr();
	int count = mgr->getAngleCount();
	if (index < 0 || index > count - 1) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::getIndexedCameraAngle(): illegal indexed camera angle %d. Must be between 0 and %d", index, count - 1);

		index = 0;
		status = 1;
	}

	_resultText = mgr->getAngleName(index);
	*result = _resultText.c_str();
	return status;
}

int Generics::glideToCameraAngle(const Notify *waitHandle, const char *cameraName, float numSteps) {
	if (!Gk3Engine::getCameraAngleByName(cameraName))
		return 1;

	g_engine->getApp()->getCameraAngleMgr()->glideTo(cameraName, waitHandle, true, numSteps, true);
	return 0;
}

int Generics::inspectObject(const Notify *waitHandle) {
	NounObject *current = g_engine->getApp()->getActionMgr()->getCurrentObject();
	if (!current) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::inspectObject(): there is no current object in InspectObject()");

		return 1;
	}

	ModelObject *object = Gk3Engine::getModelObjectByName(current->getName());
	if (!object)
		return 1;

	g_engine->getApp()->getCamera()->inspect(object, waitHandle);
	return 0;
}

int Generics::isCameraGlideEnabled(int *result) {
	*result = g_engine->getApp()->getCamera()->getSmoothMotion();
	return 0;
}

int Generics::setCameraClipBack(float distance) {
	g_engine->getApp()->getCamera()->setBack(distance);
	return 0;
}

int Generics::setCameraClipFront(float distance) {
	g_engine->getApp()->getCamera()->setFront(distance);
	return 0;
}

int Generics::setCameraFOV(float fieldOfView) {
	int status = 0;

	if (fieldOfView < 1.0f || fieldOfView > 180.0f) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setCameraFOV(): camera FOV must be between 1 and 180. clamping to fit");

		status = 1;
	}

	if (fieldOfView >= 1.0f) {
		if (fieldOfView > 180.0f)
			fieldOfView = 180.0f;
	} else {
		fieldOfView = 1.0f;
	}

	g_engine->getApp()->getCamera()->setFov((float)(fieldOfView * 0.017453292));
	return status;
}

int Generics::setCameraGlide(int glide) {
	g_engine->getApp()->getCamera()->setSmoothMotion(glide != 0);
	g_engine->getRegistry()->setCameraGlide(glide != 0);
	return 0;
}

int Generics::clearDefaultDialogueCamera() {
	g_engine->getApp()->getCamera()->clearDefaultDialogueAngle();
	return 0;
}

int Generics::clearDialogueCameras() {
	if (g_engine->hasCurrentConversation()) {
		g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr()->clearDialogueCameras();
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::clearDialogueCameras(): ClearDialogueCameras() called before Stage constructed");

	return 1;
}

int Generics::setDefaultDialogueCamera(const char *cameraName) {
	g_engine->getApp()->getCamera()->setDefaultDialogueAngle(cameraName);
	return 0;
}

int Generics::setDialogueCameras(const char *cameraNames) {
	if (!g_engine->hasCurrentConversation()) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::setDialogueCameras(): SetDialogueCameras() called before Stage constructed");

		return 1;
	}

	ConversationMgr *conversations = g_engine->getApp()->getStageMgr()->getStage()->getConversationMgr();
	conversations->clearDialogueCameras();

	Common::Array<Common::String> tokens;
	Common::String text = cameraNames;
	uint32 position = 0;
	while (position < text.size()) {
		while (position < text.size() && (text[position] == ' ' || text[position] == ',' || text[position] == '\t'))
			position++;

		uint32 start = position;

		while (position < text.size() && text[position] != ' ' && text[position] != ',' && text[position] != '\t')
			position++;

		if (position > start)
			tokens.push_back(text.substr(start, position - start));
	}

	for (uint32 i = 0; i < tokens.size() && i < 6; i++)
		conversations->addDialogueCamera(tokens[i]);

	if (tokens.size() > 6 && Gk3Engine::isDeveloperMode())
		warning("Generics::setDialogueCameras(): more than %d cameras in call to SetDialogueCameras() - extra(s) ignored", 6);

	return 0;
}

int Generics::setForcedCameraCuts(int flag) {
	g_engine->getApp()->getCamera()->setForceCameraCuts(flag != 0);
	return 0;
}

int Generics::unInspect(const Notify *waitHandle) {
	Camera *camera = g_engine->getApp()->getCamera();
	if (camera->getLastObject()) {
		camera->restoreInspectAngle(waitHandle);
		return 0;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("Generics::unInspect(): UnInspect() called but no model is being inspected");

	return 1;
}

int Generics::setCinematicsEnabled(int enabled) {
	g_engine->getApp()->getCamera()->setCinematicsEnabled(enabled != 0, true);
	return 0;
}

int Generics::addCaptionDefault(const char *captionText) {
	Gk3Engine::getCaptionMgr()->addCaption(captionText, 0);
	return 0;
}

int Generics::addCaptionEgo(const char *captionText) {
	int noun = 0;
	Scene *scene = g_engine->getCurrentScene();
	if (!scene) {
		warning("Generics::addCaptionEgo(): there is no current scene");
	} else if (scene->getEgo()) {
		noun = scene->getEgo()->getNoun();
	}

	Gk3Engine::getCaptionMgr()->addCaption(captionText, noun);
	return 0;
}

int Generics::addCaptionVoiceOver(const char *captionText) {
	Gk3Engine::getCaptionMgr()->addCaption(captionText, 1289);
	return 0;
}

int Generics::animEvent(const char *eventType, const char *eventData) {
	int result = 1;
	uint32 length = strlen(eventData);
	char *data = new char[length + 1];
	Common::strlcpy(data, eventData, length + 1);

	GAnimEventsX *event = AnimBase::createEventFromEntry(0, "[GK3]", eventType, data, -1, nullptr);
	if (event) {
		event->execute(nullptr);
		result = 0;
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::animEvent(): unable to create event - bad data or type");
	}

	delete[] data;
	delete event;
	return result;
}

int Generics::clearCaptionText() {
	Gk3Engine::getCaptionMgr()->removeAllCaptions();
	return 0;
}

int Generics::continueDialogue(int preload, const Notify *waitHandle, int numLines, int withFidgets) {
	if (preload) {
		int index = 0;

		if (numLines > 0) {
			while (true) {
				Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(_lastDialogue.c_str());
				Common::String fileName = lineId + ".yak";
				if (!g_engine->getFileMgr()->resourceExists(fileName.c_str()))
					break;

				int status = preloadFile(fileName.c_str(), "");
				if (status)
					return status;

				if (!DialogueMgr::advanceLineId(&_lastDialogue, 1))
					break;

				if (++index >= numLines)
					return 0;
			}
		}
	} else {
		Notify notify(waitHandle);
		g_engine->getApp()->getDialogueMgr()->continueDialogue(&notify, numLines, withFidgets);
	}

	return 0;
}

int Generics::dumpAnimator() {
	int status = 1;

	if (Gk3Engine::hasAnimator()) {
		status = 0;
		ReportScope scope(__FILE__, __LINE__, 7, nullptr);
		scope.print("Dumping Animator...\n\n");
		g_engine->getApp()->getAnimator()->dump(&scope);
	} else if (Gk3Engine::isDeveloperMode()) {
		warning("Generics::dumpAnimator(): cannot dump animator - animator does not exist");
	}

	return status;
}

bool Generics::setAnimInterpolationEnabled(GAnim *anim, void *argument) {
	anim->setInterpolationEnabled(*(const bool *)argument);
	return true;
}

bool Generics::isInterpolationEnabled() {
	return g_engine->getAnimInterpolationEnabled();
}

int Generics::setInterpolationEnabled(int enabled) {
	g_engine->setAnimInterpolationEnabled(enabled != 0);

	bool value = (uint8)enabled != 0;
	g_engine->forEachAnim(setAnimInterpolationEnabled, &value);

	Scene *scene = g_engine->getCurrentScene();
	if (scene) {
		StdDeque<Actor *> &actors = scene->getSceneData()->getActors();
		for (uint32 i = 0; i < actors.size(); i++)
			actors[i]->getWalker()->setInterpolationEnabled(enabled != 0);
	}

	return 0;
}

int Generics::endConversation(const Notify *waitHandle) {
	if (!waitHandle && Gk3Engine::isDeveloperMode())
		warning("Generics::endConversation(): EndConversation() should be called with a wait");

	Notify notify(waitHandle);
	g_engine->getApp()->getDialogueMgr()->endConversation(&notify);
	return 0;
}

int Generics::setConversation(const Notify *waitHandle, const char *conversationName) {
	Common::String name = conversationName;
	Notify notify(waitHandle);
	DialogueMgr::startConversation(name, &notify);
	return 0;
}

int Generics::startAnimationCommon(int preload, const Notify *waitHandle, int animKind, int loop, int moveAllowed, const char *animationName) {
	int anim = Gk3Engine::getAnimationHandleByName(animationName, animKind);
	if (!anim)
		return 1;

	if (preload) {
		g_engine->getAnim(anim)->load();
		return 0;
	}

	Notify notify(waitHandle);
	if (g_engine->getApp()->getAnimator()->startAnim(anim, (uint8)loop != 0, &notify, moveAllowed, 1, 0))
		return 0;

	return 1;
}

int Generics::startDialogue(int preload, const Notify *waitHandle, const char *licensePlate, int numLines, int withFidgets) {
	if (preload) {
		_lastDialogue = licensePlate;
		int index = 0;

		if (numLines > 0) {
			while (true) {
				Common::String lineId = g_engine->getApp()->getDialogueMgr()->makeLineId(_lastDialogue.c_str());
				Common::String fileName = lineId + ".yak";
				int status = preloadFile(fileName.c_str(), "");
				if (status)
					return status;

				if (!DialogueMgr::advanceLineId(&_lastDialogue, 1))
					break;

				if (++index >= numLines)
					return 0;
			}
		}
	} else {
		Notify notify(waitHandle);
		g_engine->getApp()->getDialogueMgr()->playDialogue(licensePlate, &notify, numLines, withFidgets);
	}

	return 0;
}

int Generics::startMom(int preload, const Notify *waitHandle, const char *momAnimationName) {
	Common::String name = Common::String::format("%c%s", g_engine->getRegistry()->getLanguageLetter(), momAnimationName);
	return startAnimationCommon(preload, waitHandle, 1, 0, 0, name.c_str());
}

int Generics::startMorphAnimation(int preload, const Notify *waitHandle, const char *animationName, int animStartFrame, int morphFrames) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	GAnim *animation = g_engine->getAnim(anim);
	if (!animation) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): animation '%s' does not exist, cannot morph", animationName);

		return 1;
	}

	animation->touch();

	if (animStartFrame >= animation->getNumFrames()) {
		animation->touch();

		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): starting frame of anim for morph is less than the total number of frames in the anim (asked for %d, total is %d)", morphFrames, animation->getNumFrames());

		return 1;
	}

	if (morphFrames <= 0) {
		if (Gk3Engine::isDeveloperMode())
			warning("Generics::startMorphAnimation(): morph frames must be > 0 (value of %d is invalid)", morphFrames);

		return 1;
	}

	if (preload) {
		animation->load();
		return 0;
	}

	Notify notify(waitHandle);
	if (g_engine->getApp()->getAnimator()->startMorph(anim, animStartFrame, morphFrames, &notify))
		return 0;

	return 1;
}

int Generics::startVoiceOver(int preload, const Notify *waitHandle, const char *licensePlate, int numLines) {
	return startDialogue(preload, waitHandle, licensePlate, numLines, 1);
}

int Generics::startYak(int preload, const Notify *waitHandle, const char *yakAnimationName) {
	return startAnimationCommon(preload, waitHandle, 2, 0, 0, yakAnimationName);
}

int Generics::stopAllAnimations() {
	g_engine->getApp()->getAnimator()->stopAllAnims(0xFFFF, 1);
	return 0;
}

int Generics::stopAllMorphAnimations() {
	g_engine->getApp()->getAnimator()->stopAllMorphs(1);
	return 0;
}

int Generics::stopAnimation(const char *animationName) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	g_engine->getApp()->getAnimator()->stopAnim(anim, 0xFFFF, 1);
	return 0;
}

int Generics::stopMorphAnimation(const char *animationName) {
	int anim = g_engine->loadAnimHandle(animationName, -1, 0);
	g_engine->getApp()->getAnimator()->stopMorph(anim, 1);
	return 0;
}

int Generics::playMovie(int preload, const Notify *wait, const char *movieName, bool fullScreen, bool autoClose) {
	if (preload) {
		Common::String name = movieName;
		if (name.rfind('.') == Common::String::npos)
			name += ".bik";

		return preloadFile(name.c_str(), "");
	}

	if (Gk3Engine::isDeveloperMode())
		warning("PlayMovie: trying to play %s", movieName);

	Gk3Engine::getMovieLayer()->play(movieName, wait, fullScreen, autoClose, true);
	return 0;
}

int Generics::setVerbModal(int modal) {
	g_engine->getApp()->getStageMgr()->setVerbModal(modal != 0);
	return 0;
}

int Generics::startVerbCancel() {
	g_engine->getApp()->getStageMgr()->setPreventVerbCancel(false);
	return 0;
}

int Generics::stopVerbCancel() {
	g_engine->getApp()->getStageMgr()->setPreventVerbCancel(true);
	return 0;
}

} // End of namespace Gk3
