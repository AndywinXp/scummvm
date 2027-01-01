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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECT_BLIT_NOISE_H
#define VIDEO_QUICKTIME_MODERN_EFFECT_BLIT_NOISE_H

#include "common/scummsys.h"

namespace QuickTimeModern {

/**
 * The table of 64 rows of 64 offsets (-24 to 23) that the 16 bit cross fade of
 * the releases from 4.1.2 on shifts down by two bits and adds to the weight of
 * every pixel. The pixel at (x, y) takes the offset of row y % 64 and column
 * x % 64.
 */
const int8 *effectBlitNoise();

} // End of namespace QuickTimeModern

#endif
