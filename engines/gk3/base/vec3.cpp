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

#include "gk3/base/vec3.h"

namespace Gk3 {

const Vec3 Vec3::zero = { 0.0f, 0.0f, 0.0f };
const Vec3 Vec3::one = { 1.0f, 1.0f, 1.0f };
const Vec3 Vec3::huge = { 2147483648.0f, 2147483648.0f, 2147483648.0f };

Vec3 Vec3::minimum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = second.x >= first.x ? first.x : second.x;
	result.y = second.y >= first.y ? first.y : second.y;
	result.z = second.z >= first.z ? first.z : second.z;
	return result;
}

Vec3 Vec3::maximum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = first.x >= second.x ? first.x : second.x;
	result.y = first.y >= second.y ? first.y : second.y;
	result.z = first.z >= second.z ? first.z : second.z;
	return result;
}

} // End of namespace Gk3
