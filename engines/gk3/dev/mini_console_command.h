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

#ifndef GK3_DEV_MINI_CONSOLE_COMMAND_H
#define GK3_DEV_MINI_CONSOLE_COMMAND_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/interface/single_line_edit_box.h"

namespace Gk3 {

class ClassInfo;
class MiniConsoleDisplay;
class Persist;

class MiniConsoleCommand : public SingleLineEditBox {
public:
	MiniConsoleCommand(MiniConsoleDisplay *display, int32 width);
	explicit MiniConsoleCommand(int dynamicCtor);
	~MiniConsoleCommand() override;

	using SingleLineEditBox::insertText;

	void init(int32 width);
	void setOuterPosition(const Point *position);
	void getOuterRect(Rect *rect) const;
	void setHistoryIndex(int32 index);
	void clear() override;
	void insertText(const char *text);
	void execute();
	bool expandWord();
	bool getWordBeforeCursor(Common::String *word);

	int onKeyDown(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MiniConsoleCommand *object, Persist *persist, int version);
	static MiniConsoleCommand *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	bool persistHistory(Persist *persist, const char *name, int32 kind);

	MiniConsoleDisplay *_display;
	int32 _commandBorderWidth;
	int32 _maxHistory;
	Common::Array<Common::String> _history;
	int32 _historyIndex;
};

} // End of namespace Gk3

#endif // GK3_DEV_MINI_CONSOLE_COMMAND_H
