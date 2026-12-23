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
#include "gk3/game/state_lock.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistPointerVector(const char *name, Common::Array<ColorControl *> *vector, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistVectorCount(vector, scope.getName().c_str());

	if (!persistPointerElements(vector->begin(), vector->end()))
		result = false;

	return result;
}

bool Persist::persistVectorCount(Common::Array<ColorControl *> *vector, const char *name) {
	int32 count = vector->size();
	Common::String key = Common::String(name) + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);
	ColorControl *none = nullptr;

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	vector->resize(count, none);
	return result;
}

bool Persist::persistOwnedPtr(Persist *persist, const char *name, StateLock **lock) {
	const bool defaultFalse = false;
	bool present = false;

	if (persist->isSaving()) {
		present = *lock != nullptr;
		return persistBool(persist, name, &present, &defaultFalse);
	}

	bool result = persistBool(persist, name, &present, &defaultFalse);
	if (present) {
		StateLock *created = new StateLock(0, 3);
		if (*lock != created) {
			delete *lock;
			*lock = created;
		}
	}

	return result;
}

} // End of namespace Gk3
