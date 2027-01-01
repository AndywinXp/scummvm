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

#ifndef VIDEO_QUICKTIME_MODERN_SPRITE_COVERAGE_H
#define VIDEO_QUICKTIME_MODERN_SPRITE_COVERAGE_H

#include "common/scummsys.h"

#include "video/quicktime/common/atoms.h"
#include "video/quicktime/modern/compositor.h"

namespace QuickTimeModern {

/**
 * Work out which pixels of a picture of the run length codec ('rle ') its data
 * writes.
 *
 * The codec draws into the picture that is already there and leaves a pixel
 * alone when the data skips it, which is how the pictures of sprites get
 * their transparent places. The decoders of the library give a picture that is
 * whole, so the places that the data skips have to be found in the data: this
 * reads the rows the way the codec does, without decoding a pixel, and says for
 * each pixel whether the data writes it.
 *
 * The codec also answers a hit test on the data, which says that a point is on
 * the picture when the data writes the pixel there, and in a picture of
 * indexes when the index of the pixel is not 0. That answer is the second matte.
 *
 * @param description  The description of the picture: its size and depth.
 * @param data         The compressed picture.
 * @param drawn        Receives a matte the size of the picture, 255 for a pixel
 *                     that the data writes and 0 for one that it skips; left
 *                     empty when the data writes every pixel, when the picture
 *                     is not of the run length codec or of a depth that it has
 *                     rows for, and when the data is damaged.
 * @param shape        Receives a matte of the pixels that a hit test finds, 255
 *                     for a hit; empty when every pixel is one, and when the
 *                     codec has no hit test for the depth of the picture.
 */
void buildImageCoverage(const QuickTime::SampleDescription &description, const byte *data, uint32 size, Matte &drawn, Matte &shape);

} // End of namespace QuickTimeModern

#endif
