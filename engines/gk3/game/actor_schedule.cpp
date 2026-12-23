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

#include "gk3/game/actor_schedule.h"
#include "gk3/game/actor_walker.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ActorSchedule::ActorSchedule(ActorWalker *walker, int period) : Timer(), _walker(walker) {
	_period = period;
	setParentToDefaultTimeSource();
	start();
}

ActorSchedule::ActorSchedule(int dynamicCtor) : Timer(dynamicCtor), _walker(nullptr) {
}

ActorSchedule::~ActorSchedule() {
}

ActorSchedule *ActorSchedule::createInstance() {
	return new ActorSchedule(0);
}

void ActorSchedule::serializeFieldsCallback(ActorSchedule *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ActorSchedule::serializeFields(Persist *persist, int version) {
	persist->persistInstanceReference("mWalker", (void **)&_walker, ClassInfo::findByName("ActorWalker"));
}

void ActorSchedule::onExpired(uint32 nextUpdate, uint32 now) {
	_walker->resumeAfterCollisionWait();
}

} // End of namespace Gk3
