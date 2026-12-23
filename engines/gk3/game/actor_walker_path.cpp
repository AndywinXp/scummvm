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
#include "gk3/game/actor.h"
#include "gk3/game/actor_fidget.h"
#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/animator.h"
#include "gk3/game/auto_script.h"
#include "gk3/game/character_data.h"
#include "gk3/game/collision.h"
#include "gk3/game/game_state.h"
#include "gk3/game/scene.h"
#include "gk3/interface/app.h"

namespace Gk3 {

static const float kTwoPi = 6.2831855f;
static const float kUnsetHeading = 2147483648.0f;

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
		g_engine->getApp()->getAnimator()->stopAnimByActor(_parent, 65534, 1);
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

} // End of namespace Gk3
