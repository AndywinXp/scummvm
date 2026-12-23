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
#include "gk3/base/vector3.h"
#include "gk3/events/action_event.h"
#include "gk3/game/action_mgr.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/game_state.h"
#include "gk3/game/scene.h"
#include "gk3/game/scene_data.h"
#include "gk3/game/stage_mgr.h"
#include "gk3/game/trigger.h"
#include "gk3/game/trigger_coll.h"
#include "gk3/graphics/g_model.h"
#include "gk3/graphics/g_model_x.h"
#include "gk3/graphics/g_morph.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kUnsetHeading = 2147483648.0f;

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

			delta.x = _curPos.x - lastX;
			delta.y = _curPos.z - lastZ;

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
	Gk3Engine::sendEventToInterface(ActionEvent::create(14));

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
	Gk3Engine::sendEventToInterface(ActionEvent::create(15));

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
		_headingAdjustedSinceAnimStart = step + _headingAdjustedSinceAnimStart;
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

		reference = _headingAtAnimStart + 2.3561945f;
	} else {
		if (_curHeading == _headingAtAnimStart)
			return 0.0f;

		reference = _headingAtAnimStart + 3.9269907f;
	}

	return Gk3Engine::angleDifference(heading, reference + _headingAdjustedSinceAnimStart);
}

float ActorWalker::limitTurnStep(float delta, int elapsed) {
	if (delta < -kPi) {
		do {
			delta = delta + kTwoPi;
		} while (delta < -kPi);
	}

	if (delta > kPi) {
		do {
			delta = delta - kTwoPi;
		} while (delta > kPi);
	}

	if (fabs(delta) < 0.000001f)
		return delta;

	float step = (float)((double)elapsed * _turnSpeed);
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
