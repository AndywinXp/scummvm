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
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/text_run.h"

namespace Gk3 {

static const int kDebugFlagGlyphRects = 19;

TextRun::TextRun(Font *font, int target, const Point *origin, int mode, const char *text, int32 length, const Rect *clip) : _font(font), _targetSprite(target), _textPos(0), _lineIndex(0), _text(text) {
	if (length == -1)
		length = strlen(text);

	_textLength = length;
	_origin = *origin;

	switch (mode) {
	case 0:
		_origin.y -= _font->_baseline;
		break;
	case 1:
		_origin.y += _font->_baseline / -2;
		break;
	case 2:
		_origin.y += _font->_lineHeight / -2;
		break;
	case 3:
		_origin.y -= _font->_lineHeight;
		break;
	default:
		break;
	}

	_cursor = _origin;
	_glyphSource = Rect(1, 1, 0, _font->_lineHeight + 1);

	if (clip) {
		_clipRect = *clip;
	} else {
		const Point *size = g_engine->getSpriteSize(target);

		_clipRect = Rect(0, 0, size->x, size->y);
	}
}

void TextRun::draw(const BlitFx *fx) {
	if (!clipLine())
		return;

	BlitFx effect = _font->_blitFx;

	if (fx) {
		effect = *fx;
		effect.alphaChannel = _font->_blitFx.alphaChannel;
	}

	while (_textPos < _textLength) {
		byte character = _text[_textPos];
		switch ((char)character) {
		case 10:
		case -1:
			_textPos++;

			if (!advanceLine())
				_textPos = _textLength;

			continue;
		case 13:
			_textPos++;
			continue;
		case 9:
		case -2:
			character = 32;
			break;
		default:
			break;
		}

		if (_cursor.x < _clipRect.right) {
			int32 glyph = _font->getGlyphIndex(character);
			int32 glyphLeft = _font->_glyphLeft[glyph];
			int32 glyphRight = _font->_glyphLeft[glyph + 1];
			int32 glyphWidth = glyphRight - glyphLeft;
			int32 glyphEnd = glyphWidth + _cursor.x;
			int32 advance = glyphWidth + _font->_charExtra;
			bool visible = true;

			_glyphSource.left = glyphLeft;
			_glyphSource.right = glyphRight;

			if (_cursor.x < _clipRect.left) {
				if (glyphEnd > _clipRect.left) {
					int32 cut = _clipRect.left - _cursor.x;

					advance -= cut;
					_cursor.x += cut;
					_glyphSource.left = glyphLeft + cut;
				} else {
					visible = false;
				}
			}

			if (visible) {
				if (glyphEnd > _clipRect.right)
					_glyphSource.right = glyphRight + _clipRect.right - glyphEnd;

				Rect source = _glyphSource;

				if (_font->_lineCount > 1) {
					int32 line = _font->_glyphLine[glyph];
					int32 width = _glyphSource.right - _glyphSource.left;
					int32 height = _glyphSource.bottom - _glyphSource.top;

					source.left = _glyphSource.left - _font->_lineStartX[line];
					source.top = _font->_lineTopY[line] + _glyphSource.top - 1;
					source.right = source.left + width;
					source.bottom = source.top + height;
				}

				g_engine->blitSprite(_targetSprite, _font->_spriteHandle, &_cursor, &source, &effect);

				if (g_engine->getDebugManagerFlag(kDebugFlagGlyphRects)) {
					Rect outline(_cursor.x, _cursor.y, _cursor.x + (source.right - source.left), _cursor.y + (source.bottom - source.top));
					int32 green = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * 256.0);
					int32 red = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * 256.0);
					int32 blue = (int32)((double)g_engine->getRandomValue() * 0.000030518509 * 256.0);

					g_engine->drawRectOutline(_targetSprite, ((red & 0xFF) << 16) | ((green & 0xFF) << 8) | (blue & 0xFF), &outline);
				}
			}

			_cursor.x += advance;
		}

		_textPos++;
	}
}

bool TextRun::advanceLine() {
	_lineIndex++;
	_cursor.x = _origin.x;
	_cursor.y = _origin.y + _lineIndex * (_font->_lineHeight + _font->_lineExtra);
	return clipLine();
}

bool TextRun::skipLine() {
	if (_textPos < _textLength) {
		do {
			if (_text[_textPos] == 10)
				break;

			_textPos++;
		} while (_textPos < _textLength);
	}

	_textPos++;
	return advanceLine();
}

bool TextRun::clipLine() {
	int32 y = _cursor.y;
	int32 bottomEdge = y + _font->_lineHeight;
	int32 sourceBottom = _font->_lineHeight + 1;

	_glyphSource.top = 1;
	_glyphSource.bottom = sourceBottom;

	if (y >= _clipRect.bottom)
		return false;

	if (y >= _clipRect.top) {
		if (bottomEdge > _clipRect.bottom)
			_glyphSource.bottom = sourceBottom + _clipRect.bottom - bottomEdge;
	} else if (bottomEdge > _clipRect.top) {
		int32 cut = _clipRect.top - y;

		_cursor.y = cut + y;
		_glyphSource.top = cut + 1;

		if (bottomEdge > _clipRect.bottom)
			_glyphSource.bottom += _clipRect.bottom - bottomEdge;
	} else {
		skipLine();
	}

	return _textPos < _textLength;
}

} // End of namespace Gk3
