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

#ifndef VIDEO_QUICKTIME_CODECS_H263_TABLES_H
#define VIDEO_QUICKTIME_CODECS_H263_TABLES_H

#include "common/array.h"
#include "common/scummsys.h"

#include "video/quicktime/codecs/h263_bits.h"

namespace QuickTime {

enum H263MacroblockType {
	kH263Inter = 0,
	kH263InterQuant = 1,
	kH263Inter4V = 2,
	kH263Intra = 3,
	kH263IntraQuant = 4
};

struct H263VlcRow {
	uint16 code;   // The bits of the code, as a number.
	uint8 length;  // How many bits the code has.
	int16 value;
};

/**
 * A table of variable length codes that is read with one look up.
 *
 * The table is indexed by the next bits of the stream, as many as the longest
 * code has; each entry holds the value of the code that starts with them and
 * the length of that code.
 */
class H263Vlc {
public:
	/** The answer for bits that start no code. */
	static const int kInvalid = -0x7FFF;

	H263Vlc() : _bits(0) {}

	/**
	 * Builds the table from its codes.
	 *
	 * @param rows   The codes; none of them starts another one.
	 * @param bits   The length of the longest code. Bits that start no code
	 *               are read as a whole of this many.
	 */
	void build(const H263VlcRow *rows, uint count, uint bits);

	/**
	 * Tells how many bits are read when the bits that start with some others are
	 * not a code.
	 *
	 * @param first  The first and the last of the windows of bits.
	 * @param last   The first and the last of the windows of bits.
	 */
	void setInvalidLength(uint first, uint last, uint bits) {
		for (uint i = first; i <= last; i++)
			_invalid[i] = (uint8)bits;
	}

	/**
	 * Reads one code.
	 *
	 * @return The value of the code, or kInvalid when the bits are not a code:
	 *         the bits that the decoder took a look at are read then, which is
	 *         where it goes on looking for the next group of blocks.
	 */
	int read(H263Bits &stream) const {
		const uint32 index = stream.peek(_bits);
		if (!_length[index]) {
			stream.skip(_invalid[index]);
			return kInvalid;
		}

		stream.skip(_length[index]);
		return _value[index];
	}

private:
	uint _bits;
	Common::Array<int16> _value;
	Common::Array<uint8> _length;
	Common::Array<uint8> _invalid;
};

/**
 * One code of the table of the transform coefficients, without its sign bit.
 */
struct H263CoefficientRow {
	uint16 code;
	uint8 length;
	uint8 last;   // Whether the coefficient is the last of the block.
	uint8 run;    // How many coefficients of the scan it skips.
	uint8 level;  // The size of the level.
};

struct H263Coefficient {
	bool last;
	int run;
	int level;   // With its sign.
};

/**
 * The table of the transform coefficients: a run of zeros, a level and whether
 * it is the last one, in the codes of the standard or in an escape code that
 * spells them out.
 */
class H263CoefficientVlc {
public:
	/** The codes of the table are at most this long, with the sign bit. */
	static const uint kBits = 13;

	void build();

	/**
	 * Reads one coefficient.
	 *
	 * @return false for bits that are not a code; all the bits that were looked
	 *         at are read then
	 */
	bool read(H263Bits &stream, H263Coefficient &coefficient) const;

private:
	// The entry of a 13 bit prefix: the length of its code with the sign bit, what the code says
	// and the size of the level with 0x80 added for a negative one; the level of the escape code is
	// 0.
	struct Entry {
		uint8 length;
		uint8 last;
		uint8 run;
		uint8 level;
	};

	Common::Array<Entry> _entries;
};

/**
 * What the decoder needs as data: the tables of codes and the tables that
 * turn a quantized level into the value of the transform.
 */
class H263Tables {
public:
	H263Tables();

	H263Vlc intraMacroblock;       // Macroblock type and chroma pattern of a picture without prediction.
	H263Vlc interMacroblock;       // The same in a picture with prediction.
	H263Vlc lumaPattern;           // The luma blocks that have coefficients.
	H263Vlc motionVector;          // The difference of a vector component.
	H263CoefficientVlc coefficient;

	/**
	 * The value that a level has in the transform: the reconstruction level of
	 * the standard times 256.
	 *
	 * @param quantizer  1 to 31. A damaged stream can leave a quantizer that
	 *                   is out of that range: the row of the table that its
	 *                   five low bits name is read then.
	 * @param level      -128 to 127.
	 */
	int fullLevel(int quantizer, int level) const { return _full[quantizer & 31][(level + 128) & 255]; }

	/**
	 * The same times the square root of a half: the value of a coefficient that
	 * has the lowest frequency in one of the two directions.
	 */
	int halfLevel(int quantizer, int level) const { return _half[quantizer & 31][(level + 128) & 255]; }

private:
	int32 _full[32][256];
	int32 _half[32][256];
};

/**
 * The place in the block of the coefficient that is read at a place of the
 * scan: row * 8 + column.
 */
extern const uint8 kH263Zigzag[64];

/**
 * The rounding of the sixteenths of a sample that the sum of four vectors of a
 * macroblock leaves, for the chroma vector.
 */
extern const int kH263ChromaRounding[16];

/**
 * The weights of the overlapped prediction of a block of 8x8 luma samples. A sample is predicted
 * with the vector of the block, with the one of the block above or below it and with the one of the
 * block at its left or right; the three weights of a sample add up to eight.
 */
//@{
extern const int kH263ObmcOwn[64];    // The block's own vector.
extern const int kH263ObmcAbove[32];  // The vector of the block above, for the four upper rows.
extern const int kH263ObmcBelow[32];  // The vector of the block below, for the four lower rows.
extern const int kH263ObmcSide[64];   // The vector of the block at the left for the first four columns, the one at the right for the last four.
//@}

} // End of namespace QuickTime

#endif
