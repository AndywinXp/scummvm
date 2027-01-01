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

#ifndef VIDEO_QUICKTIME_MODERN_TRANSFER_H
#define VIDEO_QUICKTIME_MODERN_TRANSFER_H

#include "common/rect.h"
#include "graphics/pixelformat.h"
#include "graphics/surface.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/compositor.h"

namespace QuickTimeModern {

/**
 * The pixels that a transfer reads: a surface, and for an indexed one the
 * depth of its data and its colour table.
 *
 * A direct surface has 2, 3 or 4 bytes per pixel in any Graphics::PixelFormat;
 * the 15 and 16 bit formats of QuickTime are X1R5G5B5 and R5G6B5 words, the
 * 24 bit one red, green and blue bytes and the 32 bit one alpha, red, green and
 * blue. An indexed surface is CLUT8: one index per byte whatever the depth of
 * the data, 1, 2, 4 or 8. The colours of its table are looked up in an indexed
 * target as the system looks up a picture that has a colour table: the grey
 * devices work out the luminance from the 16 bit components of the table.
 */
struct TransferSource {
	const Graphics::Surface *surface;
	uint8 depth;           // Indexed: the bits of the data (1, 2, 4 or 8). Direct: 0.
	const byte *palette;   // Indexed: red, green and blue bytes of every entry.
	uint paletteSize;      // The number of entries.

	TransferSource() : surface(nullptr), depth(0), palette(nullptr), paletteSize(0) {}

	explicit TransferSource(const Graphics::Surface &direct) : surface(&direct), depth(0), palette(nullptr), paletteSize(0) {}

	TransferSource(const Graphics::Surface &indexed, uint bits, const byte *rgb, uint colors) : surface(&indexed), depth((uint8)bits), palette(rgb),
			paletteSize(colors) {}

	bool isIndexed() const { return depth != 0; }
};

/**
 * The picture that a transfer writes: the same description as the source, the
 * surface being writable. An indexed target is a device: its colour table is the
 * one that the colours of the source are looked up in.
 */
struct TransferTarget {
	Graphics::Surface *surface;
	uint8 depth;           // Indexed: the bits of the data (1, 2, 4 or 8). Direct: 0.
	const byte *palette;   // Indexed: red, green and blue bytes of every entry.
	uint paletteSize;      // The number of entries.

	TransferTarget() : surface(nullptr), depth(0), palette(nullptr), paletteSize(0) {}

	explicit TransferTarget(Graphics::Surface &direct) : surface(&direct), depth(0), palette(nullptr), paletteSize(0) {}

	TransferTarget(Graphics::Surface &indexed, uint bits, const byte *rgb, uint colors) : surface(&indexed), depth((uint8)bits), palette(rgb),
			paletteSize(colors) {}

	bool isIndexed() const { return depth != 0; }
};

struct TransferOptions {
	GraphicsMode mode;                 // The transfer mode with its opcolor.
	const QuickTime::Region *clip;     // The part of the target that may change, in its coordinates; 0 for all.
	const Matte *matte;                // The mask that the source is seen through; 0 for none.
	Common::Point matteOffset;         // Added to the coordinates of a pixel of the source surface to find it in the coordinates of the matte bounds.
	TransferPath path;                 // Who scales, flips and turns the picture.
	bool smoothDouble;                 // A picture at exactly twice its size is made smooth, as the converters for raw pictures do.
	bool raster;                       // QuickDraw writes the pixels, which it does for a picture drawn through the bits of a matte.
	bool mirrorsByWalking;             // A raw picture that is mirrored is converted by walking its source, with no map of pixels.
	bool maskedConverter;              // The converter of a picture that is drawn through a mask or cut by the destination: its rows end one pixel short.
	bool diffuse;                      // A copy that dithers at the size of the picture is made by the stretch of QuickDraw, which diffuses the error.
	bool plain32Target;                // The 32 bit target is a picture of the plain 32 bit format: its converters work on a word with alpha in the low byte.
	bool sameFormat32;                 // The picture and the 32 bit target are of the same pixel format: the converter of the transparent transfer for that pair leaves the alpha out of the comparison.
	bool maskedDither;                 // The converter that dithers for a device of 256 colours draws through a mask: it counts the columns down from the width.
	bool displayOrder;                 // The 32 bit source is a picture in the order of the display (blue, green, red, alpha): 4.1.2 has converters for that order.
	bool diffuseIndexed;               // CopyBits dithers a copy to a device of 256 colours: the error goes on to the next pixel and to the one below it.
	bool averagesIndexed;              // A stretch that CopyBits makes with the dither flag in the mode averages the colours of an indexed picture, whatever the target is.

	TransferOptions() : clip(nullptr), matte(nullptr), path(kPathImageCodec), smoothDouble(false), raster(false), mirrorsByWalking(false), maskedConverter(false), diffuse(false), plain32Target(false), sameFormat32(false), displayOrder(false), maskedDither(false), diffuseIndexed(false), averagesIndexed(false) {}
};

/**
 * Whether the kernels draw a graphics mode, and in which family it is.
 */
enum TransferFamily {
	kFamilyCopy,        // srcCopy, and ditherCopy: a copy that converts.
	kFamilyBoolean,     // srcOr, srcXor, srcBic and the three that complement the source.
	kFamilyArithmetic,  // blend, addPin, addOver, subPin, addMax, subOver, adMin.
	kFamilyTransparent, // transparent: the pixels of the opcolor are not drawn.
	kFamilyAlpha,       // straightAlpha, premulWhiteAlpha, premulBlackAlpha, composition, straightAlphaBlend.
	kFamilyUnknown      // A mode that no kernel draws; the transfer does nothing.
};

/**
 * The family of a graphics mode. The dither flag (kModeDitherCopy) is not part
 * of the mode number of the families other than a copy and is ignored.
 */
TransferFamily transferFamily(const GraphicsMode &mode);

/**
 * The mode number that an indexed target works with: the mode with the bits
 * cleared that the target does not distinguish. Which bits are cleared depends
 * on the release.
 */
uint32 indexedTransferMode(uint16 mode, QuickTime::Version version);

/**
 * Draw a rectangle of a picture into another one, converting the pixels to the
 * format of the target and combining them with what is there as the mode says
 * (what CopyBits does, for the part of it that composition uses).
 *
 * The rectangles have the same size when the picture is copied at an offset;
 * when the size differs the source is resampled with the stepping that QuickDraw
 * uses. The part of the target that changes is the rectangle cut by the
 * clip region, the surface and the matte.
 *
 * @param source          The picture.
 * @param sourceRect      The part of it, in the coordinates of its surface.
 * @param target          The picture to draw into.
 * @param targetRect      Where the part goes, in the coordinates of its surface.
 * @param options         The mode, the clip region and the matte.
 */
void transferRect(const TransferSource &source, const Common::Rect &sourceRect, const TransferTarget &target, const Common::Rect &targetRect,
	const TransferOptions &options, QuickTime::Version version);

/**
 * Draw a rectangle of a picture through a matrix that is more than a scale and a
 * move: every pixel of the target in the bounds of the transformed rectangle
 * takes the pixel of the source that the inverse matrix maps it to, if there is
 * one.
 *
 * @param source      The picture.
 * @param sourceRect  The part of it that is drawn.
 * @param matrix      From the coordinates of the source to those of the target.
 * @param target      The picture to draw into.
 * @param options     The mode, the clip region and the matte.
 */
void transferWarp(const TransferSource &source, const Common::Rect &sourceRect, const QuickTime::Matrix &matrix, const TransferTarget &target,
	const TransferOptions &options, QuickTime::Version version);

/**
 * The pixels that a rectangle covers when a matrix that turns or skews it draws
 * it: the area inside the outline of its four corners, each rounded to a whole
 * pixel, as the outline of a rectangle is made into a region. The transfer
 * kernels draw exactly these pixels through such a matrix.
 *
 * @param matrix  From the coordinates of the rectangle to those of the target.
 */
void outlineRegion(const QuickTime::Matrix &matrix, const Common::Rect &rect, QuickTime::Region &region);

/**
 * Fill a rectangle of a picture with a colour of the display (the erase of the
 * movie background); the colour is a pixel value of the target.
 */
void fillRect(const TransferTarget &target, const Common::Rect &rect, uint32 color);

/**
 * Make the colour table of a gray pixel format (the gray depths 2, 4 and 8 of
 * the ICM: index 0 is white).
 *
 * @param depth  2, 4 or 8.
 * @param rgb    Receives 3 bytes for each of the 1 << depth entries.
 */
void grayPalette(uint depth, byte *rgb);

} // End of namespace QuickTimeModern

#endif
