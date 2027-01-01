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

#ifndef VIDEO_QUICKTIME_CODECS_INDEO3_CONVERT_H
#define VIDEO_QUICKTIME_CODECS_INDEO3_CONVERT_H

#include "common/array.h"
#include "common/scummsys.h"

#include "video/quicktime/common/pixel/dither.h"

namespace QuickTime {

/**
 * How the planes of a strip lie in its memory.
 *
 * The image is cut in vertical strips of 160 luma pixels. Every strip keeps its planes in rows of
 * the same length: a luma plane takes the whole row, and the four chroma planes of the strip (V and
 * U of the two frames) share the rows of an area of their own, a plane next to the other. A row of
 * the neutral sample is above every plane.
 */
struct IndeoLayout {
	uint rowBytes;          // The bytes of a row of a strip.
	uint uOffset;           // The bytes from a sample of V to the sample of U of the same block.
	uint chromaColumn[6];   // Where the plane of the same index starts in the rows of the chroma area (luma planes: unused).
	uint chromaBorder;      // Where the row of the neutral sample above the chroma area starts.
	uint chromaStart;       // Where the first row of the chroma area starts.
	uint chromaTail;        // The bytes between the end of the chroma area and the rows above the first luma plane.
	uint rowsAbove;         // The rows of the neutral sample above a luma plane.
	uint lumaLeft;          // The samples from the start of the row of a luma plane to its first sample.
	uint lumaGap;           // The bytes between the end of a luma plane and the rows above the next one.
	uint arenaPerRow;       // The bytes of memory that a strip needs for every row of the image, and
	uint arenaFixed;        // the bytes it needs besides.
};

extern const IndeoLayout kIndeo3Layout;
extern const IndeoLayout kYvu9Layout;

/**
 * A vertical strip of the planes of an image.
 *
 * The planes hold 7 bit samples, with a block of 4x4 luma samples sharing one sample of V and one
 * of U. The high bit of a chroma sample is a mark for the converters: when the sample of U is
 * marked, the block did not change since the frame before and is not converted; when only the
 * sample of V is marked, all the pixels of the block have the luma of its first sample.
 */
struct IndeoStrip {
	byte *plane[6];  // Y, V and U of the first frame, then Y, V and U of the second.
	int height;      // Rows of the luma plane.
	int width;       // Luma samples of a row: 160, or what is left for the last strip.
	bool isLast;
	Common::Array<byte> memory;

	IndeoStrip() : height(0), width(0), isLast(false) {
		for (int i = 0; i < 6; i++)
			plane[i] = nullptr;
	}
};

class IndeoStrips {
public:
	static const uint kMaxStrips = 8;

	IndeoStrips() : _count(0), _layout(nullptr) {}

	/**
	 * Makes the strips of an image of a size that is a multiple of four.
	 *
	 * Every plane holds the neutral sample 0x40 where it is not written.
	 */
	void setUp(const IndeoLayout &layout, uint width, uint height);

	uint count() const { return _count; }
	IndeoStrip &strip(uint index) { return _strips[index]; }
	const IndeoStrip &strip(uint index) const { return _strips[index]; }
	const IndeoLayout &layout() const { return *_layout; }

private:
	IndeoStrip _strips[kMaxStrips];
	uint _count;
	const IndeoLayout *_layout;
};

/** The colour of the pixels that an Indeo module writes. */
enum IndeoWriter {
	kIndeoRaw,      // Three bytes: red, green and blue.
	kIndeoBitmap8,  // The index in the palette of the display, from the dither table.
	kIndeoBitmap16, // A word of 5 bits of red, 5 or 6 of green and 5 of blue.
	kIndeoBitmap24  // Three bytes: blue, green and red.
};

/**
 * Makes pixels of the samples of the strips.
 *
 * The raw output and the one of 24 bits add the contributions of luma and chroma in the four byte
 * lanes of a number, and redo the rows whose sums leave the range. The outputs of 8 and 16 bits go
 * through a table of 65536 pixels, indexed by the chroma and the six bits of luma of every pixel,
 * one for each phase of a pattern of 4x4 pixels; at 8 bits the pixel is a cell of the dither table
 * of the display.
 */
class IndeoConverter {
public:
	explicit IndeoConverter(const IndeoLayout &layout);

	/**
	 * Gets the tables ready for a writer.
	 *
	 * @param is565   The 16 bit pixels have 6 bits of green.
	 */
	void prepare(IndeoWriter writer, bool is565);

	/**
	 * Converts the blocks that changed.
	 *
	 * The pixels of the blocks that did not change are not written, so the destination keeps the
	 * frame before.
	 *
	 * @param writer       The pixels to write; prepare() was called for it.
	 * @param scale        1, or 2 for twice the size in both directions.
	 * @param planeSet     0 or 3: the planes of the frame that was decoded.
	 * @param destination  The first pixel of the image.
	 * @param dither       The table of the display, for 8 bit pixels.
	 */
	void convert(IndeoWriter writer, int scale, IndeoStrips &strips, int planeSet, byte *destination, int pitch, const DitherTable *dither);

private:
	// What the four lanes of a table sum hold for a sample
	struct SampleTables {
		uint32 lumaLanes[128];
		uint32 chromaV[128];
		uint32 chromaU[128];
		byte lumaByte[128];
		byte clamp[640];
		uint32 chromaVGreen[256];
		uint32 chromaUGreen[256];
	};

	struct BlockColors {
		uint16 word[4];
	};

	void buildSampleTables(bool blueFirst);
	void buildMasks(int mode);
	void buildPixelTable(int mode);

	uint32 lumaLanes(uint sample) const { return sample < 128 ? _tables.lumaLanes[sample] : _tables.chromaV[sample - 128]; }
	uint lumaValue(uint sample) const { return sample < 128 ? _tables.lumaByte[sample] : _tables.clamp[sample - 128]; }
	uint32 chromaVLanes(uint sample) const { return sample < 128 ? _tables.chromaV[sample] : _tables.chromaU[sample - 128]; }

	void blockColors(uint v, uint u, BlockColors &colors) const;
	uint16 pixel16(uint16 colorWord, uint lumaBits) const;
	static uint16 lumaBitsOf(uint32 samples, int column);
	void normalBlock24(const byte *luma, uint v, uint u, byte pixels[4][4][3]) const;
	void solidBlock24(const byte *luma, uint v, uint u, byte row[12]) const;

	void convertStrip(IndeoWriter writer, int scale, IndeoStrip &strip, int planeSet, byte *destination, int pitch, const DitherTable *dither);

	const IndeoLayout &_layout;
	SampleTables _tables;
	uint16 _masks[1024];
	Common::Array<uint16> _pixelTable;
};

} // End of namespace QuickTime

#endif
