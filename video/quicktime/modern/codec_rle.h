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


#ifndef VIDEO_QUICKTIME_MODERN_CODEC_RLE_H
#define VIDEO_QUICKTIME_MODERN_CODEC_RLE_H

#include "common/scummsys.h"
#include "graphics/surface.h"

namespace QuickTimeModern {

class IndexedDevice;

/**
 * Decode a sample of Animation (RLE) with 16 or 24 bit colours straight into a
 * device of 256 colours, as the decoder does when the destination is one.
 *
 * The pixels that the sample skips are left as they are. Every colour is
 * replaced by one of the four entries that the lookup of the device holds for
 * it: the first one when the picture is not dithered, else the one that the
 * place of the pixel gives it. Data of 16 bits repeats a pattern of 4 by 4
 * pixels, with the rows counted from the first row of the sample and the
 * columns from the memory of the destination; data of 24 bits repeats one of 2
 * by 2.
 *
 * @param depth        The bits of a colour of the data: 16 or 24.
 * @param dither       Whether the transfer mode is a dithering copy.
 * @param destination  The surface of the device, one index to a byte; the
 *                     first pixel is the corner of the image.
 * @param device       The colour table of the device and its lookup.
 * @param column       The column of the picture where the first pixel of the
 *                     destination lies, for a destination that is a buffer
 *                     drawn there later.
 * @return false for a sample that is not a frame of the format; the
 *         destination is left as it was
 */
bool decodeRleIndexed(const byte *data, uint32 size, uint depth, bool dither, Graphics::Surface &destination, const IndexedDevice &device, int column);

} // End of namespace QuickTimeModern

#endif
