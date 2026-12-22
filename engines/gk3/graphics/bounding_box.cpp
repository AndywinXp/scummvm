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

#include "gk3/graphics/bounding_box.h"

namespace Gk3 {

BoundingBox::BoundingBox() {
	min.x = 2147483648.0f;
	min.y = 2147483648.0f;
	min.z = 2147483648.0f;
	max.x = -2147483648.0f;
	max.y = -2147483648.0f;
	max.z = -2147483648.0f;
}

BoundingBox::BoundingBox(const Vec3 *minimum, const Vec3 *maximum) {
	min = *minimum;
	max = *maximum;
}

BoundingBox &BoundingBox::unionWith(const BoundingBox &other) {
	min = Vec3::minimum(min, other.min);
	max = Vec3::maximum(max, other.max);
	return *this;
}

} // End of namespace Gk3
