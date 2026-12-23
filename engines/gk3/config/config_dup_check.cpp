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

#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/gk3.h"
#include "gk3/config/config_dup_check.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/dev/report_scope.h"

namespace Gk3 {

bool ConfigDupCheck::reportDuplicateKeys() {
	if (!load(nullptr)) {
		Gk3Engine::report(__FILE__, __LINE__, 6, 0, "Unable to load file %s\n", getFileName());
		return false;
	}

	ReportScope *scope = nullptr;
	GConfigSection *sectionIterator;

	for (const char *section = getFirstSectionName(&sectionIterator); section; section = getNextSectionName(&sectionIterator)) {
		restoreSection(&sectionIterator);

		Common::StableMap<Common::String, bool, StringLessNoCase> keys;
		GConfigEntry *entryIterator;

		for (const char *key = getFirstKey(&entryIterator); key; key = getNextKey(&entryIterator)) {
			if (!entryIterator->value)
				continue;

			Common::String keyText = key;

			if (keys.find(keyText) != keys.end()) {
				if (!scope)
					scope = new ReportScope(__FILE__, __LINE__, 6, nullptr);

				scope->print("Duplicate found in section '%s': key is '%s'\n", section, key);
			} else {
				keys[keyText] = true;
			}
		}
	}

	delete scope;
	return true;
}

} // End of namespace Gk3
