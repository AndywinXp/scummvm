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

#ifndef VIDEO_QUICKTIME_MODERN_CODEC_CINEPAK_H
#define VIDEO_QUICKTIME_MODERN_CODEC_CINEPAK_H

#include "common/array.h"
#include "graphics/surface.h"

namespace QuickTimeModern {

class IndexedDevice;

/**
 * How the blocks of a Cinepak picture were drawn by the frames so far: from the
 * one-vector codebook, from the same codebook by a chunk of the delta kind, or
 * from the four-vector one.
 *
 * The modern decoder writes 16 bit pixels with a checkerboard of rounded and
 * truncated colours: the pixels of a row come in pairs and the pair of a row is
 * the pair of the row above with its two pixels swapped. A one-vector block of
 * a delta chunk breaks the pattern in the left pair of its third row, which
 * keeps the order of the row above it. The pixels that it writes to a device of
 * 256 colours follow patterns of their own for each kind of block. The decoder
 * that writes the pixels does not tell which blocks are which, and the blocks
 * that a frame leaves alone keep what an earlier frame drew, so every frame of a
 * sequence is walked here once more, only far enough to update the kinds.
 */
class CinepakBlocks {
public:
	enum BlockKind {
		kBlockNone,           // Not drawn yet.
		kBlockOneVector,
		kBlockOneVectorDelta, // Drawn from the one-vector codebook by a chunk of the delta kind.
		kBlockFourVectors
	};

	CinepakBlocks(uint width, uint height);

	/**
	 * Walk a sample that was decoded: the blocks that it draws take their new
	 * kind, the others keep theirs.
	 */
	void update(const byte *data, uint32 size);

	/**
	 * The kind of the block that holds a pixel; kBlockNone outside the picture.
	 */
	BlockKind kindAt(int x, int y) const;

	/**
	 * Whether the pixel is one of the two whose rounding is the other way: the
	 * left pair of the third row of a one-vector block of a delta chunk.
	 */
	bool swapsRounding(int x, int y) const;

	/**
	 * Write the rows of a decoded picture to a device of 256 colours the way the
	 * decoder does: every pixel takes the entry of the dither lookup of its
	 * colour that belongs to its place in its block.
	 *
	 * @param image        The picture, in full colour.
	 * @param destination  The surface of the device, one index to a byte.
	 * @param top          The first row.
	 * @param bottom       One past the last row.
	 * @param device       The colour table of the device and its lookup.
	 */
	void writeIndexed(const Graphics::Surface &image, Graphics::Surface &destination, int top, int bottom, const IndexedDevice &device) const;

private:
	void walkStrips(const byte *frame, uint32 size);
	void walkChunk(const byte *chunk, uint32 size, uint kind, uint firstRow, uint rows);

	uint _columns;
	uint _rows;
	Common::Array<byte> _kinds;
};

} // End of namespace QuickTimeModern

#endif
