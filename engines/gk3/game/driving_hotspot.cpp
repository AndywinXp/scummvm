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
#include "gk3/game/driving_hotspot.h"
#include "gk3/graphics/g_sprite.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/interface/sprite_control.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

DrivingHotspot::DrivingHotspot(int32 x, int32 y, const Common::String &spriteName, const Common::String &nodeName, int locationId, int visible) : _x(x), _y(y), _selectedName(spriteName), _locationName(nodeName) {
	_tooltipName = g_engine->getStringDefaultSection(spriteName.c_str(), true);
	_locationTag = locationId;
	_visible = visible;
	_mySprite = nullptr;
	_highlighted = 0;
	_blinking = 0;
}

DrivingHotspot::DrivingHotspot(int dynamicCtor) : _mySprite(nullptr), _locationTag(0), _visible(0), _highlighted(0), _blinking(0), _x(0), _y(0) {
}

DrivingHotspot::~DrivingHotspot() {
	delete _mySprite;
}

DrivingHotspot *DrivingHotspot::createInstance() {
	return new DrivingHotspot(0);
}

void DrivingHotspot::serializeFieldsCallback(DrivingHotspot *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void DrivingHotspot::serializeFields(Persist *persist, int version) {
	const int32 defaultZeroInt = 0;
	const int defaultLocation = 0;

	persist->persistInstanceReference("mySprite", (void **)&_mySprite, ClassInfo::findByName("SpriteControl"));
	persist->persistLocationName("locationTag", &_locationTag, &defaultLocation);
	Persist::persistValue(persist, "fVisible", (int32 *)&_visible);
	Persist::persistValue(persist, "fHighlighted", (int32 *)&_highlighted, &defaultZeroInt);
	Persist::persistValue(persist, "fBlinking", (int32 *)&_blinking, &defaultZeroInt);
	Persist::persistValue(persist, "x", &_x, &defaultZeroInt);
	Persist::persistValue(persist, "y", &_y, &defaultZeroInt);
	Persist::persistString(persist, "selectedName", &_selectedName);
	Persist::persistString(persist, "locationName", &_locationName);
	Persist::persistString(persist, "tooltipName", &_tooltipName);
}

Common::String DrivingHotspot::getSuffixedSpriteName() {
	Common::String name = _selectedName;

	name += "_ul";
	return name;
}

void DrivingHotspot::setHighlighted(bool highlighted) {
	if (highlighted) {
		if (!_highlighted) {
			Point position = getScaledPosition();

			_mySprite->setSprite(&position, g_engine->getSprite(_selectedName.c_str(), 0, 0));
			_highlighted = 1;
		}
	} else if (_highlighted) {
		Point position = getScaledPosition();
		Common::String name = getSuffixedSpriteName();

		_mySprite->setSprite(&position, g_engine->getSprite(name.c_str(), 0, 0));
		_highlighted = 0;
	}
}

void DrivingHotspot::createControl() {
	_mySprite = new SpriteControl();

	int handle = g_engine->getSprite(_selectedName.c_str(), 0, 0);
	GSprite *sprite = g_engine->getSpriteObject(handle);

	if (sprite->isLoaded()) {
		sprite->unlock();
		sprite->unload();
	}

	Common::String suffixedName = getSuffixedSpriteName();
	int suffixedHandle = g_engine->getSprite(suffixedName.c_str(), 0, 0);

	sprite->touch();

	Point size;

	size.x = g_engine->getScreenSize()->x * sprite->getSurface()->getWidth() / 640;
	sprite->touch();
	size.y = g_engine->getScreenSize()->y * sprite->getSurface()->getHeight() / 480;
	g_engine->resizeSprite(handle, &size, false);
	g_engine->resizeSprite(suffixedHandle, &size, false);
	_highlighted = 0;

	Point position = getScaledPosition();

	_mySprite->setSprite(&position, suffixedHandle);
	_mySprite->setToolTipText(_tooltipName.c_str());
}

Point DrivingHotspot::getScaledPosition() {
	Point position;

	position.x = g_engine->getScreenSize()->x * _x / 640;
	position.y = g_engine->getScreenSize()->y * _y / 480;
	return position;
}

} // End of namespace Gk3
