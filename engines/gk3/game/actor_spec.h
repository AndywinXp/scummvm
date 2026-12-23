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

#ifndef GK3_GAME_ACTOR_SPEC_H
#define GK3_GAME_ACTOR_SPEC_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/vec3.h"
#include "gk3/game/std_deque.h"
#include "gk3/graphics/model_spec.h"

namespace Gk3 {

class Persist;

class ActorSpec {
public:
	ActorSpec();

	bool persist(Persist *persist, const char *name);
	ModelSpec toModelSpec() const;
	bool preload();
	bool operator==(const ActorSpec &other) const;
	Common::String describe() const;

	Common::String model;
	int noun;
	Common::String posLabel;
	Common::String idleAnim;
	Common::String talkAnim;
	Common::String listenAnim;
	bool hidden;
	bool ego;
	bool fixedLight;
	Vec3 fullLight;
	float ambientRange;
	float swAmbientRange;
	bool shadow;
	Common::String shadowTexture;
	Common::String initAnim;
};

template<>
struct StdDequeDescribe<ActorSpec> {
	static Common::String describe(const ActorSpec &value) {
		return value.describe();
	}
};

} // End of namespace Gk3

#endif // GK3_GAME_ACTOR_SPEC_H
