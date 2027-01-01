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

#include "video/quicktime/modern/synth_math.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

namespace {

const int32 kLog2Table[17] = {
	0x00000000, 0x00001663, 0x00002B80, 0x00003F78, 0x00005269, 0x0000646E,
	0x0000759D, 0x00008608, 0x000095C0, 0x0000A4D3, 0x0000B350, 0x0000C140,
	0x0000CEAE, 0x0000DBA4, 0x0000E829, 0x0000F446, 0x00010000};

const int32 kExp2Table[17] = {
	0x00010000, 0x00010B55, 0x0001172B, 0x00012387, 0x0001306F, 0x00013DEA,
	0x00014BFD, 0x00015AB0, 0x00016A09, 0x00017A11, 0x00018ACE, 0x00019C49,
	0x0001AE89, 0x0001C199, 0x0001D581, 0x0001EA4A, 0x00020000};

// A table lookup with a linear step between two entries, 12 bits of fraction below the index.
int32 interpolate(const int32 *table, uint32 fraction) {
	int32 low = table[fraction >> 12];
	int32 high = table[(fraction >> 12) + 1];
	int32 product = (int32)((uint32)(high - low) * (fraction & 0xFFF));
	return product / 4096 + low;
}

// The Toolbox adds a power of two to the result in double precision and reads the answer from
// the bits of the mantissa; the one rounding of that sum is the rounding of the result.
union Biased {
	double value;
	uint64 bits;
};

} // End of anonymous namespace

QuickTime::Fixed synthFixLog2(QuickTime::Fixed value) {
	int32 normalized = value;
	int32 exponent = 0;

	if (normalized <= 0)
		return (QuickTime::Fixed)0x80000000;

	while (normalized >= 0x20000) {
		normalized >>= 1;
		exponent += 0x10000;
	}

	while (normalized < 0x10000) {
		normalized *= 2;
		exponent -= 0x10000;
	}

	return (QuickTime::Fixed)((uint32)exponent + (uint32)interpolate(kLog2Table, (uint32)normalized & 0xFFFF));
}

QuickTime::Fixed synthFixExp2(QuickTime::Fixed value) {
	int32 integerPart = value >> 16;

	if (integerPart >= 16)
		return 0x7FFFFFFF;

	if (integerPart < -16)
		return 0;

	int32 scale = 0x10000;
	if (integerPart < 0)
		scale >>= -integerPart;
	else
		scale = (int32)((uint32)scale << integerPart);

	return QuickTime::fixMul(scale, interpolate(kExp2Table, (uint32)value & 0xFFFF));
}

QuickTime::Fixed synthFixPow(QuickTime::Fixed base, QuickTime::Fixed exponent) {
	return synthFixExp2(QuickTime::fixMul(synthFixLog2(base), exponent));
}

int32 synthFracCos(int32 radians) {
	uint32 magnitude = (uint32)radians;
	if (magnitude & 0x80000000)
		magnitude = 0u - magnitude;

	// The circle is split in eight arcs of a quarter turn each of 0xC910 and 0x19220 is a half turn
	uint32 octant = (magnitude / 0xC910) & 7;
	uint32 remainder = magnitude % 0x19220;

	volatile double argument = (octant & 1) ? (double)(int32)(0x19220 - remainder) : (double)(int32)remainder;
	argument = argument * 7.62939453125e-06;
	volatile double square = argument * argument;
	volatile double accumulator;

	if (octant == 0 || octant == 3 || octant == 4 || octant == 7) {
		accumulator = square * -0.08702605744713808;
		accumulator = accumulator + 0.666500711384623;
		accumulator = accumulator * square;
		accumulator = accumulator - 1.999995791183554;
		accumulator = accumulator * square;
		accumulator = accumulator + 4194305.0;
	} else {
		accumulator = square * 0.2598898155860769;
		accumulator = accumulator - 1.3328129532011865;
		accumulator = accumulator * square;
		accumulator = accumulator + 1.9999899949540323;
		accumulator = accumulator * argument;
		accumulator = accumulator + 4194304.0;
	}

	Biased stored;
	stored.value = accumulator;
	if (octant >= 2 && octant <= 5)
		return (int32)(0u - (uint32)stored.bits);

	return (int32)(uint32)stored.bits;
}

int32 synthMulDivRound(int32 value, int32 multiplier, int32 divisor) {
	bool negative = (value < 0) != (multiplier < 0);
	uint32 magnitudeValue = value < 0 ? 0u - (uint32)value : (uint32)value;
	uint32 magnitudeMultiplier = multiplier < 0 ? 0u - (uint32)multiplier : (uint32)multiplier;
	uint32 magnitudeDivisor = divisor < 0 ? 0u - (uint32)divisor : (uint32)divisor;

	if (divisor < 0)
		negative = !negative;

	uint64 product = (uint64)magnitudeValue * magnitudeMultiplier + (magnitudeDivisor >> 1);

	// A quotient of 2^31 and more does not fit, nor does a division by zero
	if (product >= ((uint64)magnitudeDivisor << 31))
		return negative ? (int32)0x80000000 : 0x7FFFFFFF;

	uint32 quotient = (uint32)(product / magnitudeDivisor);
	return negative ? (int32)(0u - quotient) : (int32)quotient;
}

int32 synthUnsignedMulDiv(uint32 a, uint32 b, uint32 divisor) {
	if (divisor != 0) {
		uint64 product = (uint64)a * b;
		if ((uint32)(product >> 32) < divisor)
			return (int32)(uint32)(product / divisor);
	}

	return 0x7FFFFFFF;
}

} // End of namespace QuickTimeModern
