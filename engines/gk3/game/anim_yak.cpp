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
#include "gk3/game/animator.h"
#include "gk3/game/anim_yak.h"
#include "gk3/graphics/bounding_box.h"
#include "gk3/interface/app.h"

namespace Gk3 {

AnimYak::AnimYak(const char *name) : AnimBase(name, 2, kAllowedEventMask, ".yak") {
}

AnimYak::AnimYak(void *unused, const char *name) : AnimBase(unused, name, 2, kAllowedEventMask, ".yak") {
}

AnimYak::~AnimYak() {
}

const char *AnimYak::getTypeName() {
	return "yak animation";
}

bool AnimYak::hasAnimator() {
	return Gk3Engine::hasApp() && g_engine->getApp()->getAnimator();
}

void AnimYak::addSound(int32 frame, int channelType, const char *name, int volume, bool positional, const Vec3 *position, int model, float minDistance, float maxDistance) {
	Vec3 pos = *position;

	if (positional && model && hasAnimator()) {
		char modelName[32];

		g_engine->getModelName(model, modelName, 32);

		Actor *actor = g_engine->getApp()->getAnimator()->findActorByName(modelName);
		if (actor) {
			float heading;

			actor->getSoundParams(&pos.x, &heading, &minDistance, &maxDistance);

			BoundingBox *bounds = g_engine->getModelBoundingBox(model);
			Vector3 corners[2];
			Vector3 middle;

			corners[0].x = bounds->min.x;
			corners[0].y = bounds->min.y;
			corners[0].z = bounds->min.z;
			corners[1].x = bounds->max.x;
			corners[1].y = bounds->max.y;
			corners[1].z = bounds->max.z;
			corners[0].midpointOfPair(&middle.x);
			pos.x = pos.x - middle.x;
			pos.y = pos.y - middle.y;
			pos.z = pos.z - middle.z;
		}
	}

	AnimBase::addSound(frame, 8, name, volume, positional, &pos, model, minDistance, maxDistance);
}

} // End of namespace Gk3
