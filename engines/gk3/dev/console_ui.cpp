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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config.h"
#include "gk3/dev/console_ui.h"
#include "gk3/dev/debug_mgr.h"
#include "gk3/dev/report_system.h"
#include "gk3/game/generics.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/host/mouse.h"
#include "gk3/interface/app.h"
#include "gk3/interface/cursors.h"
#include "gk3/interface/hook_controls.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/layers.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_db.h"
#include "gk3/sheep/sheep_engine.h"
#include "gk3/sheep/sys_exports.h"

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

ConsoleBuffer::ConsoleBuffer() : _cells(nullptr), _columnCount(0), _ringSize(0), _head(0), _tail(0) {
	ClassInfo::registerObject("ConsoleBuffer", this);
}

ConsoleBuffer::ConsoleBuffer(int dynamicCtor) : _cells(nullptr), _columnCount(0), _ringSize(0), _head(0), _tail(0) {
	ClassInfo::registerObject("ConsoleBuffer", this);
}

ConsoleBuffer::~ConsoleBuffer() {
	ClassInfo::unregisterObject("ConsoleBuffer", this);

	delete[] _cells;
}

ClassInfo *ConsoleBuffer::initClassInfo() {
	return new ClassInfo("ConsoleBuffer", 1, 24, 500, reinterpret_cast<CreateInstanceFunction>(&ConsoleBuffer::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConsoleBuffer::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ConsoleBuffer::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConsoleBuffer", kInstanceKindHeap);
}

void ConsoleBuffer::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

ConsoleDisplay::ConsoleDisplay(const Rect *rect) : Control(rect), _font(nullptr), _editCursor(nullptr), _selectionCursor(nullptr), _borderWidth(0), _selColor(0), _selOpacity(0.0f), _boundColor(0), _screenLine(0), _leftMargin(0), _lineHeight(0) {
	ClassInfo::registerObject("ConsoleDisplay", this);

	init(rect);
}

ConsoleDisplay::ConsoleDisplay(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _editCursor(nullptr), _selectionCursor(nullptr), _borderWidth(0), _selColor(0), _selOpacity(0.0f), _buffer(dynamicCtor), _boundColor(0), _screenLine(0), _leftMargin(0), _lineHeight(0) {
	ClassInfo::registerObject("ConsoleDisplay", this);
}

ConsoleDisplay::~ConsoleDisplay() {
	ClassInfo::unregisterObject("ConsoleDisplay", this);
}

ClassInfo *ConsoleDisplay::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("ConsoleDisplay", 2, 124, 500, reinterpret_cast<CreateInstanceFunction>(&ConsoleDisplay::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConsoleDisplay::serializeFieldsCallback), nullptr, 1, parents);
}

void *ConsoleDisplay::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConsoleDisplay", kInstanceKindHeap);
}

void ConsoleDisplay::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

ConsoleCommand::ConsoleCommand(int32 x, int32 width) : SingleLineEditBox(), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	ClassInfo::registerObject("ConsoleCommand", this);

	init(x, width);
}

ConsoleCommand::ConsoleCommand(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _commandBorderWidth(0), _maxHistory(0), _historyIndex(0) {
	ClassInfo::registerObject("ConsoleCommand", this);
}

ConsoleCommand::~ConsoleCommand() {
	ClassInfo::unregisterObject("ConsoleCommand", this);
}

ClassInfo *ConsoleCommand::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox"};

	return new ClassInfo("ConsoleCommand", 2, 212, 501, reinterpret_cast<CreateInstanceFunction>(&ConsoleCommand::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConsoleCommand::serializeFieldsCallback), nullptr, 1, parents);
}

void *ConsoleCommand::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConsoleCommand", kInstanceKindHeap);
}

void ConsoleCommand::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

ConsoleCommand *ConsoleCommand::createInstance() {
	return new ConsoleCommand(0);
}

void ConsoleCommand::serializeFieldsCallback(ConsoleCommand *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConsoleCommand::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;

	Persist::persistValue(persist, "mBorderWidth", &_commandBorderWidth, &defaultZero);
	Persist::persistInt(persist, "mMaxHistory", &_maxHistory, &defaultZero);
	persistAliases(persist, "mAliases", kScopePrefix);
	persistTemplates(persist, "mTemplates", kScopeMember);
	persistHistory(persist, "mHistory", kScopeMember);
	Persist::persistValue(persist, "mHistoryIndex", &_historyIndex, &defaultZero);

	if (!persist->isSaving())
		clear();
}

bool ConsoleCommand::persistAliases(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultZero = 0;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = (int32)_aliases.size();
		int32 index = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		for (AliasMap::iterator it = _aliases.begin(); it != _aliases.end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			if (!Persist::persistStringFlagged(persist, valueName.c_str(), &it->second))
				result = false;

			index++;
		}
	} else {
		int32 count = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		_aliases.clear();

		Common::String key;
		Common::String value;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			if (!Persist::persistStringFlagged(persist, valueName.c_str(), &value))
				result = false;

			_aliases[key] = value;
		}
	}

	return result;
}

bool ConsoleCommand::persistTemplates(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	const int32 defaultZero = 0;
	const bool defaultFalse = false;
	Common::String countKey = scope.getName() + "-count";

	if (persist->isSaving()) {
		int32 count = (int32)_templates.size();
		int32 index = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		for (TemplateMap::iterator it = _templates.begin(); it != _templates.end(); ++it) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String key = it->first;
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			persist->beginObject(valueName.c_str());

			if (!Persist::persistString(persist, "first", &it->second.text))
				result = false;

			if (!Persist::persistBool(persist, "second", &it->second.removeName, &defaultFalse))
				result = false;

			persist->endObject();
			index++;
		}
	} else {
		int32 count = 0;

		if (!Persist::persistInt(persist, countKey.c_str(), &count, &defaultZero))
			result = false;

		_templates.clear();

		Common::String key;
		ConsoleTemplate entry;

		entry.removeName = false;

		for (int32 index = 0; index < count; index++) {
			Common::String base = scope.getName() + Gk3Engine::toString(index);
			Common::String keyName = base + "-key";
			Common::String valueName = base + "-value";

			if (!Persist::persistString(persist, keyName.c_str(), &key))
				result = false;

			persist->beginObject(valueName.c_str());

			if (!Persist::persistString(persist, "first", &entry.text))
				result = false;

			if (!Persist::persistBool(persist, "second", &entry.removeName, &defaultFalse))
				result = false;

			persist->endObject();
			_templates[key] = entry;
		}
	}

	return result;
}

bool ConsoleCommand::persistHistory(Persist *persist, const char *name, int32 kind) {
	bool result = true;
	PersistScope scope(persist, name, kind);
	int32 count = (int32)_history.size();
	Common::String countKey = scope.getName() + "-count";

	if (!Persist::persistInt(persist, countKey.c_str(), &count, &count))
		result = false;

	if (count < 0) {
		warning("ConsoleCommand::persistHistory(): negative count %d", count);
		count = 0;
	}

	_history.resize(count);

	for (int32 index = 0; index < count; index++) {
		Common::String key = scope.getName() + Gk3Engine::toString(index);

		if (!Persist::persistString(persist, key.c_str(), &_history[index]))
			result = false;
	}

	return result;
}

void ConsoleCommand::init(int32 x, int32 width) {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Console");

	Common::String fontName = config->ConfigFile::getString("Command Font", "f_console_command");
	uint32 caretColor = config->getColor("Command Caret Color", 0xFFC8C8);

	_commandBorderWidth = config->getInt("Command Border", 2);
	_maxHistory = config->getInt("Command Max History", 40);
	_historyIndex = -1;

	Font *font = g_engine->getFontMgr()->getFont(fontName.c_str());

	setFont(font);
	setCaretColor(caretColor);

	int32 lineBox = font->getLineExtra() + font->getLineHeight();
	Rect rect(_commandBorderWidth + x, -(lineBox + _commandBorderWidth), width - 2 * _commandBorderWidth + _commandBorderWidth + x, -_commandBorderWidth);

	setRect(&rect);
	addAlias("?", "HelpConsole()");
	addAlias("help", "HelpConsole()");
}

void ConsoleCommand::getOuterRect(Rect *rect) const {
	*rect = _rect;
	rect->left -= _commandBorderWidth;
	rect->right += _commandBorderWidth;
	rect->top -= _commandBorderWidth;
	rect->bottom += _commandBorderWidth;
}

void ConsoleCommand::setHistoryIndex(int32 index) {
	int32 size = (int32)_history.size();

	if (size > 0) {
		int32 last = size - 1;
		int32 clamped = index;

		if (index >= 0) {
			if (index > last)
				clamped = last;
		} else {
			clamped = 0;
		}

		if (_historyIndex != clamped) {
			_historyIndex = clamped;

			const Common::String &entry = _history[clamped];

			setText(entry.c_str());
			setScrollPos(0);
			setCaretPos((int32)entry.size());
		}
	}
}

void ConsoleCommand::clear() {
	setText("");
	_historyIndex = -1;
}

bool ConsoleCommand::addAlias(const char *name, const char *command) {
	bool result = false;

	if (!*command) {
		removeAlias(name);
	} else if (g_engine->getApp()->getSheepEngine()->checkCommandSyntax(command)) {
		_aliases[name] = command;
		result = true;
	}

	return result;
}

void ConsoleCommand::removeAlias(const char *name) {
	AliasMap::iterator found = _aliases.find(name);

	if (found != _aliases.end())
		_aliases.erase(found);
}

void ConsoleCommand::addTemplate(const char *name, const char *text, bool removeName) {
	if (*text) {
		StringTokenizer tokenizer("|", name, false);
		Common::String token;

		while (tokenizer.getToken(&token, true)) {
			if (!token.empty()) {
				ConsoleTemplate entry;

				entry.text = text;
				entry.removeName = removeName;
				_templates[token] = entry;
			}
		}
	} else {
		removeTemplate(name);
	}
}

void ConsoleCommand::removeTemplate(const char *name) {
	StringTokenizer tokenizer("|", name, false);
	Common::String token;

	while (tokenizer.getToken(&token, true)) {
		if (!token.empty()) {
			TemplateMap::iterator found = _templates.find(token);

			if (found != _templates.end())
				_templates.erase(found);
		}
	}
}

void ConsoleCommand::insertText(const char *text) {
	const char *marker = strchr(text, '&');

	if (marker) {
		uint32 position = (uint32)(marker - text);
		Common::String copy = text;

		insertText(copy.substr(0, position).c_str());

		const char *rest = copy.c_str() + position + 1;

		if (*rest)
			SingleLineEditBox::insertText(_caretPos, rest);
	} else {
		int32 position = _caretPos;
		uint32 inserted = SingleLineEditBox::insertText(position, text);

		setCaretPos(position + (int32)inserted);
	}
}

int ConsoleCommand::onKeyDown(int key, int modifiers) {
	int handled = 0;
	int virtualKey = UITranslator::keyCodeToVirtualKey(key);

	if ((g_engine->getButtonAndModifierState(0) & 0x38) == 0) {
		handled = 1;

		switch (virtualKey) {
		case 13:
			execute();
			clearModified();
			break;

		case 27:
			clear();
			clearModified();
			break;

		case 38:
			setHistoryIndex(_historyIndex + 1);
			clearModified();
			break;

		case 40:
			setHistoryIndex(_historyIndex - 1);
			clearModified();
			break;

		default:
			handled = 0;
			break;
		}
	}

	bool wasModified = _modified;

	if (!handled)
		handled = SingleLineEditBox::onKeyDown(key, modifiers);

	if (!wasModified && _modified)
		_historyIndex = -1;

	return handled;
}

int ConsoleCommand::onChar(int key, int modifiers) {
	bool wasModified = _modified;
	bool expanded = false;
	int result = 1;

	if (key == 32 && (g_engine->getButtonAndModifierState(0) & 8) == 0)
		expanded = expandWord();

	if (!expanded)
		result = SingleLineEditBox::onChar(key, modifiers);

	if (!wasModified && _modified)
		_historyIndex = -1;

	return result;
}

int ConsoleCommand::onLeftClick(const Point *point, int buttons) {
	return 1;
}

int ConsoleCommand::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDragBegin(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDrag(const Point *point, const Point *delta, int buttons) {
	return 1;
}

int ConsoleCommand::onDragEnd(const Point *point, int buttons) {
	return 1;
}

void ConsoleCommand::execute() {
	Common::String line = _text;

	line.trim();

	if (!line.empty()) {
		Gk3Engine::report(__FILE__, __LINE__, 13, 0, "console command: '%s'\n", line.c_str());

		Common::String command = line;
		AliasMap::iterator alias = _aliases.find(line);

		if (alias != _aliases.end())
			command = alias->second;

		if (!g_engine->getApp()->getGenerics()->warp(nullptr, line.c_str(), true, 1))
			command.clear();

		if (!command.empty()) {
			SheepEngine *sheepEngine = g_engine->getApp()->getSheepEngine();
			bool printErrors = sheepEngine->getPrintErrors();

			sheepEngine->setPrintErrors(false);
			sheepEngine->runCommand("Console", command.c_str(), nullptr, g_engine->getInterfaceMgr()->getGlobalLayer());
			sheepEngine->setPrintErrors(printErrors);
		}

		if (_historyIndex == -1) {
			if (_history.empty() || !Gk3Engine::stringsEqual(_history[0].c_str(), line.c_str(), Gk3Engine::kNoStringLimit)) {
				_history.insert_at(0, line);

				while ((int32)_history.size() > _maxHistory)
					_history.remove_at(_history.size() - 1);
			}
		} else if (_historyIndex != 0) {
			_history.remove_at(_historyIndex);
			_history.insert_at(0, line);
		}

		clear();
	} else {
		g_engine->getApp()->getDebugMgr()->printToConsole("----------------------------------------\n");
	}
}

bool ConsoleCommand::getWordBeforeCursor(Common::String *word) {
	word->clear();

	bool found = false;
	Common::String text = _text;
	int32 caret = _caretPos;

	if ((int32)text.size() <= caret || Common::isSpace(text[caret])) {
		int32 i = caret - 1;

		for (; i >= 0; i--) {
			char character = text[i];

			if (!Common::isAlnum(character) && character != '_' && character != '?')
				break;
		}

		int32 start = i + 1;

		if (start >= 0 && start < caret)
			*word = text.substr(start, caret - start);

		if (!word->empty())
			found = true;
	}

	return found;
}

bool ConsoleCommand::expandWord() {
	bool expanded = false;
	Common::String word;

	if (getWordBeforeCursor(&word)) {
		Common::String name = word;
		bool showHelp = false;

		if (name[name.size() - 1] == '?') {
			showHelp = true;
			name.deleteLastChar();
		}

		SysExports *sysExports = g_engine->getApp()->getSheepEngine()->getSysExports();
		TemplateMap::iterator found = _templates.find(name);
		const SysExport *command = nullptr;

		if (found == _templates.end()) {
			command = sysExports->findExport(name.c_str(), name.size());

			if (command) {
				int32 position = _caretPos - (int32)word.size();

				setCaretPos(position);
				deleteText(position, (int32)word.size());

				uint32 inserted = SingleLineEditBox::insertText(position, command->name);

				setCaretPos(position + (int32)inserted);
			}
		} else {
			if (found->second.removeName) {
				int32 position = _caretPos - (int32)word.size();

				setCaretPos(position);
				deleteText(position, (int32)word.size());
			}

			command = sysExports->findExport(found->second.text.c_str(), found->second.text.size());

			if (command) {
				int32 position = _caretPos;

				setScrollPos(0);

				uint32 inserted = SingleLineEditBox::insertText(position, command->name);

				setCaretPos(position + (int32)inserted);
			} else {
				insertText(found->second.text.c_str());
				expanded = true;
			}
		}

		if (command) {
			if (showHelp)
				Gk3Engine::report(__FILE__, __LINE__, 13, 0, "-----\n[%s]: %s\n", command->name, command->help);

			if (g_engine->getDebugManagerFlag(2)) {
				if (showHelp)
					Gk3Engine::reportRaw(__FILE__, __LINE__, 13, 0, "-----\n", -1);

				Gk3Engine::report(__FILE__, __LINE__, 13, 0, "%s\n", command->signatureText);
			}

			Common::String arguments = "(";
			bool first = true;

			for (int32 i = 0; i < command->paramCount; i++) {
				int32 type = command->paramTypes[i];

				if (!first)
					arguments += ", ";

				if (type == 1) {
					arguments += "1";

					if (first)
						arguments += "&";
				} else if (type == 2) {
					arguments += "1.0";

					if (first)
						arguments += "&";
				} else if (type == 3) {
					if (first)
						arguments += "\"&\"";
					else
						arguments += "\"\"";
				}

				if (first)
					first = false;
			}

			arguments += ")";
			insertText(arguments.c_str());
			expanded = true;
		}
	}

	return expanded;
}

Console::Console() : ParentControl(), _visibleLines(0), _maxVisibleLines(0), _animationSpeed(0), _display(nullptr), _command(nullptr), _backgroundSprite(0), _background(nullptr) {
	ClassInfo::registerObject("Console", this);

	rebuild();
}

Console::Console(int dynamicCtor) : ParentControl(dynamicCtor), _visibleLines(0), _maxVisibleLines(0), _animationSpeed(0), _display(nullptr), _command(nullptr), _backgroundSprite(0), _background(nullptr) {
	ClassInfo::registerObject("Console", this);
}

Console::~Console() {
	ClassInfo::unregisterObject("Console", this);

	g_engine->releaseSpriteRef(_backgroundSprite);
	delete _display;
	delete _command;
	delete _background;
}

ClassInfo *Console::initClassInfo() {
	static const char *const parents[] = {"ParentControl"};

	return new ClassInfo("Console", 2, 228, 500, reinterpret_cast<CreateInstanceFunction>(&Console::createInstance), reinterpret_cast<PersistCallbackFunction>(&Console::serializeFieldsCallback), nullptr, 1, parents);
}

void *Console::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "Console", kInstanceKindHeap);
}

void Console::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

Console *Console::createInstance() {
	return new Console(0);
}

void Console::serializeFieldsCallback(Console *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void Console::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const int defaultSpriteHandle = 0;

	Persist::persistValue(persist, "mVisibleLines", &_visibleLines, &defaultZero);
	Persist::persistValue(persist, "mMaxVisibleLines", &_maxVisibleLines, &defaultZero);
	Persist::persistValue(persist, "mAnimationSpeed", &_animationSpeed, &defaultZero);
	persist->persistInstanceReference("mDisplay", (void **)&_display, ClassInfo::findByName("ConsoleDisplay"));
	persist->persistInstanceReference("mCommand", (void **)&_command, ClassInfo::findByName("ConsoleCommand"));
	persist->persistSpriteHandle("mBackgroundSprite", &_backgroundSprite, &defaultSpriteHandle);
	persist->persistInstanceReference("mBackground", (void **)&_background, ClassInfo::findByName("BackgroundControl"));
}

void Console::rebuild() {
	StaticConfig *config = g_engine->getApp()->getStaticConfig();

	config->setSection("Console");

	int32 xOffset = config->getInt("Console X Offset", 0);
	int32 width = config->getInt("Console Width", 100);
	Common::String backgroundName = config->ConfigFile::getString("Console Background", "snaky");
	bool transparent = config->ConfigFile::getBool("Console Transparent", false);
	int32 initialLines = config->getInt("Console Initial Lines", 7);
	int32 animationSpeed = config->getInt("Console Anim Speed", 200);
	int32 screenWidth = g_engine->getScreenWidth();
	int32 commandX = xOffset * screenWidth / 100;
	int32 commandWidth = width * screenWidth / 100;
	ReportStream *stream = g_engine->getApp()->getReportMgr()->getStream(4);
	bool hadConsoleOutput = (stream->getOutput() & ReportStream::kOutputConsole) == ReportStream::kOutputConsole;

	stream->setOutput(stream->getOutput() & ~(uint32)ReportStream::kOutputConsole);

	if (_command) {
		_command->init(commandX, commandWidth);
	} else {
		_command = new ConsoleCommand(commandX, commandWidth);
		addChildLast(_command, true);
		_command->setVisible(true);
	}

	Rect commandRect;

	_command->getOuterRect(&commandRect);

	Rect displayRect(commandRect.left, -g_engine->getScreenHeight(), commandRect.right, commandRect.top);

	if (_display) {
		_display->init(&displayRect);
	} else {
		_display = new ConsoleDisplay(&displayRect);
		addChildLast(_display, true);
	}

	Rect consoleRect(displayRect.left, displayRect.top, displayRect.right, commandRect.bottom);

	setRect(&consoleRect);
	setCursor(g_engine->getApp()->getCursorMgr()->getSpec(nullptr, 1));
	setToolTipText("");

	if (_background) {
		g_engine->releaseSpriteRef(_backgroundSprite);
		removeChild(_background);
		delete _background;
	}

	if (!backgroundName.empty()) {
		_backgroundSprite = g_engine->getSprite(backgroundName.c_str(), 0, 0);
		g_engine->addSpriteRef(_backgroundSprite);
		_background = new BackgroundControl(&consoleRect);

		Point offset(0, consoleRect.bottom - consoleRect.top);

		_background->setBackground(_backgroundSprite, &offset, 0, 0x7FFFFFFF, -2147483647);
		addChildLast(_background, true);

		if (!transparent)
			_background->setVisible(true);
	} else {
		_background = nullptr;
	}

	_animationSpeed = animationSpeed;
	_maxVisibleLines = _display->getLinesForHeight(commandRect.top + consoleRect.bottom - consoleRect.top - commandRect.bottom);
	_visibleLines = 0;
	setVisibleLines(initialLines);

	if (hadConsoleOutput) {
		stream = g_engine->getApp()->getReportMgr()->getStream(4);
		stream->setOutput(stream->getOutput() | ReportStream::kOutputConsole);
	}
}

void Console::show(bool visible, int arg) {
	Layer *globalLayer = g_engine->getInterfaceMgr()->getGlobalLayer();

	if (visible)
		globalLayer->addChildAfter(g_engine->getApp()->getDebugMgr(), this, true);

	setVisible(visible);

	if (!visible) {
		globalLayer->removeChild(this);
		disable();
	}
}

void Console::hide(int arg) {
	show(false, arg);
}

void Console::setTransparent(bool transparent) {
	if (_background) {
		bool visible = !transparent;

		if (_background->isVisible() != visible)
			_background->setVisible(visible);
	}
}

int Console::print(const char *text) {
	return _display->addText(text);
}

void Console::setVisibleLines(int32 lines) {
	int32 clamped = lines;

	if (lines >= 1) {
		if (lines > _maxVisibleLines)
			clamped = _maxVisibleLines;
	} else {
		clamped = 1;
	}

	if (_visibleLines != clamped) {
		Point position(_rect.left, _rect.top);

		_visibleLines = clamped;
		position.y += getHeightForLines(clamped) - _rect.bottom;
		moveTo(&position);
	}
}

void Console::removeVisibleLines(int32 lines) {
	setVisibleLines(_visibleLines - lines);
}

int32 Console::getHeightForLines(int32 lines) const {
	int32 commandHeight = _command->getRect().bottom - _command->getRect().top;

	return commandHeight + _display->getHeightForLines(lines);
}

void Console::setVisible(bool visible) {
	Control::setVisible(visible);
	_display->setVisible(visible);
}

void Console::onScreenSizeChanged(const Point *size, const Rect *designRect, const Rect *screenRect) {
	rebuild();
}

int Console::onKeyDown(int key, int modifiers) {
	int handled = forwardKeyEvent(key, modifiers, &EventHandler::onKeyDown);

	if (!handled && (g_engine->getButtonAndModifierState(0) & 0x38) == 0x20) {
		handled = 1;

		switch (UITranslator::keyCodeToVirtualKey(key)) {
		case 33:
			removeVisibleLines(10);
			break;

		case 34:
			removeVisibleLines(-10);
			break;

		case 35:
			setVisibleLines(_maxVisibleLines);
			break;

		case 36:
			setVisibleLines(0);
			break;

		case 38:
			removeVisibleLines(1);
			break;

		case 40:
			removeVisibleLines(-1);
			break;

		default:
			return 0;
		}
	}

	return handled;
}

int Console::pollKeys() {
	forwardPollKeys(&EventHandler::pollKeys);
	return 1;
}

int Console::onLeftDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftDown);
	return 1;
}

int Console::onMiddleDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleDown);
	return 1;
}

int Console::onRightDown(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightDown);
	return 1;
}

int Console::onMouseMove(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMouseMove);
	return 1;
}

int Console::onLeftUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onLeftUp);
	return 1;
}

int Console::onMiddleUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onMiddleUp);
	return 1;
}

int Console::onRightUp(const Point *point) {
	forwardPointEvent(point, &EventHandler::onRightUp);
	return 1;
}

int Console::onLeftClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onLeftClick);
	return 1;
}

int Console::onRightClick(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onRightClick);
	return 1;
}

int Console::onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onMouseMoveWithButtons);
	return 1;
}

int Console::onDragBegin(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDragBegin);
	return 1;
}

int Console::onDrag(const Point *point, const Point *delta, int buttons) {
	forwardPointDeltaButtonsEvent(point, delta, buttons, &EventHandler::onDrag);
	return 1;
}

int Console::onDragEnd(const Point *point, int buttons) {
	forwardPointButtonsEvent(point, buttons, &EventHandler::onDragEnd);
	return 1;
}

void Console::insertTextAtCaret(const char *text) {
	_command->insertText(_command->getCaretPos(), text);
}

} // End of namespace Gk3
