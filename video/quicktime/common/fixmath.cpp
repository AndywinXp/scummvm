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

#include "video/quicktime/common/fixmath.h"

namespace QuickTime {

namespace {

const uint32 kMinInt32 = 0x80000000u;

// The Toolbox routines add a power of two to the exact quotient or product in double precision and
// read the result from the mantissa: the sum is rounded to the nearest (ties to even) at the
// position of the lowest bit that is kept. The same double operations give the same numbers.
struct Biased {
	union {
		double value;
		uint64 bits;
	};

	// The bits above the 32 low bits of the mantissa are the sign of an overflow
	bool overflowed() const { return ((uint32)(bits >> 32) & 0x000FFFFF) != 0; }

	// The mantissa bits below the exponent, one position up from the result
	uint32 magnitude() const { return (uint32)bits >> 1; }
};

inline uint32 negate(uint32 value) {
	return 0u - value;
}

} // End of anonymous namespace

Fixed fixMul(Fixed a, Fixed b) {
	if (a == 0 || b == 0)
		return 0;

	if (a == (Fixed)kMinInt32 || b == (Fixed)kMinInt32)
		return (Fixed)kMinInt32;

	bool negative = ((uint32)a ^ (uint32)b) & 0x80000000u;
	int32 absoluteA = a < 0 ? -a : a;
	int32 absoluteB = b < 0 ? -b : b;

	volatile double accumulator = (double)absoluteA;
	accumulator = accumulator * 2.3283064365386963e-10; // 2^-32
	accumulator = accumulator * (double)absoluteB;
	accumulator = accumulator + 34359738368.0; // 2^35

	Biased result;
	result.value = accumulator;
	if (result.overflowed())
		return negative ? (Fixed)kMinInt32 : 0x7FFFFFFF;

	uint32 magnitude = result.magnitude();
	return negative ? (Fixed)negate(magnitude) : (Fixed)magnitude;
}

Fixed fixDiv(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return numerator >= 0 ? 0x7FFFFFFF : (Fixed)kMinInt32;

	bool negative = ((uint32)numerator ^ (uint32)denominator) & 0x80000000u;
	int32 absoluteNumerator = numerator == (int32)kMinInt32 ? 0x7FFFFFFF : numerator;
	int32 absoluteDenominator = denominator == (int32)kMinInt32 ? 0x7FFFFFFF : denominator;

	if (absoluteNumerator < 0)
		absoluteNumerator = -absoluteNumerator;

	if (absoluteDenominator < 0)
		absoluteDenominator = -absoluteDenominator;

	Biased result;
	result.value = (double)absoluteNumerator / (double)absoluteDenominator + 34359738368.0;
	if (result.overflowed())
		return negative ? (Fixed)kMinInt32 : 0x7FFFFFFF;

	uint32 magnitude = result.magnitude();
	return negative ? (Fixed)negate(magnitude) : (Fixed)magnitude;
}

Fixed fixRatio(int16 numerator, int16 denominator) {
	if (denominator == 0)
		return numerator < 0 ? (Fixed)kMinInt32 : 0x7FFFFFFF;

	// The magnitudes are 16 bit values: the most negative one stays negative
	bool negative = ((uint16)numerator ^ (uint16)denominator) & 0x8000;
	int16 absoluteNumerator = numerator < 0 ? (int16)-numerator : numerator;
	int16 absoluteDenominator = denominator < 0 ? (int16)-denominator : denominator;

	Biased result;
	result.value = (double)absoluteNumerator / (double)absoluteDenominator + 34359738368.0;
	if (result.overflowed())
		return negative ? (Fixed)kMinInt32 : 0x7FFFFFFF;

	uint32 magnitude = result.magnitude();
	return negative ? (Fixed)negate(magnitude) : (Fixed)magnitude;
}

Fixed fracMul(Fract a, Fixed b) {
	if (a == 0 || b == 0)
		return 0;

	uint32 absoluteA = a < 0 ? negate((uint32)a) : (uint32)a;
	uint32 absoluteB = b < 0 ? negate((uint32)b) : (uint32)b;

	volatile double accumulator = (double)(int32)absoluteA;
	accumulator = accumulator * 8.673617379884035e-19; // 2^-60
	accumulator = accumulator * (double)(int32)absoluteB;
	accumulator = accumulator + 2097152.0; // 2^21

	Biased result;
	result.value = accumulator;
	bool sameSign = (a ^ b) >= 0;
	if (result.overflowed())
		return (Fixed)(kMinInt32 - (sameSign ? 1 : 0));

	uint32 magnitude = (uint32)result.bits >> 1;
	return sameSign ? (Fixed)magnitude : (Fixed)negate(magnitude);
}

Fract fracDiv(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return (Fract)(kMinInt32 - ((numerator & (int32)kMinInt32) == 0 ? 1 : 0));

	bool negative = ((uint32)numerator ^ (uint32)denominator) & 0x80000000u;
	uint32 absoluteNumerator = numerator < 0 ? negate((uint32)numerator) : (uint32)numerator;
	uint32 absoluteDenominator = denominator < 0 ? negate((uint32)denominator) : (uint32)denominator;

	volatile double quotient = (double)(int32)absoluteNumerator;
	quotient = quotient / (double)(int32)absoluteDenominator;
	quotient = quotient + 2097152.0; // 2^21

	Biased result;
	result.value = quotient;
	if (result.overflowed())
		return (Fract)(kMinInt32 - (negative ? 0 : 1));

	uint32 magnitude = (uint32)result.bits >> 1;
	return negative ? (Fract)negate(magnitude) : (Fract)magnitude;
}

Fract fix2Frac(Fixed value) {
	uint32 magnitude = value < 0 ? negate((uint32)value) : (uint32)value;
	bool negative = value < 0;

	if (magnitude & 0xFFFE0000u)
		return (Fract)(kMinInt32 - (negative ? 0 : 1));

	return negative ? (Fract)((uint32)-16384 * magnitude) : (Fract)(magnitude << 14);
}

Fixed frac2Fix(Fract value) {
	return ((value >> 13) + 1) >> 1;
}

int16 fixRound(Fixed value) {
	int32 scaled = value >> 15;
	int32 rounded = (scaled + 1) >> 1;
	if (scaled > 0 && (int16)rounded < 0)
		rounded = (int32)(((uint32)rounded & 0xFFFF0000u) | 0x7FFFu);

	return (int16)rounded;
}

int32 fix2Long(Fixed value) {
	return ((value >> 15) + 1) >> 1;
}

Fixed long2Fix(int32 value) {
	bool negative = value < 0;
	uint32 magnitude = negative ? negate((uint32)value) : (uint32)value;

	if (magnitude & 0xFFFF8000u)
		return (Fixed)(kMinInt32 - (negative ? 0 : 1));

	return negative ? (Fixed)((uint32)-65536 * magnitude) : (Fixed)(magnitude << 16);
}

int32 mulDiv(int32 value, int32 multiplier, int32 divisor, bool round) {
	if (divisor == 0)
		return (int32)kMinInt32;

	uint32 negatives = 0;
	uint32 magnitudeDivisor = (uint32)divisor;
	uint32 magnitudeValue = (uint32)value;
	uint32 magnitudeMultiplier = (uint32)multiplier;

	if (divisor < 0) {
		negatives++;
		magnitudeDivisor = negate(magnitudeDivisor);
	}

	if (value < 0) {
		negatives++;
		magnitudeValue = negate(magnitudeValue);
	}

	if (multiplier < 0) {
		negatives++;
		magnitudeMultiplier = negate(magnitudeMultiplier);
	}

	uint64 product = (uint64)magnitudeValue * magnitudeMultiplier;
	if ((uint32)(product >> 32) >= ((magnitudeDivisor + 1) >> 1))
		return (int32)kMinInt32;

	uint32 quotient = (uint32)(product / magnitudeDivisor);
	uint32 remainder = (uint32)(product % magnitudeDivisor);
	if (round && (uint64)remainder * 2 >= magnitudeDivisor)
		quotient++;

	return (negatives & 1) ? (int32)~quotient : (int32)quotient;
}

int32 divideWide(int64 numerator, int32 denominator) {
	bool negative = numerator < 0;
	uint64 magnitude = negative ? 0 - (uint64)numerator : (uint64)numerator;
	uint32 divisor = (uint32)denominator;
	if (denominator < 0) {
		negative = !negative;
		divisor = negate(divisor);
	}

	// The rounding half is added before the test of the range
	magnitude += divisor >> 1;
	if (magnitude >= ((uint64)divisor << 31))
		return negative ? (int32)kMinInt32 : 0x7FFFFFFF;

	const uint32 quotient = (uint32)(magnitude / divisor);
	return negative ? (int32)negate(quotient) : (int32)quotient;
}

uint32 squareRootWide(uint64 value) {
	uint64 root = 0;
	uint64 remainder = 0;
	uint64 bits = value;

	// The digit by digit method, two bits of the number at a time
	for (int i = 0; i < 32; i++) {
		remainder = (remainder << 2) | (bits >> 62);
		bits <<= 2;
		root <<= 1;

		const uint64 trial = root * 2 + 1;
		if (trial <= remainder) {
			remainder -= trial;
			root++;
		}
	}

	if (remainder > root && root != 0xFFFFFFFFu)
		root++;

	return (uint32)root;
}

uint32 hypotenuse(int32 x, int32 y) {
	if (x == 0)
		return y < 0 ? negate((uint32)y) : (uint32)y;

	if (y == 0)
		return x < 0 ? negate((uint32)x) : (uint32)x;

	return squareRootWide((uint64)((int64)x * x) + (uint64)((int64)y * y));
}

Fixed mulFixed16(Fixed a, Fixed b) {
	int64 product = (int64)a * (int64)b;
	return (Fixed)(uint32)((product + 0x8000) >> 16);
}

Fixed mulFixed30(Fixed a, Fixed b) {
	int64 product = (int64)a * (int64)b;
	return (Fixed)(uint32)((product + 0x20000000) >> 30);
}

Fixed mulFixed16TowardZero(Fixed a, Fixed b) {
	int64 product = (int64)a * (int64)b;
	uint32 result = (uint32)(product >> 16);
	if (product < 0 && (product & 0xFFFF) != 0)
		result++;

	return (Fixed)result;
}

} // End of namespace QuickTime
