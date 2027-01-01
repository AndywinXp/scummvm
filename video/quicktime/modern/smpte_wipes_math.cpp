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

#include "common/scummsys.h"
#include "common/util.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace SmpteWipes {

namespace {

// The identifiers of the wipes, in the order that the random choice indexes them: four families that the group numbers 501 to 504 pick from
const int kWipeCount = 133;
const int kSecondFamilyStart = 35;
const int kThirdFamilyStart = 61;
const int kFourthFamilyStart = 100;

const int32 kWipeIDs[kWipeCount + 1] = {
	1, 2, 3, 4, 5, 6, 7, 8, 21, 22, 23, 24, 25, 26, 41, 42, 43, 44, 45, 46, 47, 48, 61, 62,
	63, 64, 65, 66, 67, 68, 71, 72, 73, 74, 101,
	102, 103, 104, 105, 106, 107, 108, 109, 110, 111, 112, 113, 114, 119, 120, 121, 122, 123, 124, 125, 127, 128, 129,
	130, 131, 201,
	202, 203, 204, 205, 206, 207, 211, 212, 213, 214, 221, 222, 223, 224, 225, 226, 227, 228, 231, 232, 233, 234, 235,
	236, 241, 242, 243, 244, 245, 246, 251, 252, 253, 254, 261, 262, 263, 264, 301,
	302, 303, 304, 305, 306, 310, 311, 312, 313, 314, 315, 316, 317, 320, 321, 322, 323, 324, 325, 326, 327, 328, 329,
	340, 341, 342, 343, 344, 345, 350, 351, 352, 353,
	0 // the word that follows the last family, which the choice of the fourth family can reach
};

uint32 nextRandom(uint32 *seed) {
	const uint32 rotated = (*seed << 31) | (*seed >> 1);
	const uint32 result = rotated ^ ((rotated & 0x80000000u) != 0 ? 0x23000000u : 0u);
	*seed = result;
	return result;
}

// The fixed point arithmetic of the shape code: a quotient is rounded to the nearest
int32 roundedDivide(int64 dividend, int32 divisor) {
	const bool negative = (dividend < 0) != (divisor < 0);
	const uint64 magnitude = dividend < 0 ? (uint64)(-dividend) : (uint64)dividend;
	const uint64 by = divisor < 0 ? (uint64)(-(int64)divisor) : (uint64)divisor;
	if (by == 0)
		return negative ? (int32)0x80000000u : 0x7FFFFFFF;

	const uint64 quotient = (magnitude + (by >> 1)) / by;
	if (quotient > 0x7FFFFFFFu)
		return negative ? (int32)0x80000000u : 0x7FFFFFFF;

	return negative ? -(int32)quotient : (int32)quotient;
}

// The sine and cosine of the Toolbox: a polynomial in each eighth of the circle, evaluated with one rounding for every operation.
// The angle is in radians as a 16.16 number; an eighth of the circle is 0xC910 and a quarter 0x19220.
struct Octant {
	uint32 number;
	double argument;
	double square;
};

Octant makeOctant(uint32 number, uint32 remainder) {
	Octant result;
	result.number = number & 7u;
	volatile double argument = (result.number & 1u) != 0 ? (double)(int32)(0x19220u - remainder) : (double)(int32)remainder;
	argument = argument * 7.62939453125e-06;
	volatile double square = argument * argument;
	result.argument = argument;
	result.square = square;
	return result;
}

Octant octantOfSine(int32 radians) {
	if (radians < 0) {
		const uint32 magnitude = 0u - (uint32)radians;
		return makeOctant(magnitude / 0xC910u + 4u, magnitude % 0x19220u);
	}

	return makeOctant((uint32)(radians / 0xC910), (uint32)(radians % 0x19220));
}

Octant octantOfCosine(int32 radians) {
	const uint32 magnitude = radians < 0 ? 0u - (uint32)radians : (uint32)radians;
	return makeOctant(magnitude / 0xC910u, magnitude % 0x19220u);
}

// The two polynomials: the sine goes up from 0 and the cosine down from 1
int32 oddPolynomial(const Octant &octant) {
	volatile double accumulator = octant.square * 0.2598898155860769;
	accumulator = accumulator - 1.3328129532011865;
	accumulator = accumulator * octant.square;
	accumulator = accumulator + 1.9999899949540323;
	accumulator = accumulator * octant.argument;
	accumulator = accumulator + 4194304.0;
	union {
		double value;
		uint64 bits;
	} stored;
	stored.value = accumulator;
	return (int32)(uint32)stored.bits;
}

int32 evenPolynomial(const Octant &octant) {
	volatile double accumulator = octant.square * -0.08702605744713808;
	accumulator = accumulator + 0.666500711384623;
	accumulator = accumulator * octant.square;
	accumulator = accumulator - 1.999995791183554;
	accumulator = accumulator * octant.square;
	accumulator = accumulator + 4194305.0;
	union {
		double value;
		uint64 bits;
	} stored;
	stored.value = accumulator;
	return (int32)(uint32)stored.bits;
}

} // End of anonymous namespace

int32 multiplyDivide(int32 first, int32 second, int32 divisor) {
	return roundedDivide((int64)first * second, divisor);
}

int32 fractMultiply(int32 first, int32 second) {
	return (int32)(((int64)first * second + 0x20000000) >> 30);
}

int32 fractDivide(int32 dividend, int32 divisor) {
	return roundedDivide((int64)dividend << 30, divisor);
}

int32 fracSin(int32 radians) {
	const Octant octant = octantOfSine(radians);
	switch (octant.number) {
	case 0:
	case 3:
		return oddPolynomial(octant);
	case 4:
	case 7:
		return (int32)(0u - (uint32)oddPolynomial(octant));
	case 1:
	case 2:
		return evenPolynomial(octant);
	default:
		return (int32)(0u - (uint32)evenPolynomial(octant));
	}
}

int32 fracCos(int32 radians) {
	const Octant octant = octantOfCosine(radians);
	switch (octant.number) {
	case 0:
	case 7:
		return evenPolynomial(octant);
	case 3:
	case 4:
		return (int32)(0u - (uint32)evenPolynomial(octant));
	case 1:
	case 6:
		return oddPolynomial(octant);
	default:
		return (int32)(0u - (uint32)oddPolynomial(octant));
	}
}

Fixed x2Fix(double value) {
	union {
		double number;
		uint64 bits;
	} converted;
	converted.number = value;

	const bool negative = (converted.bits >> 63) != 0;
	converted.bits &= ~(UINT64_C(1) << 63);
	const uint32 high = (uint32)(converted.bits >> 32);
	const Fixed saturated = negative ? (Fixed)0x80000000u : 0x7FFFFFFF;

	if ((high & 0x7FF00000u) == 0x7FF00000u)
		return saturated;

	if ((high & 0x7FF00000u) == 0)
		return 0;

	converted.number += 34359738368.0;
	if (((uint32)(converted.bits >> 32) & 0xFFFFFu) != 0)
		return saturated;

	const uint32 magnitude = (uint32)converted.bits >> 1;
	return negative ? (Fixed)(0u - magnitude) : (Fixed)magnitude;
}

double fix2Double(Fixed value) {
	return (double)value * 0.0000152587890625;
}

// The square root of a 64 bit number, rounded to the nearest whole number
uint32 compSquareRoot(uint64 value) {
	uint64 root = 0;
	uint64 remainder = value;
	uint64 bit = UINT64_C(1) << 62;
	while (bit > remainder)
		bit >>= 2;

	while (bit != 0) {
		if (remainder >= root + bit) {
			remainder -= root + bit;
			root = (root >> 1) + bit;
		} else {
			root >>= 1;
		}

		bit >>= 2;
	}

	if (remainder > root && root != 0xFFFFFFFFu)
		root++;

	return (uint32)root;
}

void blockMove(const int32 *from, int32 *to, uint32 bytes) {
	memmove(to, from, bytes);
}

int16 intersectLines(const LineSegment *first, const LineSegment *second, int32 *intersection) {
	const int32 dy1 = first->y2 - first->y1;
	const int32 dx1 = first->x2 - first->x1;
	const int32 dy2 = second->y2 - second->y1;
	const int32 dx2 = second->x2 - second->x1;
	const int32 absDx1 = dx1 < 0 ? -dx1 : dx1;
	const int32 absDx2 = dx2 < 0 ? -dx2 : dx2;
	const int32 extent1 = absDx1 < dy1 ? absDx1 : dy1;
	const int32 extent2 = absDx2 < dy2 ? absDx2 : dy2;
	int32 start;
	int32 delta;

	if (extent2 >= extent1) {
		if (absDx2 > dy2) {
			start = first->y1 + multiplyDivide(second->x1 - first->x1, dy2, dx2);
			delta = first->y2 + multiplyDivide(second->x1 - first->x2, dy2, dx2) - start;
			if (delta == 0)
				return (int16)(2 * (second->y1 == start));

			intersection[0] = multiplyDivide(second->y1 - start, dx1, delta) + first->x1;
			intersection[1] = multiplyDivide(intersection[0] - second->x1, dy2, dx2) + second->y1;
			return 1;
		}

		start = first->x1 + multiplyDivide(second->y1 - first->y1, dx2, dy2);
		delta = first->x2 + multiplyDivide(second->y1 - first->y2, dx2, dy2) - start;
		if (delta == 0)
			return (int16)(2 * (second->x1 == start));

		intersection[1] = multiplyDivide(second->x1 - start, dy1, delta) + first->y1;
		intersection[0] = multiplyDivide(intersection[1] - second->y1, dx2, dy2) + second->x1;
		return 1;
	}

	if (absDx1 > dy1) {
		start = multiplyDivide(first->x1 - second->x1, dy1, dx1) + second->y1;
		delta = second->y2 + multiplyDivide(first->x1 - second->x2, dy1, dx1) - start;
		if (delta == 0)
			return (int16)(2 * (first->y1 == start));

		intersection[0] = multiplyDivide(first->y1 - start, dx2, delta) + second->x1;
		intersection[1] = multiplyDivide(intersection[0] - first->x1, dy1, dx1) + first->y1;
		return 1;
	}

	start = multiplyDivide(first->y1 - second->y1, dx1, dy1) + second->x1;
	delta = second->x2 + multiplyDivide(first->y1 - second->y2, dx1, dy1) - start;
	if (delta == 0)
		return (int16)(2 * (first->x1 == start));

	intersection[1] = multiplyDivide(first->x1 - start, dy2, delta) + second->y1;
	intersection[0] = multiplyDivide(intersection[1] - first->y1, dx1, dy1) + first->x1;
	return 1;
}

Fixed scaledDistance(Fixed dx, Fixed dy, Fixed scale) {
	const double realDx = fix2Double(dx);
	const double realDy = fix2Double(dy);
	return fixMul(x2Fix(sqrt(realDx * realDx + realDy * realDy)), scale);
}

uint8 isRectCorner(const int32 *point, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom) {
	const int32 x = point[0];
	const int32 y = point[1];
	return (uint8)((x == rectLeft || x == rectRight) && (y == rectTop || y == rectBottom));
}

uint8 isOnRectEdgeLine(const int32 *point, int32 rectLeft, int32 rectTop, int32 rectRight, int32 rectBottom) {
	return (uint8)(point[0] == rectLeft || point[0] == rectRight || point[1] == rectTop || point[1] == rectBottom);
}

// The random number of QuickDraw that the 3.0 wipes draw from: a 16 bit number from a seed that every user of the numbers shares and that
// starts at 1
static int16 quickDrawRandom(uint32 *seed) {
	const uint32 low = (uint16)(16807u * *seed);
	const uint32 high = ((2u * (16807u * (*seed >> 16) + ((16807u * (uint16)*seed) >> 16))) >> 16) + ((((16807u * *seed) >> 16) & 0x7FFFu) << 16);
	const int32 reduced = (int32)(high + low - 0x7FFFFFFFu);
	*seed = reduced < 0 ? high + low : (uint32)reduced;
	const int16 result = (int16)(*seed & 0xFFFFu);
	return result == (int16)0x8000 ? 0 : result;
}

int32 pickRandomWipeID(Version version, uint32 *seed, int16 group) {
	int32 wipeIDs[kWipeCount + 1];
	memcpy(wipeIDs, kWipeIDs, sizeof(wipeIDs));

	// QuickTime 5 swaps the first two wipes of the list
	if (version >= kVersion5_02) {
		wipeIDs[0] = 2;
		wipeIDs[1] = 1;
	}

	// Before 4.1.2 the 16 bit number is taken with its sign
	const uint32 random = (version >= kVersion4_12 ? nextRandom(seed) : (uint32)(int32)quickDrawRandom(seed)) & 0x7FFFFFFFu;
	switch (group) {
	case 501:
		return wipeIDs[random % 34];
	case 502:
		return wipeIDs[kSecondFamilyStart + random % 26];
	case 503:
		return wipeIDs[kThirdFamilyStart + random % 39];
	case 504:
		return wipeIDs[kFourthFamilyStart + random % 34];
	default:
		return wipeIDs[random % kWipeCount];
	}
}

int32 buildWipePath(Version version, int32 wipeID, int32 *mode, Fixed percent, int32 left, int32 top, int32 right, int32 bottom, int32 *path,
		uint32 *seed) {
	if (percent == 0) {
		path[0] = 1;
		path[1] = 0;
		return 2;
	}

	if (percent == 0x10000) {
		if (*mode == 1) {
			path[0] = 1;
			path[1] = 0;
			return 2;
		}

		const int32 rectangle[11] = {1, 4, 0, left, top, right, top, right, bottom, left, bottom};
		memcpy(path, rectangle, sizeof(rectangle));
		return 11;
	}

	int32 id = wipeID;
	if (id == 409)
		id = pickRandomWipeID(version, seed, 0);

	if (id >= 501 && id <= 504)
		id = pickRandomWipeID(version, seed, (int16)id);

	if (id > 0 && id < 100)
		return buildBarWipePath(version, left, top, right, bottom, id, mode, percent, path);

	if (id > 100 && id < 200)
		return buildIrisWipePath(version, left, top, right, bottom, id, mode, percent, path);

	if (id > 200 && id < 300)
		return buildClockWipePath(version, left, top, right, bottom, id, mode, percent, path);

	if (id > 300 && id < 400)
		return buildMatrixWipePath(version, left, top, right, bottom, id, mode, percent, path);

	return 0;
}

} // End of namespace SmpteWipes

} // End of namespace QuickTimeModern
