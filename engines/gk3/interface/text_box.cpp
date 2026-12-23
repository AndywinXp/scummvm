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

#include "gk3/gk3.h"
#include "gk3/base/rect_list.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/interface/text_box.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const int32 kTextBoxMaxLines = 20;

TextBox::TextBox() : Control(), _font(nullptr), _center(true), _numLines(0), _yOffset(0) {
}

TextBox::TextBox(int dynamicCtor) : Control(dynamicCtor), _font(nullptr), _center(false), _numLines(0), _yOffset(0) {
}

TextBox::~TextBox() {
}

TextBox *TextBox::createInstance() {
	return new TextBox(0);
}

void TextBox::serializeFieldsCallback(TextBox *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void TextBox::serializeFields(Persist *persist, int version) {
	const bool defaultFalse = false;
	const int32 defaultZero = 0;

	Gk3Engine::persistFont(persist, "mFont", &_font);
	Persist::persistString(persist, "textData", &_textData);
	Persist::persistBool(persist, "mCenter", &_center, &defaultFalse);
	Persist::persistValue(persist, "mNumLines", &_numLines, &defaultZero);
	persist->persistIntDeque("mBreakOffsets", &_breakOffsets, 1);
	persist->persistIntDeque("mXOffsets", &_xOffsets, 1);
	Persist::persistValue(persist, "mYOffset", &_yOffset, &defaultZero);
}

void TextBox::setup(const char *text, const Rect *rect, Font *font) {
	_textData = text;

	if (!font)
		font = g_engine->getFontMgr()->getFont("f_caption_default");

	_font = font;
	setRect(rect);
	wrapText();
}

void TextBox::setText(const char *text) {
	_textData = text;
	wrapText();
}

void TextBox::wrapText() {
	Point size;

	_rect.getSize(&size);

	if (_textData.size()) {
		int32 lineEnds[kTextBoxMaxLines];
		int32 lineWidths[kTextBoxMaxLines];
		int32 lines = _font->wordWrap(lineEnds, lineWidths, kTextBoxMaxLines, " \t-/", size.x, _textData.c_str(), _textData.size());

		_numLines = lines;
		_yOffset = _font->getLineExtra() + lines * (_font->getLineHeight() + _font->getLineExtra());
		_breakOffsets.clear();
		_xOffsets.clear();

		for (int32 i = 0; i < _numLines; i++) {
			_breakOffsets.push_back(lineEnds[i]);

			int32 offset = 0;

			if (_center)
				offset = size.x / 2 - lineWidths[i] / 2;

			_xOffsets.push_back(offset);
		}
	}
}

void TextBox::draw(int surface, const RectList *clip) {
	if (_visible && _textData.size()) {
		Rect rect = _rect;
		RectList clipped;
		if (clip->clip(&rect, &clipped)) {
			int32 step = _font->getLineHeight() + _font->getLineExtra();

			for (uint32 clipIndex = 0; clipIndex < clipped.getCount(); clipIndex++) {
				Rect clipRect = clipped.getRect(clipIndex);
				int32 top = rect.top;

				for (int32 line = 0; line < _numLines; line++) {
					int32 start = 0;

					if (line)
						start = _breakOffsets[line - 1];

					int32 length = _breakOffsets[line] - start;
					Point position(rect.left + _xOffsets[line], top);

					_font->drawString(surface, &position, 4, _textData.c_str() + start, length, &clipRect, nullptr);
					top += step;
				}
			}
		}

		clipped.clear();
	}
}

} // End of namespace Gk3
