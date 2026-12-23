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
#include "gk3/base/rect.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/sheep/sheep_blinker.h"

namespace Gk3 {

SpriteBlinker::SpriteBlinker(const char *spriteNameOn, const char *spriteNameOff, const Point &position, int32 period) : Blinker(period), _spriteNameOn(spriteNameOn), _spriteNameOff(spriteNameOff), _spriteOn(0), _spriteOff(0), _offscreenSprite(0), _position(position), _endPosition(position) {
}

SpriteBlinker::~SpriteBlinker() {
	if (g_engine && !g_engine->isInFatalError() && _offscreenSprite) {
		g_engine->releaseSpriteRef(_offscreenSprite);
		g_engine->getSpriteTable()->destroy(g_engine->getSpriteObject(_offscreenSprite));
	}
}

void SpriteBlinker::setSpriteName(const char *name) {
	_spriteNameOn = name;
	_spriteOn = g_engine->getSprite(_spriteNameOn.c_str(), 0, 0);
}

void SpriteBlinker::draw(bool state) {
	if (!_spriteOn || !_spriteOff)
		loadSprites();

	Rect rect(_position.x, _position.y, _endPosition.x, _endPosition.y);

	g_engine->addDirtyRect(&rect);

	int secondarySprite = g_engine->getSecondarySprite();
	Point zeroPoint(0, 0);

	rect = g_engine->clientToScreenRect(&rect);
	g_engine->blitSprite(_offscreenSprite, secondarySprite, &zeroPoint, &rect, nullptr);
	g_engine->blitSprite(_offscreenSprite, state ? _spriteOn : _spriteOff, &zeroPoint, nullptr, nullptr);

	Point destination(rect.left, rect.top);

	g_engine->blitSprite(secondarySprite, _offscreenSprite, &destination, nullptr, nullptr);
}

void SpriteBlinker::loadSprites() {
	_spriteOn = g_engine->getSprite(_spriteNameOn.c_str(), 0, 0);
	_spriteOff = g_engine->getSprite(_spriteNameOff.c_str(), 0, 0);

	const Point *size = g_engine->getSpriteSize(_spriteOn);
	int32 width = size->x;
	int32 height = size->y;

	_endPosition.x = width + _position.x;
	_endPosition.y = height + _position.y;

	Common::String offscreenName = Common::String::format("%s#Offscreen", _spriteNameOn.c_str());

	_offscreenSprite = g_engine->createSprite(offscreenName.c_str(), width, height, 0);
	g_engine->getSpriteObject(_offscreenSprite)->setVisible(false);
}

SheepBlinker::SheepBlinker() : SpriteBlinker("microsheep1", "microsheep2", Point(1, 48), 20) {
}

void SheepBlinker::setPreloading(bool preloading) {
	setSpriteName(preloading ? "microsheep3" : "microsheep1");
}

} // End of namespace Gk3
