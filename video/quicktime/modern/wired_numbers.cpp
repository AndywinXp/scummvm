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

#include "common/util.h"

#include "video/quicktime/modern/wired_numbers.h"

namespace QuickTimeModern {

int64 wiredTruncateToInt64(double value) {
	if (value >= -9223372036854775808.0 && value < 9223372036854775808.0)
		return (int64)value;

	return (int64)INT64_C(0x8000000000000000);
}

namespace {

int64 truncateToInt64(double value) {
	return wiredTruncateToInt64(value);
}

int32 truncateToInt32(double value) {
	return (int32)truncateToInt64(value);
}

union FloatBits {
	float value;
	uint32 bits;
};

bool isZeroOrNaN(double value) {
	// Unordered numbers compare equal to everything for the status flags that the original reads
	return !(value < 0.0 || value > 0.0);
}

} // End of anonymous namespace

int64 wiredRoundFloat(float value) {
	FloatBits raw;
	raw.value = value;
	double adjusted = (double)value;
	if (raw.bits <= 0x80000000u)
		adjusted += 0.5;
	else
		adjusted -= 0.5;

	return truncateToInt64(adjusted);
}

QuickTime::Fixed wiredDoubleToFixed(double value) {
	union {
		double value;
		uint64 bits;
	} number;

	number.value = value;
	const bool negative = (number.bits >> 63) != 0;
	number.bits &= UINT64_C(0x7FFFFFFFFFFFFFFF);

	const QuickTime::Fixed saturated = negative ? (QuickTime::Fixed)0x80000000u : 0x7FFFFFFF;
	const uint32 exponent = (uint32)(number.bits >> 32) & 0x7FF00000u;
	if (exponent == 0x7FF00000u)
		return saturated;

	if (exponent == 0)
		return 0;

	// The number is added to a power of two and the bits of the sum are read
	union {
		double value;
		uint64 bits;
	} biased;

	biased.value = number.value + 34359738368.0;
	if (((uint32)(biased.bits >> 32) & 0xFFFFFu) != 0)
		return saturated;

	const uint32 magnitude = (uint32)biased.bits >> 1;
	return negative ? (QuickTime::Fixed)(0u - magnitude) : (QuickTime::Fixed)magnitude;
}

double wiredApplyDeltaClampOrWrap(double value, int32 delta, uint8 flags, double minimum, double maximum) {
	double result = value;
	bool belowMinimum = false;
	bool aboveMaximum = false;

	if (flags & kWiredFlagDelta)
		result = (double)delta + value;

	if (result < minimum)
		belowMinimum = true;
	else if (result > maximum)
		aboveMaximum = true;

	if (flags & kWiredFlagWrap) {
		if (belowMinimum || aboveMaximum) {
			const double range = maximum - minimum;
			if (belowMinimum)
				result = maximum - (maximum - result - (range + 1.0) * (double)truncateToInt32((maximum - result) / (range + 1.0)));
			else
				result = result - minimum - (range + 1.0) * (double)truncateToInt32((result - minimum) / (range + 1.0)) + minimum;
		}
	} else if (belowMinimum) {
		result = minimum;
	} else if (aboveMaximum) {
		result = maximum;
	}

	return result;
}

int64 wiredScaleAndClampLong(int32 &out, int32 value, int32 delta, uint8 flags, bool hasMinimum, uint32 minimum, bool hasMaximum, int32 maximum, bool unsignedValue) {
	double converted;
	if (unsignedValue) {
		const uint32 low = hasMinimum ? minimum : 0;
		const uint32 high = hasMaximum ? (uint32)maximum : 0xFFFFFFFFu;
		converted = wiredApplyDeltaClampOrWrap((double)(uint32)value, delta, flags, (double)low, (double)high);
	} else {
		const int32 low = hasMinimum ? (int32)minimum : (int32)0x80000000u;
		const int32 high = hasMaximum ? maximum : 0x7FFFFFFF;
		converted = wiredApplyDeltaClampOrWrap((double)value, delta, flags, (double)low, (double)high);
	}

	const int64 result = truncateToInt64(converted);
	out = (int32)result;
	return result;
}

int64 wiredScaleAndClampShort(uint16 &out, uint16 value, int16 delta, uint8 flags, bool hasMinimum, uint16 minimum, bool hasMaximum, uint16 maximum, bool unsignedValue) {
	double input;
	double low;
	double high;
	if (unsignedValue) {
		input = (double)value;
		low = (double)(hasMinimum ? minimum : 0);
		high = (double)(hasMaximum ? maximum : 0xFFFF);
	} else {
		input = (double)(int16)value;
		low = (double)(hasMinimum ? (int16)minimum : (int16)-32768);
		high = (double)(hasMaximum ? (int16)maximum : (int16)32767);
	}

	const int64 result = truncateToInt64(wiredApplyDeltaClampOrWrap(input, delta, flags, low, high));
	out = (uint16)result;
	return result;
}

void wiredScaleLongUsingCurrent(int32 &value, uint8 flags, uint32 minimum, int32 maximum) {
	wiredScaleAndClampLong(value, value, 0, flags, true, minimum, true, maximum, false);
}

void wiredClampOrWrapFloat(float &value, uint8 flags, float minimum, float maximum, QuickTime::Version version) {
	if (version >= QuickTime::kVersion4_12) {
		// Range, distance and remainder are kept in extended precision (doubles stand for them), and a number
		// that is not one counts as "not greater" and as "less"
		if (flags & kWiredFlagWrap) {
			if (value > maximum || !(value >= minimum)) {
				const double range = (double)maximum - (double)minimum;
				double remainder;

				if (isZeroOrNaN(range)) {
					remainder = 0.0;
				} else {
					const double distance = !(value > maximum) ? (double)maximum - (double)value : (double)value - (double)minimum;
					const int32 quotient = truncateToInt32(distance / range);
					remainder = distance - range * (double)quotient;
				}

				if (!(value > maximum))
					value = (float)((double)maximum - remainder);
				else
					value = (float)(remainder + (double)minimum);
			}
		} else if (value > maximum) {
			value = maximum;
		} else if (!(value >= minimum)) {
			value = minimum;
		}

		return;
	}

	// Range and distance are stored as single precision numbers, as is the remainder
	if (flags & kWiredFlagWrap) {
		if (value > maximum || value < minimum) {
			const double rangeExact = (double)maximum - (double)minimum;
			const float range = (float)rangeExact;
			float remainder;

			if (rangeExact == 0.0) {
				remainder = 0.0f;
			} else {
				const float distance = value <= maximum ? (float)((double)maximum - (double)value) : (float)((double)value - (double)minimum);
				const int32 quotient = truncateToInt32((double)distance / (double)range);
				remainder = (float)((double)distance - (double)quotient * (double)range);
			}

			if (value <= maximum)
				value = (float)((double)maximum - (double)remainder);
			else
				value = (float)((double)remainder + (double)minimum);
		}
	} else if (value > maximum) {
		value = maximum;
	} else if (value < minimum) {
		value = minimum;
	}
}

Common::String wiredFormatFloat(float value, QuickTime::Version version) {
	// A number that is not one counts as whole
	bool wholeNumber = false;
	if (version >= QuickTime::kVersion4_12) {
		const double truncated = (double)truncateToInt32((double)value);
		wholeNumber = !(truncated < (double)value || truncated > (double)value);
	}

	Common::String text;
	if (wholeNumber)
		text = Common::String::format("%d", (int)(int32)wiredRoundFloat(value));
	else
		text = Common::String::format("%5.3f", (double)value);

	// The text is a string of at most 255 characters
	if (text.size() > 255)
		text = Common::String(text.c_str(), 255);

	return text;
}

} // End of namespace QuickTimeModern
