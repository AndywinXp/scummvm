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

#include "common/system.h"
#include "common/textconsole.h"
#include "common/ustr.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/interface_mgr.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int32 kCaretBlinkTime = 530;

SingleLineEditBox::SingleLineEditBox(const Rect *rect) : Control(rect), _font(nullptr), _autoScroll(false), _limits(0), _maxChars(0), _caretSize(0, 0), _borderWidth(0), _caretColor(0), _caretDelay(0), _scrollPos(0), _caretPos(0), _caretX(0), _caretVisible(false), _caretNextTime(0), _modified(false) {
	ClassInfo::registerObject("SingleLineEditBox", this);
	g_engine->registerEditBox(this);

	init();
}

SingleLineEditBox::SingleLineEditBox() : Control(), _font(nullptr), _autoScroll(false), _limits(0), _maxChars(0), _caretSize(0, 0), _borderWidth(0), _caretColor(0), _caretDelay(0), _scrollPos(0), _caretPos(0), _caretX(0), _caretVisible(false), _caretNextTime(0), _modified(false) {
	ClassInfo::registerObject("SingleLineEditBox", this);
	g_engine->registerEditBox(this);

	init();
}

SingleLineEditBox::SingleLineEditBox(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _autoScroll(false), _limits(0), _maxChars(0), _caretSize(0, 0), _borderWidth(0), _caretColor(0), _caretDelay(0), _scrollPos(0), _caretPos(0), _caretX(0), _caretVisible(false), _caretNextTime(0), _modified(false) {
	ClassInfo::registerObject("SingleLineEditBox", this);
	g_engine->registerEditBox(this);
}

SingleLineEditBox::~SingleLineEditBox() {
	ClassInfo::unregisterObject("SingleLineEditBox", this);

	if (g_engine)
		g_engine->unregisterEditBox(this);
}

ClassInfo *SingleLineEditBox::initClassInfo() {
	static const char *const parents[] = {"Control"};

	return new ClassInfo("SingleLineEditBox", 2, 120, 500, reinterpret_cast<CreateInstanceFunction>(&SingleLineEditBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&SingleLineEditBox::serializeFieldsCallback), nullptr, 1, parents);
}

void *SingleLineEditBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "SingleLineEditBox", kInstanceKindHeap);
}

void SingleLineEditBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

SingleLineEditBox *SingleLineEditBox::createInstance() {
	return new SingleLineEditBox(0);
}

void SingleLineEditBox::serializeFieldsCallback(SingleLineEditBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SingleLineEditBox::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const uint32 defaultZeroUnsigned = 0;
	const bool defaultFalse = false;

	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistBool(persist, "mAutoScroll", &_autoScroll);
	Persist::persistValue(persist, "mLimits", &_limits);
	Persist::persistValue(persist, "mMaxChars", &_maxChars);
	Persist::persistPointWithDefault(persist, "mCaretSize", &_caretSize.x);
	Persist::persistValue(persist, "mBorderWidth", &_borderWidth);
	Persist::persistHexValue(persist, "mCaretColor", &_caretColor, &defaultZeroUnsigned);
	Persist::persistValue(persist, "mCaretDelay", &_caretDelay, &defaultZero);
	Persist::persistString(persist, "mText", &_text);
	Persist::persistValue(persist, "mScrollPos", &_scrollPos, &defaultZero);
	Persist::persistValue(persist, "mCaretPos", &_caretPos, &defaultZero);
	Persist::persistValue(persist, "mCaretX", &_caretX, &defaultZero);
	Persist::persistBool(persist, "mCaretVisible", &_caretVisible, &defaultFalse);
	Persist::persistValue(persist, "mCaretNextTime", &_caretNextTime, &defaultZeroUnsigned);
	Persist::persistBool(persist, "mModified", &_modified, &defaultFalse);
}

void SingleLineEditBox::init() {
	_font = g_engine->getFontMgr()->getFont(nullptr);
	_autoScroll = true;
	_limits = 0;
	_maxChars = 0;
	_caretSize.x = 0;
	_caretSize.y = 0;
	_borderWidth = 0;
	_caretColor = 0;
	_caretDelay = kCaretBlinkTime;
	_scrollPos = 0;
	_caretPos = 0;
	_caretX = 0;
	_caretVisible = true;
	_caretNextTime = 0;
	_modified = false;
	updateMetrics();
}

void SingleLineEditBox::clear() {
	setText("");
}

void SingleLineEditBox::setModified(bool modified) {
	_modified = modified;
}

void SingleLineEditBox::clearModified() {
	setModified(false);
}

void SingleLineEditBox::onReturnKey() {
}

void SingleLineEditBox::setFont(Font *font) {
	if (_font != font) {
		_font = font;
		updateMetrics();
	}
}

void SingleLineEditBox::setAutoScroll(bool autoScroll) {
	if (_autoScroll != autoScroll) {
		_autoScroll = autoScroll;

		if (autoScroll)
			ensureCaretVisible();
	}
}

void SingleLineEditBox::limitToChars(int maxChars) {
	if (_limits != 1) {
		_limits = 1;
		_maxChars = maxChars;
		trimToLength(maxChars);
	}
}

void SingleLineEditBox::limitToWidth() {
	if (_limits != 2) {
		_maxChars = 0;
		_limits = 2;
		trimToWidth();
	}
}

void SingleLineEditBox::setCaretDelay(uint32 delay) {
	_caretDelay = (int32)delay;
}

void SingleLineEditBox::setCaretColor(uint32 color) {
	if (_caretColor != color) {
		_caretColor = color;
		invalidateCaret(false);
	}
}

void SingleLineEditBox::setText(const char *text) {
	if (Gk3Engine::stringsDiffer(_text.c_str(), text, Gk3Engine::kNoStringLimit)) {
		setModified(true);
		_text = text;
		sanitizeText(0, _text.size());

		if (_limits == 1)
			trimToLength(_maxChars);
		else if (_limits == 2)
			trimToWidth();

		clampPositions();
		invalidate();
	}

	resetCaretBlink();
}

uint32 SingleLineEditBox::insertText(int pos, const char *text) {
	if (!text || !*text)
		return 0;

	int32 position = pos;
	int32 length = _text.size();

	if (position >= 0) {
		if (position > length)
			position = length;
	} else {
		position = 0;
	}

	int32 count = strlen(text);

	if (_limits == 1) {
		int32 room = _maxChars - length;
		if (room < count)
			count = room;
	} else if (_limits == 2) {
		int32 available = _rect.right - 2 * _borderWidth - _rect.left;
		Point size;

		if (length) {
			_font->measureText(&size, &count, available, _text.c_str(), -1);
			available -= size.x;
		}

		_font->measureText(&size, &count, available, text, -1);
	}

	if (count > 0) {
		Common::String chunk(text, count);

		_text.insertString(chunk, position);
		sanitizeText(position, count);
		invalidate();
		setModified(true);
		resetCaretBlink();
	}

	return count;
}

void SingleLineEditBox::deleteText(int pos, int count) {
	int32 position = pos;
	int32 length = _text.size();

	if (position >= 0) {
		if (position > length)
			position = length;
	} else {
		position = 0;
	}

	int32 amount = count;
	int32 remaining = length - position;

	if (count >= 0) {
		if (count > remaining)
			amount = remaining;

		if (amount > 0) {
			_text.erase(position, amount);
			invalidate();
			setModified(true);
			updateCaretX();
			resetCaretBlink();
		}
	}
}

void SingleLineEditBox::ensureCaretVisible() {
	if (!isCaretInView()) {
		int32 scroll;

		if (_caretPos >= _scrollPos) {
			int32 end = _caretPos + 5;
			int32 length = _text.size();
			if (end <= length)
				length = end;

			Common::String reversed(_text.c_str(), length);

			for (int32 i = 0; i < length / 2; i++) {
				char first = reversed[i];

				reversed.setChar(reversed[length - 1 - i], i);
				reversed.setChar(first, length - 1 - i);
			}

			uint32 fitting = getFittingLength(reversed.c_str(), Gk3Engine::kNoStringLimit);

			scroll = length - (int32)fitting + 5;
		} else {
			scroll = _caretPos - 5;
		}

		setScrollPos(scroll);
	}
}

void SingleLineEditBox::setScrollPos(int pos) {
	int32 position = pos;
	int32 length = _text.size();

	if (position >= 0) {
		if (position > length)
			position = length;
	} else {
		position = 0;
	}

	if (_scrollPos != position) {
		_scrollPos = position;
		updateCaretX();
		invalidate();
	}

	resetCaretBlink();
}

void SingleLineEditBox::setCaretPos(int pos) {
	int32 position = pos;
	int32 length = _text.size();

	if (position >= 0) {
		if (position > length)
			position = length;
	} else {
		position = 0;
	}

	if (_caretPos != position) {
		_caretPos = position;
		updateCaretX();
	}

	if (_autoScroll)
		ensureCaretVisible();

	resetCaretBlink();
}

void SingleLineEditBox::cut() {
	copy();
	clear();
}

void SingleLineEditBox::copy() {
	g_system->setTextInClipboard(Common::U32String(_text.c_str(), Common::kWindows1252));
}

void SingleLineEditBox::paste() {
	Common::String clipboard = g_system->getTextFromClipboard().encode(Common::kWindows1252);
	int32 inserted = insertText(_caretPos, clipboard.c_str());

	setCaretPos(_caretPos + inserted);
}

int SingleLineEditBox::onKeyDown(int key, int modifiers) {
	int handled = 0;
	int state = g_engine->getButtonAndModifierState(0) & 0x38;
	int virtualKey = UITranslator::keyCodeToVirtualKey(key);
	bool passThrough = false;

	if (state == 16) {
		handled = 1;

		switch (virtualKey) {
		case 0x25:
			moveCaretByWord(false);
			return handled;
		case 0x27:
			moveCaretByWord(true);
			return handled;
		case 'C':
			copy();
			return handled;
		case 'V':
			paste();
			return handled;
		case 'X':
			cut();
			return handled;
		default:
			break;
		}

		handled = 0;
		passThrough = true;
	} else if (state) {
		passThrough = true;
	} else {
		handled = 1;

		switch (virtualKey) {
		case 8:
			if (_caretPos > 0) {
				setCaretPos(_caretPos - 1);
				deleteText(_caretPos, 1);
			}

			return handled;
		case 13:
			onReturnKey();
			return handled;
		case 35:
			setCaretPos(_text.size());
			return handled;
		case 36:
			setCaretPos(0);
			return handled;
		case 37: {
			int32 position = _caretPos - 1;
			if (position < 0)
				position = 0;

			setCaretPos(position);
			return handled;
		}
		case 39: {
			int32 position = _caretPos + 1;
			if (position > (int32)_text.size())
				position = _text.size();

			setCaretPos(position);
			return handled;
		}
		case 46:
			if (_caretPos < (int32)_text.size())
				deleteText(_caretPos, 1);

			return handled;
		default:
			break;
		}

		handled = 0;
		passThrough = true;
	}

	if (passThrough) {
		int mapped = 0;

		if (key >= 'a' && key <= 'z')
			mapped = key - 'a' + 'A';
		else if (key >= 32 && key < 127)
			mapped = key;

		if ((state & 0x30) == 0 && _font->acceptsChar((byte)mapped))
			return 1;
	}

	return handled;
}

int SingleLineEditBox::onChar(int key, int modifiers) {
	if (_font->acceptsChar((byte)key)) {
		char text[2];

		text[0] = (char)(byte)key;
		text[1] = '\0';

		int32 inserted = insertText(_caretPos, text);

		setCaretPos(_caretPos + inserted);
	}

	return 1;
}

int SingleLineEditBox::onLeftDown(const Point *point) {
	if (_visible) {
		g_engine->getInterfaceMgr()->setMouseCapture(this);
		setCaretFromPoint(point);
		return 1;
	}

	return 0;
}

int SingleLineEditBox::onMouseMove(const Point *point) {
	if (_visible && g_engine->getInterfaceMgr()->_mouseCaptured == this) {
		setCaretFromPoint(point);
		return 1;
	}

	return 0;
}

int SingleLineEditBox::onLeftUp(const Point *point) {
	InterfaceMgr *interfaceMgr = g_engine->getInterfaceMgr();
	if (interfaceMgr->_mouseCaptured == this) {
		interfaceMgr->releaseMouseCapture();
		return 1;
	}

	return 0;
}

void SingleLineEditBox::update(uint32 now) {
	uint32 next;

	if (_caretNextTime == 0xFFFFFFFF) {
		next = now + _caretDelay;
	} else {
		if (now < _caretNextTime)
			return;

		invalidateCaret(true);
		_caretVisible = !_caretVisible;
		next = _caretNextTime + _caretDelay;
		if (next < now)
			next = now;
	}

	_caretNextTime = next;
}

void SingleLineEditBox::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	Rect area = _rect;
	RectList clipped;
	if (clip->clip(&area, &clipped)) {
		Point textPosition(area.left + _borderWidth, area.top);
		Rect caretRect(area.left + _caretX, area.top, area.left + _caretX + _caretSize.x, area.top + _caretSize.y);
		bool drawCaret = _caretVisible && isCaretInView();
		const char *text = _text.c_str() + _scrollPos;
		int32 fitting = getFittingLength(text, Gk3Engine::kNoStringLimit);

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			if (fitting > 0)
				_font->drawString(surface, &textPosition, 4, text, fitting, &clipped.getRect(i), nullptr);

			if (drawCaret) {
				Rect intersection;
				if (intersection.intersect(&clipped.getRect(i), &caretRect))
					g_engine->drawFilledRect(surface, _caretColor, _caretColor, &intersection);
			}
		}
	}

	clipped.clear();
}

void SingleLineEditBox::setCaretFromPoint(const Point *point) {
	int32 top = _rect.top;
	int32 bottom = _rect.bottom;
	int32 left = _rect.left + _borderWidth;
	int32 right = _rect.right - _borderWidth;

	if (top + _font->getLineHeight() < bottom)
		bottom = top + _font->getLineHeight();

	if (point->y >= top && point->y <= bottom - 1) {
		const char *text = _text.c_str() + _scrollPos;
		uint32 fitting = getFittingLength(text, Gk3Engine::kNoStringLimit);
		uint32 caret = _caretPos;

		if (point->x >= left) {
			if (point->x < right) {
				if (*text) {
					Point size(right - left, bottom - top);
					int32 count;
					int32 relative = point->x - left;

					_font->measureText(&size, &count, relative, text, -1);

					if (_scrollPos + count <= 0)
						caret = 0;
					else
						caret = _scrollPos + count;

					int32 offset = relative - size.x;
					char current = 0;

					if (caret <= _text.size())
						current = _text.c_str()[caret];

					if (offset > _font->getCharWidth(current) / 2 || count == (int32)fitting)
						caret++;
				}
			} else {
				caret = fitting + _scrollPos + 5;
			}
		} else {
			caret = _scrollPos - 5;
		}

		setCaretPos(caret);
	}
}

void SingleLineEditBox::updateMetrics() {
	sanitizeText(0, _text.size());
	_caretSize.y = _font->getLineHeight();

	int32 width = _caretSize.y / 6;
	if (width < 1)
		width = 1;

	_caretSize.x = width;
	_borderWidth = width / 2;

	if (_limits == 2)
		trimToWidth();

	updateCaretX();
	invalidate();
}

void SingleLineEditBox::updateCaretX() {
	int32 x;

	if (_caretPos < _scrollPos) {
		x = -1;
	} else if (_caretPos == _scrollPos) {
		x = 0;
	} else {
		const char *text = _text.c_str() + _scrollPos;
		if (_caretPos - _scrollPos > (int32)getFittingLength(text, Gk3Engine::kNoStringLimit)) {
			x = -1;
		} else {
			Point size;

			_font->measureString(&size, text, _caretPos - _scrollPos);
			x = size.x - _borderWidth;
		}
	}

	if (_caretX != x) {
		invalidateCaret(false);
		_caretX = x;
		invalidateCaret(false);
	}
}

void SingleLineEditBox::resetCaretBlink() {
	_caretNextTime = 0xFFFFFFFF;
	_caretVisible = true;
	invalidateCaret(false);
}

void SingleLineEditBox::moveCaretByWord(bool forward) {
	const char *text = _text.c_str();
	int32 length = _text.size();

	if (forward) {
		int32 caret = _caretPos;
		if (caret < length) {
			int32 index = caret;
			int32 skipped = caret;
			char current = text[index];
			if (Common::isAlnum(current)) {
				while (Common::isAlnum(index <= length ? text[index] : 0))
					index++;

				while (Common::isSpace(index <= length ? text[index] : 0))
					index++;
			} else {
				while (true) {
					current = index <= length ? text[index] : 0;
					if (Common::isAlnum(current) || Common::isSpace(current) || !current)
						break;

					index = ++skipped;
				}

				while (Common::isSpace(skipped <= length ? text[skipped] : 0))
					skipped++;

				index = skipped;
			}

			setCaretPos(index);
		}
	} else if (_caretPos > 0) {
		int32 index = _caretPos - 1;
		if (index >= 0) {
			do {
				char current = (index >= 0 && index <= length) ? text[index] : 0;
				if (!Common::isSpace(current))
					break;

				index--;
			} while (index >= 0);
		}

		char current = (index >= 0 && index <= length) ? text[index] : 0;
		if (Common::isAlnum(current)) {
			for (; index >= 0; index--) {
				current = index <= length ? text[index] : 0;
				if (!Common::isAlnum(current))
					break;
			}
		} else {
			for (; index >= 0; index--) {
				current = index <= length ? text[index] : 0;
				if (Common::isAlnum(current))
					break;

				if (Common::isSpace(current))
					break;
			}
		}

		setCaretPos(index + 1);
	}
}

bool SingleLineEditBox::isCaretInView() {
	if (_caretX >= 0)
		return _caretX + _caretSize.x <= _rect.right - _rect.left;

	return false;
}

uint32 SingleLineEditBox::getFittingLength(const char *text, uint32 length) {
	int32 count = length;

	if (length == Gk3Engine::kNoStringLimit)
		count = strlen(text);

	if (count) {
		Point size(_rect.right - _rect.left, _rect.bottom - _rect.top);

		_font->measureText(&size, &count, size.x - 2 * _borderWidth, text, count);
	}

	return count;
}

void SingleLineEditBox::trimToWidth() {
	uint32 fitting = getFittingLength(_text.c_str(), Gk3Engine::kNoStringLimit);

	trimToLength(fitting);
}

void SingleLineEditBox::trimToLength(int length) {
	if ((int32)_text.size() > length) {
		Common::String trimmed(_text.c_str(), length);

		setText(trimmed.c_str());
	}
}

void SingleLineEditBox::invalidateCaret(bool force) {
	if (force || (_caretVisible && _visible)) {
		Rect rect(_caretX + _rect.left, _rect.top, _caretX + _rect.left + _caretSize.x, _rect.top + _caretSize.y);

		g_engine->addDirtyRect(&rect);
	}
}

void SingleLineEditBox::clampPositions() {
	int32 length = _text.size();
	if (length < _scrollPos)
		_scrollPos = length;

	if (length < _caretPos)
		_caretPos = length;

	updateCaretX();

	if (_autoScroll)
		ensureCaretVisible();
}

void SingleLineEditBox::sanitizeText(int pos, int count) {
	if (count) {
		for (int32 i = pos; i < pos + count; i++) {
			if (i < 0 || i >= (int32)_text.size())
				continue;

			char current = _text[i];
			if ((current >= 10 && (current <= 11 || current == 13)) || !_font->acceptsChar((byte)current))
				_text.setChar(' ', i);
		}
	}
}

} // End of namespace Gk3
