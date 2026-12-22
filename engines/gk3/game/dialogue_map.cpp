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

#include "common/str.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/game/dialogue_map.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DialogueMap::DialogueMap() {
	memset(licensePlate, 0, sizeof(licensePlate));
	current = 0;
	lines = 0;
}

bool DialogueMap::persist(Persist *persist, const char *name) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	persist->beginObject(name);

	bool result = persist->persistCharBuffer("licensePlate", licensePlate, 16, false);

	if (!Persist::persistValue(persist, "current", &current, &defaultZeroInt))
		result = false;

	if (!Persist::persistValue(persist, "lines", &lines, &defaultZeroUnsigned))
		result = false;

	persist->endObject();
	return result;
}

int DialogueMap::addLine(const char *lineId) {
	int32 plateLength = (int32)strlen(licensePlate);
	int32 lineLength = (int32)strlen(lineId);
	bool first = false;

	if (lineLength <= 0) {
		warning("DialogueMap::addLine(): empty line id");
		return 0;
	}

	if (plateLength <= 0) {
		Common::strlcpy(licensePlate, lineId, sizeof(licensePlate));
		plateLength = (int32)strlen(licensePlate);
		first = true;
	} else if (Gk3Engine::isDeveloperMode() && strncmp(licensePlate, lineId, plateLength - 1) != 0) {
		warning("DialogueMap::addLine(): mismatched licence plates in DialogueMap: %s and %s", licensePlate, lineId);
	}

	char last = lineId[lineLength - 1];
	int32 number = (last >= '0' && last <= '9') ? last - '0' : last - 55;

	if (first)
		licensePlate[plateLength - 1] = '\0';

	uint32 bit = 1u << ((number - 1) & 31);

	lines |= bit;
	return (int)bit;
}

} // End of namespace Gk3
