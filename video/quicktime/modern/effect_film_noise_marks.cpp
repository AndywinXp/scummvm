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

#include "video/quicktime/modern/effect_film_noise.h"

#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The grey pixel of a shade. The shades of a picture of 16 bits are levels of 5 bits, and a pixel of 565 has the lowest bit of the green again
uint32 greyPixel(byte shade, const Graphics::Surface &out) {
	if (out.format.bytesPerPixel == 2) {
		const uint32 word = (uint32)shade | ((uint32)shade << 5) | ((uint32)shade << 10);
		return out.format.gBits() == 6 ? ((word & 0x3F) | ((word & 0xFFE0) << 1)) : word;
	}

	return (uint32)shade | ((uint32)shade << 8) | ((uint32)shade << 16);
}

void putPixel(Graphics::Surface &out, int x, int y, uint32 color) {
	byte *pixel = static_cast<byte *>(out.getBasePtr(x, y));
	if (out.format.bytesPerPixel == 2)
		WRITE_UINT16(pixel, (uint16)color);
	else
		WRITE_LE_UINT32(pixel, color);
}

bool isInside(int x, int y, int width, int height) {
	return x >= 0 && x < width && y >= 0 && y < height;
}

// The mark moves to one of its eight neighbours, numbered clockwise from the right; 0 stays where it is
void step(int heading, int32 &x, int32 &y) {
	switch (heading) {
	case 1:
		x++;
		break;
	case 2:
		x++;
		y--;
		break;
	case 3:
		y--;
		break;
	case 4:
		y--;
		x--;
		break;
	case 5:
		x--;
		break;
	case 6:
		x--;
		y++;
		break;
	case 7:
		y++;
		break;
	case 8:
		y++;
		x++;
		break;
	default:
		break;
	}
}

} // End of anonymous namespace

// Specks of dust: dark grey lines that wander at random from a start point, their grey going lighter or darker. A speck is only drawn
// when the draw 0 of (50 - density) comes up, and the first draw that misses ends the dust of the frame.
void FilmNoiseState::drawDust(Graphics::Surface &out, int width, int height, const Parameters &parameters) {
	const bool levels5 = out.format.bytesPerPixel == 2;
	for (int16 index = 0; index < parameters.dustDensity; index++) {
		if (draw((int16)(50 - (int16)parameters.dustDensity)))
			break;

		int32 x = draw((int16)width);
		int32 y = draw((int16)height);
		byte shade = (byte)draw(levels5 ? 15 : 25);
		uint32 color = greyPixel(shade, out);
		const int16 length = (int16)(draw(5) + (int16)parameters.dustSize);

		for (uint16 remaining = length > 0 ? (uint16)length : 0; remaining > 0; remaining--) {
			if (isInside(x, y, width, height))
				putPixel(out, x, y, color);

			step((int16)draw(8), x, y);
			if ((int16)draw(100) > 50) {
				if ((int16)draw(100) > 50)
					shade++;
				else
					shade--;

				if (levels5)
					shade = shade >= 5 ? MIN<byte>(shade, 25) : 5;
				else
					shade = shade >= 1 ? MIN<byte>(shade, 25) : 1;

				color = greyPixel(shade, out);
			}
		}
	}
}

// Hairs: longer and lighter lines that keep their heading for a while. The number of hairs is half the density plus a draw up to the density.
void FilmNoiseState::drawHair(Graphics::Surface &out, int width, int height, const Parameters &parameters) {
	const bool levels5 = out.format.bytesPerPixel == 2;
	const int32 density = parameters.hairDensity;
	const int16 jitter = draw((int16)density);
	const int16 hairCount = (int16)(jitter + (int16)(density / 2));

	for (int16 index = 0; index < hairCount; index++) {
		if (draw((int16)(50 - (int16)parameters.hairDensity)))
			break;

		int32 x = draw((int16)width);
		int32 y = draw((int16)height);
		byte shade = (byte)(levels5 ? draw(10) + 15 : draw(245) + 25);
		uint32 color = greyPixel(shade, out);
		const int16 length = (int16)(draw((int16)parameters.hairLength) + 25);
		int16 heading = draw(8);

		for (uint16 remaining = length > 0 ? (uint16)length : 0; remaining > 0; remaining--) {
			if (isInside(x, y, width, height))
				putPixel(out, x, y, color);

			step(heading, x, y);
			if ((int16)draw(100) > 65) {
				if ((int16)draw(100) > 50)
					heading++;
				else
					heading--;

				if (heading > 8 || heading < 1)
					heading = draw(8);
			}

			if ((int16)draw(100) > 80) {
				if ((int16)draw(100) > 50)
					shade++;
				else
					shade--;

				if (levels5)
					shade = shade >= 5 ? MIN<byte>(shade, 25) : 5;
				else
					shade = shade >= 0x19 ? MIN<byte>(shade, 0xF5) : 0x19;

				color = greyPixel(shade, out);
			}
		}
	}
}

// A scratch is a column of light pixels from the top to the bottom of the picture, wandering sideways, with the pixels at its two edges blended
// with the picture by how far the line is into them. The scratches are made when the first frame is drawn (how many is a draw up to the density) and
// each makes itself again when it has lived its time.
void FilmNoiseState::drawScratches(Graphics::Surface &out, int width, int height, const Parameters &parameters) {
	if (!_scratchCount && parameters.scratchDensity > 1) {
		_scratchCount = draw((int16)parameters.scratchDensity);
		for (int32 i = 0; i < _scratchCount; i++)
			_scratches[i].life = -1;
	}

	for (int32 index = 0; index < _scratchCount; index++) {
		Scratch &scratch = _scratches[index];
		if (scratch.life <= 0) {
			// Making a scratch is a draw that usually fails, which ends the scratches of the frame
			if (draw((int16)(25 - (int16)_scratchCount)))
				return;

			scratch.x = draw((int16)(width - (int16)parameters.scratchWidth - 10)) + 5;
			scratch.shade = (byte)(out.format.bytesPerPixel == 2 ? draw(5) + 26 : draw(10) - 21);
			scratch.life = draw((int16)parameters.scratchDuration) + 20;
			scratch.length = height;
			scratch.width = 1;

			if ((int16)draw(100) > 70) {
				scratch.width = draw((int16)parameters.scratchWidth);
				if (scratch.width == 0)
					scratch.width = 1;
			}

			if ((int16)draw(100) > 80) {
				const int32 eighth = draw((int16)(height / 8));
				scratch.drift = eighth + height / 10;
				scratch.driftSign = (int16)draw(100) > 50 ? 1 : -1;
			} else {
				scratch.drift = 0;
			}
		}

		drawScratch(out, width, height, scratch);
	}
}

void FilmNoiseState::drawScratch(Graphics::Surface &out, int width, int height, Scratch &scratch) {
	Fixed position = (Fixed)((uint32)scratch.x << 16);
	const Fixed slant = scratch.drift > 0 ? fixRatio(scratch.driftSign, (int16)scratch.drift) : 0;
	const uint32 color = greyPixel(scratch.shade, out);
	const bool levels5 = out.format.bytesPerPixel == 2;
	const bool green6 = out.format.gBits() == 6;

	for (int row = 0; row < scratch.length; row++) {
		position = (Fixed)((uint32)position + (uint32)slant);
		const int32 baseColumn = (int16)(position >> 16);

		for (int column = 0; column <= scratch.width; column++) {
			const int32 x = baseColumn + column;
			if (!isInside(x, row, width, height))
				continue;

			if (column != 0 && column != scratch.width) {
				putPixel(out, x, row, color);
				continue;
			}

			// The two edge columns take a part of the colour that grows with the distance of the line from the pixel
			const uint32 distance = (((uint32)x << 16) - (uint32)position) & 0xFFFF;
			const uint32 weight = column != 0 ? (0xFFFFu - distance) >> 8 : (distance & 0xFF00u) >> 8;
			if (levels5) {
				// The colours have 5 bits: a pixel of 565 is taken as a 555 one and the mix goes back to it
				const uint32 word = READ_UINT16(static_cast<const byte *>(out.getBasePtr(x, row)));
				const uint32 present = green6 ? ((word & 0x1F) | ((word >> 1) & 0x7FE0)) : word;
				const uint32 inverse = 255 - weight;
				const uint32 shade = scratch.shade;
				uint32 mixed = ((shade * weight + ((present >> 10) & 0x1F) * inverse) >> 8) << 10;
				mixed |= ((shade * weight + ((present >> 5) & 0x1F) * inverse) >> 8) << 5;
				mixed |= (shade * weight + (present & 0x1F) * inverse) >> 8;
				putPixel(out, x, row, green6 ? ((mixed & 0x3F) | ((mixed & 0xFFE0) << 1)) : mixed);
				continue;
			}

			const uint32 existing = READ_LE_UINT32(static_cast<const byte *>(out.getBasePtr(x, row)));

			uint32 blended = existing & 0xFF000000u;
			for (int shift = 0; shift < 24; shift += 8) {
				const int32 channel = (int32)((existing >> shift) & 0xFF);
				const int32 target = (int32)((color >> shift) & 0xFF);
				blended |= (uint32)((channel * 256 + (target - channel) * (int32)weight) >> 8) << shift;
			}

			putPixel(out, x, row, blended);
		}
	}

	// The scratch wanders: most of the time it moves a little to either side, and the movement of the slant is added once more
	if ((int16)draw(100) < 90) {
		const int16 direction = draw(100);
		if (direction > 50)
			scratch.x += draw((int16)(width / 60));
		else
			scratch.x -= draw((int16)(width / 60));
	}

	scratch.x = 2 * scratch.x - (int16)(position >> 16);
	if (width - 5 < scratch.x || scratch.x < 5)
		scratch.life = -1;

	scratch.life--;
	if (scratch.life < 4)
		scratch.length -= draw((int16)(scratch.length / 4));
}

} // End of namespace QuickTimeModern
