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

#ifndef GK3_DEV_CONSOLE_DISPLAY_H
#define GK3_DEV_CONSOLE_DISPLAY_H

#include "common/scummsys.h"

#include "gk3/dev/console_buffer.h"
#include "gk3/dev/console_selection.h"
#include "gk3/interface/control.h"

namespace Gk3 {

class ClassInfo;
class CursorSpec;
class Font;
class Persist;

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

} // End of namespace Gk3

#endif // GK3_DEV_CONSOLE_DISPLAY_H
