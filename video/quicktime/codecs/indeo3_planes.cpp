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

#include "video/quicktime/codecs/indeo3_planes.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/codecs/indeo3_tables.h"

namespace QuickTime {

namespace {

const uint kRow = 0xB0;               // the bytes of a row of a plane
const uint kTablesPerSet = 24;
const uint kBlockTables = 2 * kTablesPerSet;
const uint kUnwrittenBytes = 0x20000;
const uint kUnwrittenOffset = 0x1000;
const uint kFramePadding = 256;
const uint kMaxCellBlocks = 100;
const byte kMark = 0x80;

enum Family {
	kBlocks4x4, // modes 0 and 1
	kBlocks4x8, // modes 3 and 4 (intra), 11 and 12 (inter)
	kBlocks8x8  // mode 10
};

/**
 * The bits and the bytes of the data of a plane.
 *
 * The bits are kept in a byte with a marker below the ones that are not used yet: 0x80 is empty.
 * When they run out, the next byte of the data is loaded into them.
 */
struct BitStream {
	const byte *data;
	const byte *end;
	byte bits;

	bool overrun() const { return data > end; }

	// takes the top bit without asking whether it is the marker: the end of the buffer reads as a
	// one
	unsigned shiftBit() {
		const unsigned bit = bits >> 7;
		bits = (byte)(bits << 1);
		return bit;
	}

	// loads the next byte behind a bit that was taken as a one: the marker takes its place and the
	// first data bit of the byte is dropped
	void reload() {
		const unsigned value = *data++;
		bits = (byte)((value << 1) | 1);
	}

	unsigned readBit() {
		unsigned bit = shiftBit();
		if (bit && bits == 0) {
			const unsigned value = *data++;
			bits = (byte)((value << 1) | 1);
			bit = value >> 7;
		}

		return bit;
	}
};

inline uint32 load32(const byte *p) {
	return READ_LE_UINT32(p);
}

inline void store32(byte *p, uint32 value) {
	WRITE_LE_UINT32(p, value);
}

inline uint32 average(uint32 a, uint32 b) {
	return ((a + b) >> 1) & 0x7F7F7F7Fu;
}

// A code whose delta makes the sum negative as a 32 bit number is the first half of a pair (a
// dyad): the delta of the second code, in the upper half of its table entry, corrects the lower
// half, and the marks of both halves are taken off.
inline uint32 fixDyad(uint32 value, uint32 secondEntry) {
	value ^= 0x80008000u;
	return (value & 0xFFFF0000u) | ((value + (secondEntry >> 16)) & 0xFFFFu);
}

inline uint32 applyDelta(uint32 value, const uint32 *table, const byte *code, bool &dyad) {
	value += table[code[0]];
	dyad = (int32)value < 0;
	if (dyad)
		value = fixDyad(value, table[code[1]]);

	return value;
}

} // End of anonymous namespace

class Indeo3PlaneDecoder {
public:
	Indeo3PlaneDecoder(Indeo3Planes &owner, int current, int reference, const Indeo3Planes::Geometry &geometry,
			const Indeo3Planes::Geometry &lastGeometry) : _owner(owner), _strips(owner._strips), _current(current), _reference(reference),
			_geometry(geometry), _lastGeometry(lastGeometry), _savedBits(0) {}

	bool decode(const byte *stream, const byte *end);

private:
	struct Cell {
		Family family;
		bool inter;             // the blocks add their deltas to the pixels in place instead of to the line above
		bool hasMotion;
		byte *dst;              // the top left pixel of the next block
		byte columnsLeft;       // blocks left in the row of blocks
		int32 rowsLeft;         // rows of blocks left after this one
		int32 width;            // blocks in a row
		int32 rowStep;          // from the end of a row of blocks to the first block of the next row
		byte *flags;            // one past the mark of the last block of the row, in the plane after this one
		bool pairPending;       // the escape byte under the data pointer serves the next block too
		bool topOfStrip;
		bool firstRow;
		const Indeo3Planes::DeltaTable *table;
		const Indeo3Planes::DeltaTable *auxTable;
		byte *savedBits;
		bool trapped;           // the data holds a code that has no meaning
	};

	bool decodeLeaf(unsigned columnNode, unsigned rowNode, bool hasMotion, uint32 motion);
	bool decodeBlocks(Cell &c);
	bool blockLines(Cell &c, int firstLine, bool checkFirst, const byte *base, uint32 left, uint32 right);
	bool blockEscape(Cell &c, int line, unsigned code, const byte *base, uint32 left, uint32 right);
	void codedLine(Cell &c, int line, const byte **base, uint32 &left, uint32 &right);
	void fillLines(Cell &c, int from, int to, uint32 left, uint32 right);
	bool solidBlock(Cell &c);
	bool runBlocks(Cell &c);
	bool nextBlock(Cell &c);
	void markUnchanged(Cell &c);
	void markSolid(Cell &c);
	void markCell(const Cell &c, int32 rows);
	void loadPredictor(const Cell &c, uint32 &left, uint32 &right);
	void filterLineAbove(const Cell &c, unsigned table);

	static int blockUnits(const Cell &c) { return c.family == kBlocks8x8 ? 2 : 1; }
	static byte *rowOf(const Cell &c, int row) { return c.dst + kRow * row; }
	static const uint32 *lineTable(const Cell &c, int line) { return (line & 1) ? c.table->primary : c.table->secondary; }

	bool insideArena(const IndeoStrip &strip, const byte *p, int64 size) const;

	Indeo3Planes &_owner;
	IndeoStrips &_strips;
	BitStream _bits;
	const int _current;
	const int _reference;
	const Indeo3Planes::Geometry &_geometry;
	const Indeo3Planes::Geometry &_lastGeometry;
	byte _savedBits;
};

// Answers false when the cell is complete.
bool Indeo3PlaneDecoder::nextBlock(Cell &c) {
	const int units = blockUnits(c);

	// a block of eight samples in a cell that is a block of four wide runs out of the cell: the
	// data makes no sense
	if (c.columnsLeft < units) {
		c.trapped = true;
		return false;
	}

	c.dst += 4 * units;
	c.columnsLeft = (byte)(c.columnsLeft - units);
	if (c.columnsLeft != 0)
		return true;

	const int rowUnits = c.family == kBlocks4x4 ? 1 : 2;
	c.flags += kRow * rowUnits;
	c.dst += c.rowStep;
	c.columnsLeft = (byte)c.width;

	// only the ends of the rows of the intra 4x8 loop and of the 8x8 loops take the mark of the
	// first row away
	if (c.family != kBlocks4x8 || !c.inter)
		c.topOfStrip = false;

	c.firstRow = false;
	if (c.rowsLeft < rowUnits)
		return false;

	c.rowsLeft -= rowUnits;
	return true;
}

// The high bit of the samples of V and U of a block that is as it was: the sample of U of the same
// set sits 88 bytes behind the one of V. The blocks of the 4x8 family cover two rows of chroma,
// those of the 8x8 family two samples of each.
void Indeo3PlaneDecoder::markUnchanged(Cell &c) {
	byte *flag = c.flags - c.columnsLeft;
	switch (c.family) {
	case kBlocks4x4:
		flag[0] |= kMark;
		flag[0x58] |= kMark;
		break;
	case kBlocks4x8:
		flag[0x108] |= kMark;
		flag[0x58] |= kMark;
		flag[0xB0] |= kMark;
		flag[0] |= kMark;
		break;
	default:
		flag[0x108] |= kMark;
		flag[0x109] |= kMark;
		flag[0x58] |= kMark;
		flag[0x59] |= kMark;
		flag[0xB0] |= kMark;
		flag[0xB1] |= kMark;
		flag[0] |= kMark;
		flag[1] |= kMark;
		break;
	}
}

// The mark of a block of one value is in the sample of V only
void Indeo3PlaneDecoder::markSolid(Cell &c) {
	byte *flag = c.flags - c.columnsLeft;
	switch (c.family) {
	case kBlocks4x4:
		flag[0] |= kMark;
		break;
	case kBlocks4x8:
		flag[0xB0] |= kMark;
		flag[0] |= kMark;
		break;
	default:
		flag[0xB4] |= kMark;
		flag[4] |= kMark;
		flag[0xB0] |= kMark;
		flag[0] |= kMark;
		break;
	}
}

// The blocks of 8x8 samples of the first row of a cell take the samples of the line above, each
// repeated; the inter blocks are predicted from the pixels in place.
void Indeo3PlaneDecoder::loadPredictor(const Cell &c, uint32 &left, uint32 &right) {
	left = 0;
	right = 0;
	if (c.inter && c.family != kBlocks4x8)
		return;

	if (c.family != kBlocks8x8 || !c.firstRow) {
		left = load32(c.dst - kRow);
		if (c.family == kBlocks8x8)
			right = load32(c.dst - kRow + 4);

		return;
	}

	const byte *above = c.dst - kRow;
	left = (uint32)above[0] | ((uint32)above[0] << 8) | ((uint32)above[2] << 16) | ((uint32)above[2] << 24);
	right = (uint32)above[4] | ((uint32)above[4] << 8) | ((uint32)above[6] << 16) | ((uint32)above[6] << 24);
}

// One coded line of a block. A dyad uses two codes, so the position in the data moves on by one.
// The intra blocks hand the values of their last line on in left and right.
void Indeo3PlaneDecoder::codedLine(Cell &c, int line, const byte **base, uint32 &left, uint32 &right) {
	const byte *code = *base + line;
	bool dyad = false;
	switch (c.family) {
	case kBlocks4x4: {
		const uint32 *table = lineTable(c, line);
		byte *row = rowOf(c, line);
		const uint32 value = applyDelta(c.inter ? load32(row) : left, table, code, dyad);
		store32(row, value);
		left = value;
		break;
	}
	case kBlocks4x8:
		if (c.inter) {
			const uint32 *table = lineTable(c, line);
			byte *rowA = rowOf(c, 2 * line);
			byte *rowB = rowOf(c, 2 * line + 1);
			const uint32 delta = table[code[0]];
			uint32 a = load32(rowA) + delta;
			uint32 b = load32(rowB) + delta;
			dyad = (int32)b < 0;
			if (dyad) {
				const uint32 second = table[code[1]];
				a = fixDyad(a, second);
				b = fixDyad(b, second);
			}

			store32(rowA, a);
			store32(rowB, b);
		} else {
			const uint32 *table = lineTable(c, line);
			const uint32 previous = left;
			const uint32 value = applyDelta(previous, table, code, dyad);
			store32(rowOf(c, 2 * line + 1), value);
			store32(rowOf(c, 2 * line), line == 0 && c.topOfStrip ? average(value, value) : average(value, previous));
			left = value;
		}

		break;
	default: {
		const uint32 *auxPrimary = c.auxTable->primary;
		const uint32 *auxSecondary = c.auxTable->secondary;
		if (c.inter) {
			byte *rowA = rowOf(c, 2 * line);
			byte *rowB = rowOf(c, 2 * line + 1);
			unsigned leftCode = code[0];
			const uint32 deltaRight = auxSecondary[leftCode];
			uint32 b = load32(rowB + 4) + deltaRight;
			uint32 a = deltaRight + load32(rowA + 4);
			dyad = (int32)a < 0;
			if (dyad) {
				leftCode = code[1];
				a ^= 0x80000000u;
				b ^= 0x80000000u;
			}

			store32(rowA + 4, a);
			store32(rowB + 4, b);
			const uint32 deltaLeft = auxPrimary[leftCode];
			store32(rowA, load32(rowA) + deltaLeft);
			store32(rowB, load32(rowB) + deltaLeft);
		} else {
			unsigned leftCode = code[0];
			uint32 r = right + auxSecondary[leftCode];
			dyad = (int32)r < 0;
			if (dyad) {
				leftCode = code[1];
				r ^= 0x80000000u;
			}

			const uint32 l = left + auxPrimary[leftCode];
			byte *rowCoded = rowOf(c, 2 * line + 1);
			byte *rowMean = rowOf(c, 2 * line);
			store32(rowCoded + 4, r);
			store32(rowCoded, l);
			if (line == 0) {
				if (c.topOfStrip) {
					store32(rowMean, l);
					store32(rowMean + 4, r);
				} else {
					store32(rowMean, average(l, load32(rowMean - kRow)));
					store32(rowMean + 4, average(r, load32(rowMean - kRow + 4)));
				}
			} else {
				store32(rowMean, average(l, left));
				store32(rowMean + 4, average(r, right));
			}

			left = l;
			right = r;
		}

		break;
	}
	}

	if (dyad)
		++*base;
}

// The lines of the block that are not coded repeat the last values (the inter blocks leave the
// pixels). The first row of a block of 8 samples is the mean of the value and the line above, or a
// copy of it at the top of a strip.
void Indeo3PlaneDecoder::fillLines(Cell &c, int from, int to, uint32 left, uint32 right) {
	if (c.inter)
		return;

	switch (c.family) {
	case kBlocks4x4:
		for (int row = from; row < to; row++)
			store32(rowOf(c, row), left);

		break;
	case kBlocks4x8:
		for (int row = 2 * from; row < 2 * to; row++)
			store32(rowOf(c, row), left);

		break;
	default:
		for (int row = 2 * from; row < 2 * to; row++) {
			if (row == 0) {
				if (c.topOfStrip) {
					store32(rowOf(c, 0), left);
					store32(rowOf(c, 0) + 4, right);
				} else {
					store32(rowOf(c, 0), average(left, load32(rowOf(c, 0) - kRow)));
					store32(rowOf(c, 0) + 4, average(right, load32(rowOf(c, 0) - kRow + 4)));
				}
			} else {
				store32(rowOf(c, row), left);
				store32(rowOf(c, row) + 4, right);
			}
		}

		break;
	}
}

// 0xF8: a block of one value. The value byte follows; one with bit 7 set serves two blocks, the
// first of them leaves the pair pending. The 8x8 family toggles the pair state even for a value
// below 0x80. An intra block of 8x8 samples counts as one unit of the row here, so the loop goes on
// past the end of the row: a stream that does that has no meaning.
bool Indeo3PlaneDecoder::solidBlock(Cell &c) {
	BitStream &s = _bits;
	unsigned value = s.data[1];
	if (c.family == kBlocks8x8) {
		c.pairPending = !c.pairPending;
		if (value >= 0x80) {
			if (c.pairPending)
				s.data -= 2;

			value &= 0x7F;
		}
	} else if (value >= 0x80) {
		if (!c.pairPending)
			s.data -= 2;

		c.pairPending = !c.pairPending;
		value &= 0x7F;
	}

	markSolid(c);
	s.data += 2;
	const uint32 fill = value * 0x01010101u;
	const int rows = c.family == kBlocks4x4 ? 4 : 8;
	for (int row = 0; row < rows; row++) {
		store32(rowOf(c, row), fill);
		if (c.family == kBlocks8x8)
			store32(rowOf(c, row) + 4, fill);
	}

	if (c.family == kBlocks8x8 && !c.inter) {
		c.trapped = true;
		return false;
	}

	// the handler of the blocks of 4x8 samples serves the loop of the intra blocks and the one of
	// the inter blocks: it goes on with the one that the motion vector of the cell chooses, not
	// with the one it came from
	if (c.family == kBlocks4x8)
		c.inter = c.hasMotion;

	return nextBlock(c);
}

// 0xFB at the start of a block: a run of blocks. The byte after the escape is the count and,
// through the table of run classes, the kind of run: class 1 copies the line above into the blocks
// (intra) or leaves them as the motion copy made them (inter); class 2 leaves them and marks the
// chroma blocks as unchanged (its count is 0x20 more than the number of blocks). The other classes
// have no meaning. The count is a signed byte counted down to -1, so counts of 0x81 and more run no
// block; a pending pair takes one block off the first kind.
bool Indeo3PlaneDecoder::runBlocks(Cell &c) {
	BitStream &s = _bits;
	int8 count = (int8)s.data[1];
	const unsigned klass = kIndeo3RunClass[(byte)count] >> 2;
	s.data += 2;
	if (klass == 0 || klass == 3) {
		c.trapped = true;
		return false;
	}

	if (klass == 2) {
		count = (int8)(count - 0x20);
		byte *flag = c.flags - c.columnsLeft;
		for (;;) {
			count = (int8)(count - 1);
			if (count < 0)
				return true;

			if (c.family == kBlocks8x8) {
				flag[0x108] |= kMark;
				flag[0x109] |= kMark;
				flag[0x58] |= kMark;
				flag[0x59] |= kMark;
				flag[0xB0] |= kMark;
				flag[0xB1] |= kMark;
				flag[0] |= kMark;
				flag[1] |= kMark;
			} else {
				markUnchanged(c);
			}

			const byte *flagsBefore = c.flags;
			if (!nextBlock(c))
				return false;

			if (c.flags != flagsBefore)
				flag = c.flags - c.columnsLeft;
			else
				++flag;
		}
	}

	if (c.pairPending) {
		c.pairPending = false;
		count = (int8)(count - 1);
	}

	for (;;) {
		count = (int8)(count - 1);
		if (count < 0)
			return true;

		uint32 left, right;
		loadPredictor(c, left, right);
		fillLines(c, 0, 4, left, right);
		if (!nextBlock(c))
			return false;
	}
}

// The lines of a block from firstLine on. `base` is where the code of line 0 is (moved on by the
// dyads of the lines before). The escapes that mean something are, at line 0: F8 to FF; at line 1:
// FB to FE; at line 2: FB to FD; at line 3: FB and FC. Any other code has no meaning. Answers false
// when the cell is complete or the data is not valid.
bool Indeo3PlaneDecoder::blockLines(Cell &c, int firstLine, bool checkFirst, const byte *base, uint32 left, uint32 right) {
	for (int line = firstLine; line < 4; line++) {
		const unsigned code = base[line];
		if (code >= 0xF8 && (line != firstLine || checkFirst))
			return blockEscape(c, line, code, base, left, right);

		codedLine(c, line, &base, left, right);
	}

	_bits.data = base + 4;
	return nextBlock(c);
}

bool Indeo3PlaneDecoder::blockEscape(Cell &c, int line, unsigned code, const byte *base, uint32 left, uint32 right) {
	BitStream &s = _bits;
	if (line == 0 && code == 0xF8) {
		s.data = base;
		return solidBlock(c);
	}

	if (line == 0 && (code == 0xF9 || code == 0xFA)) {
		if (code == 0xF9)
			c.pairPending = !c.pairPending;

		s.data = base;
		if (!c.pairPending)
			s.data++;

		markUnchanged(c);
		return nextBlock(c);
	}

	if (line == 0 && code == 0xFB) {
		s.data = base;
		return runBlocks(c);
	}

	if (code == 0xFB || code == 0xFC) {
		// the rest of the block repeats the last value or is left alone; the escape byte stays for
		// the next block as the second half of the pair
		c.pairPending = !c.pairPending;
		fillLines(c, line, 4, left, right);
		s.data = base + line;
		if (line == 0 && !c.pairPending)
			s.data++;

		return nextBlock(c);
	}

	if (code == 0xFD && line <= 2) {
		fillLines(c, line, 4, left, right);
		s.data = base + line + 1;
		return nextBlock(c);
	}

	if (code == 0xFE && line <= 1) {
		fillLines(c, line, 3, left, right);
		return blockLines(c, 3, false, base - (line == 0 ? 2 : 1), left, right);
	}

	if (code == 0xFF && line == 0) {
		fillLines(c, 0, 2, left, right);
		return blockLines(c, 2, false, base - 1, left, right);
	}

	c.trapped = true;
	return false;
}

bool Indeo3PlaneDecoder::decodeBlocks(Cell &c) {
	// the loops of the blocks of 4x8 and 8x8 samples keep the bit buffer and the end of the cell
	// restores it; the loops of 4x4 samples do not
	if (c.family != kBlocks4x4)
		*c.savedBits = _bits.bits;

	for (;;) {
		if (_bits.overrun())
			return false;

		uint32 left, right;
		loadPredictor(c, left, right);
		if (!blockLines(c, 0, true, _bits.data, left, right))
			return !c.trapped && !_bits.overrun();
	}
}

// The line above a cell, translated before the cell uses it: the cells whose table number has bit 3
// set ask for it
void Indeo3PlaneDecoder::filterLineAbove(const Cell &c, unsigned table) {
	byte *above = c.dst - kRow;
	const byte *filter = kIndeo3BorderFilter + ((table & 7) << 7);
	for (int x = 4 * c.width - 1; x >= 0; x--)
		above[x] = filter[above[x]];
}

// A null cell that is followed by a one: the blocks of the cell are unchanged, a pair of marks for
// each
void Indeo3PlaneDecoder::markCell(const Cell &c, int32 rows) {
	byte *rowStart = c.flags - c.width;
	for (int32 row = 0; row < rows; row++) {
		for (int32 x = 0; x < c.width; x++) {
			rowStart[x + 0x58] |= kMark;
			rowStart[x] |= kMark;
		}

		rowStart += kRow;
	}
}

bool Indeo3PlaneDecoder::insideArena(const IndeoStrip &strip, const byte *p, int64 size) const {
	const byte *begin = strip.memory.data();
	return p >= begin && size >= 0 && (int64)(p - begin) + size <= (int64)strip.memory.size();
}

// `motion` is the offset in the plane of the vector of the cell, when it has one.
bool Indeo3PlaneDecoder::decodeLeaf(unsigned columnNode, unsigned rowNode, bool hasMotion, uint32 motion) {
	const uint stripIndex = _geometry.columnStrip[columnNode];
	if (stripIndex >= _strips.count())
		return false;

	IndeoStrip &strip = _strips.strip(stripIndex);
	const Indeo3Planes::Geometry &geo = strip.isLast ? _lastGeometry : _geometry;
	byte *referencePlane = strip.plane[_reference];
	byte *currentPlane = strip.plane[_current];
	byte *nextPlane = _current + 1 < 6 ? strip.plane[_current + 1] : _owner._unwritten.data() + kUnwrittenOffset;

	const int32 rows = geo.rowBlocks[rowNode];
	const uint32 rowOffset = geo.rowOffset[rowNode];
	const int32 width = geo.columnBlocks[columnNode];
	const int32 position = (int32)(rowOffset + geo.columnOffset[columnNode]);
	if (rows <= 0 || rows >= (int32)kMaxCellBlocks || width <= 0 || width >= (int32)kMaxCellBlocks || position < 0)
		return false;

	// the cell, the line above it and the marks that it makes have to lie inside the memory of the
	// strip
	const int64 cellBytes = (int64)(4 * rows - 1) * kRow + 4 * width + 8;
	if (!insideArena(strip, currentPlane + position - kRow, cellBytes + kRow))
		return false;

	const bool flagsInStrip = _current + 1 < 6;
	const int64 flagBytes = (int64)width + (int64)kRow * rows + 0x120;
	if (flagsInStrip && !insideArena(strip, nextPlane + (position >> 2), flagBytes))
		return false;

	if (!flagsInStrip && (position >> 2) + flagBytes + kUnwrittenOffset > kUnwrittenBytes)
		return false;

	Cell cell;
	memset(&cell, 0, sizeof(cell));
	cell.hasMotion = hasMotion;
	cell.width = width;
	cell.columnsLeft = (byte)width;
	cell.dst = currentPlane + position;
	cell.flags = nextPlane + (position >> 2) + width;
	cell.topOfStrip = rowOffset == 0;
	cell.savedBits = _owner._sharedStripEdges ? &_owner._stripSavedBits[stripIndex] : &_savedBits;
	const int32 rowSkip = (int32)kRow * 4 - 4 * width;

	byte *dst = cell.dst;
	if (hasMotion) {
		// the motion copy: the vector is a whole number of pixels
		const int32 delta = (int32)motion >> 2;
		byte *source = referencePlane + position + delta;
		if (!insideArena(strip, source, cellBytes))
			return false;

		for (int32 row = 0; row < rows; row++) {
			for (int32 x = 0; x < width; x++) {
				store32(dst, load32(source));
				store32(dst + kRow, load32(source + kRow));
				store32(dst + 2 * kRow, load32(source + 2 * kRow));
				store32(dst + 3 * kRow, load32(source + 3 * kRow));
				source += 4;
				dst += 4;
			}

			source += rowSkip;
			dst += rowSkip;
		}

		dst = cell.dst;
	}

	BitStream &s = _bits;
	if (!s.shiftBit()) {
		// the null cell: a bit that is a one loads the next byte into the bit buffer, and the bit
		// after it tells what kind of null cell it is
		if (s.shiftBit())
			s.reload();

		if (s.shiftBit()) {
			markCell(cell, rows);
			// the end of the marking gives the bits back from the copy that the last cell with data
			// kept: a stale value, which only a stream that marks a cell after the null code in the
			// middle of a plane can show
			s.bits = *cell.savedBits;
		} else if (!hasMotion) {
			for (int32 row = 0; row < rows; row++) {
				for (int32 x = 0; x < width; x++) {
					const uint32 above = load32(dst - kRow);
					store32(dst, above);
					store32(dst + kRow, above);
					store32(dst + 2 * kRow, above);
					store32(dst + 3 * kRow, above);
					dst += 4;
				}

				dst += rowSkip;
			}
		}

		return true;
	}

	// a cell with data: the byte of the descriptor holds the mode (high nibble) and the number of
	// the delta table (low nibble)
	const unsigned descriptor = *s.data++;
	const unsigned mode = descriptor >> 4;
	const unsigned table = descriptor & 0xF;
	const Indeo3Planes::DeltaTable *codebookTable = _owner._codebook + table;
	const Indeo3Planes::DeltaTable *frameTable = &_owner._frameTables[table];
	switch (mode) {
	case 0:
		cell.family = kBlocks4x4;
		cell.inter = hasMotion;
		cell.table = codebookTable;
		if (table & 8)
			filterLineAbove(cell, table);

		break;
	case 1:
		cell.family = kBlocks4x4;
		cell.inter = hasMotion;
		cell.table = frameTable;
		break;
	case 3:
		cell.family = kBlocks4x8;
		cell.inter = false;
		cell.table = codebookTable;
		if (table & 8)
			filterLineAbove(cell, table);

		break;
	case 4:
		cell.family = kBlocks4x8;
		cell.inter = false;
		cell.table = frameTable;
		break;
	case 10:
		cell.family = kBlocks8x8;
		cell.inter = hasMotion;
		cell.table = codebookTable;
		cell.auxTable = codebookTable + kTablesPerSet;
		cell.firstRow = true;

		// the tables of the blocks of 8 by 8 samples are the 24 that follow the tables of 4 by 4: a
		// codebook near the end has none
		if (cell.auxTable >= _owner._deltaTables + kBlockTables)
			return false;

		if (table & 8)
			filterLineAbove(cell, table);

		break;
	case 11:
		cell.family = kBlocks4x8;
		cell.inter = true;
		cell.table = codebookTable;
		break;
	case 12:
		cell.family = kBlocks4x8;
		cell.inter = true;
		cell.table = frameTable;
		break;
	default:
		return false;
	}

	cell.rowStep = rowSkip + (cell.family == kBlocks4x4 ? 0 : 0x2C0);
	cell.rowsLeft = rows - (cell.family == kBlocks4x4 ? 1 : 2);

	// the blocks of eight rows write two rows of blocks even in a cell that has one
	if (cell.family != kBlocks4x4 && rows < 2 && !insideArena(strip, currentPlane + position, (int64)7 * kRow + 4 * width + 8))
		return false;

	return decodeBlocks(cell);
}

bool Indeo3PlaneDecoder::decode(const byte *stream, const byte *end) {
	// the planes that the frame predicts from are copied around: the four bytes before a row hold
	// the last four samples and the four behind it the first four
	if (_reference != 0 && _reference != 3) {
		if (_owner._sharedStripEdges) {
			// each strip shares its edge with the next one: its right border takes the first four
			// samples of the next strip, and the left border of the next strip takes its last four;
			// the borders of the first and of the last strip stay as they are
			for (uint i = 0; i + 1 < _strips.count(); i++) {
				byte *row = _strips.strip(i).plane[_reference];
				byte *nextRow = _strips.strip(i + 1).plane[_reference];
				for (int32 left = _strips.strip(i).height; left > 0; left -= 4) {
					store32(nextRow - 4, load32(row + 0x24));
					store32(row + 0x28, load32(nextRow));
					row += kRow;
					nextRow += kRow;
				}
			}
		} else {
			for (uint i = 0; i < _strips.count(); i++) {
				byte *row = _strips.strip(i).plane[_reference];
				for (int32 left = _strips.strip(i).height; left > 0; left -= 4) {
					store32(row - 4, load32(row + 0x24));
					store32(row + 0x28, load32(row));
					row += kRow;
				}
			}
		}
	}

	_bits.data = stream;
	_bits.end = end;
	_bits.bits = 0x80;

	uint32 path = 1; // the splits that are open: two bits each, 2 is a split of the rows and 0 one of the columns, with a one under the root
	uint32 treeFlag = 0; // 0 in the tree of the motion vectors, a power of two (the depth) in a tree of cells
	unsigned columnNode = 1;
	unsigned rowNode = 1;
	bool hasMotion = false;
	uint32 motion = 0;
	bool planeDone = false;

	// every step of a plane that has sense takes two bits at least; the bits of a plane that ran
	// dry stay empty, so the steps are counted
	uint32 steps = 0;
	const uint32 maxSteps = 8 * (uint32)(end - stream) + 64;

	while (!planeDone) {
		if (_bits.overrun() || ++steps > maxSteps)
			return false;

		if (!_bits.readBit()) {
			path <<= 2;
			treeFlag <<= 1;
			if (!_bits.shiftBit()) {
				rowNode = (rowNode << 1) & 0xFF;
				path += 2;
			} else {
				columnNode = (columnNode << 1) & 0xFF;
			}

			continue;
		}

		if (treeFlag == 0) {
			// a leaf of the tree of motion vectors: the next bit says whether a vector follows (the
			// byte that names it) or the cell is intra
			path = (path << 2) + 1;
			treeFlag = 1;
			if (_bits.shiftBit()) {
				motion = _owner._motionOffset[*_bits.data++];
				hasMotion = true;
			} else {
				hasMotion = false;
			}

			continue;
		}

		if (!decodeLeaf(columnNode, rowNode, hasMotion, motion))
			return false;

		// the next cell: up the tree while both halves are done, then across to the other half
		for (;;) {
			if (path & 1) {
				if (treeFlag == 1) {
					treeFlag = 0;
				} else {
					treeFlag >>= 1;
					if (path & 2)
						rowNode >>= 1;
					else
						columnNode >>= 1;
				}

				path >>= 2;
				if (path == 0) {
					planeDone = true;
					break;
				}

				continue;
			}

			++path;
			if (path & 2)
				rowNode = (rowNode + 1) & 0xFF;
			else
				columnNode = (columnNode + 1) & 0xFF;

			break;
		}
	}

	// the borders of the plane: a luma plane repeats its first sample to the left, the planes of
	// neighbouring strips share their edge samples, and the last strip repeats its last sample to
	// the right
	if (_current == 0 || _current == 3) {
		const IndeoStrip &first = _strips.strip(0);
		byte *row = first.plane[_current];
		for (int32 left = first.height; left > 0; left -= 2) {
			row[-1] = row[0];
			row[kRow - 1] = row[kRow];
			row += 2 * kRow;
		}
	}

	const bool luma = _current == 0 || _current == 3;
	for (uint i = 0; i < _strips.count(); i++) {
		IndeoStrip &strip = _strips.strip(i);
		if (i + 1 == _strips.count()) {
			byte *row = strip.plane[_current];
			int32 left = strip.height;
			int32 columns = strip.width;
			if (!luma) {
				left >>= 2;
				columns >>= 2;
			}

			row += columns;
			for (; left > 0; left -= 2) {
				row[0] = row[-1];
				row[kRow] = row[kRow - 1];
				row += 2 * kRow;
			}

			break;
		}

		byte *a = strip.plane[_current];
		byte *b = _strips.strip(i + 1).plane[_current];
		if (!luma) {
			for (int32 left = strip.height; left != 0; left -= 4) {
				store32(b - 4, load32(a + 0x24));
				store32(a + 0x28, load32(b));
				a += kRow;
				b += kRow;
			}
		} else {
			for (int32 left = strip.height; left != 0; left--) {
				store32(b - 4, load32(a + 0x9C));
				store32(a + 0xA0, load32(b));
				store32(b - 8, load32(a + 0x98));
				store32(a + 0xA4, load32(b + 4));
				a += kRow;
				b += kRow;
			}
		}
	}

	return true;
}

Indeo3Planes::Indeo3Planes(bool sharedStripEdges) : _sharedStripEdges(sharedStripEdges), _planeSet(0), _width(0), _height(0), _codebook(nullptr) {
	memset(_deltaTables, 0, sizeof(_deltaTables));
	memset(_frameTables, 0, sizeof(_frameTables));
	memset(_motionOffset, 0, sizeof(_motionOffset));
	memset(_stripSavedBits, 0, sizeof(_stripSavedBits));
	memset(&_chroma, 0, sizeof(_chroma));
	memset(&_chromaLast, 0, sizeof(_chromaLast));
	memset(&_luma, 0, sizeof(_luma));
	memset(&_lumaLast, 0, sizeof(_lumaLast));
	_unwritten.resize(kUnwrittenBytes);
	memset(_unwritten.data(), 0, _unwritten.size());
	buildDeltaTables();
	_codebook = _deltaTables;
	for (int i = 0; i < 16; i++) {
		// a table that no frame has picked yet ends in a value that no table ends in
		_frameTables[i].primary[255] = 99999;
		_frameTables[i].secondary[255] = 99999;
	}
}

Indeo3Planes::~Indeo3Planes() {
}

// The 24 tables that a frame picks from, and the 24 that go with them for the blocks of 8x8
// samples, are made from lists: the count n of dyads, n pairs (a, b) of signed bytes and an
// exponent m. Dyad k becomes entry k - 1 of the table: the pair of deltas in the upper half of the
// entry, with b biased so that the entry is negative as a 32 bit number; in the table that goes
// with it the entry holds the bytes a, a, b, b. The entries n to n + m * m - 1 are the quads: the
// combinations of two dyads, the pair of the first one in the lower half and the one of the second
// in the upper half. A list with a negative exponent combines them the other way round. What no
// list sets starts as the offset of its own entry in the block of tables.
void Indeo3Planes::buildDeltaTables() {
	for (uint t = 0; t < kBlockTables; t++) {
		for (uint e = 0; e < 256; e++) {
			const uint32 first = t * (uint32)sizeof(DeltaTable) + e * 4;
			if (first != 0)
				_deltaTables[t].primary[e] = first;

			_deltaTables[t].secondary[e] = first + (uint32)sizeof(_deltaTables[0].primary);
		}
	}

	const byte *source = kIndeo3DeltaLists;
	DeltaTable *table = _deltaTables;
	DeltaTable *auxiliary = _deltaTables + kTablesPerSet;
	do {
		const uint32 count = *source;
		for (uint32 k = count; k >= 1; k--) {
			const int32 a = (int8)source[2 * k - 1];
			const int32 b = (int8)source[2 * k];
			const uint32 high = (((uint32)b + (a < 0 ? 0xFFu : 0u)) & 0xFFu) ^ 0x80u;
			const uint32 entry = (high << 24) | (((uint32)a & 0xFFu) << 16);
			table->primary[k - 1] = entry;
			table->secondary[k - 1] = entry;
			const uint32 bytes = (uint32)a + (((uint32)a + 65792u * (uint32)b) << 8);
			auxiliary->primary[k - 1] = bytes;
			auxiliary->secondary[k - 1] = bytes ^ 0x80000000u;
		}

		source += 2 * count + 2;
		uint32 quad = count;
		int32 exponent = (int8)source[-1];
		const bool reversed = exponent < 0;
		if (reversed)
			exponent = -exponent;

		for (int32 outer = 0; outer < exponent && quad < 256; outer++) {
			for (int32 inner = 0; inner < exponent && quad < 256; inner++) {
				const int32 first = reversed ? inner : outer;
				const int32 second = reversed ? outer : inner;
				const uint32 low = (uint32)((int32)(table->primary[first] ^ 0x80000000u) >> 16);
				const uint32 combined = low + (table->primary[second] ^ 0x80000000u);
				table->primary[quad] = combined;
				table->secondary[quad] = combined;
				auxiliary->primary[quad] = auxiliary->primary[first];
				auxiliary->secondary[quad] = reversed ? auxiliary->secondary[second] : auxiliary->primary[second];
				quad++;
			}
		}

		table++;
		auxiliary++;
	} while (*source != 0 && table < _deltaTables + kTablesPerSet);
}

// The header of a frame names a set of tables and, for each of 16 numbers, the table of the odd
// lines (high nibble) and the one of the even lines (low nibble) in it; a zero leaves the number as
// it is. A table is copied only when its last entry is not the one that the number has already,
// which no two tables share.
void Indeo3Planes::selectFrameTables(int codebookOffset, const byte *tableCodes) {
	_codebook = _deltaTables + codebookOffset;
	for (int i = 0; i < 16; i++) {
		const byte code = tableCodes[i];
		if (code == 0)
			continue;

		DeltaTable &entry = _frameTables[i];
		const uint32 *odd = _codebook[code >> 4].primary;
		if (odd[255] != entry.primary[255])
			memcpy(entry.primary, odd, sizeof(entry.primary));

		const uint32 *even = _codebook[code & 0xF].primary;
		if (even[255] != entry.secondary[255])
			memcpy(entry.secondary, even, sizeof(entry.secondary));
	}
}

// The tree of cells of a plane numbers its nodes like a heap, the root is 1 and the children of
// node n are 2n and 2n + 1: one tree for the columns and one for the rows, in units of four
// samples. A node halves its size, the first half rounded to a multiple of 8 when the size is over
// 8. The offsets of a node are the sums of the sizes of the ones before it; the column offset that
// reaches the width of the strip starts again at 0 (the first node of the next strip), and the
// nodes under four samples get the size 99 and offsets that no cell can have. `twoStrips` makes the
// column tree two strips deep and maps the fourth strip to the third (the last strip of an image
// between 321 and 480 samples wide).
void Indeo3Planes::buildGeometry(Geometry &geometry, int rows, int firstColumns, int stride, int columns, uint nominalColumns, bool twoStrips) {
	int32 strips = (int32)((uint32)(columns + (int32)nominalColumns - 1) / nominalColumns);
	int32 levels = 1;
	if (strips > 1) {
		do
			levels *= 2;
		while (strips > levels);
	}

	int32 node = 1;
	if (levels > 1) {
		memset(geometry.columnStrip + 1, 2, (size_t)(levels - 1));
		node = levels;
	}

	for (; node < 2 * levels; node++) {
		geometry.columnStrip[node] = (byte)(node - levels);
		if (twoStrips && node - levels == 3)
			geometry.columnStrip[node] = 2;
	}

	for (; node < 256; node += 2) {
		geometry.columnStrip[node] = geometry.columnStrip[node >> 1];
		geometry.columnStrip[node + 1] = geometry.columnStrip[node >> 1];
	}

	if (twoStrips)
		strips = 2;

	int32 depth = 1;
	while (strips > depth)
		depth *= 2;

	int32 size[256];
	memset(size, 0, sizeof(size));
	node = 1;
	if (depth > 1)
		node = depth;

	for (; node < 2 * depth; node++)
		size[node] = firstColumns;

	for (; node < 256; node += 2) {
		const int32 parent = size[node >> 1];
		if (parent <= 8) {
			size[node + 1] = parent >> 1;
			size[node] = parent - (parent >> 1);
		} else {
			const int32 first = (byte)(8 * ((parent + 8) / 16));
			size[node] = first;
			size[node + 1] = parent - first;
		}
	}

	geometry.columnOffset[1] = 0;
	geometry.columnBlocks[1] = (byte)(size[1] >> 2);
	for (int32 k = 2; k < 256; k++) {
		const uint32 offset = geometry.columnOffset[k - 1] + (uint32)size[k - 1];
		geometry.columnOffset[k] = offset;
		if (offset == (uint32)firstColumns)
			geometry.columnOffset[k] = 0;

		if (size[k] >= 4) {
			geometry.columnBlocks[k] = (byte)(size[k] >> 2);
		} else {
			geometry.columnOffset[k] = 0;
			geometry.columnBlocks[k] = 99;
		}
	}

	size[1] = rows;
	for (node = 2; node < 256; node += 2) {
		const int32 parent = size[node >> 1];
		if (parent <= 8) {
			size[node + 1] = parent >> 1;
			size[node] = parent - (parent >> 1);
		} else {
			const int32 first = 8 * ((parent + 8) / 16);
			size[node] = first;
			size[node + 1] = parent - first;
		}
	}

	geometry.rowBlocks[1] = (byte)(size[1] >> 2);
	geometry.rowOffset[1] = 0;
	for (int32 k = 2; k < 256; k++) {
		const uint32 offset = geometry.rowOffset[k - 1] + (uint32)(stride * size[k - 1]);
		geometry.rowOffset[k] = offset;
		if (offset == (uint32)(rows * stride))
			geometry.rowOffset[k] = 0;

		if (size[k] >= 4) {
			geometry.rowBlocks[k] = (byte)(size[k] >> 2);
		} else {
			geometry.rowOffset[k] = 999999;
			geometry.rowBlocks[k] = 99;
		}
	}
}

void Indeo3Planes::setUp(uint width, uint height) {
	_width = width;
	_height = height;
	_strips.setUp(kIndeo3Layout, width, height);

	const int chromaColumns = (int)(((width >> 2) + 3) & ~3u);
	const int chromaRows = (int)(((height >> 2) + 3) & ~3u);
	const bool wide = width > 0x140 && width <= 0x1E0;
	buildGeometry(_chroma, chromaRows, 40, kRow, chromaColumns, 40, false);
	buildGeometry(_chromaLast, chromaRows, (chromaColumns - 1) % 40 + 1, kRow, chromaColumns, 40, wide);
	buildGeometry(_luma, (int)height, 160, kRow, (int)width, 160, false);
	buildGeometry(_lumaLast, (int)height, ((int)width - 1) % 160 + 1, kRow, (int)width, 160, wide);
}

Indeo3Planes::Result Indeo3Planes::decodeFrame(const byte *data, uint32 size) {
	if (_strips.count() == 0 || size < 64)
		return kTrapped;

	// the plane decoder looks a few bytes ahead of the data that it uses, so the frame has zeros
	// behind it
	_frame.resize(size + kFramePadding);
	memcpy(_frame.data(), data, size);
	memset(_frame.data() + size, 0, kFramePadding);
	const byte *frame = _frame.data();

	if (READ_LE_UINT32(frame + 20) == 128)
		return kEmpty;

	const uint32 words0 = READ_LE_UINT32(frame);
	const uint32 words1 = READ_LE_UINT32(frame + 4);
	const uint32 words2 = READ_LE_UINT32(frame + 8);
	const uint32 words3 = READ_LE_UINT32(frame + 12);
	const uint16 version = READ_LE_UINT16(frame + 16);
	const uint16 flags = READ_LE_UINT16(frame + 18);
	if (version != 32 || (flags & 0x32) != 0 || (words0 ^ words3 ^ words1 ^ MKTAG('F', 'R', 'M', 'H')) != words2)
		return kRefused;

	// the codebook is 16 tables from this one on; the frames pick from the 48 tables of the module
	const int codebookOffset = (int8)frame[24];
	if (codebookOffset < 0 || codebookOffset > (int)(kBlockTables - 16))
		return kTrapped;

	selectFrameTables(codebookOffset, frame + 48);
	const bool alternate = (flags & 0x200) != 0;
	memset(_stripSavedBits, 0, sizeof(_stripSavedBits));

	for (int plane = 2; plane >= 0; plane--) {
		const uint32 offset = READ_LE_UINT32(frame + 32 + 4 * plane);
		if ((uint64)16 + offset + 4 > size)
			return kTrapped;

		const byte *planeData = frame + 16 + offset;
		// the older releases count the vectors in a signed word, the newest in a 32 bit number
		const int32 vectors = _sharedStripEdges ? (int32)(int16)READ_LE_UINT16(planeData) : (int32)READ_LE_UINT32(planeData);
		if (vectors < 0 || vectors > 256 || (uint64)16 + offset + 4 + 2 * (uint64)vectors > size)
			return kTrapped;

		const byte *vector = planeData + 4;
		for (int32 i = 0; i < vectors; i++) {
			const int32 rows = (int8)vector[0];
			const int32 columns = (int8)vector[1];
			vector += 2;
			_motionOffset[i] = (uint32)(4 * (columns + (int32)kRow * rows));
		}

		const Geometry &geometry = plane ? _chroma : _luma;
		const Geometry &lastGeometry = plane ? _chromaLast : _lumaLast;
		const int current = alternate ? plane + 3 : plane;
		const int reference = alternate ? plane : plane + 3;
		Indeo3PlaneDecoder decoder(*this, current, reference, geometry, lastGeometry);
		if (!decoder.decode(vector, frame + size))
			return kTrapped;
	}

	_planeSet = alternate ? 3 : 0;
	return kDecoded;
}

} // End of namespace QuickTime
