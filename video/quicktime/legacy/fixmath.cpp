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

#include "video/quicktime/legacy/fixmath.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/common/timemap.h"

namespace QuickTimeLegacy {

namespace {

const int64 kInt32Min = -2147483647 - 1;
const int64 kInt32Max = 2147483647;

// The quotient of an unsigned division whose result is a 32 bit number. The original divides
// with the processor instruction, which faults for a zero divisor or a larger quotient.
Fixed unsignedQuotient(uint64 dividend, uint32 divisor) {
	if (divisor == 0)
		return (Fixed)0xFFFFFFFFu;

	uint64 quotient = dividend / divisor;
	return quotient > 0xFFFFFFFFu ? (Fixed)0xFFFFFFFFu : (Fixed)(uint32)quotient;
}

} // End of anonymous namespace

FixMath::FixMath(QuickTime::Version version) : _mulDivRounds(version >= QuickTime::kVersion2_01) {
}

int32 FixMath::mulDiv(int32 value, int32 multiplier, int32 divisor) const {
	return QuickTime::legacyMulDiv(value, multiplier, divisor, _mulDivRounds);
}

Fixed FixMath::timeScaleFactor(int32 destinationScale, uint32 sourceScale, uint32 mediaRate) const {
	return QuickTime::legacyTimeScaleFactor(destinationScale, sourceScale, mediaRate);
}

Fixed FixMath::fixedMul(Fixed a, Fixed b) const {
	return QuickTime::legacyFixedMul(a, b);
}

Fixed FixMath::fixedMulRounded(Fixed a, Fixed b) const {
	return QuickTime::mulFixed16(a, b);
}

Fixed FixMath::fixedMul30(Fixed a, Fixed b) const {
	return QuickTime::mulFixed30(a, b);
}

Fixed FixMath::safeMulDiv(int32 divisor, int32 multiplicand1, int32 multiplicand2) const {
	Fixed saturated = multiplicand2 < 0 ? -1 : 1;
	int64 product = (int64)multiplicand1 * multiplicand2;

	// The guard of the original looks at the high half of the product only
	int32 high = (int32)(product >> 32);
	if (high > divisor || high < (int32)(0u - (uint32)divisor))
		return saturated;

	if (divisor == 0)
		return saturated;

	int64 quotient = product / divisor;
	if (quotient < kInt32Min || quotient > kInt32Max)
		return saturated;

	uint32 result = (uint32)(int32)quotient;
	if (quotient >= 0 && product % divisor != 0)
		result++;

	return (Fixed)result;
}

Fixed FixMath::fromInt16(uint32 value, uint32 divisor) const {
	return unsignedQuotient((uint64)value << 16, divisor);
}

Fixed FixMath::fromInt8_24(uint32 value, uint32 divisor) const {
	return unsignedQuotient((uint64)value << 24, divisor);
}

} // End of namespace QuickTimeLegacy
