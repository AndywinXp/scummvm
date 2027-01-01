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

#ifndef VIDEO_QUICKTIME_MODERN_DOUBLE_ROWS_H
#define VIDEO_QUICKTIME_MODERN_DOUBLE_ROWS_H

#include "common/rect.h"
#include "graphics/surface.h"

namespace QuickTimeModern {

/**
 * Draw a picture of 32 bits at exactly twice its size into a picture of 16 bits
 * as the image codec of 4.1.2 and 5.02 does.
 *
 * The converters write the doubled rows pair by pair. Which of two paths they
 * take depends on whether the first pixel of the target is the first or the
 * second of a pair of 16 bit pixels in memory (an odd column). Each source pixel
 * gives its own colour and the mean with the pixel at its right, and the rows
 * between are the means with the row below; the mean is taken on the 32 bit
 * words of the source before the colours are cut to five bits. The last row of
 * the source also writes a pixel more than the width of the picture on the
 * right, one that the target can hold. A target of 5-5-5 bits carries the two
 * high bits of green of a pixel into the mean that follows it.
 *
 * @param source      The picture, 4 bytes for each pixel in any order of channels.
 * @param sourceRect  The part of it that is drawn.
 * @param target      The picture of 16 bits, 5-5-5 or 5-6-5 bits for a colour.
 * @param targetRect  Where the part goes, twice as wide and as high; all of it
 *                    must be inside the target.
 * @param dither      Whether the colours are dithered with the ordered pattern of
 *                    four by four pixels.
 */
void drawDoubledTo16(const Graphics::Surface &source, const Common::Rect &sourceRect, Graphics::Surface &target, const Common::Rect &targetRect,
	bool dither);

} // End of namespace QuickTimeModern

#endif
