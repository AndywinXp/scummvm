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
#include "gk3/game/action_data.h"
#include "gk3/game/verb_table.h"

namespace Gk3 {

bool ActionData::addAction(int noun, int verb, int caseId, const ActionParams *params, bool allowEasySkip) {
	ActionEntry entry(noun, verb, caseId, *params, allowEasySkip);

	if (VerbTable::hasIcon(verb)) {
		g_engine->loadSprite(VerbTable::getUpIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getDownIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getHoverIcon(verb), 0);
		g_engine->loadSprite(VerbTable::getDisabledIcon(verb), 0);
	}

	bool replaced = false;

	for (uint32 i = 0; i < _actions.size(); i++) {
		if (_actions[i] == entry && _actions[i].params.isDefault) {
			_actions[i] = entry;
			replaced = true;
			break;
		}
	}

	bool result = true;

	if (!replaced)
		result = _actions.appendReportingDuplicate(entry, true);

	return result;
}

} // End of namespace Gk3
