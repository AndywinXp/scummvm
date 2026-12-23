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

#ifndef GK3_INTERFACE_PLATE_SPEC_H
#define GK3_INTERFACE_PLATE_SPEC_H

#include "gk3/base/point.h"
#include "gk3/interface/spec_base.h"

namespace Gk3 {

class PlateSpec : public SpecBase {
public:
	PlateSpec();
	PlateSpec(const PlateSpec &other);

	PlateSpec &operator=(const PlateSpec &other);
	bool operator==(const PlateSpec &other) const;

	Common::String toString() const;
	bool persist(Persist *persist, const char *label);
	bool persistFields(Persist *persist);

	bool hidden;
	Point pos;
	int cycleType;
	int32 frameCount;
	int32 frameRate;
	bool startAnim;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_PLATE_SPEC_H
