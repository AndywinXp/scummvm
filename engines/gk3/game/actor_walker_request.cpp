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
#include "gk3/anim/g_anim.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/model_object.h"
#include "gk3/game/position.h"
#include "gk3/game/region_coll.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const float kPosAccuracyNormal = 2.0f;
static const float kPosAccuracyTight = 1.0f;
static const float kHeadingAccuracyNormal = 0.2617994f;
static const float kHeadingAccuracyTight = 0.015f;
static const float kWalkToSeeModelPosAccuracy = 24.0f;
static const float kUnsetHeading = 2147483648.0f;

bool ActorWalker::walkNear(const char *positionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk, float accuracy) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkNear position(%s)", _characterData->modelName.c_str(), positionName).c_str(), sizeof(_walkErrorInfo));

	Position *position = g_engine->getCurrentScene()->findPosition(positionName);
	if (position) {
		WalkToInfo info;

		info.destPos = position->getPosition();
		info.destHeading = position->getHeading();
		info.destPosAccuracy = accuracy;
		info.startIdle = startIdle;
		info.skipToView = skipToView;
		info.autoScriptWalk = autoScriptWalk;
		info.destHeadingAccuracy = 0.78539819f;

		Notify moved(&param);
		bool result = walk(&info, &moved);

		param.postAndAssign(nullptr);
		return result;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("%s, position is not found", _walkErrorInfo);

	param.postAndAssign(nullptr);
	return false;
}

bool ActorWalker::walkNearModel(ModelObject *model, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk, float accuracy) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkNear ModelObject(%s) ModelObjectNoun(%s)", _characterData->modelName.c_str(), model->getName(), Gk3Engine::nounToString(model->getNoun()).c_str()).c_str(), sizeof(_walkErrorInfo));

	BoundingBox sceneBounds;
	BoundingBox *bounds;

	if (model->getHandle())
		bounds = g_engine->getModelBoundingBox(model->getHandle());
	else
		bounds = g_engine->getSceneModelBounds(&sceneBounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), model->getName());

	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	float center[3];
	float span[3];

	pair[0].midpointOfPair(center);
	pair[0].spanOfPair(span);

	Vector3 spanVector(span[0], span[1], span[2]);
	double halfLength = spanVector.length() * 0.5;

	if (accuracy < 0.0f)
		accuracy = (float)(-(halfLength * accuracy));
	else
		accuracy = (float)(halfLength + accuracy);

	WalkToInfo info;

	info.destPos.x = center[0];
	info.destPos.y = 0.0f;
	info.destPos.z = center[2];
	info.destPosAccuracy = accuracy;
	info.startIdle = startIdle;
	info.skipToView = skipToView;
	info.autoScriptWalk = autoScriptWalk;
	info.destHeadingAccuracy = 0.78539819f;
	info.usePathEndAsDestHeading = 1;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

bool ActorWalker::walkToSeeModel(ModelObject *model, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkToSee ModelObject(%s) ModelObjectNoun(%s)", _characterData->modelName.c_str(), model->getName(), Gk3Engine::nounToString(model->getNoun()).c_str()).c_str(), sizeof(_walkErrorInfo));

	Vec3 center;
	float radius;
	float heading;

	getModelInspectInfo(model, &center.x, &radius, &heading);

	Vec2 delta;

	delta.x = center.x - _curPos.x;
	delta.y = center.z - _curPos.z;

	Vec3 position = center;
	float accuracy = kWalkToSeeModelPosAccuracy;
	float distance = delta.length();
	if (distance > radius) {
		position = center;
		if (movePointAlongHeadingToWalkable(&position.x, radius, heading)) {
			delta.x = position.x - _curPos.x;
			delta.y = position.z - _curPos.z;
			distance = delta.length();
		} else if (accuracy < radius) {
			accuracy = radius;
		}
	}

	if (distance <= radius)
		position = _curPos;

	WalkToInfo info;

	info.destPos = position;
	info.destPosAccuracy = accuracy;
	info.destHeadingAccuracy = kHeadingAccuracyNormal;
	info.startIdle = startIdle;
	info.skipToView = skipToView;
	info.autoScriptWalk = autoScriptWalk;
	info.usePathEndAsDestHeading = 2;
	info.stopType = 1;
	Common::strlcpy(info.modelName, model->getName(), sizeof(info.modelName));
	info.modelPos = center;
	info.modelHeading = heading;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

bool ActorWalker::walkToClearRegion(int regionId, const char *exitPosition, float destAccuracy, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkToClearRegion region(%d) to position(%s)", _characterData->modelName.c_str(), regionId, exitPosition).c_str(), sizeof(_walkErrorInfo));

	Scene *scene = g_engine->getCurrentScene();
	Collision *collision = nullptr;

	if (_useBoundary && scene->hasCollision())
		collision = scene->getCollision();

	if (!collision || !collision->isPointInRegion(&_curPos.x, regionId)) {
		param.postAndAssign(nullptr);
		return true;
	}

	Position *position = scene->findPosition(exitPosition);
	if (!position) {
		if (Gk3Engine::isDeveloperMode())
			warning("%s, position is not found", _walkErrorInfo);

		param.postAndAssign(nullptr);
		return false;
	}

	WalkToInfo info;

	info.destPos = position->getPosition();
	info.destHeading = position->getHeading();
	info.destPosAccuracy = kPosAccuracyNormal;
	info.destHeadingAccuracy = kHeadingAccuracyNormal;
	info.startIdle = startIdle;
	info.skipToView = skipToView;
	info.autoScriptWalk = autoScriptWalk;
	info.keepHandsOff = _parent->getNoun() == g_engine->getApp()->getStageMgr()->getEgo();
	info.destPosMustBeExact = 1;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

void ActorWalker::getModelInspectInfo(ModelObject *model, float *outCenter, float *outRadius, float *outHeading) {
	BoundingBox sceneBounds;
	BoundingBox *bounds;

	if (model->getHandle())
		bounds = g_engine->getModelBoundingBox(model->getHandle());
	else
		bounds = g_engine->getSceneModelBounds(&sceneBounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), model->getName());

	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;
	pair[0].midpointOfPair(outCenter);

	float span[3];

	pair[0].spanOfPair(span);
	*outRadius = (float)(sqrt(span[2] * span[2] + span[0] * span[0]) * 0.5);

	const CameraAngleSpec *camera = model->getInspectCamera();
	if (camera->target.x == kUnsetHeading || camera->target.y == kUnsetHeading || camera->target.z == kUnsetHeading) {
		if (Gk3Engine::isDeveloperMode())
			warning("%s inspect camera is not set properly.\n", _walkErrorInfo);

		*outHeading = 0.0f;
	} else {
		*outHeading = (float)(camera->horizAngle + 3.1415927);
	}
}

bool ActorWalker::movePointAlongHeadingToWalkable(float *position, float distance, float heading) {
	float sine = (float)sin(heading);
	float cosine = (float)cos(heading);

	position[0] = sine * distance + position[0];
	position[2] = cosine * distance + position[2];

	Scene *scene = g_engine->getCurrentScene();
	if (_useBoundary && scene->hasCollision()) {
		Collision *collision = scene->getCollision();
		if (collision->getBoundCellAt(position) == Collision::kCellBlocked) {
			if (!collision->isInsideMap(position)) {
				Vec2 worldSize = *collision->getWorldSize();
				Vec3 end;
				Vec3 minimum;
				Vec3 maximum;

				end.x = position[0];
				end.y = position[1];
				end.z = position[2];

				float scale = worldSize.length();

				end.x = scale * sine * distance + end.x;
				end.z = scale * cosine * distance + end.z;
				collision->getWorldExtents(&minimum.x, &maximum.x);
				minimum.y = position[1];
				maximum.y = position[1];

				Vec3 boxMaximum = Vec3::maximum(minimum, maximum);
				Vec3 boxMinimum = Vec3::minimum(minimum, maximum);
				BoundingBox box(&boxMinimum, &boxMaximum);
				Vec3 start;

				start.x = position[0];
				start.y = position[1];
				start.z = position[2];

				if (!Gk3Engine::segmentBoxIntersect(&start, &end, &box, nullptr))
					return false;
			}

			Vec3 probe;

			probe.x = position[0];
			probe.y = position[1];
			probe.z = position[2];

			float stepX = sine * 3.0f;
			float stepZ = cosine * 3.0f;

			if (!collision->isInsideMap(&probe.x))
				return false;

			while (true) {
				probe.x = probe.x + stepX;
				probe.z = probe.z + stepZ;

				bool blocked = collision->getBoundCellAt(&probe.x) == Collision::kCellBlocked;
				if (!blocked)
					break;

				if (!collision->isInsideMap(&probe.x))
					return false;
			}

			position[0] = probe.x;
			position[2] = probe.z;
		}
	}

	return true;
}

bool ActorWalker::faceModel(ModelObject *model, const Notify *notify, int startIdle) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) FaceModel ModelObject(%s) ModelObjectNoun(%s)", _characterData->modelName.c_str(), model->getName(), Gk3Engine::nounToString(model->getNoun()).c_str()).c_str(), sizeof(_walkErrorInfo));

	BoundingBox sceneBounds;
	BoundingBox *bounds;

	if (model->getHandle())
		bounds = g_engine->getModelBoundingBox(model->getHandle());
	else
		bounds = g_engine->getSceneModelBounds(&sceneBounds, g_engine->getCurrentScene()->getSceneData()->getGraphicsScene(), model->getName());

	Vector3 pair[2];

	pair[0].x = bounds->min.x;
	pair[0].y = bounds->min.y;
	pair[0].z = bounds->min.z;
	pair[1].x = bounds->max.x;
	pair[1].y = bounds->max.y;
	pair[1].z = bounds->max.z;

	float center[3];

	pair[0].midpointOfPair(center);

	Vec2 current;
	Vec2 target;

	current.x = _curPos.x;
	current.y = _curPos.z;
	target.x = center[0];
	target.y = center[2];

	WalkToInfo info;

	info.destPos = _curPos;
	info.destHeading = current.headingTo(&target);
	info.destHeadingAccuracy = kHeadingAccuracyTight;
	info.startIdle = startIdle;
	info.destPosAccuracy = kUnsetHeading;
	info.autoScriptWalk = 0;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

bool ActorWalker::walkToAnim(const char *animName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkToAnim anim(%s)", _characterData->modelName.c_str(), animName).c_str(), sizeof(_walkErrorInfo));

	int handle = g_engine->loadAnimHandle(animName, -1, 0);
	GAnim *anim = g_engine->getAnim(handle);
	bool result = false;

	if (anim && anim->findActionEvent(_animHi.model)) {
		AnimHi info = _animHi;

		initAnimHi(anim, &info, false);

		WalkToInfo walkInfo;

		walkInfo.destPos = info.startWalkFrame0Pos;
		walkInfo.destHeading = info.startWalkFrame0Dir;
		walkInfo.destPosAccuracy = kPosAccuracyTight;
		walkInfo.destHeadingAccuracy = kHeadingAccuracyTight;
		walkInfo.startIdle = startIdle;
		walkInfo.skipToView = skipToView;
		walkInfo.autoScriptWalk = autoScriptWalk;
		walkInfo.destPosMustBeExact = 1;

		Notify moved(&param);

		result = walk(&walkInfo, &moved);
	}

	param.postAndAssign(nullptr);
	return result;
}

bool ActorWalker::walkToPosition(const char *positionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkTo position(%s)", _characterData->modelName.c_str(), positionName).c_str(), sizeof(_walkErrorInfo));

	Position *position = g_engine->getCurrentScene()->findPosition(positionName);
	if (position) {
		WalkToInfo info;

		info.destPos = position->getPosition();
		info.destHeading = position->getHeading();
		info.destPosAccuracy = kPosAccuracyNormal;
		info.destHeadingAccuracy = kHeadingAccuracyNormal;
		info.startIdle = startIdle;
		info.skipToView = skipToView;
		info.autoScriptWalk = autoScriptWalk;
		info.destPosMustBeExact = 1;

		Notify moved(&param);
		bool result = walk(&info, &moved);

		param.postAndAssign(nullptr);
		return result;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("%s, position is not found", _walkErrorInfo);

	param.postAndAssign(nullptr);
	return false;
}

bool ActorWalker::walkToRegion(const char *regionName, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkToRegion region(%s)", _characterData->modelName.c_str(), regionName).c_str(), sizeof(_walkErrorInfo));

	Vec2 point;
	Vec3 destination = _curPos;

	point.x = _curPos.x;
	point.y = _curPos.z;

	Vec4 *found = g_engine->getCurrentScene()->getRegions()->getRegion(regionName);
	if (found) {
		Vec4 region = *found;
		if (!region.contains(&point)) {
			Vec2 clamped;

			region.scaleAboutCenter(0.89999998f);
			region.clampPointToRegion(&point, &clamped);
			destination.x = clamped.x;
			destination.z = clamped.y;
		}

		WalkToInfo info;

		info.destPos = destination;
		info.destPosAccuracy = kPosAccuracyNormal;
		info.startIdle = startIdle;
		info.skipToView = skipToView;
		info.autoScriptWalk = autoScriptWalk;
		info.stopType = 2;
		info.region = region;

		Notify moved(&param);
		bool result = walk(&info, &moved);

		param.postAndAssign(nullptr);
		return result;
	}

	if (Gk3Engine::isDeveloperMode())
		warning("%s, position is not found", _walkErrorInfo);

	param.postAndAssign(nullptr);
	return false;
}

bool ActorWalker::walkToPoint(const float *position, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);

	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) WalkTo position(%8.2f, %8.2f, %8.2f)", _characterData->modelName.c_str(), position[0], position[1], position[2]).c_str(), sizeof(_walkErrorInfo));

	WalkToInfo info;

	info.destPos.x = position[0];
	info.destPos.y = position[1];
	info.destPos.z = position[2];
	info.destPosAccuracy = kPosAccuracyNormal;
	info.startIdle = startIdle;
	info.skipToView = skipToView;
	info.autoScriptWalk = autoScriptWalk;
	info.destPosMustBeExact = 1;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

bool ActorWalker::walkToPointWithHeading(const float *position, float heading, const Notify *notify, int startIdle, int skipToView, int autoScriptWalk) {
	Notify param(notify);
	WalkToInfo info;

	info.destPos.x = position[0];
	info.destPos.y = position[1];
	info.destPos.z = position[2];
	info.destHeading = heading;
	info.destPosAccuracy = kPosAccuracyNormal;
	info.destHeadingAccuracy = kHeadingAccuracyNormal;
	info.startIdle = startIdle;
	info.skipToView = skipToView;
	info.autoScriptWalk = autoScriptWalk;
	info.destPosMustBeExact = 1;

	Notify moved(&param);
	bool result = walk(&info, &moved);

	param.postAndAssign(nullptr);
	return result;
}

} // End of namespace Gk3
