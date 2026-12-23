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

#ifndef GK3_BASE_CHOP_FLOAT_H
#define GK3_BASE_CHOP_FLOAT_H

#include "common/scummsys.h"

namespace Gk3 {

// Game logic that the original computes in 24 bit precision with rounding toward zero uses these
// helpers (each result is the exact result truncated to a float); everything else is IEEE nearest.

inline float chopPredecessor(float value) {
	uint32 bits;

	memcpy(&bits, &value, sizeof(bits));
	bits--;
	memcpy(&value, &bits, sizeof(value));
	return value;
}

inline float chopToFloat(double value) {
	if (value != value)
		return (float)value;

	double magnitude = value < 0.0 ? -value : value;
	float result;

	if (magnitude > 3.4028234663852886e38) {
		if (magnitude - magnitude != 0.0)
			return (float)value;

		result = 3.4028234663852886e38f;
	} else {
		result = (float)magnitude;

		if ((double)result > magnitude)
			result = chopPredecessor(result);
	}

	return value < 0.0 ? -result : result;
}

inline float chopFromInt(int32 value) {
	return chopToFloat((double)value);
}

inline float chopAdd(double left, double right) {
	double sum = left + right;
	double virtualRight = sum - left;
	double error = (left - (sum - virtualRight)) + (right - virtualRight);
	float result = chopToFloat(sum);

	if (error != 0.0 && result != 0.0f && sum - sum == 0.0 && (double)result == sum && (error < 0.0) != (sum < 0.0))
		result = chopPredecessor(result);

	return result;
}

inline float chopSub(double left, double right) {
	return chopAdd(left, -right);
}

inline float chopMul(double left, double right) {
	double product = left * right;
	double error = fma(left, right, -product);
	float result = chopToFloat(product);

	if (error != 0.0 && result != 0.0f && product - product == 0.0 && (double)result == product && (error < 0.0) != (product < 0.0))
		result = chopPredecessor(result);

	return result;
}

inline float chopDiv(double left, double right) {
	double quotient = left / right;
	double remainder = fma(-quotient, right, left);
	float result = chopToFloat(quotient);
	bool errorNegative = (remainder < 0.0) != (right < 0.0);

	if (remainder != 0.0 && result != 0.0f && quotient - quotient == 0.0 && (double)result == quotient && errorNegative != (quotient < 0.0))
		result = chopPredecessor(result);

	return result;
}

} // End of namespace Gk3

#endif
