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

#ifndef GK3_SHEEP_SHEEP_BLINKER_H
#define GK3_SHEEP_SHEEP_BLINKER_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/point.h"
#include "gk3/graphics/blinker.h"

namespace Gk3 {

class SpriteBlinker : public Blinker {
public:
	SpriteBlinker(const char *spriteNameOn, const char *spriteNameOff, const Point &position, int32 period);
	~SpriteBlinker() override;

	void draw(bool state) override;

	void setSpriteName(const char *name);
	void loadSprites();

private:
	Common::String _spriteNameOn;
	Common::String _spriteNameOff;
	int _spriteOn;
	int _spriteOff;
	int _offscreenSprite;
	Point _position;
	Point _endPosition;
};

class SheepBlinker : public SpriteBlinker {
public:
	SheepBlinker();

	virtual void setPreloading(bool preloading);
};

} // End of namespace Gk3

#endif // GK3_SHEEP_SHEEP_BLINKER_H
