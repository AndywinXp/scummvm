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

#include "common/array.h"
#include "common/noncopyable.h"
#include "common/rect.h"
#include "graphics/surface.h"

#include "video/quicktime/common/pixel/dither.h"
#include "video/quicktime/display.h"

namespace QuickTime {

/**
 * What the original knew about indexed pixels besides their values.
 *
 * The pixels of a CLUT8 surface hold the indices whatever the depth of the data
 * was before it was expanded to bytes.
 */
struct SourceInfo {
	const byte *palette;  // Red, green and blue bytes of every entry of the colour table.
	uint paletteSize;     // Entries of the table, as the file declares them.
	uint8 depth;          // Bits per pixel of the data: 1, 2, 4 or 8.

	SourceInfo() : palette(0), paletteSize(256), depth(8) {}
};

/**
 * Converts the frames of a movie to the display of a DisplayModel.
 *
 * One parametric converter replaces the hundreds of specialised conversion and
 * stretch routines of the original, with the rules of the selected release.
 *
 * Sources are CLUT8 surfaces with a colour table (data of 1, 2, 4 and 8 bits)
 * and direct surfaces of any pixel format. The 16 bit data of the original is
 * X1R5G5B5, the 24 bit data red, green and blue, and the 32 bit data alpha,
 * red, green and blue. Destinations are CLUT8 surfaces at the indexed depths
 * and the pixel format of the model above them.
 *
 * The model is not copied: it has to outlive the converter.
 */
class FrameConverter : public Common::NonCopyable {
public:
	FrameConverter(const DisplayModel &display, Version version);
	~FrameConverter();

	/**
	 * Convert rows of a source surface to the display.
	 *
	 * The rows from @p top up to @p bottom are converted into the same rows of
	 * the destination, and dithered when the model says so.
	 *
	 * @param src         The source. A CLUT8 surface is taken as 8 bit data.
	 * @param srcPalette  The 256 colour table entries of a CLUT8 source.
	 */
	void convert(const Graphics::Surface &src, const byte *srcPalette, Graphics::Surface &dst, int top, int bottom);

	/** The same, with the colour table and the depth of the source data. */
	void convert(const Graphics::Surface &src, const SourceInfo &info, Graphics::Surface &dst, int top, int bottom);

	/**
	 * Copy a rectangle of a surface to a rectangle of another one, nearest
	 * neighbour, with the fixed point steps of the original.
	 *
	 * Both surfaces have the same pixel format. The destination rectangle
	 * decides the factors.
	 */
	void stretch(const Graphics::Surface &src, const Common::Rect &srcRect, Graphics::Surface &dst, const Common::Rect &dstRect);

	/**
	 * Stretch a rectangle of the source and convert it to the display.
	 *
	 * The rectangle is stretched in the format of the source and converted
	 * afterwards, as the original did: the pattern of the dither follows the
	 * pixels of the destination, counted from the corner of the rectangle. Data
	 * of one bit keeps its set pixels when it shrinks, so a destination pixel is
	 * set when any of the source pixels it passes over is.
	 */
	void convertScaled(const Graphics::Surface &src, const Common::Rect &srcRect, const SourceInfo &info, Graphics::Surface &dst, const Common::Rect &dstRect);

	/** The table of the dithered displays (4 and 8 bits), 0 for the others. */
	const DitherTable *ditherTable() const { return _dither; }

	/**
	 * The palette of the frames at the indexed depths.
	 *
	 * It is the palette of the model, or the one of the last CLUT8 source when
	 * the model follows the movie.
	 */
	const byte *outputPalette() const;

	/** Build the dither table again after the palette of the model changed. */
	void displayPaletteChanged();

private:
	enum Output {
		kOutputMono,     // 1 bit.
		kOutputGrey,     // 2 bits: the driver picks the nearest of four greys.
		kOutputDithered, // 4 and 8 bits: palette indices from the four-phase table.
		kOutputDirect    // 15, 16, 24 and 32 bits.
	};

	const DisplayModel &_display;
	Version _version;
	DitherTable *_dither;
	Output _output;

	// The colour table of the source, converted for the display
	byte _tablePalette[256 * 3];
	uint _tableSize;
	uint _tableDepth;
	bool _tableValid;
	byte _phaseTable[DitherTable::kPhases][256];  // Dithered displays: the palette index of an entry per phase.
	uint32 _colorTable[256];                      // Direct displays: the pixel value of an entry.
	byte _greyTable[256];                         // 1 and 2 bits: the grey of an entry, or the level picked for it.
	Common::Array<int8> _errors;                  // 1 bit: the error of the two previous rows.

	void buildDither();
	void stretchOneBit(const Graphics::Surface &src, const Common::Rect &srcRect, Graphics::Surface &dst, int dstWidth, int dstHeight) const;
	void applyOneBitDefects(const byte *in, byte *out, int width) const;
	void prepareTables(const SourceInfo &info);
	void convertRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info);
	void convertMonoRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info);
	void convertGreyRow(const byte *in, byte *out, int width, const Graphics::Surface &src, const SourceInfo &info) const;
	void convertDitheredRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info) const;
	void convertDirectRow(const byte *in, byte *out, int width, const Graphics::Surface &src, const SourceInfo &info) const;
};

} // End of namespace QuickTime

#endif
