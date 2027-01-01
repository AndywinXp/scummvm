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

#ifndef VIDEO_QUICKTIME_DISPLAY_H
#define VIDEO_QUICKTIME_DISPLAY_H

#include "common/rect.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The display that the original ran on, as the engine has to reproduce it.
 *
 * The engine produces its frames in this model and the host converts them to
 * the real screen afterwards. A frame is a Graphics::Surface: one palette index
 * per byte for the depths 1, 2, 4 and 8, 16 bit words for 15 and 16, the bytes
 * red, green and blue for 24 and 0x00RRGGBB words for 32.
 *
 * forDepth() builds the display of the original for a depth:
 *  - 1: black and white, index 1 is white.
 *  - 2: four greys, 0, 85, 170 and 255. The display has no colour driver, so
 *       the engine hands it Windows bitmaps and the driver picks the nearest
 *       grey.
 *  - 4: the sixteen colours of the Windows VGA palette.
 *  - 8: the 256 colours of the Windows system palette: ten static colours, the
 *       6x6x6 cube, twenty greys and ten more static colours.
 *  - 15: X1R5G5B5 words.
 *  - 16: R5G6B5 words.
 *  - 24: the bytes red, green and blue.
 *  - 32: the words of truecolor32(). The unused byte of the original is an
 *        opaque alpha here.
 *
 * The original shows the depths 1, 2, 4, 8, 16, 24 and 32. Its
 * depth 16 is a display of 5-5-5 words, so it is forDepth(15) here.
 */
struct DisplayModel {
	enum PaletteMode {
		kPaletteSystem, // The fixed palette of the driver, as 8 bit modes had it.
		kPaletteMovie,  // The palette of the movie follows the video track.
		kPaletteCustom
	};
	enum Dither {
		kDitherAuto, // As the selected release does for the depth.
		kDitherOff,  // The first phase of the table, and a threshold at 1 bit.
		kDitherOn    // The same as kDitherAuto.
	};
	enum Scale {
		kScaleOriginal, // The stepping of the original.
		kScaleNearest,  // The same as kScaleOriginal.
		kScaleSmooth    // Not implemented: the same as kScaleOriginal.
	};

	uint8 depth;                   // 1, 2, 4, 8, 15, 16, 24 or 32.
	Graphics::PixelFormat format;  // Used above 8 bits.
	PaletteMode paletteMode;
	byte palette[256 * 3];         // Used at 8 bits and below.
	Dither dither;
	Scale scale;

	DisplayModel();
	static DisplayModel truecolor32();
	static DisplayModel indexed8(const byte *palette);

	/**
	 * The display of the original at a depth.
	 *
	 * @param depth  1, 2, 4, 8, 15, 16, 24 or 32. Any other depth gives the 32
	 *               bit display.
	 */
	static DisplayModel forDepth(uint depth);

	/** True for the depths whose frames hold palette indices. */
	bool isIndexed() const { return depth <= 8; }

	/** The colours of the palette: 2, 4, 16 or 256, and 0 above 8 bits. */
	uint paletteSize() const { return isIndexed() ? (1u << depth) : 0; }

	Graphics::PixelFormat frameFormat() const { return isIndexed() ? Graphics::PixelFormat::createFormatCLUT8() : format; }
};

} // End of namespace QuickTime

#endif
