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

#ifndef VIDEO_QUICKTIME_COMMON_PIXEL_CONVERTER_H
#define VIDEO_QUICKTIME_COMMON_PIXEL_CONVERTER_H

#include "common/rect.h"
#include "graphics/surface.h"

#include "video/quicktime/common/pixel/dither.h"
#include "video/quicktime/display.h"

namespace QuickTime {

/**
 * Parametric replacement for the hundreds of specialised conversion and stretch routines of the original:
 * one kernel per (source layout, destination layout, scale step), selected once per frame.
 */
class FrameConverter {
public:
	FrameConverter(const DisplayModel &display, Version version);

	/** The source rows [top, bottom) are converted (and dithered when the model says so) into the destination at the same rows. */
	void convert(const Graphics::Surface &src, const byte *srcPalette, Graphics::Surface &dst, int top, int bottom);

	/** Fixed point stepping of the original; the destination rectangle decides the factors. */
	void stretch(const Graphics::Surface &src, const Common::Rect &srcRect, Graphics::Surface &dst, const Common::Rect &dstRect);

	const DitherTable *ditherTable() const { return _dither; }

private:
	const DisplayModel &_display;
	Version _version;
	DitherTable *_dither;
};

} // End of namespace QuickTime

#endif
