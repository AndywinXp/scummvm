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
#include "gk3/graphics/g_auto_sprite.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/sidney/sidney_serpent.h"

namespace Gk3 {

SidneySerpent::SidneySerpent() : _position(0, 0), _largeSerpent(0), _smallSerpent(0) {
	_primitiveType = kTypeSerpent;
	_largeSerpent = g_engine->getSprite("serpent", 0, 0);
	_smallSerpent = g_engine->getSprite("serplitmap", 0, 0);
}

SidneySerpent::SidneySerpent(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _position(0, 0), _largeSerpent(0), _smallSerpent(0) {
}

SidneySerpent::~SidneySerpent() {
}

SidneySerpent *SidneySerpent::createInstance() {
	return new SidneySerpent(0);
}

void SidneySerpent::serializeFieldsCallback(SidneySerpent *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneySerpent::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;

	Persist::persistPointWithDefault(persist, "mPos", &_position.x);
	persist->persistSpriteHandle("mLargeSerpent", &_largeSerpent, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallSerpent", &_smallSerpent, &defaultSpriteHandle);
}

bool SidneySerpent::isPoint() {
	return false;
}

bool SidneySerpent::isLine() {
	return false;
}

bool SidneySerpent::isCircle() {
	return false;
}

bool SidneySerpent::isSquare() {
	return false;
}

bool SidneySerpent::isGrid() {
	return false;
}

bool SidneySerpent::isHexagram() {
	return false;
}

bool SidneySerpent::containsPoint(const Point *point) {
	return false;
}

void SidneySerpent::draw(GSurface *surface, int collisionPass, int selected) {
}

Point *SidneySerpent::getSize(Point *result) {
	result->x = _position.x;
	result->y = _position.y;
	return result;
}

void SidneySerpent::drawSprite(const GAutoSprite *destination) {
	if (_scale == 1) {
		Point position(_origin.x + _position.x, _origin.y + _position.y);

		g_engine->blitSprite(destination->getHandle(), _largeSerpent, &position, nullptr, nullptr);
	} else if (_scale == 4) {
		Point position(_position.x / 4, _position.y / 4);

		g_engine->blitSprite(destination->getHandle(), _smallSerpent, &position, nullptr, nullptr);
	}
}

void SidneySerpent::setPosition(int32 x, int32 y) {
	_position.x = x;
	_position.y = y;
}

void SidneySerpent::setPosition(const Point *point) {
	_position = *point;
}

void SidneySerpent::moveBy(int32 deltaX, int32 deltaY) {
	_position.x += deltaX;
	_position.y += deltaY;
}

} // End of namespace Gk3
