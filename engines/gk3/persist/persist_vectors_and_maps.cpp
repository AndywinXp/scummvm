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
#include "common/stablemap.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/graphics/model_support.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"

namespace Gk3 {

bool Persist::persistVector(const char *name, Common::Array<Primitive *> *vector, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistVectorCount(vector, scope.getName().c_str());

	if (!persistVectorElements(vector->begin(), vector->end()))
		result = false;

	return result;
}

bool Persist::persistVectorCount(Common::Array<Primitive *> *vector, const char *name) {
	int32 count = vector->size();
	Common::String key = Common::String(name) + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);
	Primitive *none = nullptr;

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	vector->resize(count, none);
	return result;
}

bool Persist::persistVector(const char *name, Common::Array<Subject *> *vector, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistVectorCount(vector, &scope);

	if (!persistVectorElements(vector->begin(), vector->end()))
		result = false;

	return result;
}

bool Persist::persistVectorCount(Common::Array<Subject *> *vector, const PersistScope *scope) {
	int32 count = vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);
	Subject *none = nullptr;

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	vector->resize(count, none);
	return result;
}

bool Persist::persistVector(const char *name, Common::Array<GNotifyTarget *> *vector, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	int32 count = vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);
	GNotifyTarget *none = nullptr;

	if (count < 0) {
		warning("Persist::persistVector(): negative count %d for key '%s'", count, countKey.c_str());
		count = 0;
	}

	vector->resize(count, none);

	for (int32 i = 0; i < count; i++) {
		Common::String key = Gk3Engine::toString(i);

		if (!persistInstanceReference(key.c_str(), (void **)&(*vector)[i], ClassInfo::findByName("GNotifyTarget")))
			result = false;
	}

	return result;
}

bool Persist::persistList(const char *name, Common::List<Multilink *> *list, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = true;

	if (_isSaving) {
		int32 count = list->size();
		const int32 defaultCurrentIndex = 0;
		Common::String countKey = scope.getName() + "-count";
		int32 index = 0;

		if (!persistInt(this, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		for (Common::List<Multilink *>::iterator it = list->begin(); it != list->end(); ++it) {
			Common::String key = scope.getName() + Gk3Engine::toString(index);

			if (!persistInstanceReference(key.c_str(), (void **)&(*it), ClassInfo::findByName("Multilink")))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;
		Common::String countKey = scope.getName() + "-count";

		if (!persistCurrentIndex(this, countKey.c_str(), &count))
			result = false;

		list->clear();

		for (int32 i = 0; i < count; i++) {
			Common::String key = scope.getName() + Gk3Engine::toString(i);
			Multilink *link = nullptr;

			if (!persistInstanceReference(key.c_str(), (void **)&link, ClassInfo::findByName("Multilink")))
				result = false;

			list->push_back(link);
		}
	}

	return result;
}

bool Persist::persistVector(const char *name, Common::Array<uint32> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistVectorCount(vector, &scope);

	if (!persistUIntRange(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

bool Persist::persistVectorCount(Common::Array<uint32> *vector, const PersistScope *scope) {
	int32 count = vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	vector->resize(count, 0);
	return result;
}

bool Persist::persistVector(const char *name, Common::Array<float> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistVectorCount(vector, &scope);

	if (!persistFloatRange(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

bool Persist::persistVectorCount(Common::Array<float> *vector, const PersistScope *scope) {
	int32 count = vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d for key '%s'", count, key.c_str());
		count = 0;
	}

	vector->resize(count, 0.0f);
	return result;
}

bool Persist::persistSpriteHandleVector(const char *name, Common::Array<int> *vector, bool memberScope) {
	PersistScope scope(this, name, memberScope ? kScopeMember : kScopeNone);
	bool result = persistSpriteHandleVectorCount(vector, &scope);

	if (!vector->empty()) {
		int *first = &(*vector)[0];
		if (!persistSpriteHandleVectorElements(first, first + vector->size(), &scope))
			result = false;
	}

	return result;
}

bool Persist::persistSpriteHandleVectorCount(Common::Array<int> *vector, const PersistScope *scope) {
	int32 count = (int32)vector->size();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistSpriteHandleVectorCount(): negative count %d", count);
		count = 0;
	}

	vector->resize(count, 0);
	return result;
}

bool Persist::persistIntDeque(const char *name, Common::Array<int32> *deque, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);
	const int32 defaultZero = 0;

	if (count < 0) {
		warning("Persist::persistIntDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persistValue(this, key.c_str(), &(*deque)[index], &defaultZero))
			result = false;
	}

	return result;
}

bool Persist::persistBoolDeque(const char *name, Common::Array<bool> *deque, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = deque->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);
	const bool defaultFalse = false;

	if (count < 0) {
		warning("Persist::persistBoolDeque(): negative count %d for '%s'", count, name);
		count = 0;
	}

	deque->resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persistBool(this, key.c_str(), &(*deque)[index], &defaultFalse))
			result = false;
	}

	return result;
}

bool Persist::persistModelHandleArray(const char *name, PtrArray *array, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 autoDelete = array->_ownsItems;
	Common::String autoDeleteKey = scope.getName() + "-autoDelete";
	bool result = persistValue(this, autoDeleteKey.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->_ownsItems = autoDelete != 0;

	int32 count = array->_count;
	Common::String countKey = scope.getName() + "-count";
	if (!persistInt(this, countKey.c_str(), &count, &count))
		result = false;

	if (count < 0) {
		warning("Persist::persistModelHandleArray(): negative count %d for '%s'", count, name);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;

	const int defaultModel = 0;

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		int handle = (int)(intptr)array->_items[index];
		if (!persistModelHandle(key.c_str(), &handle, &defaultModel))
			result = false;

		array->_items[index] = (void *)(intptr)handle;
	}

	return result;
}

bool Persist::persistMapStringModelGroup(const char *name, Common::StableMap<Common::String, ModelGroup, StringLessNoCase> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, ModelGroup, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!it->second.persist(this, valueName.c_str()))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			ModelGroup group;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!group.persist(this, valueName.c_str()))
				result = false;

			(*map)[key] = group;
		}
	}

	return result;
}

bool Persist::persistMapStringPosition(const char *name, Common::StableMap<Common::String, Position *, StringLessNoCase> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	int32 count = 0;
	const int32 defaultIndex = 0;
	const Common::String emptyValue;
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		count = map->size();
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<Common::String, Position *, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&it->second, ClassInfo::findByName("Position")))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			Position *position = nullptr;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key, &emptyValue))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&position, ClassInfo::findByName("Position")))
				result = false;

			(*map)[key] = position;
		}
	}

	return result;
}

} // End of namespace Gk3
