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

#include "gk3/game/dialogue_key.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DialogueKey::DialogueKey() {
	noun = 0;
	verb = 0;
	caseId = 0;
	egoIsGabe = false;
}

DialogueKey::DialogueKey(int nounId, int verbId, int caseNumber, bool ego) {
	noun = nounId;
	verb = verbId;
	caseId = caseNumber;
	egoIsGabe = ego;
}

bool DialogueKey::persist(Persist *persist, const char *name) {
	const int defaultNoun = 0;
	const int defaultVerb = 0;
	const int defaultCase = 0;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = persist->persistNounText("n", &noun, &defaultNoun);

	if (!persist->persistVerbText("v", &verb, &defaultVerb))
		result = false;

	if (!persist->persistCaseText("c", &caseId, &defaultCase))
		result = false;

	if (!Persist::persistBool(persist, "egoIsGabe", &egoIsGabe, &defaultFalse))
		result = false;

	persist->endObject();
	return result;
}

bool DialogueKey::operator==(const DialogueKey &other) const {
	return noun == other.noun && verb == other.verb && caseId == other.caseId && egoIsGabe == other.egoIsGabe;
}

bool DialogueKey::operator<(const DialogueKey &other) const {
	if (noun >= other.noun) {
		if (noun != other.noun)
			return false;

		if (verb >= other.verb) {
			if (verb != other.verb)
				return false;

			if (caseId >= other.caseId && (caseId != other.caseId || !egoIsGabe || other.egoIsGabe))
				return false;
		}
	}

	return true;
}

} // End of namespace Gk3
