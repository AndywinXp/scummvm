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

#include "gk3/gk3.h"
#include "gk3/base/vector3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_lookit.h"
#include "gk3/game/actor_lookit_event.h"
#include "gk3/game/actor_walker.h"
#include "gk3/game/head_turn.h"
#include "gk3/game/look_target.h"

namespace Gk3 {

static const float kPi = 3.1415927f;
static const float kTwoPi = 6.2831855f;
static const float kLookitTurnThresholdRadians = 0.10471976f;

ActorLookitEvent::ActorLookitEvent(ActorLookit *lookitQueue) : ActorFaceEyesEvent(kActorFaceEventLookAt), priority(0), lowPriority(false), actor(nullptr), lookit(lookitQueue), face(nullptr), eyesMode(0), head(nullptr), headMode(0), bodyMode(0) {
}

ActorLookitEvent::~ActorLookitEvent() {
}

int32 ActorLookitEvent::updateTime(int32 time) {
	ActorFaceEyesEvent::updateTime(time);

	const float *worldPosition = target.get()->getPosition();
	float headSpace[3];
	float bodySpace[3];

	headSpace[0] = worldPosition[0];
	headSpace[1] = worldPosition[1];
	headSpace[2] = worldPosition[2];
	actor->toHeadAndBodySpace(headSpace, bodySpace);

	Vec2 overshoot = Vec2::zero;
	bool eyesActive = face && face->getEyes()->getLookQueue()->containsEvent(kActorFaceEventLookAt);
	bool headActive = head && head->containsEvent(kActorFaceEventLookAt);
	bool turnBody = bodyMode == 1 && !lookit->isTimeoutActive() && actor->getWalkerMgr()->getCurWalkState() == ActorWalker::kWalkStateDone;

	if (eyesActive) {
		bool eyesOk;

		if (lowPriority && headActive)
			eyesOk = face->getEyes()->checkEyeShortFieldOfView(headSpace, &overshoot);
		else
			eyesOk = face->getEyes()->checkEyeFieldOfView(worldPosition, &overshoot);

		if (eyesOk)
			return 0;
	}

	if (headActive) {
		if (!eyesActive) {
			Vector3 headVector(headSpace[0], headSpace[1], headSpace[2]);

			overshoot.x = (float)atan2(headSpace[0], headSpace[2]);
			overshoot.y = headVector.getPitch();
			eyesActive = true;
			overshoot.x = overshoot.x - head->getAngleHoriz();
			overshoot.y = overshoot.y - head->getAngleVert();
		}

		const Vec4 *limits;

		if (lowPriority && eyesActive)
			limits = head->getLookLimits();
		else
			limits = head->getTurnLimits();

		bool headOk = head->checkLookLimits(&overshoot, limits, nullptr);
		Vector3 bodyVector(bodySpace[0], bodySpace[1], bodySpace[2]);
		Vec2 bodyAngles;

		bodyAngles.x = (float)atan2(bodySpace[0], bodySpace[2]);
		bodyAngles.y = bodyVector.getPitch();
		head->lookAtAngles(&bodyAngles, lowPriority, priority, !turnBody);

		if (headOk)
			return 0;
	}

	if (turnBody) {
		ActorWalker *walker = actor->getWalkerMgr();
		Vector3 position(walker->getCurPos()->x, walker->getCurPos()->y, walker->getCurPos()->z);
		float heading = position.headingTo(worldPosition);
		float difference = heading - walker->getCurHeading();
		while (difference < -kPi)
			difference = difference + kTwoPi;

		while (difference > kPi)
			difference = difference - kTwoPi;

		if (difference < 0.0f)
			difference = -difference;

		if (difference > kLookitTurnThresholdRadians) {
			Notify empty;

			actor->walkToPointWithHeading(&position.x, heading, &empty, 1, 1, 0);
		}
	}

	return 0;
}

} // End of namespace Gk3
