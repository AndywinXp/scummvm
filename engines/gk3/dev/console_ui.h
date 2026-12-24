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

#ifndef GK3_DEV_CONSOLE_UI_H
#define GK3_DEV_CONSOLE_UI_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"
#include "gk3/config/config.h"
#include "gk3/interface/control.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/parent_control.h"

namespace Gk3 {

class BackgroundControl;
class ClassInfo;
class CursorSpec;
class Font;
class Persist;
class RectList;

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
	static void operator delete(void *block);

private:
	char *_cells;
	int32 _columnCount;
	int32 _ringSize;
	int32 _head;
	int32 _tail;
};

class ConsolePosition {
public:
	ConsolePosition() : line(-1), column(-1) {}
	ConsolePosition(int32 lineValue, int32 columnValue) : line(lineValue), column(columnValue) {}

	bool persist(Persist *persist, const char *name);

	static bool lessOrEqual(const ConsolePosition *first, const ConsolePosition *second);
	static bool less(const ConsolePosition *first, const ConsolePosition *second);

	int32 line;
	int32 column;
};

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

class ConsoleDisplay : public Control {
public:
	explicit ConsoleDisplay(const Rect *rect);
	explicit ConsoleDisplay(int dynamicCtor);
	~ConsoleDisplay() override;

	void init(const Rect *rect);
	int32 getVisibleLineCount(int32 firstLine);
	int32 getHeightForLines(int32 lineCount) const;
	int32 getLinesForHeight(int32 height) const;
	int addText(const char *text);
	void setScreenLine(int32 line);
	void scroll(int32 delta);
	void copyAllText();
	void copyVisibleText();
	void copySelection();
	void clear();
	void setSelection(const ConsoleSelection *selection, bool redraw);
	void pointToPosition(const Point *point, int32 *line, int32 *column);
	int simulateMouseMove();
	void getTextOrigin(Point *origin, Rect *rect, Point *offset);

	int onKeyDown(int key, int modifiers) override;
	void onEnable(int value) override;
	void onDisable(int value) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;
	void draw(int surface, const RectList *clip) override;
	void onRectChanged(const Rect *oldRect, const Rect *newRect) override;

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConsoleDisplay *object, Persist *persist, int version);
	static ConsoleDisplay *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	Font *_font;
	CursorSpec *_editCursor;
	CursorSpec *_selectionCursor;
	int32 _borderWidth;
	uint32 _selColor;
	float _selOpacity;
	ConsoleBuffer _buffer;
	ConsoleSelection _sel;
	uint32 _boundColor;
	int32 _screenLine;
	int32 _leftMargin;
	int32 _lineHeight;
};

struct ConsoleTemplate {
	Common::String text;
	bool removeName = false;
};

class ConsoleCommand : public SingleLineEditBox {
public:
	typedef Common::StableMap<Common::String, Common::String, StringLessNoCase> AliasMap;
	typedef Common::StableMap<Common::String, ConsoleTemplate, StringLessNoCase> TemplateMap;

	ConsoleCommand(int32 x, int32 width);
	explicit ConsoleCommand(int dynamicCtor);
	~ConsoleCommand() override;

	using SingleLineEditBox::insertText;

	void init(int32 x, int32 width);
	void getOuterRect(Rect *rect) const;
	void setHistoryIndex(int32 index);
	void clear() override;
	bool addAlias(const char *name, const char *command);
	void removeAlias(const char *name);
	void addTemplate(const char *name, const char *text, bool removeName);
	void removeTemplate(const char *name);
	void insertText(const char *text);
	void execute();
	bool expandWord();
	bool getWordBeforeCursor(Common::String *word);

	int onKeyDown(int key, int modifiers) override;
	int onChar(int key, int modifiers) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;
	int onDragBegin(const Point *point, const Point *delta, int buttons) override;
	int onDrag(const Point *point, const Point *delta, int buttons) override;
	int onDragEnd(const Point *point, int buttons) override;

	int32 getCaretPos() const { return _caretPos; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConsoleCommand *object, Persist *persist, int version);
	static ConsoleCommand *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	bool persistAliases(Persist *persist, const char *name, int32 kind);
	bool persistTemplates(Persist *persist, const char *name, int32 kind);
	bool persistHistory(Persist *persist, const char *name, int32 kind);

	int32 _commandBorderWidth;
	int32 _maxHistory;
	AliasMap _aliases;
	TemplateMap _templates;
	Common::Array<Common::String> _history;
	int32 _historyIndex;
};

class Console : public ParentControl {
public:
	Console();
	explicit Console(int dynamicCtor);
	~Console() override;

	using ParentControl::hide;

	void rebuild();
	void show(bool visible, int arg);
	void hide(int arg);
	void setTransparent(bool transparent);
	int print(const char *text);
	void setVisibleLines(int32 lines);
	void removeVisibleLines(int32 lines);
	int32 getHeightForLines(int32 lines) const;
	void insertTextAtCaret(const char *text);

	void setVisible(bool visible) override;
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

	ConsoleCommand *getCommand() const { return _command; }
	ConsoleDisplay *getDisplay() const { return _display; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Console *object, Persist *persist, int version);
	static Console *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

private:
	int32 _visibleLines;
	int32 _maxVisibleLines;
	int32 _animationSpeed;
	ConsoleDisplay *_display;
	ConsoleCommand *_command;
	int _backgroundSprite;
	BackgroundControl *_background;
};

} // End of namespace Gk3

#endif // GK3_DEV_CONSOLE_UI_H
