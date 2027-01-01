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

#ifndef VIDEO_QUICKTIME_MODERN_CODEC_RPZA_H
#define VIDEO_QUICKTIME_MODERN_CODEC_RPZA_H

#include "common/array.h"
#include "graphics/surface.h"

namespace QuickTimeModern {

class IndexedDevice;

/**
 * The decoder of the Apple Video format (RPZA) that the modern releases run
 * when the destination holds 32 bit pixels.
 *
 * It is not the decoder that writes 15 bit pixels: it expands the 5 bit colours
 * of a block to 8 bits by shifting them (31 becomes 248) and blends the colours
 * between the two of a block on 8 bit channels. The picture is kept from one
 * sample to the next, because the blocks that a sample skips are the ones of
 * the sample before.
 */
class RpzaDecoder32 {
public:
	RpzaDecoder32(uint16 width, uint16 height);
	~RpzaDecoder32();

	/**
	 * Decode a sample into the picture.
	 *
	 * @return false for a sample that is not a frame of the format or that
	 *         reads beyond its data; the picture stays as it was
	 */
	bool decode(const byte *data, uint32 size);

	/**
	 * The picture, in the pixel format of the display: its size is the one of
	 * the image rounded up to whole blocks.
	 */
	const Graphics::Surface &picture() const { return _picture; }

private:
	uint16 _width;
	uint16 _height;
	Graphics::Surface _picture;
};

/**
 * Decode a sample of Apple Video straight into a device of 256 colours, as the
 * decoder does when the destination is one: it writes the entries of the dither
 * lookup of the device, and which of the four entries of a colour a pixel takes
 * depends on where the pixel is in its block (and, for a block of four colours,
 * in memory). A sample that is damaged leaves the destination as it was.
 *
 * @param destination  The surface of the device, one index to a byte.
 * @param device       The colour table of the device and its lookup.
 * @return false for a sample that is not a frame of the format or that reads
 *         beyond its data
 */
bool decodeRpzaIndexed(const byte *data, uint32 size, uint width, uint height, Graphics::Surface &destination, const IndexedDevice &device);

} // End of namespace QuickTimeModern

#endif
