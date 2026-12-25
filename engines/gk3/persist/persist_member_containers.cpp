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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/math_types.h"
#include "gk3/base/notify_targets.h"
#include "gk3/base/ptr_containers.h"
#include "gk3/base/timers.h"
#include "gk3/config/config.h"
#include "gk3/game/avoid.h"
#include "gk3/game/binocs.h"
#include "gk3/game/puzzle_scenes.h"
#include "gk3/game/stage.h"
#include "gk3/graphics/auto_resources.h"
#include "gk3/graphics/geometry_support.h"
#include "gk3/interface/cursors.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sidney/search_windows.h"

namespace Gk3 {

bool Persist::persistVectorCount(Common::Array<Common::Pair<Common::String, bool> > *vector, const PersistScope *scope) {
	int32 count = vector->size();
	Common::String key = scope->getName() + "-count";
	bool result;

	if (_isTextFormat)
		result = persistIntText(key.c_str(), &count, &count);
	else
		result = persistBinary(key.c_str(), &count, 4);

	if (count < 0) {
		warning("Persist::persistVectorCount(): negative count %d", count);
		count = 0;
	}

	vector->resize(count, Common::Pair<Common::String, bool>(Common::String(), false));
	return result;
}

bool Persist::persistPairStringBoolRange(Common::Pair<Common::String, bool> *first, Common::Pair<Common::String, bool> *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::Pair<Common::String, bool> *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		beginObject(key.c_str());

		bool elementResult = persistString(this, "first", &current->first);

		if (!persistBool(this, "second", &current->second))
			elementResult = false;

		endObject();

		if (!elementResult)
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistDequeCount(Common::Array<Common::Pair<Common::String, Common::String> > *deque, const PersistScope *scope) {
	bool result = true;
	uint32 count = deque->size();
	Common::String key = scope->getName() + "-count";

	if (_isTextFormat) {
		if (_isSaving) {
			Common::String text = Gk3Engine::toString(count);

			persistString(key.c_str(), &text, false);
		} else {
			Common::String text;

			result = persistString(key.c_str(), &text, false);
			if (result && !Gk3Engine::fromString(text.c_str(), &count)) {
				warning("Persist::persistDequeCount(): unable to convert value '%s' for key '%s'", text.c_str(), key.c_str());
				result = false;
			}
		}
	} else {
		result = persistBinaryUInt(key.c_str(), &count, &count);
	}

	if ((int32)count < 0) {
		warning("Persist::persistDequeCount(): negative count %d", (int32)count);
		count = 0;
	}

	deque->resize(count, Common::Pair<Common::String, Common::String>(Common::String(), Common::String()));
	return result;
}

bool Persist::persistDequeElements(Common::Pair<Common::String, Common::String> *first, Common::Pair<Common::String, Common::String> *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::Pair<Common::String, Common::String> *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);

		beginObject(key.c_str());

		bool elementResult = persistString(this, "first", &current->first);

		if (!persistString(this, "second", &current->second))
			elementResult = false;

		endObject();

		if (!elementResult)
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistIntVector(const char *name, Common::Array<int32> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistIntVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);

	if (count && !persistIntArrayElements(&(*vector)[0], &(*vector)[0] + count, &scope))
		result = false;

	return result;
}

bool Persist::persistUIKeyTypeVector(const char *name, Common::Array<int32> *vector, int32 kind) {
	PersistScope scope(this, name, kind);
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = persistInt(this, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistUIKeyTypeVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);

	if (count && !persistVectorElements(&(*vector)[0], &(*vector)[0] + count, &scope))
		result = false;

	return result;
}

bool Persist::persistIntRectMap(const char *name, Common::StableMap<int32, Rect> *map, int32 kind) {
	PersistScope scope(this, name, kind);
	const int defaultModelRef = 0;
	const int32 defaultRect[4] = { 0, 0, 0, 0 };
	const int32 defaultIndex = 0;
	bool result = true;
	Common::String countKey = scope.getName() + "-count";
	int32 count = (int32)map->size();

	if (_isSaving) {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int32, Rect>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";
			int key = it->first;
			if (!persistModelHandle(keyName.c_str(), &key, &defaultModelRef))
				result = false;

			if (!serializeRect(this, valueName.c_str(), &it->second.left, defaultRect))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";
			int key = 0;
			Rect rect;

			if (!persistModelHandle(keyName.c_str(), &key, &defaultModelRef))
				result = false;

			if (!serializeRect(this, valueName.c_str(), &rect.left, defaultRect))
				result = false;

			(*map)[key] = rect;
		}
	}

	return result;
}

bool Persist::persistIntStringMap(const char *name, Common::StableMap<int32, Common::String> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	const int32 defaultZero = 0;
	int32 count = (int32)map->size();
	Common::String countKey = scope.getName() + "-count";

	if (_isSaving) {
		if (!persistInt(this, countKey.c_str(), &count, &defaultZero))
			result = false;

		int32 index = 0;

		for (Common::StableMap<int32, Common::String>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key, &defaultZero))
				result = false;

			if (!persistStringFlagged(this, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultZero))
			result = false;

		map->clear();

		Common::String value;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			int32 key;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistValue(this, keyName.c_str(), &key))
				result = false;

			if (!persistStringFlagged(this, valueName.c_str(), &value))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

bool Persist::serializePairFloatString(Persist *persist, const char *name, Common::Pair<float, Common::String> *pair) {
	const float defaultZeroFloat = 0.0f;

	persist->beginObject(name);

	bool result = persistValue(persist, "first", &pair->first, &defaultZeroFloat) != 0;

	if (!persistString(persist, "second", &pair->second))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::serializeMapStringToFloatString(const char *name, Common::StableMap<Common::String, Common::Pair<float, Common::String> > *map, int32 kind) {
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

		for (Common::StableMap<Common::String, Common::Pair<float, Common::String> >::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!serializePairFloatString(this, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		if (!persistInt(this, countKey.c_str(), &count, &defaultIndex))
			result = false;

		map->clear();

		Common::String key;
		Common::Pair<float, Common::String> value(0.0f, Common::String());

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!serializePairFloatString(this, valueName.c_str(), &value))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

bool Persist::persistZoomLocMap(const char *name, Common::StableMap<Common::String, BinocsZoomLoc, StringLessNoCase> *map, int32 kind) {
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

		for (Common::StableMap<Common::String, BinocsZoomLoc, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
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

		BinocsZoomLoc other;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!other.persist(this, valueName.c_str()))
				result = false;

			(*map)[key] = other;
			other.camSpec = nullptr;
		}
	}

	return result;
}

bool Persist::persistVoLocMap(const char *name, Common::StableMap<Common::String, BinocsVoLoc, StringLessNoCase> *map, int32 kind) {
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

		for (Common::StableMap<Common::String, BinocsVoLoc, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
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

		BinocsVoLoc other;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!other.persist(this, valueName.c_str()))
				result = false;

			(*map)[key] = other;
		}
	}

	return result;
}

bool Persist::persistMapStringCameraAngle(const char *name, Common::StableMap<Common::String, CameraAngle *, StringLessNoCase> *map, int32 kind) {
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

		for (Common::StableMap<Common::String, CameraAngle *, StringLessNoCase>::iterator it = map->begin(); it != map->end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&it->second, ClassInfo::findByName("CameraAngle")))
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
			CameraAngle *angle = nullptr;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!persistString(this, keyName.c_str(), &key, &emptyValue))
				result = false;

			if (!persistInstanceReference(valueName.c_str(), (void **)&angle, ClassInfo::findByName("CameraAngle")))
				result = false;

			(*map)[key] = angle;
		}
	}

	return result;
}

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

bool Persist::persistMatrix4x3(Persist *persist, const char *name, Matrix4x3 *matrix) {
	const float defaultZeroFloat = 0.0f;
	bool result = true;

	persist->beginObject(name);

	if (!persistValue(persist, "v00", &matrix->m00, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v01", &matrix->m01, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v02", &matrix->m02, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v10", &matrix->m10, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v11", &matrix->m11, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v12", &matrix->m12, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v20", &matrix->m20, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v21", &matrix->m21, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v22", &matrix->m22, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v30", &matrix->translateX, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v31", &matrix->translateY, &defaultZeroFloat))
		result = false;

	if (!persistValue(persist, "v32", &matrix->translateZ, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::persistPlane(Persist *persist, const char *name, Plane *plane) {
	const float defaultZeroFloat = 0.0f;
	bool result = true;

	persist->beginObject(name);

	if (!persistVec3(persist, "N", &plane->normal, &Vec3::zero))
		result = false;

	if (!persistValue(persist, "D", &plane->distance, &defaultZeroFloat))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::persistPlaneArray(const char *name, Plane *begin, Plane *end, int32 fixedCount) {
	PersistScope scope(this, name, fixedCount);
	bool result = true;
	int32 index = 0;

	for (Plane *current = begin; current != end; current++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);
		if (!persistPlane(this, key.c_str(), current))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPlatePtrArray(const char *name, Plate **first, Plate **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPlatePtrElements(first, last);
	return result;
}

bool Persist::persistPlatePtrElements(Plate **first, Plate **last) {
	bool result = true;
	int32 index = 0;

	for (Plate **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Plate")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, FinderNode **first, FinderNode **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerArrayElements(first, last);
	return result;
}

bool Persist::persistPointerArrayElements(FinderNode **first, FinderNode **last) {
	bool result = true;
	int32 index = 0;

	for (FinderNode **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("FinderNode")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, DrivingHotspot **first, DrivingHotspot **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerArrayElements(first, last);
	return result;
}

bool Persist::persistPointerArrayElements(DrivingHotspot **first, DrivingHotspot **last) {
	bool result = true;
	int32 index = 0;

	for (DrivingHotspot **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("DrivingHotspot")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointerArray(const char *name, ColorControl **first, ColorControl **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPointerElements(first, last);
	return result;
}

bool Persist::persistPointerElements(ColorControl **first, ColorControl **last) {
	bool result = true;
	int32 index = 0;

	for (ColorControl **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ColorControl")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(Primitive **first, Primitive **last) {
	bool result = true;
	int32 index = 0;

	for (Primitive **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Subject")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(Subject **first, Subject **last) {
	bool result = true;
	int32 index = 0;

	for (Subject **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Subject")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(ReportStream **first, ReportStream **last) {
	bool result = true;
	int32 index = 0;

	for (ReportStream **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ReportStream")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(ReportGraph **first, ReportGraph **last) {
	bool result = true;
	int32 index = 0;

	for (ReportGraph **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("ReportGraph")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(GConfigFile **first, GConfigFile **last) {
	bool result = true;
	int32 index = 0;

	for (GConfigFile **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("GConfigFile")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(StageTimer **first, StageTimer **last) {
	bool result = true;
	int32 index = 0;

	for (StageTimer **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("StageTimer")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLayerPtrRange(const char *name, Layer **first, Layer **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistLayerPtrRangeElements(first, last);
	return result;
}

bool Persist::persistLayerPtrRangeElements(Layer **first, Layer **last) {
	bool result = true;
	int32 index = 0;

	for (Layer **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Layer")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistButtonRefRange(Button **first, Button **last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Button **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Button")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPtrArray(const char *name, Thumbnail **first, Thumbnail **last, int32 kind) {
	PersistScope scope(this, name, kind ? kScopeObject : kScopeMember);
	bool result = persistPtrArrayElements(first, last);
	return result;
}

bool Persist::persistPtrArrayElements(Thumbnail **first, Thumbnail **last) {
	bool result = true;
	int32 index = 0;

	for (Thumbnail **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Thumbnail")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistParentControlPtrArray(const char *name, void **first, void **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistParentControlPtrArrayElements(first, last);
	return result;
}

bool Persist::persistParentControlPtrArrayElements(void **first, void **last) {
	bool result = true;
	int32 index = 0;

	for (void **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), current, ClassInfo::findByName("ParentControl")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLinkWindowArray(const char *name, LinkWindow **first, LinkWindow **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistLinkWindowRange(first, last);
	return result;
}

bool Persist::persistLinkWindowRange(LinkWindow **first, LinkWindow **last) {
	bool result = true;
	int32 index = 0;

	for (LinkWindow **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("LinkWindow")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSidneyWindowArray(const char *name, SidneyWindow **first, SidneyWindow **last, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistSidneyWindowRange(first, last);
	return result;
}

bool Persist::persistSidneyWindowRange(SidneyWindow **first, SidneyWindow **last) {
	bool result = true;
	int32 index = 0;

	for (SidneyWindow **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("SidneyWindow")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPointer(const char *name, CameraController **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("CameraController"));
}

bool Persist::persistPointer(const char *name, CameraAngle **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("CameraAngle"));
}

bool Persist::persistPosition(const char *name, Position **position) {
	return persistInstanceReference(name, (void **)position, ClassInfo::findByName("Position"));
}

bool Persist::persistConversationDataPtr(const char *name, ConversationData **pointer) {
	return persistInstanceReference(name, (void **)pointer, ClassInfo::findByName("ConversationData"));
}

bool Persist::persistPtrList(const char *name, PtrArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPtrListHeader(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("AnimRecord")))
		result = false;

	return result;
}

bool Persist::persistControlList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistControlListCount(list, &scope);

	if (!persistControlListElements((Control **)list->getItems(), (Control **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistEventHandlerList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistEventHandlerListCount(list, &scope);

	if (!persistEventHandlerListElements((EventHandler **)list->getItems(), (EventHandler **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistBroadcastTargetList(const char *name, SafePtrList *list, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistBroadcastTargetListCount(list, &scope);

	if (!persistBroadcastTargetListElements((BroadcastTarget **)list->getItems(), (BroadcastTarget **)list->getItems() + list->getCount()))
		result = false;

	return result;
}

bool Persist::persistControlListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistControlListElements(Control **first, Control **last) {
	bool result = true;
	int32 index = 0;

	for (Control **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("Control")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistEventHandlerListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistEventHandlerListElements(EventHandler **first, EventHandler **last) {
	bool result = true;
	int32 index = 0;

	for (EventHandler **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("EventHandler")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistBroadcastTargetListCount(SafePtrList *list, const PersistScope *scope) {
	int32 count = list->getCount();
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	list->setSize(count);
	return result;
}

bool Persist::persistBroadcastTargetListElements(BroadcastTarget **first, BroadcastTarget **last) {
	bool result = true;
	int32 index = 0;

	for (BroadcastTarget **current = first; current != last; current++) {
		Common::String key = Gk3Engine::toString(index);
		if (!persistInstanceReference(key.c_str(), (void **)current, ClassInfo::findByName("BroadcastTarget")))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistPtrArray(const char *name, CursorSpecArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistPtrArrayAutoDelete(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("CursorSpec")))
		result = false;

	return result;
}

bool Persist::persistPtrArrayAutoDelete(CursorSpecArray *array, const PersistScope *scope) {
	int32 autoDelete = array->getOwnsItems();
	Common::String key = scope->getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->setOwnsItems(autoDelete != 0);

	if (!persistPtrArrayCount(array, scope))
		return false;

	return result;
}

bool Persist::persistPtrArrayCount(CursorSpecArray *array, const PersistScope *scope) {
	int32 count = array->_count;
	Common::String key = scope->getName() + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistPtrArrayCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistTimerArray(const char *name, GenericTimerArray *array, bool asObject) {
	PersistScope scope(this, name, asObject ? kScopeObject : kScopeMember);
	bool result = persistTimerArrayHeader(array, &scope);

	if (!persistPtrArrayElements(array, ClassInfo::findByName("GenericTimer")))
		result = false;

	return result;
}

bool Persist::persistTimerArrayHeader(GenericTimerArray *array, const PersistScope *scope) {
	int32 autoDelete = array->getOwnsItems();
	Common::String key = scope->getName() + "-autoDelete";
	bool result = persistValue(this, key.c_str(), &autoDelete, &autoDelete);

	if (!_isSaving)
		array->setOwnsItems(autoDelete != 0);

	if (!persistPtrArrayCount(array, &scope->getName()))
		return false;

	return result;
}

bool Persist::persistPtrArrayCount(PtrArray *array, const Common::String *baseName) {
	int32 count = array->_count;
	Common::String key = *baseName + "-count";
	bool result = persistInt(this, key.c_str(), &count, &count);

	if (count < 0) {
		warning("Persist::persistPtrArrayCount(): negative count %d", count);
		count = 0;
	}

	array->ensureCapacity(count);
	array->_count = count;
	return result;
}

bool Persist::persistAvoidEntryRange(AvoidEntry *first, AvoidEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (AvoidEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistLaserDataRange(const char *name, LaserData *first, LaserData *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistLaserDataElements(first, last, &scope);
	return result;
}

bool Persist::persistLaserDataElements(LaserData *first, LaserData *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (LaserData *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistVectorElements(BackgroundSheep *first, BackgroundSheep *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (BackgroundSheep *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistAutoSpriteArray(const char *name, GAutoSprite *first, GAutoSprite *last, int32 kind) {
	PersistScope scope(this, name, kind);
	bool result = persistAutoSpriteElements(first, last, &scope);
	return result;
}

bool Persist::persistAutoSpriteElements(GAutoSprite *first, GAutoSprite *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (GAutoSprite *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSearchDialogEntryRange(SearchDialogEntry *first, SearchDialogEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (SearchDialogEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistSearchScoreEntryRange(SearchScoreEntry *first, SearchScoreEntry *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (SearchScoreEntry *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		if (!current->persist(this, key.c_str()))
			result = false;

		index++;
	}

	return result;
}

bool Persist::persistNotifyQueueCount(Common::Array<Common::Pair<int, int> > *queue, const PersistScope *scope) {
	int32 count = queue->size();
	Common::String key = scope->getName() + "-count";
	bool result;

	if (_isTextFormat)
		result = persistIntText(key.c_str(), &count, &count);
	else
		result = persistBinary(key.c_str(), &count, 4);

	if (count < 0) {
		warning("Persist::persistNotifyQueueCount(): negative count %d", count);
		count = 0;
	}

	queue->resize(count);
	return result;
}

bool Persist::persistNotifyQueueElements(Common::Pair<int, int> *first, Common::Pair<int, int> *last, const PersistScope *scope) {
	bool result = true;
	int32 index = 0;

	for (Common::Pair<int, int> *current = first; current != last; current++) {
		Common::String key = scope->getName() + Gk3Engine::toString(index);
		Notify notify(current->first, current->second);
		if (!notify.persistWithoutAutoSend(this, key.c_str()))
			result = false;

		current->first = notify.getTarget();
		current->second = notify.getCode();
		index++;
	}

	return result;
}

} // End of namespace Gk3
