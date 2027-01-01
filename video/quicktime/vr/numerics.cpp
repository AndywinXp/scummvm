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

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

float degreesToRadians(float degrees, bool folded) {
	if (folded)
		return (float)((double)degrees * 0.017453292519943334);

	return (float)((double)degrees * 3.1415926535898 * 0.005555555555555556);
}

float radiansToDegrees(float radians, bool folded) {
	int32 fixed;

	if (folded)
		fixed = ftol32((double)radians * 57.295779513082195 * 65536.0);
	else
		fixed = ftol32((double)radians * 0.31830988618378997 * 180.0 * 65536.0);

	return (float)((double)fixed * (double)1.52587890625e-05f);
}

} // End of namespace QuickTimeVr
