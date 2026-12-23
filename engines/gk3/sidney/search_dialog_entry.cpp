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
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_scope.h"
#include "gk3/sidney/search_dialog_entry.h"

namespace Gk3 {

SearchDialogEntry::SearchDialogEntry() : flag(0), lsrState(0), lsrStateMax(0), oneTime(false) {
}

bool SearchDialogEntry::persist(Persist *persist, const char *name) {
	const int defaultFlagIndex = -1;
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistFlagName("flag", &flag, &defaultFlagIndex);

	if (!Persist::persistString(persist, "subject", &subject))
		result = false;

	if (!persist->serializeStringVector("mes", &mes, 3))
		result = false;

	if (!Persist::persistValue(persist, "lsrstate", &lsrState, &defaultZero))
		result = false;

	if (!Persist::persistValue(persist, "lsrstatemax", &lsrStateMax, &defaultZero))
		result = false;

	if (!persist->persistBoolDeque("fnots", &fnots, 3))
		result = false;

	if (!persistFlagVector(persist, "flags", &flags, 3))
		result = false;

	if (!Persist::persistBool(persist, "onetime", &oneTime, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool SearchDialogEntry::persistFlagVector(Persist *persist, const char *name, Common::Array<int> *vector, int32 kind) {
	PersistScope scope(persist, name, kind);
	int32 count = (int32)vector->size();
	Common::String countKey = scope.getName() + "-count";
	bool result = Persist::persistInt(persist, countKey.c_str(), &count, &count);

	if (count < 0) {
		warning("SearchDialogEntry::persistFlagVector(): negative count %d", count);
		count = 0;
	}

	vector->resize(count);

	if (!persist->persistFlagRange(vector->begin(), vector->end(), &scope))
		result = false;

	return result;
}

} // End of namespace Gk3
