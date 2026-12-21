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

#ifndef GK3_BASE_MATRIX4X3_H
#define GK3_BASE_MATRIX4X3_H

#include "common/scummsys.h"

namespace Gk3 {

class Matrix4x3 {
public:
	void translateBy(const float *translation);
	void swapYZ();
	void scale(float scaleX, float scaleY, float scaleZ);
	void rotateX(float angle);
	void rotateY(float angle);
	void rotateZ(float angle);
	const Matrix4x3 *multiply(const Matrix4x3 *other);
	void getEulerAngles(float *eulerX, float *eulerY, float *eulerZ) const;
	float *getYawPitchUnscaled(float *yaw, float *pitch) const;
	void compose(const float *scaleFactors, const float *rotationQuat, const float *translation);
	void transformPoints(float *dst, const float *src, int32 count, int32 stride) const;

	float *decompose(float *scaleFactors, float *rotationQuat, float *translation) const;
	void getYawPitch(float *yaw, float *pitch) const;
	void invert();

	float m00;
	float m01;
	float m02;
	float m10;
	float m11;
	float m12;
	float m20;
	float m21;
	float m22;
	float translateX;
	float translateY;
	float translateZ;

	static const Matrix4x3 identity;
};

} // End of namespace Gk3

#endif // GK3_BASE_MATRIX4X3_H
