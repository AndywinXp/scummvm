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

#include "gk3/base/matrix3x2.h"

namespace Gk3 {

void Matrix3x2::scale(float scaleX, float scaleY) {
	m00 = scaleX * m00;
	m01 = scaleY * m01;
	m10 = scaleX * m10;
	m11 = scaleY * m11;
	translateX = scaleX * translateX;
	translateY = scaleY * translateY;
}

const Matrix3x2 *Matrix3x2::multiply(const Matrix3x2 *other) {
	const Matrix3x2 previous = *this;

	m00 = previous.m01 * other->m10 + previous.m00 * other->m00;
	m01 = previous.m01 * other->m11 + previous.m00 * other->m01;
	m10 = previous.m11 * other->m10 + previous.m10 * other->m00;
	m11 = previous.m11 * other->m11 + previous.m10 * other->m01;
	translateX = previous.translateY * other->m10 + previous.translateX * other->m00 + other->translateX;
	translateY = previous.translateY * other->m11 + previous.translateX * other->m01 + other->translateY;
	return other;
}

void Matrix3x2::transformPoints(float *dst, const float *src, int32 count) const {
	for (int32 i = 0; i < count; i++) {
		float pointY = src[0] * m01 + m11 * src[1] + translateY;
		float pointX = src[0] * m00 + m10 * src[1] + translateX;

		dst[0] = pointX;
		dst[1] = pointY;
		dst += 2;
		src += 2;
	}
}

} // End of namespace Gk3
