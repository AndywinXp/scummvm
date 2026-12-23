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

#include "gk3/dev/console_position.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

bool ConsolePosition::persist(Persist *persist, const char *name) {
	const int32 defaultZero = 0;

	persist->beginObject(name);

	bool result = Persist::persistValue(persist, "mLine", &line, &defaultZero);

	if (!Persist::persistValue(persist, "mColumn", &column, &defaultZero))
		result = false;

	persist->endObject();
	return result;
}

bool ConsolePosition::lessOrEqual(const ConsolePosition *first, const ConsolePosition *second) {
	if (first->line < second->line)
		return true;

	if (first->line == second->line)
		return first->column <= second->column;

	return false;
}

bool ConsolePosition::less(const ConsolePosition *first, const ConsolePosition *second) {
	if (first->line < second->line)
		return true;

	if (first->line == second->line)
		return first->column < second->column;

	return false;
}

} // End of namespace Gk3
