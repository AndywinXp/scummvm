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

#include "gk3/base/rect_list.h"
#include "gk3/dev/console_buffer.h"
#include "gk3/dev/console_selection.h"
#include "gk3/graphics/font.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

bool ConsoleSelection::operator!=(const ConsoleSelection &other) const {
	return start.line != other.start.line || start.column != other.start.column || end.line != other.end.line || end.column != other.end.column;
}

bool ConsoleSelection::hasSelection() const {
	if (start.line != -1 && start.column != -1 && end.line != -1 && end.column != -1 && (start.line != end.line || start.column != end.column))
		return true;

	return false;
}

bool ConsoleSelection::getLineRect(Rect *rect, int32 line, Font *font, const char *text, int32 length) const {
	*rect = Rect(0, 0, 0, 0);

	if (hasSelection() && line >= start.line && line <= end.line) {
		int32 count = length;
		Point size;

		if (length == -1)
			count = (int32)strlen(text);

		if (!count) {
			rect->left = -1;
			rect->top = 0;
			rect->right = (font->getCharExtra() + font->getCharWidth(' ')) / 2;
			rect->bottom = font->getLineHeight() + font->getLineExtra();
			return true;
		}

		if (hasSelection() && line > start.line && line < end.line) {
			font->measureString(&size, text, count);
			rect->left = -1;
			rect->top = 0;
			rect->right = size.x + 1;
			rect->bottom = size.y + font->getLineExtra();
			return true;
		}

		int32 startColumn = count;
		int32 endColumn = 0;

		if (start.line == line && start.column < startColumn)
			startColumn = start.column;

		if (end.line == line)
			endColumn = end.column;

		if (start.line == end.line) {
			int32 previous = startColumn;

			startColumn = endColumn;
			endColumn = previous;
		}

		if (endColumn < startColumn) {
			int32 offset = 0;

			if (endColumn > 0) {
				font->measureString(&size, text, endColumn);
				offset = size.x;
			}

			font->measureString(&size, &text[endColumn], startColumn - endColumn);
			rect->top = 0;
			rect->left = offset - 1;
			rect->right = size.x + offset + 1;
			rect->bottom = size.y + font->getLineExtra();
			return true;
		}
	}

	return false;
}

int32 ConsoleSelection::collectLineRects(RectList *rects, Font *font, ConsoleBuffer *buffer, int32 firstLine, int32 lastLine, const Point *origin) const {
	if (!hasSelection())
		return 0;

	int32 line = start.line;
	int32 endLine = end.line;
	int32 count = 0;
	int32 lineHeight = font->getLineHeight() + font->getLineExtra();

	if (line >= firstLine) {
		if (line > lastLine)
			line = lastLine;
	} else {
		line = firstLine;
	}

	if (endLine >= firstLine) {
		if (endLine > lastLine)
			endLine = lastLine;
	} else {
		endLine = firstLine;
	}

	if (line <= endLine) {
		int32 position = lineHeight * line;
		int32 base = firstLine * lineHeight;

		do {
			Rect rect;

			if (getLineRect(&rect, line, font, buffer->getLineFromEnd(line), -1)) {
				int32 deltaY = origin->y - (position - base);

				rect.top += deltaY;
				rect.bottom += deltaY;
				rect.left += origin->x;
				rect.right += origin->x;
				rects->add(&rect);
				count++;
			}

			line++;
			position += lineHeight;
		} while (line <= endLine);
	}

	return count;
}

bool ConsoleSelection::persist(Persist *persist, const char *name) {
	persist->enterState4(name);

	bool result = start.persist(persist, "mStart");

	if (!end.persist(persist, "mEnd"))
		result = false;

	persist->leaveState4();
	return result;
}

void ConsoleSelection::normalize() {
	if (hasSelection() && ConsolePosition::less(&end, &start)) {
		ConsolePosition previousStart = start;

		start = end;
		end = previousStart;
	}
}

} // End of namespace Gk3
