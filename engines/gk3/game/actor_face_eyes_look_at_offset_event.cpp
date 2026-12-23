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
#include "gk3/base/vec3.h"
#include "gk3/game/actor.h"
#include "gk3/game/actor_face_eyes.h"
#include "gk3/game/actor_face_eyes_look_at_offset_event.h"
#include "gk3/game/look_target.h"

namespace Gk3 {

ActorFaceEyesLookAtOffsetEvent::ActorFaceEyesLookAtOffsetEvent(ActorFaceEyes *eyesComponent) : ActorFaceEyesEvent(kActorFaceEventLookAtOffset), eyes(eyesComponent), suppressLimitWarning(false) {
	lookRatio.x = 0.0f;
	lookRatio.y = 0.0f;
}

ActorFaceEyesLookAtOffsetEvent::~ActorFaceEyesLookAtOffsetEvent() {
}

void ActorFaceEyesLookAtOffsetEvent::assignFrom(const ActorFaceEyesLookAtOffsetEvent *other) {
	ActorFaceEyesEvent::assignFrom(other);
	target = other->target;
	eyes = other->eyes;
	lookRatio = other->lookRatio;
	suppressLimitWarning = other->suppressLimitWarning;
}

int32 ActorFaceEyesLookAtOffsetEvent::updateTime(int32 time) {
	ActorFaceEyesEvent::updateTime(time);

	if (target.get() && eyes && _duration) {
		const float *position = target->getPosition();
		Vec3 direction;
		Vec2 outLeft;
		Vec2 outRight;

		direction.x = position[0];
		direction.y = position[1];
		direction.z = position[2];
		eyes->getOwner()->toHeadAndBodySpace(&direction.x, nullptr);

		if (!eyes->computeEyeAngles(&direction.x, &outLeft, &outRight, &lookRatio) && !suppressLimitWarning) {
			if (Gk3Engine::isDeveloperMode() && g_engine->getDebugManagerFlag(26))
				warning("Warning: actor %s unable to look with eyes - requested angle exceeds limits", eyes->getOwner()->getName());

			outRight.x = Vec2::zero.x;
			outRight.y = Vec2::zero.y;
			outLeft.x = Vec2::zero.x;
			outLeft.y = Vec2::zero.y;
		}

		eyes->setLook(&outLeft, &outRight, false);
	}

	return 0;
}

} // End of namespace Gk3
