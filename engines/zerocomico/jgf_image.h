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

#ifndef ZEROCOMICO_JGF_IMAGE_H
#define ZEROCOMICO_JGF_IMAGE_H

#include "common/path.h"
#include "common/scummsys.h"
#include "common/stream.h"

#include "graphics/pixelformat.h"
#include "graphics/surface.h"

namespace ZeroComico {

struct ConversionTables {
	ConversionTables();

	Graphics::PixelFormat format;
	uint32 red[256];
	uint32 green[256];
	uint32 blue[256];
	uint32 alpha[256];
};

class ImageConverter {
public:
	ImageConverter();

	ConversionTables *buildTables(const Graphics::PixelFormat &format);
	void setCurrentTables(const ConversionTables *tables);

	// Only the table fast path is ported: the source is always ARGB32 and the destination must match the current tables.
	byte *convert(const byte *source, int32 sourceWidth, int32 sourceHeight, const Graphics::PixelFormat &sourceFormat, int32 sourcePitch,
	              byte *destination, int32 destinationWidth, int32 destinationHeight, const Graphics::PixelFormat *destinationFormat, int32 destinationPitch);

	// A null destination is allocated with new[] and owned by the caller.
	byte *convertFast(const byte *source, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch,
	                  byte *destination, int32 destinationWidth, int32 destinationHeight, int32 destinationPitch, const ConversionTables *tables);

	static uint32 packColor(const Graphics::PixelFormat &format, const float *color);

private:
	void stretchNearest(const ConversionTables *tables, const byte *source, int32 sourceWidth, int32 sourceHeight, int32 sourcePitch,
	                    byte *destination, int32 destinationPitch, int32 destinationWidth, int32 destinationHeight);

	const ConversionTables *_currentTables;
};

class ImageFile {
public:
	// Bytes B, G, R, A in memory.
	static Graphics::PixelFormat argb32Format();

	// The stream is positioned at the start of the file.
	static bool probeJgf(Common::SeekableReadStream *stream, int32 *width, int32 *height, int32 *format);
	static bool loadJgf(Common::SeekableReadStream *stream, int32 *width, int32 *height, Graphics::Surface &surface);

	// Zero width or height means the size of the image; the destination keeps its own pitch.
	static bool loadConverted(const Common::Path &path, int32 width, int32 height, ImageConverter *converter, Graphics::Surface *destination);
};

} // End of namespace ZeroComico

#endif
