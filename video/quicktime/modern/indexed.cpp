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

#include "video/quicktime/modern/indexed.h"

#include "common/array.h"
#include "common/util.h"

#include "video/quicktime/modern/indexed_tables.h"

namespace QuickTimeModern {

namespace {

// The patterns of black and white pixels that stand for the 17 levels of grey on a device of two
// colours.
const uint32 kGrayPatterns[17] = {
	0xFFFFFFFFu, 0x77FFFFFFu, 0x77FFDDFFu, 0x55FFDDFFu, 0x55FF55FFu, 0x55BB55FFu, 0x55BB55EEu, 0x55AA55EEu, 0x55AA55AAu,
	0x11AA11AAu, 0x11AA44AAu, 0x00AA44AAu, 0x00AA00AAu, 0x004400AAu, 0x00440088u, 0x00000088u, 0x00000000u
};

// The entry that stands for each cell of the inverse table of a device of 16 levels for each colour,
// as QuickDraw makes it: every entry claims the cell of its colour (the first of them keeps a cell
// that several share) and the cells that no colour falls in take the entry of a neighbour that has
// one, the cells nearest to a colour first. The first release leaves out the entries whose number
// has the bit 0x40.
struct CellNode {
	uint16 entry;
	uint16 red;
	uint16 green;
	uint16 blue;
};

void seedCell(uint entry, const byte *rgb, bool skipsBit6, Common::Array<int16> &cells, Common::Array<CellNode> &queue, byte *links, uint &collisions) {
	if (skipsBit6 && (entry & 0x40))
		return;

	CellNode node;
	node.entry = (uint16)entry;
	node.red = rgb[entry * 3] >> 4;
	node.green = rgb[entry * 3 + 1] >> 4;
	node.blue = rgb[entry * 3 + 2] >> 4;

	// The entries that share a cell are kept in a ring, in which the next entry of the first is the
	// last one that joined
	int16 &cell = cells[(node.red << 8) | (node.green << 4) | node.blue];
	if (cell >= 0) {
		links[entry] = links[cell];
		links[cell] = (byte)entry;
		collisions++;
		return;
	}

	links[entry] = (byte)entry;
	cell = (int16)entry;
	queue.push_back(node);
}

void spread(Common::Array<int16> &cells, Common::Array<CellNode> &queue, int red, int green, int blue, uint16 entry) {
	int16 &cell = cells[(red << 8) | (green << 4) | blue];
	if (cell >= 0)
		return;

	cell = (int16)entry;
	CellNode node;
	node.entry = entry;
	node.red = (uint16)red;
	node.green = (uint16)green;
	node.blue = (uint16)blue;
	queue.push_back(node);
}

void buildInverseTable(const byte *rgb, uint colors, bool skipsBit6, byte *inverse, byte *links, uint &collisions) {
	Common::Array<int16> cells;
	Common::Array<CellNode> queue;
	cells.resize(4096);

	for (uint i = 0; i < 4096; i++)
		cells[i] = -1;

	collisions = 0;
	if (colors > 0) {
		seedCell(0, rgb, skipsBit6, cells, queue, links, collisions);
		seedCell(colors - 1, rgb, skipsBit6, cells, queue, links, collisions);

		for (uint i = 1; i + 1 < colors; i++)
			seedCell(i, rgb, skipsBit6, cells, queue, links, collisions);
	}

	// The neighbours of a cell are looked at in the order blue up, blue down, green up, green down,
	// red up and red down
	for (uint read = 0; read < queue.size(); read++) {
		const CellNode node = queue[read];

		if (node.blue < 15)
			spread(cells, queue, node.red, node.green, node.blue + 1, node.entry);

		if (node.blue > 0)
			spread(cells, queue, node.red, node.green, node.blue - 1, node.entry);

		if (node.green < 15)
			spread(cells, queue, node.red, node.green + 1, node.blue, node.entry);

		if (node.green > 0)
			spread(cells, queue, node.red, node.green - 1, node.blue, node.entry);

		if (node.red < 15)
			spread(cells, queue, node.red + 1, node.green, node.blue, node.entry);

		if (node.red > 0)
			spread(cells, queue, node.red - 1, node.green, node.blue, node.entry);
	}

	for (uint i = 0; i < 4096; i++)
		inverse[i] = (byte)(cells[i] < 0 ? 0 : cells[i]);
}

// The nearest entry to the centre of every cell
void buildGrayInverse(const byte *rgb, uint colors, byte *inverse) {
	for (uint cell = 0; cell < 4096; cell++) {
		int r = (int)(cell >> 8) * 16 + 8, g = (int)((cell >> 4) & 15) * 16 + 8, b = (int)(cell & 15) * 16 + 8;
		uint best = 0;
		int bestDistance = 0x7FFFFFFF;

		for (uint i = 0; i < colors; i++) {
			int dr = r - rgb[i * 3], dg = g - rgb[i * 3 + 1], db = b - rgb[i * 3 + 2];
			int distance = dr * dr + dg * dg + db * db;

			if (distance < bestDistance) {
				bestDistance = distance;
				best = i;
			}
		}

		inverse[cell] = (byte)best;
	}
}

inline int clampChannel(int value) {
	return value < 0 ? 0 : (value > 255 ? 255 : value);
}

// The entries of four samples of a colour, each with the error of the earlier ones added, as the
// four bytes of one number.
uint32 diffusedEntries(const byte *rgb, const byte *inverse, int red, int green, int blue) {
	int redError = 0, greenError = 0, blueError = 0;
	uint32 packed = 0;

	for (int i = 0; i < 4; i++) {
		int r = clampChannel(red + redError);
		int g = clampChannel(green + greenError);
		int b = clampChannel(blue + blueError);
		byte entry = inverse[(((r >> 4) << 4 | (g >> 4)) << 4) | (b >> 4)];
		packed = (packed << 8) | entry;
		redError = r - rgb[entry * 3];
		greenError = g - rgb[entry * 3 + 1];
		blueError = b - rgb[entry * 3 + 2];
	}

	byte byte0 = (byte)packed;
	byte byte1 = (byte)(packed >> 8);
	byte byte2 = (byte)(packed >> 16);
	byte byte3 = (byte)(packed >> 24);
	uint32 middle, high;

	// the four samples are laid out so that equal ones sit where the pattern repeats
	if (byte2 == byte3) {
		middle = byte1;
		high = byte0 | ((uint32)byte2 << 16);
	} else if (byte1 == byte3 || byte0 == byte2) {
		middle = byte0;
		high = byte2 | ((uint32)byte1 << 16);
	} else {
		middle = byte1;
		high = byte2 | ((uint32)byte0 << 16);
	}

	return byte3 | (middle << 16) | (high << 8);
}

uint32 grayPattern(uint red, uint green, uint blue) {
	uint shift = (red + 2 * green + 2) & 31;
	int value = (int)((green + red + 2 * blue) >> shift);
	value = ((11 * (value >> 2)) >> 3) - 48;
	value = value < 0 ? 0 : (value >= 255 ? 255 : value);
	return kGrayPatterns[(value + 12) >> 4];
}

} // End of anonymous namespace

void buildDitherLookup(const byte *rgb, uint colors, const byte *inverse, bool skipsValues, uint32 *entries) {
	memset(entries, 0, kDitherLookupCells * sizeof(uint32));
	uint red = 0, green = 0, blue = 0;
	uint index = 0;

	do {
		uint32 entry = colors == 2 ? grayPattern(red, green, blue) : diffusedEntries(rgb, inverse, (int)red, (int)green, (int)blue);

		if (index < kDitherLookupCells)
			entries[index++] = entry;

		blue += 17;
		if (blue > 255) {
			blue = 0;
			green += 8;

			if (skipsValues && (green & 0x18) == 0)
				green++;

			if (green > 255) {
				green = 0;
				red += 8;

				if (skipsValues && (red & 0x18) == 0)
					red++;
			}
		}
	} while (red <= 255);
}

void buildGrayLinks(const byte *rgb, uint colors, byte *links) {
	int levels[257];

	for (int i = 1; i < 255; i++)
		levels[i] = -1;

	levels[0] = 255;
	levels[255] = 0;

	for (uint i = 0; i < colors; i++)
		levels[rgb[i * 3]] = (int)i;

	bool changed;
	do {
		changed = false;

		// upwards: a level that has no entry takes the one of the level below it, and the next
		// level is left for the next round
		int position = 1;
		do {
			int level = position++;

			if (levels[level] < 0) {
				position++;
				levels[level] = levels[level - 1];
				changed = true;
			}
		} while (position < 256);

		// downwards, the same with the level above
		int level = position - 1;
		while (level > 0) {
			int target = --level;

			if (levels[target] < 0) {
				--level;
				levels[target] = levels[target + 1];
				changed = true;
			}
		}
	} while (changed);

	for (int i = 0; i < 256; i++)
		links[i] = (byte)levels[i];
}

IndexedDevice::IndexedDevice(QuickTime::Version version) : _version(version), _depth(8), _colors(0), _collisions(0), _ready(false), _standard(false),
		_gray(false) {
	memset(_palette, 0, sizeof(_palette));
	memset(_links, 0, sizeof(_links));
	memset(_grayLinks, 0, sizeof(_grayLinks));
}

void IndexedDevice::setPalette(uint depth, const byte *rgb, uint colors) {
	colors = MIN<uint>(colors, 256);

	// A picture is drawn many times with the same table, and the tables take long to build
	if (_ready && depth == _depth && colors == _colors && memcmp(_palette, rgb, colors * 3) == 0)
		return;

	_ready = true;
	_depth = depth;
	_colors = colors;
	memcpy(_palette, rgb, _colors * 3);
	_inverse.resize(4096);

	const byte *standard = defaultIndexedPalette(depth);
	_standard = _colors == (1u << depth) && memcmp(standard, _palette, _colors * 3) == 0;
	_gray = _colors > 0;

	for (uint i = 0; i < _colors; i++) {
		if (_palette[i * 3] != _palette[i * 3 + 1] || _palette[i * 3] != _palette[i * 3 + 2])
			_gray = false;
	}

	if (_gray)
		buildGrayLinks(_palette, _colors, _grayLinks);

	_collisions = 0;
	if (_standard) {
		memcpy(_inverse.data(), defaultInverseTable(depth), 4096);

		// the entries that share a cell are found the same way as for another table
		byte scratch[4096];
		buildInverseTable(_palette, _colors, _version < QuickTime::kVersion4_12, scratch, _links, _collisions);
	} else if (_gray) {
		buildGrayInverse(_palette, _colors, _inverse.data());
	} else {
		buildInverseTable(_palette, _colors, _version < QuickTime::kVersion4_12, _inverse.data(), _links, _collisions);
	}

	_lookup.resize(kDitherLookupCells);
	buildDitherLookup(_palette, _colors, _inverse.data(), _version < QuickTime::kVersion4_12, _lookup.data());
}

byte IndexedDevice::entryOf(byte red, byte green, byte blue) const {
	byte entry = nearest(red, green, blue);
	if (!_collisions || _links[entry] == entry)
		return entry;

	// The entries that share the cell of the entry: the one of the colour itself, or else the nearest by the
	// sum of the differences of the channels
	const byte first = entry;
	byte best = entry;
	uint bestDistance = 0xFFFFFFFFu;

	do {
		const byte *c = _palette + entry * 3;
		const uint distance = (uint)(ABS<int>(c[0] - red) + ABS<int>(c[1] - green) + ABS<int>(c[2] - blue));

		if (!distance)
			return entry;

		if (distance < bestDistance) {
			bestDistance = distance;
			best = entry;
		}

		entry = _links[entry];
	} while (entry != first);

	return best;
}

byte IndexedDevice::nearest(byte red, byte green, byte blue) const {
	return _inverse[((uint)(red >> 4) << 8) | ((uint)(green >> 4) << 4) | (uint)(blue >> 4)];
}

byte IndexedDevice::quantize(byte red, byte green, byte blue) const {
	if (_gray)
		return _grayLinks[(9 * green + 5 * red + 2 * blue) >> 4];

	return nearest(red, green, blue);
}

byte IndexedDevice::quantizeDirect16(byte red, byte green, byte blue) const {
	if (!_gray)
		return nearest(red, green, blue);

	const uint r5 = red >> 3, g5 = green >> 3, b5 = blue >> 3;
	const uint r8 = (r5 << 3) | (g5 >> 2), g8 = (g5 << 3) | (b5 >> 2), b8 = b5 << 3;
	return _grayLinks[(9 * g8 + 5 * r8 + 2 * b8) >> 4];
}

byte IndexedDevice::quantizeEntry(byte red, byte green, byte blue) const {
	if (!_gray)
		return nearest(red, green, blue);

	// the components of a colour table have 16 bits: 257 times the byte
	const uint sum = 257u * (9u * green + 5u * red + 2u * blue);

	// the black and white device has white first and black last
	if (_depth == 1 && _standard)
		return (byte)(1 - (sum >> 19));

	return _grayLinks[sum >> 12];
}

byte IndexedDevice::mapped(byte red, byte green, byte blue) const {
	if (_depth == 1 && _standard)
		return _grayLinks[(9 * green + 5 * red + 2 * blue) >> 4];

	return nearest(red, green, blue);
}

byte IndexedDevice::mappedFiveBits(byte red, byte green, byte blue) const {
	if (_depth == 1 && _standard)
		return 5 * (red >> 3) + 9 * (green >> 3) + 2 * (blue >> 3) < 256 ? 1 : 0;

	return nearest(red, green, blue);
}

byte IndexedDevice::plain(byte red, byte green, byte blue) const {
	return (byte)(_lookup[cell(red, green, blue)] >> 24);
}

byte IndexedDevice::dithered(byte red, byte green, byte blue, int columnsLeft, int rowNumber) const {
	static const int kCellOffset[4] = {0, -1, 1, 2};
	uint32 entry = _lookup[cell(red, green, blue)];
	return (byte)(entry >> (8 * ((columnsLeft + kCellOffset[rowNumber & 3]) & 3)));
}

} // End of namespace QuickTimeModern
