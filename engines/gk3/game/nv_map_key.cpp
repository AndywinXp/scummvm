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
#include "gk3/game/nv_map_key.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

namespace Gk3 {

NVMapKey::NVMapKey() {
	noun = 0;
	verb = 0;
	egoIsGabe = false;
}

bool NVMapKey::operator<(const NVMapKey &other) const {
	if (noun != other.noun)
		return noun < other.noun;

	if (verb != other.verb)
		return verb < other.verb;

	return egoIsGabe && !other.egoIsGabe;
}

bool NVMapKey::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistNounText("noun", &noun, &defaultNoun);

	if (!persist->persistVerbText("verb", &verb, &defaultVerb))
		result = false;

	if (!Persist::persistBool(persist, "egoIsGabe", &egoIsGabe, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool Persist::persistNounVerbMap(const char *name, Common::StableMap<NVMapKey, uint8> *map, int32 kind) {
	bool result = true;
	PersistScope scope(this, name, kind);
	const int32 defaultCurrentIndex = 0;
	const uint8 defaultByteZero = 0;
	int32 count = (int32)map->size();

	if (_isSaving) {
		Common::String countKey = scope.getName() + "-count";
		if (!persistInt(this, countKey.c_str(), &count, &defaultCurrentIndex))
			result = false;

		int32 index = 0;

		for (Common::StableMap<NVMapKey, uint8>::iterator it = map->begin(); it != map->end(); ++it) {
			NVMapKey key = it->first;
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			if (!key.persist(this, (entry + "-key").c_str()))
				result = false;

			if (!persistByte(this, (entry + "-value").c_str(), &it->second, &defaultByteZero))
				result = false;

			index++;
		}
	} else {
		Common::String countKey = scope.getName() + "-count";
		if (!persistCurrentIndex(this, countKey.c_str(), &count))
			result = false;

		map->clear();

		NVMapKey key;
		uint8 value = 0;

		for (int32 index = 0; index < count; index++) {
			Common::String entry = scope.getName() + Gk3Engine::toString(index);
			if (!key.persist(this, (entry + "-key").c_str()))
				result = false;

			if (!persistByte(this, (entry + "-value").c_str(), &value, &defaultByteZero))
				result = false;

			(*map)[key] = value;
		}
	}

	return result;
}

} // End of namespace Gk3
