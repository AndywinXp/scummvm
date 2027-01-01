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
 * The engine produces frames in this model; the host converts them to the real screen afterwards.
 */
struct DisplayModel {
	enum PaletteMode {
		kPaletteSystem, // the fixed palette of the driver (what the original saw in 8-bit modes)
		kPaletteMovie,  // the palette of the movie follows the video track (palette seed protocol)
		kPaletteCustom
	};
	enum Dither {
		kDitherAuto, // as the selected release does for this depth
		kDitherOff,
		kDitherOn
	};
	enum Scale {
		kScaleOriginal, // the algorithm of the selected release (codec-integrated half and double size, stretch routine, ICM matrix path)
		kScaleNearest,
		kScaleSmooth
	};

	uint8 depth;                   // 1, 2, 4, 8, 15, 16, 24, 32
	Graphics::PixelFormat format;  // used above 8 bits
	PaletteMode paletteMode;
	byte palette[256 * 3];         // used at 8 bits and below
	Dither dither;
	Scale scale;

	DisplayModel();
	static DisplayModel truecolor32();
	static DisplayModel indexed8(const byte *palette);
};

} // End of namespace QuickTime

#endif
