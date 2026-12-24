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

#ifndef GK3_GRAPHICS_FONT_H
#define GK3_GRAPHICS_FONT_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/blit_fx.h"
#include "gk3/graphics/g_auto_sprite.h"

namespace Graphics {
class Font;
}

namespace Gk3 {

class ConfigFile;

class Font {
public:
	explicit Font(const char *name);
	virtual ~Font();

	bool operator==(const Font &other) const;

	void load(const char *name);
	void initFromConfig(ConfigFile *config);
	void applyColorSpec(ConfigFile *config);
	void recolor(int mode, uint32 foreground, uint32 background);
	byte getGlyphIndex(byte character) const;
	bool hasGlyph(byte character) const { return _glyphMap[character] != 0xFF; }
	bool acceptsChar(byte character) const;
	int32 getCharWidth(char character) const;
	int32 getLayoutCharWidth(char character) const;

	void drawString(int target, const Point *position, int mode, const char *text, int32 length, const Rect *clip, const BlitFx *fx);
	void drawText(int target, const Point *position, int mode, char alignment, const char *text, int32 length, const Rect *clip, const BlitFx *fx);
	void drawTextInRect(int target, const Rect *rect, int mode, char alignment, const char *text, int32 length, const Rect *clip, const BlitFx *fx);
	int32 measureString(Point *outSize, const char *text, int32 length);
	int32 measureText(Point *outSize, int32 *outCount, int32 maxWidth, const char *text, int32 length);
	int32 wordWrap(int32 *lineEnds, int32 *lineWidths, int32 maxLines, const char *breakChars, int32 maxWidth, const char *text, int32 length);

	const Common::String &getName() const { return _name; }
	int getSpriteHandle() const { return _spriteHandle; }
	int32 getLineHeight() const { return _useTtf ? _textHeight : _lineHeight; }
	int32 getBaseline() const { return _baseline; }
	int32 getMaxGlyphWidth() const { return _maxGlyphWidth; }
	int32 getCharExtra() const { return _charExtra; }
	int32 getLineExtra() const { return _lineExtra; }

private:
	friend class TextRun;

	void initTtf(const Common::String &bitmapName);
	void drawStringTtf(int target, const Point *position, int mode, const char *text, int32 length);

	uint32 _textColor;
	bool _useTtf;
	Graphics::Font *_ttf;
	bool _ttfFallback;
	int32 _ttfAscentShift;
	int32 _textHeight;
	int32 _charWidth[256];
	int _spriteHandle;
	BlitFx _blitFx;
	GAutoSprite _autoSprite;
	Common::String _name;
	byte _defaultChar;
	int32 _bitmapWidth;
	int32 _lineHeight;
	int32 _maxGlyphWidth;
	int32 _baseline;
	int32 _charExtra;
	int32 _lineExtra;
	int32 _lineCount;
	uint16 _glyphLeft[257];
	byte *_glyphLine;
	uint16 *_lineStartX;
	uint16 *_lineTopY;
	byte _glyphMap[256];
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_FONT_H
