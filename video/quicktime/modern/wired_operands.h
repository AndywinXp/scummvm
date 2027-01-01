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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_OPERANDS_H
#define VIDEO_QUICKTIME_MODERN_WIRED_OPERANDS_H

#include "common/system.h"

#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

// The operands of the general, date, movie and typed groups, which several source files make.

/**
 * The movie that an operand is for: the movie of the engine in QuickTime 3.0, the movie that the
 * `targ` atoms of the operand name from QuickTime 4.1.2 on (the movie of the engine when it names none).
 */
ModernMovie *wiredTargetMovie(WiredContext &context, const WiredActionList &actions, WiredAtom valueAtom);

/**
 * The number of a date and time operand (7 to 12 for the universal time, 13 to 18 for the local one,
 * each the day, month, year, hours, minutes and seconds).
 */
float wiredDateOperand(int32 operand, const TimeDate &date);

/** The number that a text makes, 0 for a text that is not a number. */
float wiredTextToNumber(const Common::String &text);

/**
 * The number that the movie keeps as the operand of the movie in a `plug` item of its user data, which
 * is `movieid=` and the number in decimal; 0 for a movie that has none.
 */
int32 wiredMovieId(const ModernMovie &movie);

/** The name that a `plug` item `moviename=` of the user data of the movie gives, empty for a movie that has none. */
Common::String wiredMovieName(const ModernMovie &movie);

/** The operands of the strings (10240 to 10243) and of the arithmetic (8192 to 8201), which QuickTime 5 has. */
void registerWiredTypedOperands(WiredEngine &engine);

} // End of namespace QuickTimeModern

#endif
