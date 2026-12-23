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
#include "gk3/interface/spec_base.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

SpecBase::SpecBase() : noun(0), verb(0), type(0) {
}

bool SpecBase::nameEquals(const SpecBase *other) const {
	return Gk3Engine::stringsEqualIgnoreCase(name.c_str(), other->name.c_str());
}

Common::String SpecBase::toString(const char *prefix) const {
	return Common::String::format("%s %s (%s)", prefix, name.c_str(), Gk3Engine::nounToString(noun).c_str());
}

bool SpecBase::persist(Persist *persist, const char *label) {
	persist->beginObject(label);

	bool result = persistFields(persist);

	persist->endObject();
	return result;
}

bool SpecBase::persistFields(Persist *persist) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultSpecType = 0;

	bool result = Persist::persistString(persist, "name", &name);

	if (!Persist::persistString(persist, "alpha", &alpha))
		result = false;

	if (!persist->persistNounText("noun", &noun, &defaultNoun))
		result = false;

	if (!persist->persistVerbText("verb", &verb, &defaultVerb))
		result = false;

	if (!persist->persistSpecType("type", &type, &defaultSpecType))
		return false;

	return result;
}

} // End of namespace Gk3
