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

#ifndef GK3_GAME_DRIVING_HOTSPOT_H
#define GK3_GAME_DRIVING_HOTSPOT_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class SpriteControl;

class DrivingHotspot {
public:
	DrivingHotspot(int32 x, int32 y, const Common::String &spriteName, const Common::String &nodeName, int locationId, int visible);
	explicit DrivingHotspot(int dynamicCtor);
	~DrivingHotspot();

	void setHighlighted(bool highlighted);
	void createControl();
	Point getScaledPosition();
	Common::String getSuffixedSpriteName();

	int getLocationTag() const { return _locationTag; }
	int isVisible() const { return _visible; }
	void setVisible(int visible) { _visible = visible; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(DrivingHotspot *object, Persist *persist, int version);
	static DrivingHotspot *createInstance();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static ClassInfo *initClassInfo();

private:
	friend class DrivingLayer;

	SpriteControl *_mySprite;
	int _locationTag;
	int _visible;
	int _highlighted;
	int _blinking;
	int32 _x;
	int32 _y;
	Common::String _selectedName;
	Common::String _locationName;
	Common::String _tooltipName;
};

} // End of namespace Gk3

#endif // GK3_GAME_DRIVING_HOTSPOT_H
