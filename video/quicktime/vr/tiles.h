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

#ifndef VIDEO_QUICKTIME_VR_TILES_H
#define VIDEO_QUICKTIME_VR_TILES_H

#include "common/array.h"
#include "graphics/managed_surface.h"
#include "graphics/pixelformat.h"

#include "video/quicktime/vr/world.h"

namespace QuickTimeVr {

/**
 * The pixel layouts that the renderers read and write, named by the order of
 * the bytes in memory as the original named them. A renderer works on the
 * layout of the display it draws for; the canvas that it reads has the same one,
 * except for the hot spot pictures, which are always indexed.
 */
enum PixelKind {
	kPixelNone,
	kPixelIndexed8,    // One byte, an index.
	kPixelRgb555Be,    // Two bytes, a big endian word 0RRRRRGGGGGBBBBB.
	kPixelRgb555Le,    // The same as a little endian word.
	kPixelRgb565Be,    // Two bytes, a big endian word RRRRRGGGGGGBBBBB.
	kPixelRgb565Le,    // The same as a little endian word.
	kPixelRgb24,       // Three bytes: red, green, blue.
	kPixelBgr24,       // Three bytes: blue, green, red.
	kPixelArgb32,      // Four bytes: alpha, red, green, blue.
	kPixelAbgr32,      // Four bytes: alpha, blue, green, red.
	kPixelBgra32,      // Four bytes: blue, green, red, alpha.
	kPixelRgba32       // Four bytes: red, green, blue, alpha.
};

/**
 * The number of bytes of a pixel of a layout.
 *
 * @return the size, 0 for kPixelNone
 */
int bytesPerPixel(PixelKind kind);

/**
 * The layout that holds the pixels of a surface of a pixel format.
 *
 * @param format  The format of the surface; 16-bit and 32-bit words are taken
 *                in the byte order of the host.
 * @return the layout, kPixelNone when the renderers have none for it
 */
PixelKind pixelKindOf(const Graphics::PixelFormat &format);

/**
 * The pixel format that describes the pixels of a layout as the host reads
 * them.
 *
 * The layouts of 16-bit words that are not in the order of the host are
 * described by the format of the same colours in the order of the host: their
 * pixels are the bytes of those words swapped.
 *
 * @return the format, a format with no bytes for kPixelNone
 */
Graphics::PixelFormat pixelFormatOf(PixelKind kind);

/**
 * Decodes the tiles of an image. The engines implement it over their own way of
 * decoding video, so that a tile has the pixels that a frame of the same track
 * would have; the VR code never opens a codec.
 */
class TileDecoder {
public:
	virtual ~TileDecoder() {}

	/**
	 * Decode one sample of an image track.
	 *
	 * @param trackId  The id of the image track.
	 * @param sample   The tile, counted from 0.
	 * @param format   The pixel format that is wanted. CLUT8 asks for the indices
	 *                 of the picture as they are: no palette is applied.
	 * @param tile     Receives the picture, in the size of the sample.
	 * @return false when the sample cannot be read or decoded
	 */
	virtual bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) = 0;
};

/**
 * The picture of a node as the warp reads it: the tiles of an image put in one
 * buffer, in a layout of the release.
 *
 * With a canvas that holds the whole image, which is what a host with memory
 * has, the tiles are all decoded when the node is loaded and never again.
 * The canvas of the first generation is the image as it is stored, a row of the
 * canvas being a column of the panorama, with a few rows added at the end for
 * the reads that go past the last one; the canvas of the later generations is
 * turned upright and has its first columns copied after the last one so that the
 * pan wraps without a test.
 */
class TileCanvas {
public:
	TileCanvas();

	/**
	 * Make the canvas of an image and decode its tiles into it.
	 *
	 * A tile that cannot be decoded is left as the missing-tile pattern of the
	 * original (grey squares on black).
	 *
	 * @param set      Where the tiles are.
	 * @return false when there is no tile to decode or none could be decoded
	 */
	bool load(const TileSetInfo &set, PixelKind kind, QuickTime::CanvasLayout layout, TileDecoder &decoder);

	bool isEmpty() const { return _pixels.empty(); }

	/** The first pixel of the first row. */
	const byte *pixels() const { return _pixels.empty() ? nullptr : &_pixels[0]; }

	/** The distance in bytes between the starts of two rows. */
	int rowBytes() const { return _rowBytes; }

	/**
	 * The size of the canvas in pixels, with the rows and columns that were
	 * added.
	 */
	int width() const { return _width; }
	int height() const { return _height; }

	PixelKind kind() const { return _kind; }

	uint decodedTiles() const { return _decoded; }

private:
	Common::Array<byte> _pixels;
	int _rowBytes;
	int _width;
	int _height;
	PixelKind _kind;
	uint _decoded;
};

} // End of namespace QuickTimeVr

#endif
