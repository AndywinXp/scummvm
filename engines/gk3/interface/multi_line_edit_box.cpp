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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/geometry_types.h"
#include "gk3/graphics/font.h"
#include "gk3/interface/edit_boxes.h"
#include "gk3/interface/ui_translator.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

MultiLineEditBox::MultiLineEditBox() : SingleLineEditBox(), _caretY(0), _wordWrapDirty(true), _numLines(1) {
	ClassInfo::registerObject("MultiLineEditBox", this);

	setAutoScroll(false);
}

MultiLineEditBox::MultiLineEditBox(int dynamicCtor) : SingleLineEditBox(dynamicCtor), _caretY(0), _wordWrapDirty(false), _numLines(0) {
	ClassInfo::registerObject("MultiLineEditBox", this);
}

MultiLineEditBox::~MultiLineEditBox() {
	ClassInfo::unregisterObject("MultiLineEditBox", this);
}

ClassInfo *MultiLineEditBox::initClassInfo() {
	static const char *const parents[] = {"SingleLineEditBox"};

	return new ClassInfo("MultiLineEditBox", 4, 180, 500, reinterpret_cast<CreateInstanceFunction>(&MultiLineEditBox::createInstance), reinterpret_cast<PersistCallbackFunction>(&MultiLineEditBox::serializeFieldsCallback), nullptr, 1, parents);
}

void *MultiLineEditBox::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "MultiLineEditBox", kInstanceKindHeap);
}

void MultiLineEditBox::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

MultiLineEditBox *MultiLineEditBox::createInstance() {
	return new MultiLineEditBox(0);
}

void MultiLineEditBox::serializeFieldsCallback(MultiLineEditBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void MultiLineEditBox::serializeFields(Persist *persist, int version) {
	const int32 defaultZero = 0;
	const bool defaultFalse = false;

	Persist::persistValue(persist, "mCaretY", &_caretY, &defaultZero);
	Persist::persistBool(persist, "mWordWrapDirty", &_wordWrapDirty, &defaultFalse);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	persist->persistIntDeque("mBreakOffsets", &_breakOffsets, 1);
}

void MultiLineEditBox::setModified(bool modified) {
	_wordWrapDirty = true;
	_modified = modified;
}

void MultiLineEditBox::onReturnKey() {
	int32 inserted = insertText(_caretPos, "\n");

	setCaretPos(_caretPos + inserted);
}

void MultiLineEditBox::draw(int surface, const RectList *clip) {
	if (!_visible)
		return;

	Rect area = _rect;
	RectList clipped;
	if (clip->clip(&area, &clipped)) {
		int32 textX = area.left + _borderWidth;
		Rect caretRect(area.left + _caretX, _caretY + area.top, area.left + _caretX + _caretSize.x, _caretY + area.top + _caretSize.y);
		bool drawCaret = _caretVisible && isCaretInView();

		rewrapText(false);

		const char *text = _text.c_str() + _scrollPos;
		int32 lineStep = _font->getLineHeight() + _font->getLineExtra();

		for (uint32 i = 0; i < clipped.getCount(); i++) {
			Point position(textX, area.top);

			for (int32 line = 0; line < _numLines; line++) {
				if ((uint32)line >= _breakOffsets.size())
					break;

				int32 start = 0;

				if (line)
					start = _breakOffsets[line - 1];

				int32 length = _breakOffsets[line] - start;

				if (text[start])
					_font->drawString(surface, &position, 4, &text[start], length, &clipped.getRect(i), nullptr);

				position.y += lineStep;
			}

			if (drawCaret) {
				Rect intersection;
				if (intersection.intersect(&clipped.getRect(i), &caretRect))
					g_engine->drawFilledRect(surface, _caretColor, _caretColor, &intersection);
			}
		}
	}

	clipped.clear();
}

void MultiLineEditBox::updateCaretX() {
	rewrapText(true);

	int32 caretY = _caretY;
	int32 x;

	if (_caretPos >= _scrollPos) {
		if (_caretPos == _scrollPos) {
			x = 0;
			caretY = 0;
		} else {
			const char *text = _text.c_str() + _scrollPos;
			int32 offset = 0;

			if (_numLines > 1) {
				offset = 0;

				if (_numLines - 1 > 0) {
					do {
						if (_caretPos < _breakOffsets[offset])
							break;

						offset++;
					} while (offset < _numLines - 1);
				}
			}

			caretY = offset * _caretSize.y;

			int32 lineStart = 0;
			int32 line = _numLines - 1;
			if (line >= 0 && _numLines != 1) {
				int32 previous = line - 1;

				while (true) {
					if (_breakOffsets[previous] <= _caretPos - _scrollPos) {
						lineStart = _breakOffsets[line - 1];
						break;
					}

					line--;
					previous--;

					if (line <= 0)
						break;
				}
			}

			if (_numLines > 1 && offset > 0 && _caretPos == _breakOffsets[offset - 1]) {
				x = 0;
			} else {
				Point size;

				_font->measureString(&size, &text[lineStart], _caretPos - lineStart - _scrollPos);
				x = size.x - _borderWidth;
			}
		}
	} else {
		x = -1;
	}

	if (_caretX != x || _caretY != caretY) {
		invalidateCaret(false);
		_caretY = caretY;
		_caretX = x;

		if (!isCaretInView())
			_caretX = -1;

		invalidateCaret(false);
	}
}

bool MultiLineEditBox::isCaretInView() {
	if (_caretX >= 0)
		return _caretX + _caretSize.x <= _rect.right - _rect.left && _caretY <= _rect.bottom - _rect.top;

	return false;
}

void MultiLineEditBox::invalidateCaret(bool force) {
	if (force || (_caretVisible && _visible)) {
		int32 top = _caretY + _rect.top;
		Rect rect(_caretX + _rect.left, top, _caretX + _rect.left + _caretSize.x, top + _caretSize.y);

		g_engine->addDirtyRect(&rect);
	}
}

void MultiLineEditBox::setCaretFromPoint(const Point *point) {
	int32 left = _rect.left + _borderWidth;
	int32 top = _rect.top;
	int32 right = _rect.right - _borderWidth;
	int32 bottom = _rect.bottom;
	if (point->y >= top && point->y <= bottom - 1) {
		const char *text = _text.c_str() + _scrollPos;
		uint32 fitting = getFittingLength(text, Gk3Engine::kNoStringLimit);
		uint32 caret = _caretPos;
		int32 x = point->x - left;
		int32 lineHeight = _font->getLineHeight();
		if (lineHeight == 0) {
			warning("MultiLineEditBox::setCaretFromPoint(): the font has no line height");
			return;
		}

		int32 line = (point->y - top) / lineHeight;
		if (line < _numLines) {
			if (point->x > left) {
				Point size(right - left, bottom - top);

				if (*text) {
					int32 lineStart = 0;
					int32 lineLength = _text.size();

					if (line > 0 && (uint32)(line - 1) < _breakOffsets.size())
						lineStart = _breakOffsets[line - 1];

					int32 last = _numLines - 1;
					if (line >= last) {
						if (line == last)
							lineLength -= lineStart;
					} else if ((uint32)line < _breakOffsets.size()) {
						lineLength = _breakOffsets[line] - lineStart;
					}

					int32 count;

					_font->measureText(&size, &count, x, &text[lineStart], lineLength);

					if (_scrollPos + count <= 0)
						caret = 0;
					else
						caret = _scrollPos + count;

					if (_numLines > 1 && line > 0)
						caret += lineStart;

					int32 offset = x - size.x;
					bool advance = false;

					if ((int32)caret < (int32)_text.size()) {
						char current = _text.c_str()[caret];
						if (_font->acceptsChar((byte)current) && offset > _font->getCharWidth(current) / 2)
							advance = true;
					}

					if (advance || count == (int32)fitting)
						caret++;
				}
			} else {
				if (_scrollPos - 5 <= 0)
					caret = 0;
				else
					caret = _scrollPos - 5;

				if (_numLines > 1 && line > 0 && (uint32)(line - 1) < _breakOffsets.size())
					caret += _breakOffsets[line - 1];
			}

			setCaretPos(caret);
		}
	}
}

void MultiLineEditBox::limitToBox() {
	if (_limits != 3) {
		_maxChars = 0;
		_limits = 3;

		uint32 fitting = getFittingLength(_text.c_str(), Gk3Engine::kNoStringLimit);

		trimToLength(fitting);
	}
}

uint32 MultiLineEditBox::insertText(int pos, const char *text) {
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

	switch (_limits) {
	case 1: {
		int32 room = _maxChars - length;
		if (room < count)
			count = room;

		break;
	}
	case 2: {
		int32 available = _rect.right - 2 * _borderWidth - _rect.left;
		Point size;

		if (length) {
			_font->measureText(&size, &count, available, _text.c_str(), -1);
			available -= size.x;
		}

		_font->measureText(&size, &count, available, text, -1);
		break;
	}
	case 3:
		if (_numLines == (_rect.bottom - _rect.top + 1) / _caretSize.y) {
			if (*text == 10)
				return 0;

			int32 available = _rect.right - 2 * _borderWidth - _rect.left;
			Point size;

			if (length) {
				const char *current = _text.c_str() + _scrollPos;
				int32 lineStart = 0;
				int32 offset = 0;

				if (_numLines - 1 > 0) {
					do {
						if (_caretPos < _breakOffsets[offset])
							break;

						offset++;
					} while (offset < _numLines - 1);

					if (offset > 0)
						lineStart = _breakOffsets[offset - 1];
				}

				int32 lineLength;

				if (offset >= _numLines - 1)
					lineLength = length - lineStart;
				else
					lineLength = _breakOffsets[offset] - lineStart;

				if (!current[lineStart])
					break;

				_font->measureText(&size, &count, available, &current[lineStart], lineLength);
				available -= size.x;
			}

			if (available <= 0)
				return 0;

			_font->measureText(&size, &count, available, text, -1);
		}

		break;
	default:
		break;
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

void MultiLineEditBox::sanitizeText(int pos, int count) {
	if (count) {
		for (int32 i = pos; i < pos + count; i++) {
			if (i < 0 || i >= (int32)_text.size())
				continue;

			byte current = (byte)_text[i];
			if (current != 10 && (current == 11 || current == 13 || !_font->acceptsChar(current)))
				_text.setChar(' ', i);
		}
	}
}

void MultiLineEditBox::rewrapText(bool force) {
	int32 width = _rect.right - _rect.left;

	if (_text.size()) {
		if (_wordWrapDirty || force) {
			int32 lineEnds[100];
			int32 lineWidths[100];

			_wordWrapDirty = false;
			_numLines = _font->wordWrap(lineEnds, lineWidths, 100, " \t-/", width, _text.c_str(), _text.size());
			_breakOffsets.clear();

			for (int32 i = 0; i < _numLines; i++)
				_breakOffsets.push_back(lineEnds[i]);

			if (_text.lastChar() == 10)
				_numLines++;
		}
	} else {
		_numLines = 0;
	}
}

int MultiLineEditBox::onKeyDown(int key, int modifiers) {
	int handled = 0;

	if ((g_engine->getButtonAndModifierState(0) & 0x38) == 0) {
		handled = 1;

		switch (UITranslator::keyCodeToVirtualKey(key)) {
		case 35:
			moveCaretToLineEnd();
			return handled;
		case 36:
			moveCaretToLineStart();
			return handled;
		case 38:
			moveCaretUp();
			return handled;
		case 40:
			moveCaretDown();
			return handled;
		default:
			break;
		}

		handled = 0;
	}

	SingleLineEditBox::onKeyDown(key, 0);
	return handled;
}

void MultiLineEditBox::moveCaretDown() {
	if (_numLines > 1) {
		int32 line = 0;

		if (_numLines - 1 > 0) {
			do {
				if (_caretPos < _breakOffsets[line])
					break;

				line++;
			} while (line < _numLines - 1);
		}

		if (line != _numLines - 1) {
			const char *text = _text.c_str() + _scrollPos;
			int32 currentStart = 0;

			if (line > 0)
				currentStart = _breakOffsets[line - 1];

			int32 currentEnd = _breakOffsets[line];
			int32 currentLength = currentEnd - currentStart;
			int32 nextLength;

			if (line + 1 >= _numLines - 1)
				nextLength = _text.size() - currentEnd;
			else
				nextLength = _breakOffsets[line + 1] - currentEnd - 1;

			Point currentSize;
			Point nextSize;

			_font->measureString(&currentSize, &text[currentStart], currentLength);
			_font->measureString(&nextSize, &text[currentEnd], nextLength);

			int32 target;

			if (_caretX >= nextSize.x) {
				target = nextLength + currentEnd;
			} else {
				int32 count = 0;

				if (_caretX > 0)
					_font->measureText(&nextSize, &count, _caretX, &text[currentEnd], nextLength);

				target = count + currentEnd;
			}

			setCaretPos(target);
		}
	}
}

void MultiLineEditBox::moveCaretUp() {
	if (_numLines > 1) {
		int32 line = 0;

		if (_numLines - 1 > 0) {
			do {
				if (_caretPos < _breakOffsets[line])
					break;

				line++;
			} while (line < _numLines - 1);

			if (line) {
				const char *text = _text.c_str() + _scrollPos;
				int32 previous = line - 1;
				int32 previousEnd = _breakOffsets[previous];
				int32 previousStart = 0;

				if (previous > 0)
					previousStart = _breakOffsets[line - 2];

				int32 currentLength = _breakOffsets[line] - previousEnd;
				int32 previousLength;

				if (previous <= 0)
					previousLength = previousEnd - 1;
				else
					previousLength = _breakOffsets[previous] - previousStart - 1;

				Point currentSize;
				Point previousSize;

				_font->measureString(&currentSize, &text[previousEnd], currentLength);
				_font->measureString(&previousSize, &text[previousStart], previousLength);

				int32 target;

				if (_caretX >= previousSize.x) {
					target = previousLength + previousStart;
				} else {
					int32 count = 0;

					if (_caretX > 0)
						_font->measureText(&previousSize, &count, _caretX, &text[previousStart], previousLength);

					target = count + previousStart;
				}

				setCaretPos(target);
			}
		}
	}
}

void MultiLineEditBox::moveCaretToLineStart() {
	if (!_caretX || _numLines == 1 || _numLines - 1 <= 0) {
		setCaretPos(0);
		return;
	}

	int32 offset = 0;

	do {
		if (_caretPos < _breakOffsets[offset])
			break;

		offset++;
	} while (offset < _numLines - 1);

	if (!offset)
		setCaretPos(0);
	else
		setCaretPos(_breakOffsets[offset - 1]);
}

void MultiLineEditBox::moveCaretToLineEnd() {
	if (_numLines == 1) {
		setCaretPos(_text.size());
		return;
	}

	int32 offset = 0;

	if (_numLines - 1 > 0) {
		do {
			if (_caretPos < _breakOffsets[offset])
				break;

			offset++;
		} while (offset < _numLines - 1);
	}

	if (offset == _numLines - 1 || _caretPos == _breakOffsets[offset] - 1)
		setCaretPos(_text.size());
	else
		setCaretPos(_breakOffsets[offset] - 1);
}

} // End of namespace Gk3
