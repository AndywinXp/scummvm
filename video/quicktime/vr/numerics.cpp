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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/vr/numerics.h"

#include "common/endian.h"

namespace QuickTimeVr {

namespace {

const double kPi = 3.1415926535898;
const double kRadiansPerDegreeFolded = 0.017453292519943334;
const double kOneOver180 = 0.005555555555555556;

} // End of anonymous namespace

double degreesToRadiansExact(double degrees, bool folded) {
	if (folded)
		return degrees * kRadiansPerDegreeFolded;

	return degrees * kPi * kOneOver180;
}

float degreesToRadians(float degrees, bool folded) {
	return (float)degreesToRadiansExact((double)degrees, folded);
}

float linkDegreesToRadians(float degrees, bool folded) {
	if (folded)
		return (float)((double)degrees * kRadiansPerDegreeFolded);

	return (float)((double)degrees * kPi / 180.0);
}

float radiansToDegrees(float radians, bool folded) {
	int32 fixed;

	if (folded)
		fixed = ftol32((double)radians * 57.295779513082195 * 65536.0);
	else
		fixed = ftol32((double)radians * 0.31830988618378997 * 180.0 * 65536.0);

	return (float)((double)fixed * (double)1.52587890625e-05f);
}

float swapFloatBytes(float value) {
	uint32 bits;
	memcpy(&bits, &value, sizeof(bits));
	bits = SWAP_BYTES_32(bits);
	memcpy(&value, &bits, sizeof(bits));
	return value;
}

} // End of namespace QuickTimeVr
