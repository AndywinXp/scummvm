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

#ifndef GK3_GRAPHICS_TEXT_RUN_H
#define GK3_GRAPHICS_TEXT_RUN_H

#include "common/scummsys.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"

namespace Gk3 {

class BlitFx;
class Font;

class TextRun {
public:
	TextRun(Font *font, int target, const Point *origin, int mode, const char *text, int32 length, const Rect *clip);

	void draw(const BlitFx *fx);
	bool advanceLine();
	bool skipLine();
	bool clipLine();

private:
	void drawChinese();

	Font *_font;
	int _targetSprite;
	Point _origin;
	Point _cursor;
	Rect _glyphSource;
	Rect _clipRect;
	int32 _textPos;
	int32 _lineIndex;
	int32 _textLength;
	const char *_text;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_TEXT_RUN_H
