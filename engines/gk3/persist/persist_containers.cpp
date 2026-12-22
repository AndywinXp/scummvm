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
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"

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

} // End of namespace Gk3
