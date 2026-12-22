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

#ifndef GK3_GRAPHICS_DECOMPOSED_TRANSFORM_H
#define GK3_GRAPHICS_DECOMPOSED_TRANSFORM_H

#include "common/scummsys.h"

#include "gk3/base/matrix4x3.h"
#include "gk3/base/quaternion.h"
#include "gk3/base/vec3.h"

namespace Gk3 {

class DecomposedTransform {
public:
	DecomposedTransform();

	void fromMatrix(const Matrix4x3 *matrix);
	void interpolate(float t, const DecomposedTransform *other, DecomposedTransform *out) const;
	void interpolateToMatrix(float t, const DecomposedTransform *other, Matrix4x3 *outMatrix) const;
	void interpolateWithMatrix(float t, const Matrix4x3 *matrix, Matrix4x3 *outMatrix) const;
	void toMatrix(Matrix4x3 *outMatrix) const;

	Vec3 scale;
	Quaternion rotation;
	Vec3 translation;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_DECOMPOSED_TRANSFORM_H
