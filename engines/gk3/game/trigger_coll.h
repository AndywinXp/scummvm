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

#ifndef GK3_GAME_TRIGGER_COLL_H
#define GK3_GAME_TRIGGER_COLL_H

#include "common/scummsys.h"

#include "gk3/base/vec2.h"
#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class Trigger;

class TriggerColl {
public:
	TriggerColl();
	explicit TriggerColl(int dynamicCtor);
	~TriggerColl();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(TriggerColl *object, Persist *persist, int version);
	static TriggerColl *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

	Trigger *findByNoun(int noun);
	void removeByNoun(int noun);
	Trigger *findTriggerAt(const Vec2 *posXZ);
	Trigger *notifyTriggerAt(const Vec2 *posXZ);

	StdDeque<Trigger *> &getTriggers() { return _triggers; }

private:
	StdDeque<Trigger *> _triggers;
};

} // End of namespace Gk3

#endif // GK3_GAME_TRIGGER_COLL_H
