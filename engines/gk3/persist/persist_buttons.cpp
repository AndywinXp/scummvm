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

#include "common/array.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/ptr_array.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

bool Persist::persistButtonVector(const char *name, Common::Array<Button *> *vector, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	int32 count = vector->size();
	Common::String key = scope.getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistButtonVector(): negative count %d for '%s'", count, name);
		count = 0;
	}

	vector->resize(count, nullptr);

	if (!persistButtonRefRange(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

bool Persist::persistButtonPtrArray(const char *name, PtrArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	int32 autoDelete = array->_ownsItems;
	Common::String key = scope.getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->_ownsItems = autoDelete != 0;

	if (!persistContainerCount(array, &scope))
		return false;

	if (!persistPtrArrayElements(array, ClassInfo::findByName("Button")))
		result = false;

	return result;
}

} // End of namespace Gk3
