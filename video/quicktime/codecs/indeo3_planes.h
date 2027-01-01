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

#ifndef VIDEO_QUICKTIME_CODECS_INDEO3_PLANES_H
#define VIDEO_QUICKTIME_CODECS_INDEO3_PLANES_H

#include "common/array.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/indeo3_convert.h"

namespace QuickTime {

/**
 * The planes of an Indeo 3 image and the decoder that fills them.
 *
 * A frame holds three planes, V and U at a fourth of the size of the luma plane in both directions.
 * Every plane is a binary tree of cells, cut in rows or columns, and every cell is coded with one
 * of three kinds of block: 4x4 samples with four coded lines, 4x8 samples whose four coded lines
 * stand for eight rows, or 8x8 samples with two table entries for a line. A cell is predicted from
 * the line above it or, when it has a motion vector, from the frame before. The samples have 7
 * bits, and a frame is made of the deltas of tables that the header of the frame picks out of 24.
 *
 * Two sets of planes hold the frame that is decoded and the one before it. The decoder marks the
 * high bit of the chroma samples of the blocks that it leaves as they were, for the converters to
 * skip.
 */
class Indeo3Planes {
public:
	enum Result {
		kDecoded,  // The planes of planeSet() hold the frame.
		kEmpty,    // The frame has no data: the image stays as it is.
		kRefused,  // The header of the frame is not one of a frame that the decoder knows.
		kTrapped   // The data of a plane has a code that has no meaning, or does not fit the image.
	};

	/**
	 * @param sharedStripEdges  The older releases do not wrap the edges of the planes that a frame
	 *                          is predicted from around the strip; a strip shares them with its
	 *                          neighbours. They also count the motion vectors in 16 bits.
	 */
	explicit Indeo3Planes(bool sharedStripEdges);
	~Indeo3Planes();

	/**
	 * Makes the strips for an image.
	 *
	 * @param width   A multiple of 4, 16 to 640.
	 * @param height  A multiple of 4, 16 to 480.
	 */
	void setUp(uint width, uint height);

	Result decodeFrame(const byte *data, uint32 size);

	/** The planes that the last decoded frame is in: 0 or 3. */
	int planeSet() const { return _planeSet; }

	IndeoStrips &strips() { return _strips; }

private:
	struct DeltaTable {
		uint32 primary[256];
		uint32 secondary[256];
	};

	struct Geometry {
		byte rowBlocks[256];
		byte columnBlocks[256];
		byte columnStrip[256];
		uint32 rowOffset[256];
		uint32 columnOffset[256];
	};

	friend class Indeo3PlaneDecoder;

	void buildDeltaTables();
	void selectFrameTables(int codebookOffset, const byte *tableCodes);
	static void buildGeometry(Geometry &geometry, int rows, int firstColumns, int stride, int columns, uint nominalColumns, bool twoStrips);

	const bool _sharedStripEdges;
	IndeoStrips _strips;
	int _planeSet;
	uint _width;
	uint _height;

	// the 24 delta tables of the module and the 24 tables of 8x8 blocks that go with them
	DeltaTable _deltaTables[48];
	// what the header of a frame picked: a pair of tables for each of 16 numbers
	DeltaTable _frameTables[16];
	const DeltaTable *_codebook;

	uint32 _motionOffset[256];
	byte _stripSavedBits[IndeoStrips::kMaxStrips];
	Geometry _chroma;
	Geometry _chromaLast;
	Geometry _luma;
	Geometry _lumaLast;

	// where the marks of a plane that has none after it are written
	Common::Array<byte> _unwritten;
	Common::Array<byte> _frame;
};

} // End of namespace QuickTime

#endif
