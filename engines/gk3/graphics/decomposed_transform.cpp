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

#include "gk3/graphics/decomposed_transform.h"

namespace Gk3 {

DecomposedTransform::DecomposedTransform() {
	scale.x = 1.0f;
	scale.y = 1.0f;
	scale.z = 1.0f;
	translation = Vec3::zero;
	rotation.x = 0.0f;
	rotation.y = 0.0f;
	rotation.z = 0.0f;
	rotation.w = 1.0f;
}

void DecomposedTransform::fromMatrix(const Matrix4x3 *matrix) {
	matrix->decompose(&scale.x, &rotation.x, &translation.x);
}

void DecomposedTransform::interpolate(float t, const DecomposedTransform *other, DecomposedTransform *out) const {
	rotation.slerp(t, &other->rotation.x, &out->rotation.x);

	float inverse = 1.0f - t;

	out->scale.x = t * other->scale.x + inverse * scale.x;
	out->scale.y = inverse * scale.y + t * other->scale.y;
	out->scale.z = inverse * scale.z + t * other->scale.z;
	out->translation.x = inverse * translation.x + t * other->translation.x;
	out->translation.y = inverse * translation.y + t * other->translation.y;
	out->translation.z = inverse * translation.z + t * other->translation.z;
}

void DecomposedTransform::interpolateToMatrix(float t, const DecomposedTransform *other, Matrix4x3 *outMatrix) const {
	DecomposedTransform out;

	interpolate(t, other, &out);
	out.toMatrix(outMatrix);
}

void DecomposedTransform::interpolateWithMatrix(float t, const Matrix4x3 *matrix, Matrix4x3 *outMatrix) const {
	DecomposedTransform other;
	DecomposedTransform out;

	other.fromMatrix(matrix);
	interpolate(t, &other, &out);
	out.toMatrix(outMatrix);
}

void DecomposedTransform::toMatrix(Matrix4x3 *outMatrix) const {
	outMatrix->compose(&scale.x, &rotation.x, &translation.x);
}

} // End of namespace Gk3
