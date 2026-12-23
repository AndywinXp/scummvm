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

#ifndef GK3_DEV_CONSOLE_BUFFER_H
#define GK3_DEV_CONSOLE_BUFFER_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ConsoleBuffer {
public:
	ConsoleBuffer();
	explicit ConsoleBuffer(int dynamicCtor);
	virtual ~ConsoleBuffer();

	void resize(int32 columnCount, int32 lineCount);
	bool hasBuffer() const;
	int32 addText(const char *text);
	int32 getUsedSlots() const;
	int32 getLineCount() const;
	int32 getRingSize() const;
	int32 getColumnCount() const;
	void copyToClipboard(int32 startLine, int32 startColumn, int32 endLine, int32 endColumn);
	void clear();
	char *getLine(int32 index, bool physical) const;
	int32 physicalIndex(int32 index, bool physical) const;
	char *getLineFromEnd(int32 index) const;
	int32 lineIndexFromEnd(int32 index) const;
	int32 newLine();
	int32 *advanceIndex(int32 *index);
	char *getCurrentLine();
	char *markFirstLine();
	char *markLastLine();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConsoleBuffer *object, Persist *persist, int version);
	static ConsoleBuffer *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	char *_cells;
	int32 _columnCount;
	int32 _ringSize;
	int32 _head;
	int32 _tail;
};

} // End of namespace Gk3

#endif // GK3_DEV_CONSOLE_BUFFER_H
