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

#include "video/quicktime/modern/codec_rpza.h"

#include "common/util.h"

#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModern {

namespace {

const uint32 kOpaque = 0xFF000000u;

// The 5 bit colours of a word as the bytes of a 24 bit colour, shifted up: red, green and blue in
// the three low bytes.
uint32 expand555(uint32 word) {
	const uint32 red = (word >> 10) & 0x1F;
	const uint32 green = (word >> 5) & 0x1F;
	const uint32 blue = word & 0x1F;
	return (red << 19) | (green << 11) | (blue << 3);
}

// The average of two colours channel by channel. The colours that reach it are multiples of eight
// and of four, so rounding it up or cutting it gives the same bytes.
uint32 average(uint32 first, uint32 second) {
	uint32 result = 0;
	for (int shift = 0; shift < 24; shift += 8)
		result |= ((((first >> shift) & 0xFF) + ((second >> shift) & 0xFF)) >> 1) << shift;

	return result;
}

// The four colours of a block, from the second colour to the first: B, the colour between B and the
// middle, the one between the middle and A, A.
void blendTable(uint32 colorA, uint32 colorB, uint32 table[4]) {
	const uint32 middle = average(colorA, colorB);
	table[0] = colorB;
	table[1] = average(middle, colorB);
	table[2] = average(colorA, middle);
	table[3] = colorA;
}

// The same four colours as 5 bit colours, blended on the words themselves: the low bit of every
// component is carried by hand.
void blendTable555(uint32 colorA, uint32 colorB, uint32 table[4]) {
	const uint32 halfA = (colorA & 0x7BDE) >> 1;
	const uint32 halfB = (colorB & 0x7BDE) >> 1;
	const uint32 middle = halfA + halfB + (colorA & colorB & 0x421);
	const uint32 halfMiddle = (middle & 0x7BDE) >> 1;
	table[0] = colorB;
	table[1] = halfMiddle + halfB + (colorB & middle & 0x421);
	table[2] = halfMiddle + halfA + (middle & colorA & 0x421);
	table[3] = colorA;
}

// The bytes of a sample, read in order; a read beyond the end gives zeros and is remembered.
class Sample {
public:
	Sample(const byte *data, uint32 size) : _data(data), _size(size), _position(0), _overrun(false) {}

	// The next four bytes as one number; what lies beyond the sample reads as zeros, as it does
	// after the last opcode.
	uint32 peek(uint32 offset = 0) const {
		uint32 value = 0;
		for (uint32 i = 0; i < 4; i++)
			value = (value << 8) | at(offset + i);

		return value;
	}

	// The bytes that an opcode needs: the sample is damaged when it ends before them.
	void require(uint32 count) {
		if (_position + count > _size)
			_overrun = true;
	}

	void skip(uint32 count) { _position += count; }
	void fail() { _overrun = true; }
	bool overrun() const { return _overrun; }

private:
	byte at(uint32 offset) const {
		const uint32 position = _position + offset;
		return position < _size ? _data[position] : 0;
	}

	const byte *_data;
	uint32 _size;
	uint32 _position;
	bool _overrun;
};

/** What a block of the picture is drawn with; the colours are 5 bit words. */
class Painter {
public:
	virtual ~Painter() {}

	// A block of sixteen colours, row by row.
	virtual void sixteenColors(int blockX, int blockY, const uint16 colors[16]) = 0;

	// A block of four colours: the ends of the blend and the selectors of the sixteen pixels, the
	// first one in the top bits.
	virtual void fourColors(int blockX, int blockY, uint16 colorA, uint16 colorB, uint32 selectors) = 0;

	virtual void flatRun(int blockX, int blockY, int count, uint16 color) = 0;
};

// Walk the blocks of a sample that follows the header. The picture is blocksPerRow by blockRows
// blocks; a sample that is damaged is remembered in the reader.
void walkBlocks(Sample &sample, int blocksPerRow, int blockRows, Painter &painter) {
	for (int blockY = 0; blockY < blockRows; blockY++) {
		int blockX = 0;
		for (int remaining = blocksPerRow; remaining > 0; remaining--) {
			const uint32 command = sample.peek();

			if ((command & 0x80000000u) == 0) {
				if (command & 0x8000u) {
					// a block of four colours: the two ends in the command, the selectors after it
					sample.require(8);
					painter.fourColors(blockX, blockY, (uint16)((command >> 16) & 0x7FFF), (uint16)(command & 0x7FFF), sample.peek(4));
					sample.skip(8);
				} else {
					// sixteen colours of their own, two to a word
					sample.require(32);
					uint16 colors[16];
					for (int row = 0; row < 4; row++) {
						const uint32 left = sample.peek();
						const uint32 right = sample.peek(4);
						colors[row * 4] = (uint16)((left >> 16) & 0x7FFF);
						colors[row * 4 + 1] = (uint16)(left & 0x7FFF);
						colors[row * 4 + 2] = (uint16)((right >> 16) & 0x7FFF);
						colors[row * 4 + 3] = (uint16)(right & 0x7FFF);
						sample.skip(8);
					}

					painter.sixteenColors(blockX, blockY, colors);
				}

				blockX++;
				continue;
			}

			const int count = (int)((command & 0x1F000000u) >> 24);
			if (command & 0x40000000u) {
				if (command & 0x20000000u) {
					// not an opcode of a frame
					sample.fail();
					return;
				}

				// a run of blocks of four colours with the same two ends
				remaining -= count;
				if (remaining <= 0) {
					sample.fail();
					return;
				}

				sample.require(5 + 4 * (uint32)(count + 1));
				const uint32 colors = sample.peek(1);
				sample.skip(5);
				for (int block = 0; block <= count; block++) {
					painter.fourColors(blockX++, blockY, (uint16)((colors >> 16) & 0x7FFF), (uint16)(colors & 0x7FFF), sample.peek());
					sample.skip(4);
				}
			} else if (command & 0x20000000u) {
				// a run of blocks of one colour
				remaining -= count;
				if (remaining <= 0) {
					sample.fail();
					return;
				}

				sample.require(3);
				painter.flatRun(blockX, blockY, count + 1, (uint16)((command >> 8) & 0x7FFF));
				blockX += count + 1;
				sample.skip(3);
			} else {
				// a run of blocks that are left as the sample before drew them
				remaining -= count;
				if (remaining <= 0) {
					sample.fail();
					return;
				}

				sample.require(1);
				sample.skip(1);
				blockX += count + 1;
			}
		}
	}
}

// The header of a sample: the bytes that it holds after it, or 0 when the sample is not a frame.
uint32 payloadOf(const byte *data, uint32 size) {
	if (size < 4 || data[0] != 0xE1)
		return 0;

	const uint32 length = ((uint32)data[1] << 16) | ((uint32)data[2] << 8) | data[3];
	return length == 0 || length > size ? 0 : size - 4;
}

// Draws into a picture of 32 bit pixels, blending the four colours of a block on 8 bit channels.
class Painter32 : public Painter {
public:
	explicit Painter32(Graphics::Surface &target) : _target(target) {}

	void sixteenColors(int blockX, int blockY, const uint16 colors[16]) override {
		for (int row = 0; row < 4; row++) {
			uint32 *pixel = (uint32 *)_target.getBasePtr(blockX * 4, blockY * 4 + row);
			for (int column = 0; column < 4; column++)
				pixel[column] = kOpaque | expand555(colors[row * 4 + column]);
		}
	}

	void fourColors(int blockX, int blockY, uint16 colorA, uint16 colorB, uint32 selectors) override {
		uint32 table[4];
		blendTable(expand555(colorA), expand555(colorB), table);

		int shift = 30;
		for (int row = 0; row < 4; row++) {
			uint32 *pixel = (uint32 *)_target.getBasePtr(blockX * 4, blockY * 4 + row);
			for (int column = 0; column < 4; column++) {
				pixel[column] = kOpaque | table[(selectors >> shift) & 3];
				shift -= 2;
			}
		}
	}

	void flatRun(int blockX, int blockY, int count, uint16 color) override {
		for (int block = 0; block < count; block++) {
			for (int row = 0; row < 4; row++) {
				uint32 *pixel = (uint32 *)_target.getBasePtr((blockX + block) * 4, blockY * 4 + row);
				for (int column = 0; column < 4; column++)
					pixel[column] = kOpaque | expand555(color);
			}
		}
	}

private:
	Graphics::Surface &_target;
};

// The byte of the four of a colour in the dither lookup that a pixel of a block of four colours
// takes, by the place of the pixel in a cycle of 16 that goes on from row to row of the block; the
// cycle starts where the block does in the line of memory.
const byte kLanesOfFourColors[16] = {1, 0, 2, 3, 2, 3, 1, 0, 3, 0, 2, 1, 0, 1, 3, 2};

/**
 * Draws into a device of 256 colours. Every pixel takes the entry of the dither lookup of its
 * colour that belongs to its place: the row of the block for sixteen colours, a cycle over the
 * memory of the block for four colours, and the run for a run of one colour.
 */
class PainterIndexed : public Painter {
public:
	PainterIndexed(Graphics::Surface &target, const IndexedDevice &device) : _target(target), _lookup(device.ditherLookup()) {}

	void sixteenColors(int blockX, int blockY, const uint16 colors[16]) override {
		for (int row = 0; row < 4; row++) {
			for (int column = 0; column < 4; column++)
				put(blockX * 4 + column, blockY * 4 + row, _lookup[colors[row * 4 + column] >> 1] >> (8 * (3 - row)));
		}
	}

	void fourColors(int blockX, int blockY, uint16 colorA, uint16 colorB, uint32 selectors) override {
		uint32 table[4];
		blendTable555(colorA, colorB, table);

		// the first pixel of the block is at this place of the memory, and the line of memory is a
		// row of the surface long
		const uint32 first = (uint32)(blockY * 4) * (uint32)_target.pitch + (uint32)(blockX * 4);
		int shift = 30;
		for (int row = 0; row < 4; row++) {
			for (int column = 0; column < 4; column++) {
				const uint32 lane = kLanesOfFourColors[(first + 4 * row + column) & 15];
				put(blockX * 4 + column, blockY * 4 + row, _lookup[table[(selectors >> shift) & 3] >> 1] >> (8 * lane));
				shift -= 2;
			}
		}
	}

	void flatRun(int blockX, int blockY, int count, uint16 color) override {
		const uint32 pattern = _lookup[color >> 1];

		// the pattern of a row turns by a step that goes on from block to block of the run, and the
		// first step of a row is the number of the row
		for (int row = 0; row < 4; row++) {
			for (int block = 0; block < count; block++) {
				const uint32 turn = kLanesOfFourColors[(row + block) & 15];
				for (int column = 0; column < 4; column++)
					put((blockX + block) * 4 + column, blockY * 4 + row, pattern >> (8 * ((column + turn) & 3)));
			}
		}
	}

private:
	void put(int x, int y, uint32 value) {
		if (x < _target.w && y < _target.h)
			*(byte *)_target.getBasePtr(x, y) = (byte)value;
	}

	Graphics::Surface &_target;
	const uint32 *_lookup;
};

/** Draws nothing: a walk with it only finds out whether the sample is sound. */
class NoPainter : public Painter {
public:
	void sixteenColors(int, int, const uint16 *) override {}
	void fourColors(int, int, uint16, uint16, uint32) override {}
	void flatRun(int, int, int, uint16) override {}
};

} // End of anonymous namespace

RpzaDecoder32::RpzaDecoder32(uint16 width, uint16 height) : _width(width), _height(height) {
	_picture.create((width + 3) & ~3, (height + 3) & ~3, Graphics::PixelFormat::createFormatBGRA32());
	memset(_picture.getPixels(), 0, (size_t)_picture.pitch * _picture.h);
}

RpzaDecoder32::~RpzaDecoder32() {
	_picture.free();
}

bool RpzaDecoder32::decode(const byte *data, uint32 size) {
	if (!payloadOf(data, size))
		return false;

	// the blocks are drawn on a copy so that a sample that turns out damaged leaves the picture as
	// it was
	Graphics::Surface work;
	work.copyFrom(_picture);
	Sample sample(data + 4, size - 4);
	Painter32 painter(work);
	walkBlocks(sample, (_width + 3) >> 2, (_height + 3) >> 2, painter);

	if (sample.overrun()) {
		work.free();
		return false;
	}

	_picture.free();
	_picture = work;
	return true;
}

bool decodeRpzaIndexed(const byte *data, uint32 size, uint width, uint height, Graphics::Surface &destination, const IndexedDevice &device) {
	if (!payloadOf(data, size))
		return false;

	// a sample that is damaged draws nothing: it is walked once without drawing
	NoPainter nothing;
	const int blocksPerRow = (width + 3) >> 2;
	const int blockRows = (height + 3) >> 2;
	Sample check(data + 4, size - 4);
	walkBlocks(check, blocksPerRow, blockRows, nothing);
	if (check.overrun())
		return false;

	Sample sample(data + 4, size - 4);
	PainterIndexed painter(destination, device);
	walkBlocks(sample, blocksPerRow, blockRows, painter);
	return true;
}

} // End of namespace QuickTimeModern
