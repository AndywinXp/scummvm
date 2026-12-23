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
#include "gk3/sidney/sidney_the_site.h"

namespace Gk3 {

static const int32 kLargeTheOffsetX = -8;
static const int32 kLargeTheOffsetY = -39;
static const int32 kLargeSiteOffsetX = -35;
static const int32 kLargeSiteOffsetY = 15;
static const int32 kSmallTheOffsetX = -5;
static const int32 kSmallTheOffsetY = -14;
static const int32 kSmallSiteOffsetX = -12;
static const int32 kSmallSiteOffsetY = 4;

SidneyTheSite::SidneyTheSite() : _position(0, 0), _largeThe(0), _largeSite(0), _smallThe(0), _smallSite(0) {
	_primitiveType = kTypeTheSite;
	_largeThe = g_engine->getSprite("maplg_the", 0, 0);
	_largeSite = g_engine->getSprite("maplg_site", 0, 0);
	_smallThe = g_engine->getSprite("mapsm_the", 0, 0);
	_smallSite = g_engine->getSprite("mapsm_site", 0, 0);
}

SidneyTheSite::SidneyTheSite(int dynamicCtor) : SidneyPrimitive(dynamicCtor), _position(0, 0), _largeThe(0), _largeSite(0), _smallThe(0), _smallSite(0) {
}

SidneyTheSite::~SidneyTheSite() {
}

SidneyTheSite *SidneyTheSite::createInstance() {
	return new SidneyTheSite(0);
}

void SidneyTheSite::serializeFieldsCallback(SidneyTheSite *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void SidneyTheSite::serializeFields(Persist *persist, int version) {
	const int defaultSpriteHandle = 0;

	Persist::persistPointWithDefault(persist, "mPos", &_position.x);
	persist->persistSpriteHandle("mLargeThe", &_largeThe, &defaultSpriteHandle);
	persist->persistSpriteHandle("mLargeSite", &_largeSite, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallThe", &_smallThe, &defaultSpriteHandle);
	persist->persistSpriteHandle("mSmallSite", &_smallSite, &defaultSpriteHandle);
}

bool SidneyTheSite::isPoint() {
	return false;
}

bool SidneyTheSite::isLine() {
	return false;
}

bool SidneyTheSite::isCircle() {
	return false;
}

bool SidneyTheSite::isGrid() {
	return false;
}

bool SidneyTheSite::isSquare() {
	return false;
}

bool SidneyTheSite::isHexagram() {
	return false;
}

bool SidneyTheSite::containsPoint(const Point *point) {
	return false;
}

void SidneyTheSite::draw(GSurface *surface, int collisionPass, int selected) {
}

Point *SidneyTheSite::getSize(Point *result) {
	*result = _position;
	return result;
}

void SidneyTheSite::drawSprites(const GAutoSprite *destination) {
	if (_scale == 1) {
		Point position(kLargeTheOffsetX + _origin.x + _position.x, _origin.y + _position.y + kLargeTheOffsetY);

		g_engine->blitSprite(destination->getHandle(), _largeThe, &position, nullptr, nullptr);

		position = Point(kLargeSiteOffsetX + _origin.x + _position.x, _origin.y + _position.y + kLargeSiteOffsetY);

		g_engine->blitSprite(destination->getHandle(), _largeSite, &position, nullptr, nullptr);
	} else if (_scale == 4) {
		Point position(kSmallTheOffsetX + _position.x / 4, kSmallTheOffsetY + _position.y / 4);

		g_engine->blitSprite(destination->getHandle(), _smallThe, &position, nullptr, nullptr);

		position = Point(kSmallSiteOffsetX + _position.x / _scale, kSmallSiteOffsetY + _position.y / _scale);

		g_engine->blitSprite(destination->getHandle(), _smallSite, &position, nullptr, nullptr);
	}
}

void SidneyTheSite::setPosition(int32 x, int32 y) {
	_position.x = x;
	_position.y = y;
}

void SidneyTheSite::setPosition(const Point *point) {
	_position = *point;
}

void SidneyTheSite::moveBy(int32 deltaX, int32 deltaY) {
	_position.x += deltaX;
	_position.y += deltaY;
}

} // End of namespace Gk3
