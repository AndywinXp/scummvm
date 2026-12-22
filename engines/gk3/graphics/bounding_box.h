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

#ifndef GK3_GRAPHICS_BOUNDING_BOX_H
#define GK3_GRAPHICS_BOUNDING_BOX_H

#include "common/scummsys.h"

#include "gk3/base/vec3.h"

namespace Gk3 {

class BoundingBox {
public:
	BoundingBox();
	BoundingBox(const Vec3 *minimum, const Vec3 *maximum);

	BoundingBox &unionWith(const BoundingBox &other);

	Vec3 min;
	Vec3 max;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_BOUNDING_BOX_H
