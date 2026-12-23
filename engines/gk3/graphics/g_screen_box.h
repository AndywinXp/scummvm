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

#ifndef GK3_GRAPHICS_G_SCREEN_BOX_H
#define GK3_GRAPHICS_G_SCREEN_BOX_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/graphics/g_auto_sprite.h"

namespace Gk3 {

class Font;
class HideCursor;

class GScreenBox {
public:
	GScreenBox();
	virtual ~GScreenBox();

	virtual void show();
	virtual void hide();

	void setFont(Font *font);
	void setBackground(int sprite);
	void setOverlay(int sprite, const Point *position);
	void setScreenState(bool state);

protected:
	Font *_font;
	Common::String _text;
	Point _textPos;
	int _backgroundSprite;
	int _overlaySprite;
	Rect _boxRect;
	Rect _overlayRect;
	GAutoSprite _composedSprite;
	GAutoSprite _savedSecondary;
	GAutoSprite _savedPrimary;
	Common::Array<byte> _savedPrimaryAlpha;
	HideCursor *_hideCursor;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_SCREEN_BOX_H
