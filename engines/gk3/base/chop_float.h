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
// Integer arithmetic only, so the results do not depend on the compiler, the platform or the FPU state:
// the exact result truncated toward zero, finite overflow clamped to +-FLT_MAX, infinities and NaN as in IEEE,
// a zero result keeps the sign of the exact result (an exact zero sum is +0).

enum ChopOperandKind {
	CHOP_FINITE = 0,
	CHOP_ZERO = 1,
	CHOP_INFINITY = 2,
	CHOP_NAN = 3
};

struct ChopOperand {
	uint32 kind;
	uint32 sign;
	uint64 mant; // 53 bits (bit 52 set) for finite nonzero values
	int32 exp;   // value = mant * 2^exp
	uint64 bits;
};

inline int32 chopBitLength64(uint64 value) {
	int32 length = 0;

	if (value >> 32) {
		length += 32;
		value >>= 32;
	}

	if (value >> 16) {
		length += 16;
		value >>= 16;
	}

	if (value >> 8) {
		length += 8;
		value >>= 8;
	}

	if (value >> 4) {
		length += 4;
		value >>= 4;
	}

	if (value >> 2) {
		length += 2;
		value >>= 2;
	}

	if (value >> 1) {
		length += 1;
		value >>= 1;
	}

	return length + (int32)value;
}

inline void chopUnpack(double value, ChopOperand &operand) {
	uint64 bits;

	memcpy(&bits, &value, sizeof(bits));
	operand.bits = bits;
	operand.sign = (uint32)(bits >> 63);
	operand.mant = 0;
	operand.exp = 0;

	uint32 biased = (uint32)(bits >> 52) & 0x7FF;
	uint64 fraction = bits & 0x000FFFFFFFFFFFFFULL;

	if (biased == 0x7FF) {
		operand.kind = fraction ? CHOP_NAN : CHOP_INFINITY;
		return;
	}

	operand.kind = CHOP_FINITE;

	if (biased != 0) {
		operand.exp = (int32)biased - 1075;
		operand.mant = fraction | (1ULL << 52);
		return;
	}

	if (fraction == 0) {
		operand.kind = CHOP_ZERO;
		return;
	}

	int32 shift = 53 - chopBitLength64(fraction);

	operand.mant = fraction << shift;
	operand.exp = -1074 - shift;
}

inline float chopBitsToFloat(uint32 bits) {
	float result;

	memcpy(&result, &bits, sizeof(result));
	return result;
}

inline uint32 chopNanBits(uint64 doubleBits) {
	return 0x7FC00000u | ((uint32)(doubleBits >> 63) << 31) | (uint32)((doubleBits >> 29) & 0x3FFFFF);
}

// High 64 bits of the 128 bit product: with factors of at least 2^52 it has at least 41 bits, enough for the truncation to 24 bits.
inline uint64 chopMultiplyHigh64(uint64 left, uint64 right) {
	uint64 left0 = left & 0xFFFFFFFFULL;
	uint64 left1 = left >> 32;
	uint64 right0 = right & 0xFFFFFFFFULL;
	uint64 right1 = right >> 32;
	uint64 p00 = left0 * right0;
	uint64 p01 = left0 * right1;
	uint64 p10 = left1 * right0;
	uint64 p11 = left1 * right1;
	uint64 middle = (p00 >> 32) + (p01 & 0xFFFFFFFFULL) + (p10 & 0xFFFFFFFFULL);

	return p11 + (p01 >> 32) + (p10 >> 32) + (middle >> 32);
}

// Float bits of the magnitude (value * 2^exp) truncated toward zero, with the given sign.
inline uint32 chopPack(uint32 sign, uint64 value, int32 exp) {
	uint32 signBit = sign << 31;

	if (value == 0)
		return signBit;

	int32 length = chopBitLength64(value);
	int32 top = length - 1 + exp;

	if (top > 127)
		return signBit | 0x7F7FFFFFu;

	if (top >= -126) {
		uint32 mantissa = length > 24 ? (uint32)(value >> (length - 24)) : (uint32)(value << (24 - length));

		return signBit | ((uint32)(top + 127) << 23) | (mantissa & 0x7FFFFFu);
	}

	int32 shift = -(exp + 149);
	uint32 units;

	if (shift >= 64)
		units = 0;
	else if (shift >= 0)
		units = (uint32)(value >> shift);
	else
		units = (uint32)(value << -shift);

	return signBit | units;
}

inline float chopToFloat(double value) {
	ChopOperand operand;

	chopUnpack(value, operand);

	if (operand.kind == CHOP_NAN)
		return chopBitsToFloat(chopNanBits(operand.bits));

	if (operand.kind == CHOP_INFINITY)
		return chopBitsToFloat((operand.sign << 31) | 0x7F800000u);

	if (operand.kind == CHOP_ZERO)
		return chopBitsToFloat(operand.sign << 31);

	return chopBitsToFloat(chopPack(operand.sign, operand.mant, operand.exp));
}

inline float chopFromInt(int32 value) {
	uint32 magnitude = value < 0 ? 0u - (uint32)value : (uint32)value;

	return chopBitsToFloat(chopPack(value < 0 ? 1 : 0, magnitude, 0));
}

inline float chopAdd(double left, double right) {
	ChopOperand a;
	ChopOperand b;

	chopUnpack(left, a);
	chopUnpack(right, b);

	if (a.kind != CHOP_FINITE || b.kind != CHOP_FINITE) {
		if (a.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(a.bits));

		if (b.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(b.bits));

		if (a.kind == CHOP_INFINITY || b.kind == CHOP_INFINITY) {
			if (a.kind == CHOP_INFINITY && b.kind == CHOP_INFINITY && a.sign != b.sign)
				return chopBitsToFloat(0xFFC00000u);

			return chopBitsToFloat(((a.kind == CHOP_INFINITY ? a.sign : b.sign) << 31) | 0x7F800000u);
		}

		if (a.kind == CHOP_ZERO && b.kind == CHOP_ZERO)
			return chopBitsToFloat((a.sign & b.sign) << 31);

		const ChopOperand &nonZero = a.kind == CHOP_ZERO ? b : a;

		return chopBitsToFloat(chopPack(nonZero.sign, nonZero.mant, nonZero.exp));
	}

	bool leftIsLarger = a.exp > b.exp || (a.exp == b.exp && a.mant >= b.mant);
	const ChopOperand &big = leftIsLarger ? a : b;
	const ChopOperand &small = leftIsLarger ? b : a;
	int32 distance = big.exp - small.exp;

	// Ten guard bits below the 53 bit mantissas; bits of the smaller operand that fall off the end only matter as a "sticky" borrow.
	uint64 bigValue = big.mant << 10;
	uint64 smallValue = small.mant << 10;
	uint64 sticky = 0;

	if (distance >= 64) {
		sticky = 1;
		smallValue = 0;
	} else if (distance > 0) {
		sticky = (smallValue & ((1ULL << distance) - 1)) != 0 ? 1 : 0;
		smallValue >>= distance;
	}

	uint64 result;

	if (big.sign == small.sign) {
		result = bigValue + smallValue;
	} else {
		result = bigValue - smallValue - sticky;

		if (result == 0)
			return chopBitsToFloat(0);
	}

	return chopBitsToFloat(chopPack(big.sign, result, big.exp - 10));
}

inline float chopSub(double left, double right) {
	uint64 bits;

	memcpy(&bits, &right, sizeof(bits));
	bits ^= 1ULL << 63;
	memcpy(&right, &bits, sizeof(right));
	return chopAdd(left, right);
}

inline float chopMul(double left, double right) {
	ChopOperand a;
	ChopOperand b;

	chopUnpack(left, a);
	chopUnpack(right, b);

	uint32 sign = a.sign ^ b.sign;

	if (a.kind != CHOP_FINITE || b.kind != CHOP_FINITE) {
		if (a.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(a.bits));

		if (b.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(b.bits));

		if (a.kind == CHOP_INFINITY || b.kind == CHOP_INFINITY) {
			if (a.kind == CHOP_ZERO || b.kind == CHOP_ZERO)
				return chopBitsToFloat(0xFFC00000u);

			return chopBitsToFloat((sign << 31) | 0x7F800000u);
		}

		return chopBitsToFloat(sign << 31);
	}

	// Floats widened to double have 29 zero low bits: their product is exact in 64 bits.
	if (((a.mant | b.mant) & 0x1FFFFFFFULL) == 0)
		return chopBitsToFloat(chopPack(sign, (a.mant >> 29) * (b.mant >> 29), a.exp + b.exp + 58));

	return chopBitsToFloat(chopPack(sign, chopMultiplyHigh64(a.mant, b.mant), a.exp + b.exp + 64));
}

inline float chopDiv(double left, double right) {
	ChopOperand a;
	ChopOperand b;

	chopUnpack(left, a);
	chopUnpack(right, b);

	uint32 sign = a.sign ^ b.sign;

	if (a.kind != CHOP_FINITE || b.kind != CHOP_FINITE) {
		if (a.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(a.bits));

		if (b.kind == CHOP_NAN)
			return chopBitsToFloat(chopNanBits(b.bits));

		if (a.kind == CHOP_INFINITY) {
			if (b.kind == CHOP_INFINITY)
				return chopBitsToFloat(0xFFC00000u);

			return chopBitsToFloat((sign << 31) | 0x7F800000u);
		}

		if (b.kind == CHOP_INFINITY)
			return chopBitsToFloat(sign << 31);

		if (b.kind == CHOP_ZERO) {
			if (a.kind == CHOP_ZERO)
				return chopBitsToFloat(0xFFC00000u);

			return chopBitsToFloat((sign << 31) | 0x7F800000u);
		}

		return chopBitsToFloat(sign << 31);
	}

	// The quotient of two mantissas in [2^52, 2^53) is in (0.5, 2): every path below yields at least 30 fractional bits (25 are needed).
	if (((a.mant | b.mant) & 0x1FFFFFFFULL) == 0)
		return chopBitsToFloat(chopPack(sign, ((a.mant >> 29) << 38) / (b.mant >> 29), a.exp - b.exp - 38));

	uint64 quotient = a.mant / b.mant;
	uint64 remainder = a.mant - quotient * b.mant;

	for (int32 i = 0; i < 3; i++) {
		remainder <<= 10;

		uint64 digit = remainder / b.mant;

		remainder -= digit * b.mant;
		quotient = (quotient << 10) | digit;
	}

	return chopBitsToFloat(chopPack(sign, quotient, a.exp - b.exp - 30));
}

} // End of namespace Gk3

#endif
