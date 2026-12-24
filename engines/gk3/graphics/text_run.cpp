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
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/graphics/text_run.h"

namespace Gk3 {

static const int kDebugFlagGlyphRects = 19;

// Encoding of the strings below: GB2312 bytes
static const char *const kChinesePrefixSuccess = "\xB3\xC9\xB9\xA6\xC6\xC6\xD2\xEB";
static const char *const kChineseLow = "\xB5\xCD";
static const char *const kChineseMiddle = "\xD6\xD0";
static const char *const kChineseHigh = "\xB8\xDF";
static const char *const kChineseHistory = "\xC0\xFA\xCA\xB7";
static const char *const kChineseNotFound = "\xC3\xBB\xD3\xD0\xD5\xD2\xB5\xBD\xCF\xE0\xB9\xD8\xB5\xC4\xC4\xDA\xC8\xDD";
static const char *const kChineseConfirm = "\xC8\xB7\xC8\xCF";

static const char *const kChineseNoTopTexts[] = {
	"\xD3\xCE\xCF\xB7\xBF\xD8\xD6\xC6",
	"\xBE\xB5\xCD\xB7\xBC\xFC\xC5\xCC\xBF\xD8\xD6\xC6",
	"\xBE\xB5\xCD\xB7\xCA\xF3\xB1\xEA\xBF\xD8\xD6\xC6",
	"\xBC\xFC\xC5\xCC\xC9\xE8\xD6\xC3"
};

static const char *const kChineseShiftUpTexts[] = {
	"\xB9\xFD\xB5\xC3\xD4\xF5\xC3\xB4\xD1\xF9\xA3\xBF",
	"\xC4\xE3\xBA\xC3",
	"\xC3\xFC\xD4\xCB",
	"\xBB\xD8\xB8\xB2\xA3\xBA\xCB\xF9\xC2\xDE\xC3\xC5\xC9\xF1\xC3\xED",
	"\xBB\xD8\xB8\xB2\xA3\xBA\xB7\xFB\xBA\xC5",
	"30\xCC\xEC\xBC\xF5\xB7\xCA" "30\xB0\xF5\xA3\xA1",
	"\xCD\xAC\xCA\xB1\xB7\xA2\xCB\xCD\xB8\xF8\xA3\xBA",
	"\xD6\xF7\xCC\xE2\xA3\xBA",
	"\xB7\xA2\xD0\xC5\xC8\xCB\xA3\xBA",
	"\xCA\xD5\xD0\xC5\xC8\xCB\xA3\xBA"
};

static const int32 kChineseGlyphSize = 13;
static const int32 kChineseGlyphBytes = 26;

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
	if (g_engine->isChineseBuild()) {
		drawChinese();
		return;
	}

	if (!clipLine())
		return;

	BlitFx effect = _font->_blitFx;

	if (fx) {
		effect = *fx;
		effect.alphaChannel = _font->_blitFx.alphaChannel;
	}

	while (_textPos < _textLength) {
		byte character = _text[_textPos];
		switch (character) {
		case 10:
		case 0xFF:
			_textPos++;

			if (!advanceLine())
				_textPos = _textLength;

			continue;
		case 13:
			_textPos++;
			continue;
		case 9:
		case 0xFE:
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

void TextRun::drawChinese() {
	int32 shift = 0;
	bool noTop = false;
	bool shiftUp = false;

	if (strncmp(_font->_name.c_str(), "sid_text_18", 11) != 0 && !clipLine())
		return;

	Common::String buffer(_text);

	if (buffer.hasPrefix(kChinesePrefixSuccess))
		shift = -2;

	if (buffer == "UBI21") {
		buffer = kChineseLow;
		_textLength = buffer.size();
		shift = -2;
	}

	if (buffer == "UBI22") {
		buffer = kChineseMiddle;
		_textLength = buffer.size();
		shift = -2;
	}

	if (buffer == "UBI23") {
		buffer = kChineseHigh;
		_textLength = buffer.size();
		shift = -2;
	}

	if (buffer == "History") {
		buffer = kChineseHistory;
		_textLength = buffer.size();
	}

	if (buffer == "Subject not found.") {
		buffer = kChineseNotFound;
		_textLength = buffer.size();
	}

	if (buffer == "OK") {
		buffer = kChineseConfirm;
		_textLength = buffer.size();
	}

	for (uint32 i = 0; i < ARRAYSIZE(kChineseNoTopTexts); i++) {
		if (buffer == kChineseNoTopTexts[i])
			noTop = true;
	}

	for (uint32 i = 0; i < ARRAYSIZE(kChineseShiftUpTexts); i++) {
		if (buffer == kChineseShiftUpTexts[i]) {
			shiftUp = true;
			_cursor.y = _clipRect.bottom - 15;
		}
	}

	if (g_engine->getTextBoxMode() && _glyphSource.bottom == 16 && _glyphSource.top != 1) {
		_clipRect.top--;
		_cursor.y--;
		_glyphSource.top--;
	}

	GSurface *surface = g_engine->getSpriteObject(_targetSprite)->getSurface();
	const char *characters = buffer.c_str();

	while (_textPos < _textLength) {
		byte lead = (byte)characters[_textPos];
		byte trail = 0;
		bool doubleByte = false;
		int32 skipLeft = 0;

		if (lead > 0xA0 && (byte)characters[_textPos + 1] > 0xA0) {
			_textPos++;
			trail = (byte)characters[_textPos];
			doubleByte = true;
		}

		if (lead == 9 || lead == 0xFE) {
			lead = 32;
		} else if (lead == 10 || lead == 0xFF) {
			_textPos++;

			if (!advanceLine())
				_textPos = _textLength;

			continue;
		} else if (lead == 13) {
			_textPos++;
			continue;
		}

		if (_cursor.x >= _clipRect.right) {
			_textPos++;
			continue;
		}

		int32 glyph = _font->getGlyphIndex(lead);
		int32 glyphEnd;
		int32 advance;

		if (doubleByte) {
			glyphEnd = _cursor.x + kChineseGlyphSize;
			advance = _font->_charExtra + kChineseGlyphSize;
		} else {
			int32 glyphLeft = _font->_glyphLeft[glyph];
			int32 glyphRight = _font->_glyphLeft[glyph + 1];

			_glyphSource.left = glyphLeft;
			_glyphSource.right = glyphRight;
			glyphEnd = _cursor.x + glyphRight - glyphLeft;
			advance = glyphRight - glyphLeft + _font->_charExtra;
		}

		bool visible = true;

		if (_cursor.x < _clipRect.left) {
			if (glyphEnd > _clipRect.left) {
				int32 cut = _clipRect.left - _cursor.x;

				advance -= cut;
				_glyphSource.left += cut;
				skipLeft = cut;
				_cursor.x += cut;
			} else {
				visible = false;
			}
		}

		if (visible) {
			if (glyphEnd > _clipRect.right)
				_glyphSource.right += _clipRect.right - glyphEnd;

			if (doubleByte) {
				int32 offset = kChineseGlyphBytes * (((trail - 33) & 0x7F) + 94 * ((lead - 33) & 0x7F)) - 9688;

				if (offset < 0)
					offset += 0x2630;

				const byte *glyphBits = nullptr;

				if (g_engine->getHzk13() && offset + kChineseGlyphBytes <= (int32)g_engine->getHzk13Size())
					glyphBits = g_engine->getHzk13() + offset;
				else
					warning("TextRun::drawChinese(): the glyph at offset %d is outside the font file", offset);

				int32 firstRow = 0;
				int32 lastRow = kChineseGlyphSize;
				int32 top = _cursor.y;
				uint32 color = 0;
				int embossMode = g_engine->getTextEmbossMode();

				if (embossMode == 1) {
					color = surface->packColor(0);
					top -= 2;
				} else if (embossMode == 2) {
					color = surface->packColor(0x464646);
					top -= 2;
				} else {
					firstRow = _glyphSource.top - 1;
					lastRow = _glyphSource.bottom - 1;

					if (lastRow - firstRow == _font->_lineHeight) {
						firstRow = 0;
						lastRow = kChineseGlyphSize;
					}

					if (firstRow < 0)
						firstRow = 0;

					if (firstRow >= kChineseGlyphSize)
						firstRow = kChineseGlyphSize - 1;

					if (lastRow > kChineseGlyphSize)
						lastRow = kChineseGlyphSize;

					color = surface->packColor(_font->_textColor);
				}

				if (shiftUp) {
					firstRow = 0;
					lastRow = kChineseGlyphSize;
				}

				if (noTop)
					firstRow = 0;

				top += shift;

				if (glyphBits) {
					for (int32 row = firstRow; row < lastRow; row++) {
						int32 y = top + 1 + (row - firstRow);

						for (int32 column = skipLeft; column < kChineseGlyphSize; column++) {
							if ((glyphBits[2 * row + column / 8] & (0x80 >> (column % 8))) == 0)
								continue;

							int32 checkX = _cursor.x + column - skipLeft;
							int32 x = _cursor.x + column;

							if (checkX < surface->getWidth() && y < surface->getHeight()) {
								surface->putTextPixel(x, y, color);

								if (g_engine->getTextShadow() && y + 1 < surface->getHeight())
									surface->putTextPixel(x, y + 1, 0);
							}
						}
					}
				}
			} else {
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

				g_engine->blitSprite(_targetSprite, _font->_spriteHandle, &_cursor, &source, nullptr);
			}
		}

		_cursor.x += advance;
		_textPos++;
	}
}

} // End of namespace Gk3
