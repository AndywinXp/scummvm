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

#ifndef GK3_INTERFACE_PLATE_H
#define GK3_INTERFACE_PLATE_H

#include "common/str.h"

#include "gk3/interface/cycler_control.h"

namespace Gk3 {

class ClassInfo;
class HotSpotSpec;
class Persist;
class PlateSpec;
class SpecBase;

class Plate : public CyclerControl {
public:
	explicit Plate(const PlateSpec &spec);
	explicit Plate(const HotSpotSpec &spec);
	explicit Plate(int dynamicCtor);
	~Plate() override;

	bool isPixelOpaque(const Point *point) override;
	int onLeftClick(const Point *point, int buttons) override;
	int onMouseMoveWithButtons(const Point *point, const Point *delta, int buttons) override;

	void setFromSpec(const SpecBase *spec);

	const Common::String &getName() const { return _name; }
	int getNoun() const { return _noun; }
	int getDefaultVerb() const { return _defVerb; }
	int getType() const { return _type; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(Plate *object, Persist *persist, int version);
	static Plate *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::String _name;
	int _noun;
	int _defVerb;
	int _type;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_PLATE_H
