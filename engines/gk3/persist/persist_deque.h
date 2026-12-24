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

#ifndef GK3_PERSIST_PERSIST_DEQUE_H
#define GK3_PERSIST_PERSIST_DEQUE_H

#include "common/scummsys.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/base/geometry_types.h"
#include "gk3/gk3.h"
#include "gk3/game/std_deque.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

template<class T>
bool Persist::persistDeque(const char *name, StdDeque<T> *deque, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!(*deque)[index].persist(this, key.c_str()))
			result = false;
	}

	return result;
}

template<>
inline bool Persist::persistDeque<Point>(const char *name, StdDeque<Point> *deque, int32 kind) {
	PersistScope scope(this, name, kind);
	const Point defaultOrigin(0, 0);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persistPointOrBytes(this, key.c_str(), &(*deque)[index].x, &defaultOrigin.x))
			result = false;
	}

	return result;
}

template<class T>
bool Persist::persistPointerDeque(const char *name, StdDeque<T *> *deque, bool asObject, const char *className) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);
	ClassInfo *classInfo = ClassInfo::findByName(className);

	if (count < 0) {
		warning("Persist::persistPointerDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)&(*deque)[index], classInfo))
			result = false;
	}

	return result;
}

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_DEQUE_H
