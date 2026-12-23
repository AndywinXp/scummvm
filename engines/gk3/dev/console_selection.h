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

#ifndef GK3_DEV_CONSOLE_SELECTION_H
#define GK3_DEV_CONSOLE_SELECTION_H

#include "common/scummsys.h"

#include "gk3/base/rect.h"
#include "gk3/dev/console_position.h"

namespace Gk3 {

class ConsoleBuffer;
class Font;
class Persist;
class RectList;

class ConsoleSelection {
public:
	ConsoleSelection() {}
	ConsoleSelection(int32 startLine, int32 startColumn, int32 endLine, int32 endColumn) : start(startLine, startColumn), end(endLine, endColumn) {}

	bool operator!=(const ConsoleSelection &other) const;

	bool getLineRect(Rect *rect, int32 line, Font *font, const char *text, int32 length) const;
	bool hasSelection() const;
	int32 collectLineRects(RectList *rects, Font *font, ConsoleBuffer *buffer, int32 firstLine, int32 lastLine, const Point *origin) const;
	bool persist(Persist *persist, const char *name);
	void normalize();

	ConsolePosition start;
	ConsolePosition end;
};

} // End of namespace Gk3

#endif // GK3_DEV_CONSOLE_SELECTION_H
