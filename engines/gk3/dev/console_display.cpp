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

#include "common/str.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/config/static_config.h"
#include "gk3/dev/console_display.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/g_mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursor_mgr.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

ConsoleDisplay::ConsoleDisplay(const Rect *rect) : Control(rect), _font(nullptr), _editCursor(nullptr), _selectionCursor(nullptr), _borderWidth(0), _selColor(0), _selOpacity(0.0f), _boundColor(0), _screenLine(0), _leftMargin(0), _lineHeight(0) {
	init(rect);
}

ConsoleDisplay::ConsoleDisplay(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _editCursor(nullptr), _selectionCursor(nullptr), _borderWidth(0), _selColor(0), _selOpacity(0.0f), _buffer(dynamicCtor), _boundColor(0), _screenLine(0), _leftMargin(0), _lineHeight(0) {
}

ConsoleDisplay::~ConsoleDisplay() {
}

ConsoleDisplay *ConsoleDisplay::createInstance() {
	return new ConsoleDisplay(0);
}

void ConsoleDisplay::serializeFieldsCallback(ConsoleDisplay *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConsoleDisplay::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;
	const float defaultZeroFloat = 0.0f;

	Gk3Engine::persistFont(persist, "mFont", &_font);
	persist->persistInstanceReference("mCursor", (void **)&_editCursor, ClassInfo::findByName("CursorSpec"));
	persist->persistInstanceReference("mCursorSel", (void **)&_selectionCursor, ClassInfo::findByName("CursorSpec"));
	Persist::persistValue(persist, "mBorderWidth", &_borderWidth);
	Persist::persistHexValue(persist, "mSelColor", &_selColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mSelOpacity", &_selOpacity, &defaultZeroFloat);
	persist->comment("member: type=%s, owner type=%s", "ConsoleBuffer", "ConsoleDisplay");
	_sel.persist(persist, "mSel");
	Persist::persistValue(persist, "mBoundColor", &_boundColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mScreenLine", &_screenLine, &defaultZero);
	Persist::persistValue(persist, "mLeftMargin", &_leftMargin, &defaultZero);
	Persist::persistValue(persist, "mLineHeight", &_lineHeight, &defaultZero);
}

void ConsoleDisplay::init(const Rect *rect) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	setRect(rect);
	config->setSection("Console");

	Common::String fontName = config->ConfigFile::getString("Scrollback Font", "f_console_display");
	Common::String cursorName = config->ConfigFile::getString("Scrollback Cursor", "c_editbar");
	Common::String selectionCursorName = config->ConfigFile::getString("Scrollback Sel Cursor", "c_editbarsel");
	int32 lines = config->getInt("Scrollback Lines", 1000);

	_borderWidth = config->getInt("Scrollback Border", 2);
	_selColor = config->getColor("Scrollback Sel Color", 0xFF0000);
	_selOpacity = config->ConfigFile::getFloat("Scrollback Sel Opacity", 0.5f);
	_font = g_engine->getFontMgr()->getFont(fontName.c_str());
	_editCursor = g_engine->getApp()->getCursorMgr()->getSpec(cursorName.c_str(), 1);
	_selectionCursor = g_engine->getApp()->getCursorMgr()->getSpec(selectionCursorName.c_str(), 1);
	setCursor(_editCursor);

	int32 width = rect->right - 2 * _borderWidth - rect->left;
	int32 columnWidth = _font->getMaxGlyphWidth() + _font->getCharExtra();

	if (columnWidth == 0) {
		warning("ConsoleDisplay::init(): the font has no column width");
		columnWidth = 1;
	}

	_screenLine = 0;
	_boundColor = 0xFFFFFF;
	_leftMargin = _borderWidth + width % columnWidth / 2;
	_lineHeight = _font->getLineHeight() + _font->getLineExtra();
	_buffer.resize(width / columnWidth, lines);
}

int32 ConsoleDisplay::getVisibleLineCount(int32 firstLine) {
	Rect clipped;
	Rect rect = _rect;
	int32 count = 0;

	if (_lineHeight == 0) {
		warning("ConsoleDisplay::getVisibleLineCount(): the line height is zero");
		return 0;
	}

	if (clipped.intersect(&rect, g_engine->getScreenRect())) {
		count = (clipped.bottom - 2 * _borderWidth - clipped.top) / _lineHeight;

		int32 used = _buffer.getUsedSlots() - firstLine;

		if (used < count)
			return used;
	} else {
		warning("ConsoleDisplay::getVisibleLineCount(): the console is outside the screen");
	}

	return count;
}

int32 ConsoleDisplay::getHeightForLines(int32 lineCount) const {
	return lineCount * _lineHeight + 2 * _borderWidth;
}

int32 ConsoleDisplay::getLinesForHeight(int32 height) const {
	if (_lineHeight == 0) {
		warning("ConsoleDisplay::getLinesForHeight(): the line height is zero");
		return 0;
	}

	return (height - 2 * _borderWidth) / _lineHeight;
}

int ConsoleDisplay::addText(const char *text) {
	int32 added = _buffer.addText(text);

	if (added) {
		if (_screenLine)
			scroll(added);

		if (_sel.hasSelection()) {
			ConsoleSelection moved(_sel.start.line + added, _sel.start.column, _sel.end.line + added, _sel.end.column);

			setSelection(&moved, false);
		}

		invalidate();
	} else if (!_screenLine && _visible) {
		Rect dirty(_rect.left, _rect.bottom - _borderWidth - _lineHeight, _rect.right, _rect.bottom - _borderWidth);

		g_engine->addDirtyRect(&dirty);
	}

	return simulateMouseMove();
}

void ConsoleDisplay::setScreenLine(int32 line) {
	int32 count = _buffer.getLineCount();
	int32 clamped = line;

	if (line >= 0) {
		if (line > count)
			clamped = count;
	} else {
		clamped = 0;
	}

	if (_screenLine != clamped) {
		_screenLine = clamped;
		simulateMouseMove();
		invalidate();
	}
}

void ConsoleDisplay::scroll(int32 delta) {
	setScreenLine(delta + _screenLine);
}

void ConsoleDisplay::copyAllText() {
	_buffer.copyToClipboard(0, 0, 0x7FFFFFFF, 0x7FFFFFFF);
}

void ConsoleDisplay::copyVisibleText() {
	int32 lineCount = _buffer.getLineCount();
	int32 visible = getVisibleLineCount(_screenLine);

	_buffer.copyToClipboard(lineCount - _screenLine - visible, 0, lineCount, 0x7FFFFFFF);
}

void ConsoleDisplay::copySelection() {
	ConsoleSelection selection = _sel;

	selection.normalize();

	if (selection.hasSelection()) {
		int32 endColumn = selection.end.column;
		int32 startColumn = selection.start.column;

		if (selection.end.line == selection.start.line) {
			startColumn = selection.end.column;
			endColumn = selection.start.column;
		}

		int32 lineCount = _buffer.getLineCount();

		_buffer.copyToClipboard(lineCount - selection.end.line - 1, endColumn, lineCount - selection.start.line - 1, startColumn);
	} else {
		g_system->setTextInClipboard(Common::U32String());
	}
}

void ConsoleDisplay::clear() {
	_buffer.clear();
	_screenLine = 0;
	invalidate();
}

void ConsoleDisplay::setSelection(const ConsoleSelection *selection, bool redraw) {
	if (_sel != *selection) {
		ConsoleSelection previous = _sel;

		previous.normalize();

		ConsoleSelection next = *selection;

		next.normalize();

		if (redraw) {
			RectList rects;
			int32 lastLine = getVisibleLineCount(_screenLine) + _screenLine - 1;
			Point origin;
			Point offset;
			Rect textRect;

			getTextOrigin(&origin, &textRect, &offset);
			origin.x -= offset.x;
			origin.y -= offset.y;
			previous.collectLineRects(&rects, _font, &_buffer, _screenLine, lastLine, &origin);
			next.collectLineRects(&rects, _font, &_buffer, _screenLine, lastLine, &origin);

			Rect bounds;

			rects.getBounds(&bounds);
			g_engine->addDirtyRect(&bounds);
			rects.clear();
		}

		_sel = *selection;
		setCursor(_sel.hasSelection() ? _selectionCursor : _editCursor);
	}
}

void ConsoleDisplay::pointToPosition(const Point *point, int32 *line, int32 *column) {
	Point origin;
	Rect textRect;

	*line = 0;
	*column = 0;
	getTextOrigin(&origin, &textRect, nullptr);

	int32 screenLine = _screenLine;

	origin.y += _lineHeight;

	int32 lastLine = screenLine + getVisibleLineCount(screenLine);
	int32 x = point->x - origin.x;

	if (origin.y - point->y >= 0) {
		*line = (origin.y - point->y) / _lineHeight + screenLine;

		if (*line < lastLine) {
			if (x > 0) {
				const char *text = _buffer.getLineFromEnd(*line);

				if (*text) {
					Point size;

					_font->measureText(&size, column, x, text, -1);

					if (*column < (int32)strlen(text)) {
						int32 half = _font->getCharWidth(text[*column]) / 2;

						if (x - size.x > half)
							(*column)++;
					}
				}
			}
		} else {
			*line = lastLine - 1;
		}
	} else {
		*line = screenLine;
		*column = 0x7FFFFFFF;
	}
}

int ConsoleDisplay::simulateMouseMove() {
	Point position;
	Point delta(0, 0);

	GMouse::instance();
	int buttons = g_engine->getButtonAndModifierState(0);

	g_engine->getMousePosition(&position);
	return onMouseMoveWithButtons(&position, &delta, buttons);
}

void ConsoleDisplay::getTextOrigin(Point *origin, Rect *rect, Point *offset) {
	*rect = _rect;
	origin->x = rect->left + _leftMargin;
	origin->y = rect->bottom - _lineHeight - _borderWidth;

	if (offset) {
		offset->x = 0;
		offset->y = 0;

		if (_font->getLineExtra() > 0)
			offset->y = 1;
	}
}

int ConsoleDisplay::onKeyDown(int key, int modifiers) {
	int state = g_engine->getButtonAndModifierState(0) & 0x38;
	int virtualKey = UITranslator::keyCodeToVirtualKey(key);

	if (state != 16) {
		if (state != 48)
			return 0;

		if (virtualKey == 'C') {
			if (!_sel.hasSelection()) {
				copyVisibleText();
				return 1;
			}
		} else {
			if (virtualKey != 'X')
				return 0;

			if (!_sel.hasSelection()) {
				copyVisibleText();
				clear();
				return 1;
			}
		}

		copySelection();
		return 1;
	}

	switch (virtualKey) {
	case 33:
		scroll(getVisibleLineCount(0));
		break;

	case 34:
		scroll(-getVisibleLineCount(0));
		break;

	case 35:
		setScreenLine(0);
		break;

	case 36:
		setScreenLine(_buffer.getLineCount());
		break;

	case 38:
		scroll(1);
		break;

	case 40:
		scroll(-1);
		break;

	default:
		return 0;
	}

	return 1;
}

void ConsoleDisplay::onEnable(int value) {
	_isActive = true;
}

void ConsoleDisplay::onDisable(int value) {
	_isActive = false;
	g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);
}

int ConsoleDisplay::onLeftClick(const Point *point, int buttons) {
	ConsoleSelection empty;

	setSelection(&empty, true);
	return 1;
}

int ConsoleDisplay::onDragBegin(const Point *point, const Point *delta, int buttons) {
	int32 line;
	int32 column;

	setCursor(_editCursor);
	g_engine->getApp()->getInterfaceMgr()->setMouseCapture(this);
	pointToPosition(delta, &line, &column);

	ConsoleSelection selection(line, column, line, column);

	setSelection(&selection, true);
	return 1;
}

int ConsoleDisplay::onDrag(const Point *point, const Point *delta, int buttons) {
	if (g_engine->getApp()->getInterfaceMgr()->_mouseCaptured == this) {
		int32 line;
		int32 column;

		pointToPosition(point, &line, &column);

		ConsoleSelection selection(_sel.start.line, _sel.start.column, line, column);

		setSelection(&selection, true);
	}

	return 1;
}

int ConsoleDisplay::onDragEnd(const Point *point, int buttons) {
	g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);
	return 1;
}

void ConsoleDisplay::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	RectList clipped;

	if (!clip->clip(&_rect, &clipped))
		return;

	ConsoleSelection selection;

	if (_sel.hasSelection()) {
		selection = _sel;
		selection.normalize();
	}

	Point origin;
	Point offset;
	Rect textRect;

	getTextOrigin(&origin, &textRect, &offset);

	int32 visibleCount = getVisibleLineCount(_screenLine);
	int32 lastLine = _screenLine + visibleCount;
	Rect boundRect(textRect.left + _borderWidth, 0, textRect.right - _borderWidth, 0);

	for (uint32 i = 0; i < clipped.getCount(); i++) {
		Rect clipRect = clipped.getRect(i);
		int32 x = origin.x;
		int32 y = origin.y;
		int32 index = _screenLine;

		while (index < lastLine) {
			if (_lineHeight + y <= clipRect.top)
				break;

			if (y - offset.y <= clipRect.bottom) {
				const char *text = _buffer.getLineFromEnd(index);
				char flag = text[-1];

				if (flag == '2' || flag == '3') {
					boundRect.top = _lineHeight / 2 + y - 1;
					boundRect.bottom = boundRect.top + 1;
				}

				Rect lineRect;

				if ((!flag || *text) && selection.getLineRect(&lineRect, index, _font, text, -1)) {
					lineRect.top += y - offset.y;
					lineRect.bottom += y - offset.y;
					lineRect.left += x - offset.x;
					lineRect.right += x - offset.x;

					if (!lineRect.intersect(&clipRect, &lineRect))
						lineRect = Rect(0, 0, 0, 0);

					if (lineRect.left < lineRect.right && lineRect.top < lineRect.bottom)
						g_engine->fillSpriteRectFactor(surface, _selColor, &lineRect, _selOpacity);
				}

				if (!flag || flag == '3') {
					if (*text) {
						Point position(x, y);

						_font->drawString(surface, &position, 4, text, -1, &clipRect, nullptr);

						if (flag == '3') {
							Point size;

							_font->measureString(&size, text, -1);

							Rect ruler = boundRect;

							ruler.left = boundRect.left + 2 * _borderWidth + size.x;

							if (!lineRect.intersect(&clipRect, &ruler))
								lineRect = Rect(0, 0, 0, 0);

							if (lineRect.left < lineRect.right && lineRect.top < lineRect.bottom)
								g_engine->drawFilledRect(surface, _boundColor, _boundColor, &lineRect);
						}
					}
				}

				if (flag == '2' || (flag == '3' && !*text)) {
					if (lineRect.intersect(&clipRect, &boundRect))
						g_engine->drawFilledRect(surface, _boundColor, _boundColor, &lineRect);
				}
			}

			index++;
			y -= _lineHeight;
		}
	}
}

void ConsoleDisplay::onRectChanged(const Rect *oldRect, const Rect *newRect) {
	g_engine->getApp()->getInterfaceMgr()->releaseMouseCaptureIf(this);
}

} // End of namespace Gk3
