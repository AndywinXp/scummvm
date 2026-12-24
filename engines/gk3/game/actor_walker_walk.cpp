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
#include "gk3/events/game_progress_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/game_state.h"
#include "gk3/game/model_object.h"
#include "gk3/game/position.h"
#include "gk3/game/region_coll.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kUnsetHeading = 2147483648.0f;
static const float kPosAccuracyNormal = 2.0f;
static const float kPosAccuracyTight = 1.0f;
static const float kHeadingAccuracyNormal = 0.2617994f;
static const float kHeadingAccuracyTight = 0.015f;
static const float kWalkToSeeModelPosAccuracy = 24.0f;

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

void ActorWalker::beginPathWalk(const WalkToInfo *info, const Common::Array<Vec2> *path, bool morph) {
	if (path->size() < 2)
		endWalk(true);

	if (_scheduleResume) {
		_scheduleResume->destroy();
		_scheduleResume = nullptr;
	}

	if (_curWalkState > kWalkStateWalking) {
		if (_curWalkState == kWalkStateStop) {
			if (!isWalkAnimationDone()) {
				setPendingWalkTo(info);
				return;
			}
		} else if (_curWalkState > kWalkStateDone) {
			return;
		}

		setCurrWalkTo(info, path);

		Vec2 delta;

		delta.x = _curPos.x - info->destPos.x;
		delta.y = _curPos.z - info->destPos.z;

		if (delta.length() > info->destPosAccuracy) {
			if (!skipToViewIfRequested()) {
				if (morph)
					beginMorphToStart();
				else
					takeOff();
			}
		} else {
			enterStopState(true);
		}

		return;
	}

	Vec2 delta;

	delta.x = _curPos.x - info->destPos.x;
	delta.y = _curPos.z - info->destPos.z;

	if (delta.length() <= info->destPosAccuracy) {
		setCurrWalkTo(info, path);
		enterStopState(true);
	} else if (!info->skipToView || isPositionVisible(&_curPos.x)) {
		Vec2 current;

		current.x = _curPos.x;
		current.y = _curPos.z;

		float heading = current.headingTo(&(*path)[1]);
		if (Gk3Engine::isAngleWithin(heading, _curHeading, 1.5707964f)) {
			resetTurnSpeed();
			setCurrWalkTo(info, path);
		} else {
			setPendingWalkTo(info);
			enterStopState(false);
		}
	} else {
		setCurrWalkTo(info, path);
		skipToViewIfRequested();
	}
}

void ActorWalker::findPathUpdatingAvoidList(bool anyStartHeading, WalkToInfo *info, Common::Array<Vec2> *path) {
	detectActorCollisions();
	findPath(anyStartHeading, info, path);
}

void ActorWalker::updateSpecialMapPoints(const WalkToInfo *info) {
	Collision *collision = g_engine->getCurrentScene()->getCollision();
	Common::List<Vec3>::iterator it = _specialMapPoints.begin();
	while (it != _specialMapPoints.end()) {
		if (collision->isSameCell(&it->x, &_curPos.x))
			++it;
		else
			it = _specialMapPoints.erase(it);
	}

	if (info->destPosMustBeExact == 1 && !isPositionWalkable(&info->destPos.x)) {
		if (collision->isAreaBlocked(&info->destPos.x)) {
			if (Gk3Engine::isDeveloperMode())
				warning("%s is too far into the black.  This is serious folks!", _walkErrorInfo);
		} else {
			_specialMapPoints.push_back(info->destPos);
		}
	}

	if (!isPositionWalkable(&_curPos.x)) {
		if (collision->isAreaBlocked(&_curPos.x)) {
			if (Gk3Engine::isDeveloperMode())
				warning("%s is standing too far into the black.  This is serious folks!", _walkErrorInfo);
		} else {
			_specialMapPoints.push_back(_curPos);
		}
	}

	for (it = _specialMapPoints.begin(); it != _specialMapPoints.end(); ++it)
		collision->openSpecialPoint(&it->x);
}

void ActorWalker::findPath(bool anyStartHeading, WalkToInfo *info, Common::Array<Vec2> *path) {
	path->clear();

	Scene *scene = g_engine->getCurrentScene();
	if (_useBoundary && scene->hasCollision()) {
		Collision *collision = scene->getCollision();

		collision->rebuildLocalBoundMap(false);

		for (uint32 i = 0; i < _walkerAvoidList->size(); i++)
			collision->markWalkerPosition((*_walkerAvoidList)[i].actor, 1, false);

		if (!collision->isInsideMap(&info->destPos.x) && Gk3Engine::isDeveloperMode())
			warning("%s is not on the walker boundary map!", _walkErrorInfo);

		updateSpecialMapPoints(info);
		collision->notifyObservers();

		float startHeading = kUnsetHeading;

		if (!anyStartHeading) {
			startHeading = _curHeading;
			while (startHeading < 0.0f)
				startHeading = startHeading + kTwoPi;

			while (startHeading > kTwoPi)
				startHeading = startHeading - kTwoPi;
		}

		float destHeading = kUnsetHeading;

		if (info->destHeading != kUnsetHeading) {
			destHeading = info->destHeading;
			while (destHeading < 0.0f)
				destHeading = destHeading + kTwoPi;

			while (destHeading > kTwoPi)
				destHeading = destHeading - kTwoPi;
		}

		float accuracy = info->destPosAccuracy;

		if (info->stopType)
			accuracy = 2.0f;

		int flags = collision->findPath(startHeading, &_curPos.x, destHeading, &info->destPos.x, accuracy, path, info->userWalk == 1);
		uint32 count = path->size();
		if (info->destPosMustBeExact == 1 && (count < 2 || (flags & 0xC) != 0) && Gk3Engine::isDeveloperMode())
			warning("%s, Cannot find a path", _walkErrorInfo);

		if (count > 1 && (flags & 0xC) != 0) {
			if (info->destPosMustBeExact) {
				Vec2 end;

				end.x = info->destPos.x;
				end.y = info->destPos.z;
				path->push_back(end);
			} else {
				info->destPos.x = (*path)[path->size() - 1].x;
				info->destPos.z = (*path)[path->size() - 1].y;
			}

			if (info->userWalk == 1 && (*path)[0].distanceTo(&(*path)[path->size() - 1]) < 24.0f)
				path->clear();
		}
	} else {
		Vec2 point;

		point.x = _curPos.x;
		point.y = _curPos.z;
		path->push_back(point);
		point.x = info->destPos.x;
		point.y = info->destPos.z;
		path->push_back(point);
	}

	if (path->size() > 400 && Gk3Engine::isDeveloperMode())
		warning("ActorWalker::FindPath: Long path (%d points) from Point(%5.1f, %5.1f, %5.1f) to Point(%5.1f, %5.1f, %5.1f)", (int)path->size(), info->destPos.x, info->destPos.y, info->destPos.z, _curPos.x, _curPos.y, _curPos.z);
}

void ActorWalker::setCurrWalkTo(const WalkToInfo *info, const Common::Array<Vec2> *path) {
	_currWalkToInfo = *info;

	if (path->size() >= 2) {
		_pathWalker.setPath(*path);

		if (_currWalkToInfo.destPosMustBeExact) {
			Vec2 *end = _pathWalker.getPathEnd();

			end->x = _currWalkToInfo.destPos.x;
			end->y = _currWalkToInfo.destPos.z;
		}
	}
}

void ActorWalker::setPendingWalkTo(const WalkToInfo *info) {
	_havePendingWalkTo = true;
	_pendingWalkToInfo = *info;
}

void ActorWalker::snapToDestination(const WalkToInfo *info) {
	if (info->destPosMustBeExact == 1) {
		float offset[3];

		Vector3::subtract(offset, &info->destPos.x, &_curPos.x);
		moveBy(offset, info->destHeading - _curHeading, true);
	}

	Common::Array<Vec2> path;

	setCurrWalkTo(info, &path);

	if (_curWalkState >= kWalkStateStop)
		endWalk(true);
	else
		enterStopState(true);
}

void ActorWalker::onPathNotFound(const WalkToInfo *info) {
	if (Gk3Engine::isDeveloperMode())
		warning("ActorWalker: Actor(%s), Failed to find a path.", _characterData->modelName.c_str());

	snapToDestination(info);
}

void ActorWalker::startWalk(const WalkToInfo *info, bool morph) {
	WalkToInfo walkToInfo = *info;
	Common::Array<Vec2> path;

	findPathUpdatingAvoidList(true, &walkToInfo, &path);

	if (path.size() >= 2)
		beginPathWalk(&walkToInfo, &path, morph);
	else
		onPathNotFound(info);
}

void ActorWalker::startWalkRequest(const WalkToInfo *info, bool morph) {
	if (info->autoScriptWalk) {
		_parent->setState(2);
	} else {
		_parent->setState(1);
		g_engine->getApp()->getAnimator()->stopAnimByActor(_parent, 65534, !g_engine->isChineseBuild());
	}

	startWalk(info, morph);
}

bool ActorWalker::walk(WalkToInfo *info, const Notify *notify) {
	Notify param(notify);
	Notify moved(&param);
	bool morph = false;

	setNotify(&moved);

	int state = _parent->getState();
	if (state && state != 2) {
		startWalkRequest(info, morph);
	} else if (info->autoScriptWalk) {
		_parent->pauseFidget();
		startWalkRequest(info, morph);
	} else {
		AutoScript *idleScript = _parent->getFidgetMgr()->getIdleScript();
		bool started = false;

		if (!idleScript || !idleScript->isComplexScript()) {
			GAnim *egoAnimation = getEgoAnimation();
			if (egoAnimation) {
				int32 curFrame = egoAnimation->getCurFrame();

				egoAnimation->touch();

				if (egoAnimation->getNumFrames() - curFrame > 4) {
					Notify empty;

					morph = true;
					_parent->stopFidget(false, false, &empty);
					_fidgetWaitWalkInfo.waiting = false;
					startWalkRequest(info, morph);
					started = true;
				}
			}
		}

		if (!started) {
			if (_fidgetWaitWalkInfo.waiting) {
				if (Gk3Engine::isDeveloperMode())
					warning("ActorWalker::Walk: Actor '%s' has Multiple walk requests while still fidgeting", _characterData->modelName.c_str());
			} else {
				Notify wait(this, 0);

				_parent->stopFidget(false, true, &wait);

				if (_parent == g_engine->getCurrentScene()->getEgo()) {
					AutoScript *currentIdle = _parent->getFidgetMgr()->getIdleScript();
					if (currentIdle && currentIdle->isComplexScript() && !g_engine->getApp()->getGameState()->isStateOneOrTwo() && Gk3Engine::isDeveloperMode())
						warning("ActorWalker::Walk: Actor '%s' requested to walk while in a complex idle", _characterData->modelName.c_str());
				}
			}

			_fidgetWaitWalkInfo.waiting = true;
			static_cast<WalkToInfo &>(_fidgetWaitWalkInfo) = *info;
		}
	}

	param.postAndAssign(nullptr);
	return true;
}

bool ActorWalker::getWalkDestination(float *outPosition, float *outHeading) {
	if (_curWalkState == kWalkStateDone)
		return false;

	const WalkToInfo *info = _havePendingWalkTo ? &_pendingWalkToInfo : &_currWalkToInfo;

	if (outPosition) {
		outPosition[0] = info->destPos.x;
		outPosition[1] = info->destPos.y;
		outPosition[2] = info->destPos.z;
	}

	if (outHeading)
		*outHeading = info->destHeading;

	return true;
}

bool ActorWalker::userWalkTo(const Vec3 *position) {
	if (Gk3Engine::isDeveloperMode())
		Common::strlcpy(_walkErrorInfo, Common::String::format("Actor(%s) UserWalkTo position(%8.2f, %8.2f, %8.2f)", _characterData->modelName.c_str(), position->x, position->y, position->z).c_str(), sizeof(_walkErrorInfo));

	WalkToInfo info;

	info.destPos = *position;
	info.autoScriptWalk = 0;
	info.userWalk = 1;

	Vec2 delta;

	delta.x = _curPos.x - position->x;
	delta.y = _curPos.z - position->z;

	if (delta.length() < 24.0f) {
		snapToDestination(&info);
		return false;
	}

	Notify empty;
	return walk(&info, &empty);
}

void ActorWalker::stopWalk(const Notify *notify) {
	Notify param(notify);

	_havePendingWalkTo = false;

	Notify moved(&param);

	setNotify(&moved);

	if (_curWalkState == kWalkStateDone)
		setNotify(nullptr);
	else if (_curWalkState < kWalkStateStop)
		enterStopState(false);

	param.postAndAssign(nullptr);
}

void ActorWalker::update(int elapsed) {
	App *app = g_engine->getApp();

	if (_curWalkState == kWalkStateDone) {
		if (_parent->isVisible()) {
			updateFloorHeight(false);
			_lastUpdateWalkTime += elapsed;
		}
	} else {
		int32 frameRate;

		if (_curWalkAnim)
			frameRate = _curWalkAnim->getFrameRate();
		else
			frameRate = g_engine->getFrameRate();

		if (app->getGameState()->isStateTwo())
			skipToViewIfWalking();

		float lastX = _curPos.x;
		float lastZ = _curPos.z;
		int remaining = elapsed;
		int step = 0;

		while (remaining > 0) {
			if (_curWalkState == kWalkStateDone)
				break;

			step = frameRate;

			if (remaining < frameRate)
				step = remaining;

			remaining -= step;
			advanceWalkAnimation(step);
			updateFloorHeight(true);

			Vec2 delta;

			delta.x = chopSub(_curPos.x, lastX);
			delta.y = chopSub(_curPos.z, lastZ);

			float movedDistance = delta.length();

			lastX = _curPos.x;
			lastZ = _curPos.z;
			checkStopConditions(movedDistance);
			updateHeading(step);
			updateWalkState();
			_lastUpdateWalkTime += step;
		}

		handleCollisions();
	}

	if (_curWalkState != kWalkStateDone && _currWalkToInfo.keepHandsOff == 1 && !app->getGameState()->isStateOneOrTwo()) {
		Common::String script = Common::String::format("wait HandsOffWalker(\"%s\")", Gk3Engine::nounToString(_parent->getNoun()).c_str());

		app->getActionMgr()->playSheepScript(script.c_str(), false, nullptr);
	}

	updateTrigger(&_curPos.x);

	if (_clownShoes)
		applyClownShoesScale();
}

bool ActorWalker::skipToViewIfRequested() {
	if (!_currWalkToInfo.skipToView)
		return false;

	_currWalkToInfo.skipToView = 0;
	return skipToView(true);
}

bool ActorWalker::skipToView(bool checkVisible) {
	float position[3];
	float heading = 0.0f;

	position[0] = _curPos.x;
	position[1] = _curPos.y;
	position[2] = _curPos.z;

	int result = _pathWalker.skipToView(_collisionRadius, position, &heading, this, checkVisible);
	switch (result) {
	case 0:
		return false;

	case 1:
	case 2: {
		float offset[3];

		Vector3::subtract(offset, position, &_curPos.x);
		moveBy(offset, heading - _curHeading, true);

		if (_curWalkState == kWalkStateDone || _curWalkState < kWalkStateWalking)
			startWalkCycle(0);

		if (result == 1)
			updateTrigger(&_curPos.x);

		break;
	}

	default: {
		float offset[3];

		enterStopState(true);

		float destHeading;

		if (_currWalkToInfo.destHeadingAccuracy == kUnsetHeading)
			destHeading = heading;
		else
			destHeading = _currWalkToInfo.destHeading;

		const float *target = &_currWalkToInfo.destPos.x;

		if (_currWalkToInfo.destPosMustBeExact != 1)
			target = position;

		float delta = destHeading - _curHeading;

		Vector3::subtract(offset, target, &_curPos.x);
		moveBy(offset, delta, true);
		break;
	}
	}

	static_cast<GModelX *>(_animHi.model)->updateLightFromFloor();
	return true;
}

void ActorWalker::beginMorphToStart() {
	_curWalkState = kWalkStateMorphToStart;
	playWalkAnim(kWalkAnimStart, 0, true);
}

void ActorWalker::takeOff() {
	_curWalkState = kWalkStateTakeOff;
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(14));

	Vec2 delta;

	delta.x = _curPos.x - _currWalkToInfo.destPos.x;
	delta.y = _curPos.z - _currWalkToInfo.destPos.z;

	if (delta.length() > _currWalkToInfo.destPosAccuracy) {
		float pathHeading = getPathHeading();
		float difference = Gk3Engine::angleDifference(pathHeading, _curHeading);

		resetTurnSpeed();

		if (_anims[kWalkAnimStartTurnRight] && difference >= 1.5707964f && difference <= kPi)
			playWalkAnim(kWalkAnimStartTurnRight, 0, false);
		else if (_anims[kWalkAnimStartTurnLeft] && difference <= -1.5707964f && difference >= -kPi)
			playWalkAnim(kWalkAnimStartTurnLeft, 0, false);
		else
			playWalkAnim(kWalkAnimStart, 0, false);
	} else {
		enterStopState(true);
	}
}

void ActorWalker::startWalkCycle(int frame) {
	_curWalkState = kWalkStateWalking;
	resetTurnSpeed();
	playWalkAnim(kWalkAnimCont, frame, false);
}

void ActorWalker::enterStopState(bool rotate) {
	_curWalkState = kWalkStateStop;
	prepareStop();
	_stateStopRotate = rotate;

	if (rotate) {
		if (isHeadingWithinAccuracy())
			_stateStopRotate = false;
		else if (_currWalkToInfo.destHeadingAccuracy > 0.062831856f)
			_currWalkToInfo.destHeadingAccuracy = _currWalkToInfo.destHeadingAccuracy * 0.25f;

		adjustTurnSpeed(0.0f);
	}
}

bool ActorWalker::isHeadingWithinAccuracy() {
	return _currWalkToInfo.destHeadingAccuracy == kUnsetHeading || Gk3Engine::isAngleWithin(_currWalkToInfo.destHeading, _curHeading, _currWalkToInfo.destHeadingAccuracy);
}

void ActorWalker::prepareStop() {
	if (_curWalkAnim) {
		playWalkAnim(kWalkAnimStart, 0, true);
		_parent->playFootscuffSound();
	}

	const Vec3 *target;

	if (_currWalkToInfo.usePathEndAsDestHeading == 1) {
		target = &_currWalkToInfo.destPos;
	} else {
		if (_currWalkToInfo.usePathEndAsDestHeading != 2)
			return;

		target = &_currWalkToInfo.modelPos;
	}

	Vector3 current(_curPos.x, _curPos.y, _curPos.z);

	_currWalkToInfo.destHeading = current.headingTo(&target->x);
}

float ActorWalker::distanceToPathEnd(const float *position) {
	const Common::Array<Vec2> &points = _pathWalker.getPathPoints();
	Vec2 current;

	current.x = position[0];
	current.y = position[2];

	if (points.empty()) {
		warning("ActorWalker::distanceToPathEnd(): the walker has no path");
		return 0.0f;
	}

	return current.distanceTo(&points[points.size() - 1]);
}

void ActorWalker::endWalk(bool snap) {
	_curWalkState = kWalkStateDone;
	Gk3Engine::sendEventToInterface(GameProgressEvent::create(15));

	if (_havePendingWalkTo) {
		_havePendingWalkTo = false;
		startWalk(&_pendingWalkToInfo, false);
	} else {
		if (!snap) {
			if (_currWalkToInfo.destPosMustBeExact) {
				float offset[3];

				Vector3::subtract(offset, &_currWalkToInfo.destPos.x, &_curPos.x);
				moveBy(offset, 0.0f, true);
			}
		}

		completeWalk();
	}
}

bool ActorWalker::isWalkAnimationDone() {
	if (_modelAnimFlag) {
		if (_modelAnim)
			return _modelAnim->getCurrentFrame() >= _modelAnim->getFrameCount() - 1;

		return true;
	}

	if (!_curWalkAnim)
		return true;

	uint32 flags = _curWalkAnim->getFlags();
	return ((flags & 4) == 0 || (flags & 1) != 0) && (_curWalkAnim->getFlags() & 1) == 0;
}

bool ActorWalker::isAtDestModel() {
	bool result = false;
	Vector3 modelPosition(_currWalkToInfo.modelPos.x, _currWalkToInfo.modelPos.y, _currWalkToInfo.modelPos.z);
	float heading = modelPosition.headingTo(&_curPos.x);
	if (Gk3Engine::isAngleWithin(heading, _currWalkToInfo.modelHeading, 1.2217305f)) {
		result = true;

		if (hasValidSceneData()) {
			Vec3 start;
			Vec3 eye;
			char name[32];

			name[0] = 0;
			_parent->getEyePos(&eye);
			start = eye;

			bool saved = g_engine->swapIgnoreSceneChanged(true);
			int scene = g_engine->getCurrentScene()->getSceneData()->getGraphicsScene();

			result = g_engine->traceSceneRay(scene, &start, &_currWalkToInfo.modelPos, name, 31, nullptr, nullptr, nullptr, nullptr, nullptr) == 0;

			if (scumm_stricmp(name, _currWalkToInfo.modelName) == 0)
				result = true;

			g_engine->swapIgnoreSceneChanged(saved);
		}
	}

	return result;
}

void ActorWalker::checkStopConditions(float movedDistance) {
	float distance = distanceToPathEnd(&_curPos.x);

	adjustTurnSpeed(distance);

	if (_curWalkState > kWalkStateMorphToStart && _curWalkState <= kWalkStateWalking
		&& (_currWalkToInfo.userWalk != 1 || !_useBoundary || isPositionWalkable(&_curPos.x))
		&& (distance < movedDistance
			|| distance <= _currWalkToInfo.destPosAccuracy
			|| (_currWalkToInfo.stopType == 2 && _currWalkToInfo.region.containsXZ(&_curPos.x))
			|| (_currWalkToInfo.stopType == 1 && isAtDestModel())))
		enterStopState(true);
}

void ActorWalker::updateWalkState() {
	if (!isWalkAnimationDone())
		return;

	switch (_curWalkState) {
	case kWalkStateMorphToStart:
		takeOff();
		break;

	case kWalkStateTakeOff: {
		int frame = 0;

		if (_curWalkAnimType == kWalkAnimStartTurnRight)
			frame = _characterData->startTurnRightFrame;

		startWalkCycle(frame);
		break;
	}

	case kWalkStateWalking:
		playWalkAnim(kWalkAnimCont, 0, false);
		break;

	case kWalkStateStop:
		if (!_stateStopRotate || isHeadingWithinAccuracy())
			endWalk(false);

		break;

	case kWalkStateCollision:
		if ((int32)(_lastUpdateWalkTime - _stateCollisionPausedTime) >= 30000) {
			if (Gk3Engine::isDeveloperMode())
				warning("%s, maximum collision wait time exceeded.", _walkErrorInfo);

			snapToDestination(&_currWalkToInfo);
		}

		break;

	default:
		break;
	}
}

void ActorWalker::handleCollisions() {
	if (_curWalkState > kWalkStateMorphToStart && _curWalkState <= kWalkStateWalking) {
		int result = detectActorCollisions();
		if (result == 1)
			enterCollisionState();
		else if (result == 2)
			startWalk(&_currWalkToInfo, false);
	}
}

float ActorWalker::getPathHeading() {
	float result = _pathWalker.getDesiredHeading();
	if (result < 0.0f) {
		do {
			result = result + kTwoPi;
		} while (result < 0.0f);
	}

	while (result > kTwoPi)
		result = result - kTwoPi;

	return result;
}

void ActorWalker::updateHeading(int elapsed) {
	if (_curWalkState > kWalkStateMorphToStart) {
		if (_curWalkState <= kWalkStateWalking) {
			_pathWalker.setPosition(&_curPos.x, _curHeading);
			_pathWalker.updateHeading();
			turnToward(getPathHeading(), elapsed);
		} else if (_curWalkState == kWalkStateStop && _stateStopRotate && _currWalkToInfo.destHeading != kUnsetHeading) {
			turnToward(_currWalkToInfo.destHeading, elapsed);
		}
	}
}

void ActorWalker::turnToward(float heading, int elapsed) {
	float delta = calcHeadingDelta(heading);
	float step = limitTurnStep(delta, elapsed);
	if (!isAngleNearZero(step)) {
		_headingAdjustedSinceAnimStart = chopAdd(step, _headingAdjustedSinceAnimStart);
		moveBy(&Vec3::zero.x, step, false);
	}
}

float ActorWalker::calcHeadingDelta(float heading) {
	float result = Gk3Engine::angleDifference(heading, _curHeading);
	float reference;

	if (_curWalkAnimType != kWalkAnimStartTurnLeft) {
		if (_curWalkAnimType != kWalkAnimStartTurnRight)
			return result;

		if (_curHeading == _headingAtAnimStart)
			return 0.0f;

		reference = chopAdd(_headingAtAnimStart, 2.3561945f);
	} else {
		if (_curHeading == _headingAtAnimStart)
			return 0.0f;

		reference = chopAdd(_headingAtAnimStart, 3.9269907f);
	}

	return Gk3Engine::angleDifference(heading, chopAdd(reference, _headingAdjustedSinceAnimStart));
}

float ActorWalker::limitTurnStep(float delta, int elapsed) {
	if (delta < -kPi) {
		do {
			delta = chopAdd(delta, kTwoPi);
		} while (delta < -kPi);
	}

	if (delta > kPi) {
		do {
			delta = chopSub(delta, kTwoPi);
		} while (delta > kPi);
	}

	if (fabs(delta) < 0.000001f)
		return delta;

	float step = chopMul(elapsed, _turnSpeed);
	if (step <= kTwoPi) {
		if (step < -kTwoPi)
			step = -kTwoPi;
	} else {
		step = kTwoPi;
	}

	if (step >= fabs(delta))
		return delta;

	if (delta < 0.0f)
		return -step;

	return step;
}

void ActorWalker::completeWalk() {
	finishWalkState();

	if (_currWalkToInfo.startIdle) {
		Notify empty;

		_parent->startFidget(0, &empty);
	} else if (_parent->getState() == 2) {
		_parent->setState(0);
		_parent->resumeFidget();
	} else {
		_parent->setState(3);
	}
}

void ActorWalker::collectNearbyActors(float range, AvoidList *toAvoid, AvoidList *toCollide) {
	StdDeque<Actor *> &actors = g_engine->getCurrentScene()->getSceneData()->getActors();
	Vec2 current;

	current.x = _curPos.x;
	current.y = _curPos.z;

	for (uint32 i = 0; i < actors.size(); i++) {
		Actor *other = actors[i];
		if (other == _parent || !other->isVisible())
			continue;

		Vec2 otherPosition;

		other->getWalkerPosXZ(&otherPosition);

		ActorWalker *otherWalker = other->getWalkerMgr();
		float distance = current.distanceTo(&otherPosition) - otherWalker->_collisionRadius;

		if (otherWalker->_curWalkState >= kWalkStateStop) {
			AvoidEntry entry;

			entry.actor = other;
			otherWalker->getPosXZ(&entry.actorLoc);
			toAvoid->push_back(entry);
		} else if (distance >= _collisionRadius) {
			if (distance < range) {
				AvoidEntry entry;

				entry.actor = other;
				other->getWalkerPosXZ(&entry.actorLoc);
				toAvoid->push_back(entry);
			}
		} else {
			toCollide->push_back(AvoidEntry(other));
		}
	}
}

Vec2 *ActorWalker::getPosXZ(Vec2 *out) const {
	out->x = _curPos.x;
	out->y = _curPos.z;
	return out;
}

bool ActorWalker::applyPlayerPriority(AvoidList *list) {
	if (list->size()) {
		Actor *ego = g_engine->getCurrentScene()->getEgo();
		bool egoListed = false;

		if (!ego) {
			warning("ActorWalker::applyPlayerPriority(): the scene has no ego");
		} else if (ego->getWalkerMgr()->_curWalkState < kWalkStateStop) {
			egoListed = list->findActor(ego) != nullptr;
		}

		if (_parent != ego && egoListed)
			return true;

		for (uint32 i = 0; i < list->size(); i++) {
			ActorWalker *walker = (*list)[i].actor->getWalkerMgr();
			if (walker->_curWalkState < kWalkStateStop)
				walker->enterCollisionStateUnlessDone();
		}
	}

	return false;
}

int ActorWalker::detectActorCollisions() {
	if (!_useBoundary || !g_engine->getCurrentScene()->hasCollision())
		return 0;

	AvoidList toAvoid;
	AvoidList toCollide;

	collectNearbyActors(_collisionRadius + _collisionRadius, &toAvoid, &toCollide);

	bool wait = applyPlayerPriority(&toCollide);
	bool nearPath = toAvoid.size() != 0;
	if (nearPath) {
		AvoidList combined;

		for (uint32 i = 0; i < toAvoid.size(); i++)
			combined.push_back(toAvoid[i]);

		for (uint32 i = 0; i < toCollide.size(); i++)
			combined.push_back(toCollide[i]);

		if (combined.isSameAs(_walkerAvoidList)) {
			nearPath = false;
		} else {
			nearPath = false;
			for (uint32 i = 0; i < combined.size() && !nearPath; i++)
				nearPath = isActorNearPath(combined[i].actor);

			if (nearPath)
				*_walkerAvoidList = combined;
		}
	}

	if (wait)
		return 1;

	if (!nearPath)
		return 0;

	return 2;
}

bool ActorWalker::isActorNearPath(Actor *other) {
	ActorWalker *walker = other->getWalkerMgr();
	float radius = walker->_collisionRadius + _collisionRadius;
	return _pathWalker.isNearRemainingPath(&walker->_curPos.x, radius);
}

void ActorWalker::enterCollisionStateUnlessDone() {
	if (_curWalkState != kWalkStateDone)
		enterCollisionState();
}

void ActorWalker::enterCollisionState() {
	if (_curWalkState != kWalkStateCollision)
		_stateCollisionPausedTime = _lastUpdateWalkTime;

	uint32 delay = 751 + (uint32)(int64)((double)g_engine->getRandomValue() * 0.000030518509 * 1250.0);
	if ((_curWalkState == kWalkStateTakeOff || _curWalkState == kWalkStateWalking) && delay < 1000)
		delay += 250;

	_curWalkState = kWalkStateCollision;
	prepareStop();

	if (_scheduleResume)
		_scheduleResume->destroy();

	_scheduleResume = new ActorSchedule(this, delay);
}

void ActorWalker::resumeAfterCollisionWait() {
	_scheduleResume->destroy();
	_scheduleResume = nullptr;

	if (_curWalkState == kWalkStateCollision) {
		int32 waited = (int32)(_lastUpdateWalkTime - _stateCollisionPausedTime);
		bool gaveUp = waited > 30000;
		int result = 0;

		if (!gaveUp)
			result = detectActorCollisions();

		if (result) {
			if (result == 1) {
				enterCollisionStateUnlessDone();
				return;
			}

			if (result != 2)
				return;
		}

		Common::Array<Vec2> path;

		findPath(false, &_currWalkToInfo, &path);

		if (path.size() >= 2) {
			beginPathWalk(&_currWalkToInfo, &path, false);
			return;
		}

		if (gaveUp) {
			onPathNotFound(&_currWalkToInfo);
			return;
		}

		enterCollisionStateUnlessDone();
	}
}

bool ActorWalker::isEnteringNewTrigger(const float *position) {
	if (_parent->getNoun() != g_engine->getApp()->getStageMgr()->getEgo())
		return false;

	Vec2 xz;

	xz.x = position[0];
	xz.y = position[2];

	Trigger *trigger = g_engine->getCurrentScene()->getTriggers()->findTriggerAt(&xz);
	return trigger && trigger != _lastTrigger;
}

void ActorWalker::updateTrigger(const float *position) {
	if (_parent->getNoun() == g_engine->getApp()->getStageMgr()->getEgo()) {
		Vec2 xz;

		xz.x = position[0];
		xz.y = position[2];

		Trigger *trigger = g_engine->getCurrentScene()->getTriggers()->findTriggerAt(&xz);
		if (trigger && trigger != _lastTrigger) {
			Notify notify(trigger->getHandle(), 1);

			g_engine->postNotify(&notify);
		}

		_lastTrigger = trigger;
	}
}

} // End of namespace Gk3
