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

#ifndef GK3_DEV_MINI_CONSOLE_H
#define GK3_DEV_MINI_CONSOLE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/parent_control.h"
#include "gk3/interface/text_controls.h"

namespace Gk3 {

class BackgroundControl;
class ClassInfo;
class Persist;

class MiniConsoleDisplay : public TextControl {
public:
	explicit MiniConsoleDisplay(int32 width);
	explicit MiniConsoleDisplay(uint32 dynamicCtor);
	~MiniConsoleDisplay() override;

	void init(int32 width);
	void setOuterPosition(const Point *position);
	void getOuterRect(Rect *rect) const;
	void setDisplayText(const char *text);
	void showVersionString();

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MiniConsoleDisplay *object, Persist *persist, int version);
	static MiniConsoleDisplay *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _originalWidth;
	int32 _displayBorderWidth;
};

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
	static void operator delete(void *block);

private:
	bool persistHistory(Persist *persist, const char *name, int32 kind);

	MiniConsoleDisplay *_display;
	int32 _commandBorderWidth;
	int32 _maxHistory;
	Common::Array<Common::String> _history;
	int32 _historyIndex;
};

class MiniConsole : public ParentControl {
public:
	MiniConsole();
	explicit MiniConsole(int dynamicCtor);
	~MiniConsole() override;

	void rebuild();
	void show(bool visible);

	void onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) override;
	int onKeyDown(int key, int modifiers) override;
	int pollKeys() override;
	int onLeftDown(const Point *point) override;
	int onMiddleDown(const Point *point) override;
	int onRightDown(const Point *point) override;
	int onMouseMove(const Point *point) override;
	int onLeftUp(const Point *point) override;
	int onMiddleUp(const Point *point) override;
	int onRightUp(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onRightClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(MiniConsole *object, Persist *persist, int version);
	static MiniConsole *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Point _offset;
	MiniConsoleDisplay *_display;
	MiniConsoleCommand *_command;
	BackgroundControl *_background;
};

} // End of namespace Gk3

#endif // GK3_DEV_MINI_CONSOLE_H
