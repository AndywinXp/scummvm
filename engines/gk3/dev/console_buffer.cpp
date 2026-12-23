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

#include "common/array.h"
#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"

#include "gk3/dev/console_buffer.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ConsoleBuffer::ConsoleBuffer() : _cells(nullptr), _columnCount(0), _ringSize(0), _head(0), _tail(0) {
}

ConsoleBuffer::ConsoleBuffer(int dynamicCtor) : _cells(nullptr), _columnCount(0), _ringSize(0), _head(0), _tail(0) {
}

ConsoleBuffer::~ConsoleBuffer() {
	delete[] _cells;
}

ConsoleBuffer *ConsoleBuffer::createInstance() {
	return new ConsoleBuffer(0);
}

void ConsoleBuffer::serializeFieldsCallback(ConsoleBuffer *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConsoleBuffer::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mBufferColumnCount", &_columnCount, &defaultZero);
	Persist::persistValue(persist, "mBufferLineCount", &_ringSize, &defaultZero);

	if (!persist->isSaving()) {
		_cells = nullptr;
		resize(_columnCount, _ringSize);
	}
}

void ConsoleBuffer::resize(int32 columnCount, int32 lineCount) {
	char *previous = _cells;

	if (columnCount < 0 || lineCount < 0) {
		warning("ConsoleBuffer::resize(): negative size %d x %d", columnCount, lineCount);
		columnCount = columnCount < 0 ? 0 : columnCount;
		lineCount = lineCount < 0 ? 0 : lineCount;
	}

	_head = 0;
	_columnCount = columnCount;
	_tail = 1;
	_ringSize = lineCount + 2;
	delete[] previous;
	_cells = new char[(lineCount + 2) * (columnCount + 2)];
	markFirstLine();
	markLastLine();
}

bool ConsoleBuffer::hasBuffer() const {
	return _cells != nullptr;
}

int32 ConsoleBuffer::addText(const char *text) {
	int32 added = 0;
	const char separators[3] = { '\n', (char)-1, 0 };
	const char *current = getCurrentLine();
	size_t used = strlen(current);

	if (used) {
		if (used == (size_t)_columnCount) {
			used = 0;
			newLine();
			added = 1;
		}
	}

	while (true) {
		const char *end = &text[strcspn(text, separators)];
		int32 size = (int32)(end - text);

		while (size > 0) {
			char *line = getCurrentLine();
			int32 room = _columnCount - (int32)used;

			if (size <= room) {
				memcpy(line + used, text, size);
				line[size + used] = 0;
			} else {
				memcpy(line + used, text, room);
				line[_columnCount] = 0;
				newLine();
				added++;
			}

			size -= room;
			text += room;
			used = 0;
		}

		used = 0;

		if (!*end)
			break;

		added++;
		text = end + 1;
		newLine();
	}

	return added;
}

int32 ConsoleBuffer::getUsedSlots() const {
	if (_tail >= _head)
		return _tail - _head + 1;

	return _ringSize;
}

int32 ConsoleBuffer::getLineCount() const {
	int32 slots = getUsedSlots();

	return slots != 0 ? slots - 1 : 0;
}

int32 ConsoleBuffer::getRingSize() const {
	return _ringSize;
}

int32 ConsoleBuffer::getColumnCount() const {
	return _columnCount;
}

void ConsoleBuffer::copyToClipboard(int32 startLine, int32 startColumn, int32 endLine, int32 endColumn) {
	if (!getUsedSlots()) {
		g_system->setTextInClipboard(Common::U32String());
		return;
	}

	int32 lineCount = getLineCount();

	if (lineCount > 0)
		lineCount--;

	if (startLine >= 0) {
		if (startLine > lineCount)
			startLine = lineCount;
	} else {
		startLine = 0;
	}

	if (endLine >= startLine) {
		if (endLine > lineCount)
			endLine = lineCount;
	} else {
		endLine = startLine;
	}

	Common::Array<int32> lengths;

	lengths.resize(endLine - startLine + 1, 0);

	int32 index = 0;

	for (int32 line = startLine; line <= endLine; line++) {
		const char *text = getLine(line, false);
		int32 length = (int32)strlen(text);
		int32 fullLength = length;

		if (line == startLine) {
			if (startColumn >= 0) {
				if (startColumn > length)
					startColumn = length;
			} else {
				startColumn = 0;
			}

			length -= startColumn;
		}

		if (line == endLine) {
			if (endColumn >= 0) {
				if (endColumn > fullLength)
					endColumn = fullLength;
			} else {
				endColumn = 0;
			}

			length += endColumn - fullLength;
		}

		if (length < 0) {
			warning("ConsoleBuffer::copyToClipboard(): negative length %d on line %d", length, line);
			length = 0;
		}

		lengths[index] = length;
		index++;
	}

	Common::String result;

	index = 0;

	for (int32 line = startLine; line <= endLine; line++) {
		const char *text = getLine(line, false);

		if (line == startLine)
			text += startColumn;

		result += Common::String(text, lengths[index]);

		if (line < endLine)
			result += '\n';

		index++;
	}

	g_system->setTextInClipboard(Common::U32String(result.c_str(), Common::kWindows1252));
}

void ConsoleBuffer::clear() {
	resize(_columnCount, _ringSize - 2);
}

char *ConsoleBuffer::getLine(int32 index, bool physical) const {
	return &_cells[(_columnCount + 2) * physicalIndex(index, physical) + 1];
}

int32 ConsoleBuffer::physicalIndex(int32 index, bool physical) const {
	if (physical)
		return index;

	int32 result = index + _head + 1;

	if (result >= _ringSize)
		result -= _ringSize;

	return result;
}

char *ConsoleBuffer::getLineFromEnd(int32 index) const {
	return getLine(lineIndexFromEnd(index), true);
}

int32 ConsoleBuffer::lineIndexFromEnd(int32 index) const {
	int32 result = _tail - index;

	if (result < 0)
		return _tail - index + getRingSize();

	return result;
}

int32 ConsoleBuffer::newLine() {
	int32 previousTail = _tail;

	advanceIndex(&_tail);

	if (_tail == _head) {
		advanceIndex(&_head);
		markFirstLine();
	}

	*(getLine(previousTail, true) - 1) = 0;
	markLastLine();
	return previousTail;
}

int32 *ConsoleBuffer::advanceIndex(int32 *index) {
	if (++*index == _ringSize)
		*index = 0;

	return index;
}

char *ConsoleBuffer::getCurrentLine() {
	return getLine(_tail, true);
}

char *ConsoleBuffer::markFirstLine() {
	char *line = getLine(_head, true);

	*line = 0;
	*(line - 1) = '2';
	return line;
}

char *ConsoleBuffer::markLastLine() {
	char *line = getLine(_tail, true);

	*line = 0;
	*(line - 1) = '3';
	return line;
}

} // End of namespace Gk3
