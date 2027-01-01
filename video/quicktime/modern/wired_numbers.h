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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_NUMBERS_H
#define VIDEO_QUICKTIME_MODERN_WIRED_NUMBERS_H

#include "common/str.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

// The arithmetic of the parameters of wired actions: how a number that a movie states is rounded, moved
// by the number it has now, kept between its limits or wrapped around them.

/** The flags of a parameter (the `flag` atom with the index of the parameter, cut by what the action allows). */
enum WiredParameterFlag {
	kWiredFlagDelta = 2,    // the value is added to the one the property has now
	kWiredFlagWrap = 4,     // a value beyond the limits comes back from the other end
	kWiredFlagToggle = 8    // the value is 1 when the property is 0 now and 0 otherwise
};

/** A number cut to an integer the way the processor of the original does: a number that does not fit gives the smallest integer. */
int64 wiredTruncateToInt64(double value);

/** A number as the original rounds it to an integer: half is moved away from zero, then the fraction is cut. */
int64 wiredRoundFloat(float value);

/** A number as the 16.16 fixed number that the original makes of it: it saturates, and a number that is not one is 0 or saturates. */
QuickTime::Fixed wiredDoubleToFixed(double value);

/**
 * The value that a delta, the limits and the wrap flag make of a number.
 *
 * @param value  The number now, or the number that the action states when the delta flag is not set.
 * @param delta  Added to the value when the delta flag is set.
 */
double wiredApplyDeltaClampOrWrap(double value, int32 delta, uint8 flags, double minimum, double maximum);

/**
 * The same for a 32 bit integer; the result is the number before it was cut to 32 bits.
 *
 * @param unsignedValue  The integer is read as an unsigned one, and the limits that are not given are 0 and the largest unsigned number.
 */
int64 wiredScaleAndClampLong(int32 &out, int32 value, int32 delta, uint8 flags, bool hasMinimum, uint32 minimum, bool hasMaximum, int32 maximum, bool unsignedValue);

/** The same for a 16 bit integer. */
int64 wiredScaleAndClampShort(uint16 &out, uint16 value, int16 delta, uint8 flags, bool hasMinimum, uint16 minimum, bool hasMaximum, uint16 maximum, bool unsignedValue);

/** An integer that is kept between two limits as a signed number, and wrapped when the flags say so. */
void wiredScaleLongUsingCurrent(int32 &value, uint8 flags, uint32 minimum, int32 maximum);

/** A number that is kept between two limits, or wrapped around them: QuickTime 4 and later work out NaN as the x87 compares do. */
void wiredClampOrWrapFloat(float &value, uint8 flags, float minimum, float maximum, QuickTime::Version version);

/**
 * The text of a number: a whole number as an integer, any other as three decimals; QuickTime 3.0
 * writes three decimals always.
 */
Common::String wiredFormatFloat(float value, QuickTime::Version version);

} // End of namespace QuickTimeModern

#endif
