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

#ifndef VIDEO_QUICKTIME_MODERN_SOUND_MACE_TABLES_H
#define VIDEO_QUICKTIME_MODERN_SOUND_MACE_TABLES_H

#include "common/scummsys.h"

namespace QuickTimeModern {

enum {
	kMaceStepRows = 128   // the rows of the levels: the step size in steps of 16
};

/** How the step size moves after each code of two bits and of three. */
extern const int16 kMaceStepAdapt2[4];
extern const int16 kMaceStepAdapt3[8];

/**
 * The levels of the codes at a step size: for two bits the first two of the four, for three bits
 * the first four of the eight. The level of a code above the middle is minus one less the level of
 * its mirror.
 */
extern const int16 kMaceLevels2[kMaceStepRows][2];
extern const int16 kMaceLevels3[kMaceStepRows][4];

} // End of namespace QuickTimeModern

#endif
