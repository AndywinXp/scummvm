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

#ifndef GK3_BASE_MATRIX3X2_H
#define GK3_BASE_MATRIX3X2_H

#include "common/scummsys.h"

namespace Gk3 {

class Matrix3x2 {
public:
	void scale(float scaleX, float scaleY);
	const Matrix3x2 *multiply(const Matrix3x2 *other);
	void transformPoints(float *dst, const float *src, int32 count) const;

	float m00;
	float m01;
	float m10;
	float m11;
	float translateX;
	float translateY;
};

} // End of namespace Gk3

#endif // GK3_BASE_MATRIX3X2_H
