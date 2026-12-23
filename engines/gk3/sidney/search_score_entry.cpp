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

#include "gk3/persist/persist.h"
#include "gk3/sidney/search_score_entry.h"

namespace Gk3 {

SearchScoreEntry::SearchScoreEntry() : score(0), set(false) {
}

bool SearchScoreEntry::persist(Persist *persist, const char *name) {
	const int defaultScoreName = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistString(persist, "subject", &subject);

	if (!persist->persistScoreName("score", &score, &defaultScoreName))
		result = false;

	if (!Persist::persistBool(persist, "set", &set, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

} // End of namespace Gk3
