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
#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/base/color_lerp.h"
#include "gk3/config/config_file.h"
#include "gk3/graphics/font.h"
#include "gk3/graphics/font_mgr.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/text_run.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const uint32 kEngineFlagResources = 0x40000;
static const uint32 kFontKeyColor = 0xF800F8;
static const char *const kDefaultBreakChars = " \t-/";
static const char *const kDefaultFontName = "f_arial_t12";

Font::Font(const char *name) : _spriteHandle(0), _defaultChar(0), _bitmapWidth(0), _lineHeight(0), _maxGlyphWidth(0), _baseline(0), _charExtra(0), _lineExtra(0), _lineCount(0), _glyphLine(nullptr), _lineStartX(nullptr), _lineTopY(nullptr) {
	memset(_glyphLeft, 0, sizeof(_glyphLeft));
	memset(_glyphMap, 0, sizeof(_glyphMap));
	load(name);
}

Font::~Font() {
	delete[] _lineTopY;
	delete[] _lineStartX;
	delete[] _glyphLine;
	_autoSprite.release();
}

bool Font::operator==(const Font &other) const {
	if (this == &other)
		return true;

	return _defaultChar == other._defaultChar && _bitmapWidth == other._bitmapWidth && _lineHeight == other._lineHeight && _baseline == other._baseline && _charExtra == other._charExtra && _lineExtra == other._lineExtra && _lineCount == other._lineCount && !memcmp(_glyphLeft, other._glyphLeft, sizeof(_glyphLeft)) && !memcmp(_glyphMap, other._glyphMap, sizeof(_glyphMap));
}

void Font::load(const char *name) {
	_name = name;

	ConfigFile config((_name + ".fon").c_str(), _name.c_str());
	if (config.load(true))
		initFromConfig(&config);
	else
		warning("Font::load(): unable to initialize font '%s' - cannot find configuration file", name);
}

void Font::initFromConfig(ConfigFile *config) {
	Common::String bitmapName = config->getString("Bitmap Name", _name.c_str());

	if ((g_engine->getEngineFlags() & kEngineFlagResources) != 0)
		debug("GK3: Loading font '%s' (bitmap is '%s')", _name.c_str(), bitmapName.c_str());

	_spriteHandle = g_engine->getSprite(bitmapName.c_str(), 0, 0);

	GSprite *sprite = g_engine->getSpriteObject(_spriteHandle);

	sprite->lockBits();

	const Point *spriteSize = g_engine->getSpriteSize(_spriteHandle);

	_bitmapWidth = spriteSize->x;
	_lineHeight = spriteSize->y;
	config->getBlitFx(&_blitFx, "");
	_charExtra = config->getInt("Char Extra", 0);
	_lineExtra = config->getInt("Line Extra", 0);
	_lineCount = config->getInt("Line Count", 1);

	Common::String defaultChar = config->getString("Default Char", "");

	_defaultChar = defaultChar.empty() ? 0 : (byte)defaultChar[0];
	if (!_defaultChar)
		_defaultChar = 32;

	Common::String spec = config->getString("Font", "");
	if (spec.empty() && Gk3Engine::isDeveloperMode())
		warning("Font::initFromConfig(): invalid font spec - bad or missing \"Font\" string");

	int32 specLength = spec.size();
	uint32 markerColor = g_engine->getSpritePixel(_spriteHandle, 0, 2);

	if (_lineCount == 0) {
		warning("Font::initFromConfig(): font '%s' has a line count of zero", _name.c_str());
		_lineCount = 1;
	}

	int32 rowHeight = _lineHeight / _lineCount;

	_baseline = 2;
	for (int32 limit = rowHeight - 1; _baseline < limit; _baseline++) {
		if (g_engine->getSpritePixel(_spriteHandle, 0, _baseline) != markerColor)
			break;
	}

	if (_lineCount > 1) {
		byte *glyphLine = new byte[257]();
		if (_glyphLine != glyphLine) {
			delete[] _glyphLine;
			_glyphLine = glyphLine;
		}

		uint16 *lineStartX = new uint16[_lineCount]();
		if (_lineStartX != lineStartX) {
			delete[] _lineStartX;
			_lineStartX = lineStartX;
		}

		uint16 *lineTopY = new uint16[_lineCount]();
		if (_lineTopY != lineTopY) {
			delete[] _lineTopY;
			_lineTopY = lineTopY;
		}
	}

	memset(_glyphLeft, 0xFF, sizeof(_glyphLeft));

	int16 lineTop = 0;
	uint16 lineStart = 0;
	int32 glyphCount = 0;
	int32 rowY = 0;

	for (int32 row = 0; row < _lineCount; row++) {
		int32 column = 1;

		if (_lineCount > 1) {
			_lineStartX[row] = lineStart;
			_lineTopY[row] = lineTop + 1;
		}

		if (_bitmapWidth > 1) {
			do {
				if (glyphCount < 256) {
					uint32 pixel = g_engine->getSpritePixel(_spriteHandle, column, rowY);
					if (pixel != markerColor) {
						_glyphLeft[glyphCount] = column + lineStart;

						if (_lineCount > 1)
							_glyphLine[glyphCount] = row;

						glyphCount++;
					}
				}

				column++;
			} while (column < _bitmapWidth);
		}

		if (_lineCount <= 1) {
			_glyphLeft[glyphCount] = column;
		} else {
			if (glyphCount == 0) {
				warning("Font::initFromConfig(): font '%s' has a row without glyph markers", _name.c_str());
				break;
			}

			glyphCount--;
			lineStart = _glyphLeft[glyphCount] - 1;
		}

		lineTop = rowHeight + rowY;
		rowY += rowHeight;
	}

	memset(_glyphMap, 0xFF, sizeof(_glyphMap));

	for (int32 k = 0; k < glyphCount; k++) {
		if (k >= specLength)
			break;

		_glyphMap[(byte)spec[k]] = k;
	}

	applyColorSpec(config);

	_bitmapWidth--;
	_lineHeight = _lineHeight / _lineCount - 1;
	_maxGlyphWidth = 0;

	for (int32 i = 0; i < 256; i++) {
		int32 width = _glyphLeft[_glyphMap[i] + 1] - _glyphLeft[_glyphMap[i]];
		if (width > _maxGlyphWidth)
			_maxGlyphWidth = width;
	}

	sprite->unlockBits();
}

void Font::applyColorSpec(ConfigFile *config) {
	Common::String type = config->getString("Type", "");
	if (Gk3Engine::stringsEqualIgnoreCase(type.c_str(), "Color Replacement")) {
		uint32 color;

		if (config->getColor("Color", &color))
			recolor(0, color, 0);
		else if (Gk3Engine::isDeveloperMode())
			warning("Font::applyColorSpec(): invalid font spec - bad or missing \"Color\" for replacement");
	} else if (Gk3Engine::stringsEqualIgnoreCase(type.c_str(), "Alpha Blend")) {
		uint32 foreground;
		uint32 background;

		if (config->getColor("Foreground Color", &foreground)) {
			if (config->getColor("Background Color", &background))
				recolor(1, foreground, background);
			else if (Gk3Engine::isDeveloperMode())
				warning("Font::applyColorSpec(): invalid font spec - bad or missing \"Background Color\" for alpha blend");
		} else if (Gk3Engine::isDeveloperMode()) {
			warning("Font::applyColorSpec(): invalid font spec - bad or missing \"Foreground Color\" for alpha blend");
		}
	}
}

void Font::recolor(int mode, uint32 foreground, uint32 background) {
	int sourceHandle = _spriteHandle;

	_autoSprite.create("Font", _bitmapWidth, _lineHeight, 0);
	g_engine->getSpriteObject(_autoSprite.getHandle())->setVisible(false);
	_spriteHandle = _autoSprite.getHandle();

	GSurface *source = g_engine->getSpriteObject(sourceHandle)->getSurface();
	GSurface *destination = g_engine->getSpriteObject(_spriteHandle)->getSurface();

	destination->setFormat(source->getFormat());
	destination->setTextureFlag(source->getFlags() & 4);
	destination->setTransparent(source->getFlags() & 1);
	destination->setColorKey(source->getColorKey());

	byte *sourceBits = (byte *)source->lock(0xFFFF);
	byte *destinationBits = (byte *)destination->lock(0xFFFF);
	int32 width = source->getWidth();
	int32 height = source->getHeight();
	int32 rowPixels = source->getPitch() / 2;
	int32 rowSkip = rowPixels - width;

	if (mode == 0) {
		const uint16 *sourcePixel = (const uint16 *)(sourceBits + 2 * rowPixels);
		uint16 *destinationPixel = (uint16 *)(destinationBits + 2 * rowPixels);
		uint16 keyPixel = *sourcePixel;
		uint32 replacement = destination->packColor(foreground);

		for (int32 row = height - 1; row > 0; row--) {
			for (int32 column = width; column > 0; column--) {
				uint16 pixel = *sourcePixel;
				if (pixel == keyPixel)
					pixel = replacement;

				*destinationPixel = pixel;
				sourcePixel++;
				destinationPixel++;
			}

			sourcePixel += rowSkip;
			destinationPixel += rowSkip;
		}
	} else if (mode == 1) {
		uint16 colors[32];
		ColorLerp lerp(background, foreground, 32);

		for (int32 i = 0; i < 32; i++)
			colors[i] = destination->packColor(lerp.nextColor());

		uint16 keyPixel = destination->packColor(kFontKeyColor);
		const uint16 *sourcePixel = (const uint16 *)(sourceBits + 2 * rowPixels);
		uint16 *destinationPixel = (uint16 *)(destinationBits + 2 * rowPixels);

		for (int32 row = height - 1; row > 0; row--) {
			for (int32 column = width; column > 0; column--) {
				uint16 pixel;

				if (*sourcePixel == keyPixel)
					pixel = keyPixel;
				else
					pixel = colors[*sourcePixel & 0x1F];

				*destinationPixel = pixel;
				sourcePixel++;
				destinationPixel++;
			}

			sourcePixel += rowSkip;
			destinationPixel += rowSkip;
		}
	}

	destination->unlock();
	source->unlock();
}

byte Font::getGlyphIndex(byte character) const {
	byte index = _glyphMap[character];
	if (index == 0xFF)
		index = _glyphMap[_defaultChar];

	return index;
}

int32 Font::getCharWidth(char character) const {
	if (!character)
		return 0;

	byte index = _glyphMap[(byte)character];
	if (index == 0xFF)
		return _glyphLeft[0];

	if (index >= 128) {
		warning("Font::getCharWidth(): glyph index %d is outside the glyph table", index);
		return 0;
	}

	return _glyphLeft[index + 1] - _glyphLeft[index];
}

void Font::drawString(int target, const Point *position, int mode, const char *text, int32 length, const Rect *clip, const BlitFx *fx) {
	TextRun run(this, target, position, mode, text, length, clip);

	run.draw(fx);
}

void Font::drawText(int target, const Point *position, int mode, char alignment, const char *text, int32 length, const Rect *clip, const BlitFx *fx) {
	int horizontal = alignment & 0x38;
	int vertical = alignment & 7;
	if (horizontal == 56 && vertical == 7) {
		drawString(target, position, mode, text, length, clip, fx);
		return;
	}

	if (length == -1)
		length = strlen(text);

	Common::Array<int32> lineStarts;

	lineStarts.push_back(0);

	for (int32 i = 0; i < length; i++) {
		if (text[i] == 10 && i < length - 1)
			lineStarts.push_back(i + 1);
	}

	int32 lineCount = lineStarts.size();

	lineStarts.push_back(length);

	Point origin = *position;

	if (lineCount > 1 && vertical != 7) {
		int32 totalHeight = (lineCount - 1) * (_lineExtra + _lineHeight) - _lineExtra;

		if (vertical == 1)
			origin.y -= totalHeight;
		else if (vertical == 3)
			origin.y += totalHeight / -2;
	}

	if (horizontal == 56) {
		drawString(target, &origin, mode, text, length, clip, fx);
		return;
	}

	int32 step = _lineHeight + _lineExtra;
	Point linePosition = origin;

	for (int32 i = 0; i < lineCount; i++) {
		const char *lineText = text + lineStarts[i];
		int32 lineLength = lineStarts[i + 1] - lineStarts[i];
		Point size;

		linePosition.y = origin.y + i * step;
		measureString(&size, lineText, lineLength);

		if (horizontal == 8)
			linePosition.x = origin.x - size.x;
		else if (horizontal == 24)
			linePosition.x = origin.x - size.x / 2;

		drawString(target, &linePosition, mode, lineText, lineLength, clip, fx);
	}
}

void Font::drawTextInRect(int target, const Rect *rect, int mode, char alignment, const char *text, int32 length, const Rect *clip, const BlitFx *fx) {
	Point position(0, 0);

	switch (alignment & 0x38) {
	case 8:
		position.x = rect->right;
		break;
	case 24:
		position.x = rect->left + (rect->right - rect->left) / 2;
		break;
	case 56:
		position.x = rect->left;
		break;
	default:
		warning("Font::drawTextInRect(): alignment %d has no horizontal part", alignment);
		break;
	}

	switch (alignment & 7) {
	case 1:
		position.y = rect->bottom;
		break;
	case 3:
		position.y = rect->top + (rect->bottom - rect->top) / 2;
		break;
	case 7:
		position.y = rect->top;
		break;
	default:
		warning("Font::drawTextInRect(): alignment %d has no vertical part", alignment);
		break;
	}

	drawText(target, &position, mode, alignment, text, length, clip, fx);
}

int32 Font::measureString(Point *outSize, const char *text, int32 length) {
	int32 count;
	return measureText(outSize, &count, 0x7FFFFFFF, text, length);
}

int32 Font::measureText(Point *outSize, int32 *outCount, int32 maxWidth, const char *text, int32 length) {
	if (length == -1)
		length = strlen(text);

	int32 width = 0;
	int32 count = 0;
	int32 index = 0;
	int32 height = _lineHeight;

	outSize->x = 0;
	*outCount = 0;

	if (length > 0) {
		while (true) {
			char character = text[index];
			if (character == 10) {
				int32 lineWidth = width - _charExtra;
				if (lineWidth > outSize->x)
					outSize->x = lineWidth;

				if (count > *outCount)
					*outCount = count;

				width = 0;
				count = 0;
				height += _lineHeight + _lineExtra;
			} else if (character != 13) {
				int32 glyph = getGlyphIndex(character);
				int32 glyphWidth = _glyphLeft[glyph + 1] - _glyphLeft[glyph];
				if (glyphWidth + width <= maxWidth) {
					width += glyphWidth + _charExtra;
				} else {
					count--;
					index = length;
				}
			}

			index++;
			count++;

			if (index >= length)
				break;
		}
	}

	int32 lastWidth = width - _charExtra;
	if (lastWidth > outSize->x)
		outSize->x = lastWidth;

	if (count > *outCount)
		*outCount = count;

	outSize->y = height;
	return height;
}

int32 Font::wordWrap(int32 *lineEnds, int32 *lineWidths, int32 maxLines, const char *breakChars, int32 maxWidth, const char *text, int32 length) {
	if (length == -1)
		length = strlen(text);

	if (!breakChars)
		breakChars = kDefaultBreakChars;

	int32 position = 0;
	int32 breakCount = strlen(breakChars);
	int32 lineCount = 0;
	int32 segmentEnd = 0;
	bool scanForNewline = true;
	bool hasNewline = false;
	char character = 0;
	Point size(0, 0);

	while (position < length) {
		int32 segmentStart = position;

		if (scanForNewline) {
			hasNewline = false;

			while (position < length) {
				character = text[position];
				if (!character)
					break;

				if (character == 10) {
					hasNewline = true;
					break;
				}

				position++;
			}

			segmentEnd = position;
		}

		int32 segmentLength = segmentEnd - segmentStart;
		if (segmentLength <= 0) {
			if (!character || position >= length)
				return lineCount;

			position++;
			size.x = 0;
		} else {
			int32 fitCount;

			measureText(&size, &fitCount, maxWidth, text + segmentStart, segmentLength);
			position = fitCount + segmentStart;
			if (fitCount >= segmentLength) {
				if (hasNewline) {
					position++;
					scanForNewline = true;
				}
			} else {
				bool found = false;
				int32 probe = position - 1;

				scanForNewline = false;

				if (probe >= segmentStart) {
					while (!found) {
						int32 i = 0;

						character = text[probe];

						if (breakCount > 0) {
							while (character != breakChars[i]) {
								if (++i >= breakCount)
									break;
							}

							if (i < breakCount) {
								position = probe + 1;
								found = true;
							}
						}

						if (--probe < segmentStart)
							break;
					}

					if (found)
						measureText(&size, &fitCount, maxWidth, text + segmentStart, position - segmentStart);
				}
			}
		}

		if (lineCount < maxLines) {
			if (lineEnds)
				lineEnds[lineCount] = position;

			if (lineWidths)
				lineWidths[lineCount] = size.x;
		}

		lineCount++;
	}

	return lineCount;
}

FontMgr::FontMgr() {
}

FontMgr::~FontMgr() {
	for (uint32 i = 0; i < _fonts.size(); i++)
		delete _fonts[i];
}

Font *FontMgr::getFont(const char *name) {
	if (!name || !*name)
		name = kDefaultFontName;

	for (uint32 i = 0; i < _fonts.size(); i++) {
		if (Gk3Engine::stringsEqualIgnoreCase(_fonts[i]->getName().c_str(), name))
			return _fonts[i];
	}

	Font *font = new Font(name);

	_fonts.push_back(font);
	return font;
}

bool Gk3Engine::persistFont(Persist *persist, const char *name, Font **font) {
	Common::String fontName;

	if (persist->isSaving()) {
		const Common::String defaultName;

		if (*font)
			fontName = (*font)->getName();

		return Persist::persistString(persist, name, &fontName, &defaultName);
	}

	bool result = Persist::persistString(persist, name, &fontName);

	if (!fontName.empty())
		*font = g_engine->getFontMgr()->getFont(fontName.c_str());
	else
		*font = nullptr;

	return result;
}

} // End of namespace Gk3
