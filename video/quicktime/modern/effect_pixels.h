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

#ifndef VIDEO_QUICKTIME_MODERN_EFFECT_PIXELS_H
#define VIDEO_QUICKTIME_MODERN_EFFECT_PIXELS_H

#include "common/endian.h"
#include "graphics/surface.h"

namespace QuickTimeModern {

/**
 * The levels of the channels of the pictures that an effect makes: 8 bits in a
 * picture of 32 bits, 5 in a picture of 16 bits.
 */
struct EffectLevels {
	int scale;       // The highest level.
	int colorShift;  // How far the 16 bit numbers of a colour go down to be levels.
	int bytes;       // The bytes of a pixel.
	bool green6;     // The green of a 16 bit pixel has 6 bits.

	explicit EffectLevels(const Graphics::Surface &surface) : scale(surface.format.bytesPerPixel == 2 ? 31 : 255),
		colorShift(surface.format.bytesPerPixel == 2 ? 11 : 8), bytes(surface.format.bytesPerPixel), green6(surface.format.gBits() == 6) {}
};

/**
 * The channels of a pixel and the part of it that an effect that works on the
 * levels keeps as it is: the alpha byte of a 32 bit pixel, the top bit of a 555
 * one.
 */
struct EffectChannels {
	uint32 red;
	uint32 green;
	uint32 blue;
	uint32 kept;
};

/**
 * Read the channels of a pixel, with the blue byte first in a 32 bit one. A 565
 * pixel is taken as a 555 one: the lowest bit of its green is dropped.
 */
inline EffectChannels effectUnpack(const byte *pixel, const EffectLevels &levels) {
	EffectChannels channels;
	if (levels.bytes == 4) {
		channels.blue = pixel[0];
		channels.green = pixel[1];
		channels.red = pixel[2];
		channels.kept = pixel[3];
	} else {
		const uint32 word = READ_UINT16(pixel);
		const uint32 narrowed = levels.green6 ? ((word & 0xFFC1) >> 1) : word;
		channels.blue = word & 0x1F;
		channels.green = (narrowed >> 5) & 0x1F;
		channels.red = (narrowed >> 10) & 0x1F;
		channels.kept = levels.green6 ? 0 : (word & 0x8000);
	}

	return channels;
}

/**
 * Write the channels of a pixel: the green of a 565 pixel has the lowest bit of
 * the 555 one again.
 */
inline void effectPack(byte *pixel, uint32 red, uint32 green, uint32 blue, uint32 kept, const EffectLevels &levels) {
	if (levels.bytes == 4) {
		pixel[0] = (byte)blue;
		pixel[1] = (byte)green;
		pixel[2] = (byte)red;
		pixel[3] = (byte)kept;
	} else {
		const uint32 word = blue | kept | (red << 10) | (green << 5);
		WRITE_UINT16(pixel, (uint16)(levels.green6 ? ((word & 0x3F) | ((word & 0xFFE0) << 1)) : word));
	}
}

} // End of namespace QuickTimeModern

#endif
