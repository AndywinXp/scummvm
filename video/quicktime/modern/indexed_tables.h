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

#ifndef VIDEO_QUICKTIME_MODERN_INDEXED_TABLES_H
#define VIDEO_QUICKTIME_MODERN_INDEXED_TABLES_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The colour table that a display of 1, 2, 4 or 8 bits has by default: black
 * and white, four greys, the sixteen colours of the system palette and its 256
 * colours.
 *
 * @param depth  1, 2, 4 or 8.
 * @return the red, green and blue bytes of its 2, 4, 16 or 256 entries
 */
const byte *defaultIndexedPalette(uint depth);

/**
 * The inverse table of the default colour table of a depth: for every cell of
 * a cube of 16 steps for each channel (red varies the slowest, blue the
 * fastest) the entry of the palette that the system finds nearest to it.
 *
 * @return 4096 entries
 */
const byte *defaultInverseTable(uint depth);

} // End of namespace QuickTimeModern

#endif
