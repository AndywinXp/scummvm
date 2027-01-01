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

#ifndef VIDEO_QUICKTIME_CODECS_SVQ1_TABLES_H
#define VIDEO_QUICKTIME_CODECS_SVQ1_TABLES_H

#include "common/array.h"
#include "common/endian.h"
#include "common/scummsys.h"

namespace QuickTime {

/**
 * Reads the bits of a Sorenson Video 1 stream, most significant bit first.
 *
 * Bits past the end read as zeros and set the overrun flag, so a damaged
 * stream never makes the reader leave its buffer. The buffer has to be
 * followed by at least four readable bytes.
 */
class Svq1BitReader {
public:
	Svq1BitReader() : _data(nullptr), _bits(0), _pos(0) {}

	/**
	 * Starts reading a buffer.
	 *
	 * @param data   The bytes. They are not copied.
	 */
	void reset(const byte *data, uint32 bytes) {
		_data = data;
		_bits = bytes * 8;
		_pos = 0;
	}

	/** The position of the next bit. */
	uint32 position() const { return _pos; }

	/** Whether a read went beyond the end of the data. */
	bool overrun() const { return _pos > _bits; }

	uint32 peek32() const {
		if (_pos >= _bits)
			return 0;

		const byte *at = _data + (_pos >> 3);
		const uint shift = _pos & 7;
		uint32 window = READ_BE_UINT32(at) << shift;
		if (shift)
			window |= (uint32)at[4] >> (8 - shift);

		return window;
	}

	void skip(uint count) { _pos += count; }

	/** Reads 1 to 32 bits as a number. */
	uint32 getBits(uint count) {
		const uint32 value = peek32() >> (32 - count);
		_pos += count;
		return value;
	}

	uint32 getBit() { return getBits(1); }

	/**
	 * Reads up to the next byte boundary and tells whether the bits that were
	 * skipped are all zero.
	 */
	bool padToByte() {
		const uint left = (8 - (_pos & 7)) & 7;
		return left == 0 || getBits(left) == 0;
	}

private:
	const byte *_data;
	uint32 _bits;
	uint32 _pos;
};

/**
 * A prefix code of the stream, as a tree that is walked bit by bit.
 *
 * The codes of the codebooks are short, the longest of the tables are the 22
 * bits of the mean values, and decoding is done once for every vector of a
 * picture, so a plain tree is quick enough.
 */
class Svq1CodeTable {
public:
	Svq1CodeTable() {}

	/**
	 * Builds the table. The symbol of a code is its index in the lists.
	 *
	 * @param codes    The codes, as numbers of their length in bits.
	 * @param lengths  The lengths in bits.
	 */
	void build(uint count, const uint32 *codes, const byte *lengths);

	/**
	 * Reads the next code.
	 *
	 * @return The symbol, or -1 when the bits are not a code of the table.
	 */
	int decode(Svq1BitReader &bits) const;

private:
	// A node holds two entries: the node to go to for a 0 and for a 1. An entry above 0 is the
	// index of a node, an entry below 0 is the symbol that ends the code as -(symbol + 1), and 0 is
	// a code that does not exist.
	Common::Array<int32> _nodes;
};

/**
 * The tables of the Sorenson Video 1 decoder: the prefix codes of the stream
 * and the codebooks of the vectors.
 */
class Svq1Tables {
public:
	Svq1Tables();

	enum BlockType {
		kBlockSkip = 0,   // The block of the previous picture at the same place.
		kBlockInter = 1,  // One motion vector for the whole macroblock.
		kBlockInter4V = 2,// One motion vector for each 8x8 quarter.
		kBlockIntra = 3   // Coded without a prediction.
	};

	/**
	 * The levels of the tree of blocks of a macroblock, from 4x2 (0) to 16x16
	 * (5).
	 */
	static const int kLevels = 6;

	/** The levels that have codebooks: those of up to 8x8 samples. */
	static const int kCodebookLevels = 4;

	static const int kVectorsPerStage = 16;
	static const int kStages = 6;

	const Svq1CodeTable &blockTypes() const { return _blockTypes; }
	const Svq1CodeTable &stages(bool intra, int level) const { return intra ? _intraStages[level] : _interStages[level]; }
	const Svq1CodeTable &mean(bool intra) const { return intra ? _intraMean : _interMean; }
	const Svq1CodeTable &motion() const { return _motion; }

	/**
	 * The first value of the symbols of the mean of predicted blocks: the table
	 * has 512 of them, from -256.
	 */
	static const int kInterMeanBase = -256;

	/**
	 * The first value of the symbols of the motion vector table: 64 of them,
	 * from -32.
	 */
	static const int kMotionBase = -32;

	/**
	 * The vectors of one level, as signed samples in rows of the width of the block, kStages * 16
	 * of them.
	 *
	 * @param level  0 to kCodebookLevels - 1.
	 */
	static const int8 *codebook(bool intra, int level);

private:
	Svq1CodeTable _blockTypes;
	Svq1CodeTable _intraStages[kLevels];
	Svq1CodeTable _interStages[kLevels];
	Svq1CodeTable _intraMean;
	Svq1CodeTable _interMean;
	Svq1CodeTable _motion;
};

} // End of namespace QuickTime

#endif
