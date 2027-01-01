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

#include "video/quicktime/modern/codec_cinepak.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/modern/indexed.h"

namespace QuickTimeModern {

namespace {

const uint kFrameHeaderSize = 10;
const uint kStripHeaderSize = 12;
const uint kChunkHeaderSize = 4;

const uint kChunkVectorsIntra = 0x30;
const uint kChunkVectorsDelta = 0x31;
const uint kChunkVectorsOneOnly = 0x32;

// The entry of the four of a colour that a pixel of a block takes. A block of four vectors is four
// entries of two by two pixels that take the entries in turn; a block of one vector takes them in
// the order below, row by row.
const byte kLanesFourVectors[2][2] = {{0, 1}, {2, 3}};
const byte kLanesOneVector[4][4] = {{3, 2, 1, 0}, {0, 3, 2, 1}, {2, 1, 0, 3}, {1, 0, 3, 2}};

uint32 readUint24(const byte *p) {
	return ((uint32)p[0] << 16) | ((uint32)p[1] << 8) | p[2];
}

// The flags of the blocks, a 32 bit word at a time, the first block in the top bit.
class FlagReader {
public:
	FlagReader(const byte *data, const byte *end) : _data(data), _end(end), _word(0), _left(0) {}

	// false when the data ends before the flag
	bool next(bool &flag) {
		if (_left == 0) {
			if (_end - _data < 4)
				return false;

			_word = READ_BE_UINT32(_data);
			_data += 4;
			_left = 32;
		}

		flag = (_word & 0x80000000u) != 0;
		_word <<= 1;
		_left--;
		return true;
	}

	bool skip(uint count) {
		if ((uint)(_end - _data) < count)
			return false;

		_data += count;
		return true;
	}

private:
	const byte *_data;
	const byte *_end;
	uint32 _word;
	uint _left;
};

} // End of anonymous namespace

CinepakBlocks::CinepakBlocks(uint width, uint height) : _columns((width + 3) / 4), _rows((height + 3) / 4) {
	_kinds.resize(_columns * _rows);
	for (uint i = 0; i < _kinds.size(); i++)
		_kinds[i] = kBlockNone;
}

void CinepakBlocks::update(const byte *data, uint32 size) {
	// the frame starts after the blocks of the sample that are not frames
	uint32 offset = 0;
	for (;;) {
		if (size - offset < kFrameHeaderSize)
			return;

		const uint32 length = readUint24(data + offset + 1);
		if (length > size - offset)
			return;

		if (data[offset] <= 1) {
			if (length >= kFrameHeaderSize)
				walkStrips(data + offset, length);

			return;
		}

		if (length == 0)
			return;

		offset += length;
		if (offset >= size)
			return;
	}
}

CinepakBlocks::BlockKind CinepakBlocks::kindAt(int x, int y) const {
	if (x < 0 || y < 0)
		return kBlockNone;

	const uint column = (uint)x >> 2;
	const uint row = (uint)y >> 2;
	return column < _columns && row < _rows ? (BlockKind)_kinds[row * _columns + column] : kBlockNone;
}

bool CinepakBlocks::swapsRounding(int x, int y) const {
	return (y & 3) == 2 && (x & 3) < 2 && kindAt(x, y) == kBlockOneVectorDelta;
}

void CinepakBlocks::writeIndexed(const Graphics::Surface &image, Graphics::Surface &destination, int top, int bottom, const IndexedDevice &device) const {
	const uint32 *lookup = device.ditherLookup();
	const int width = MIN<int>(image.w, destination.w);
	const int last = MIN<int>(bottom, MIN<int>(image.h, destination.h));

	QuickTime::PixelChannel channel[3];
	for (int i = 0; i < 3; i++)
		channel[i].init(image.format, i + 1);

	const uint bytes = image.format.bytesPerPixel;

	for (int y = MAX<int>(top, 0); y < last; y++) {
		byte *out = (byte *)destination.getBasePtr(0, y);
		const byte *in = (const byte *)image.getBasePtr(0, y);
		for (int x = 0; x < width; x++, in += bytes) {
			const uint32 pixel = QuickTime::pixelWordAt(in, bytes);

			const byte red = (byte)channel[0].of(pixel);
			const byte green = (byte)channel[1].of(pixel);
			const byte blue = (byte)channel[2].of(pixel);

			const BlockKind kind = kindAt(x, y);
			const uint lane = kind == kBlockOneVector || kind == kBlockOneVectorDelta ? kLanesOneVector[y & 3][x & 3] : kLanesFourVectors[y & 1][x & 1];
			out[x] = (byte)(lookup[IndexedDevice::cell(red, green, blue)] >> (8 * lane));
		}
	}
}

void CinepakBlocks::walkStrips(const byte *frame, uint32 size) {
	const uint strips = READ_BE_UINT16(frame + 8);
	uint32 offset = kFrameHeaderSize;
	uint row = 0;

	for (uint i = 0; i < strips && size - offset >= kStripHeaderSize; i++) {
		const byte *strip = frame + offset;
		const uint32 stripSize = readUint24(strip + 1);
		if (stripSize < kStripHeaderSize || stripSize > size - offset)
			return;

		if (strip[0] == 0x10 || strip[0] == 0x11) {
			const int top = (int16)READ_BE_UINT16(strip + 4);
			const int bottom = (int16)READ_BE_UINT16(strip + 8);
			const uint height = (uint16)(bottom - top);
			if (height % 4 != 0)
				return;

			uint32 chunkOffset = kStripHeaderSize;
			while (chunkOffset < stripSize && stripSize - chunkOffset >= kChunkHeaderSize) {
				const uint32 chunkSize = readUint24(strip + chunkOffset + 1);
				if (chunkSize < kChunkHeaderSize || chunkSize > stripSize - chunkOffset)
					return;

				walkChunk(strip + chunkOffset, chunkSize, strip[chunkOffset], row, height / 4);
				chunkOffset += chunkSize;
			}

			row += height / 4;
		}

		offset += stripSize;
	}
}

void CinepakBlocks::walkChunk(const byte *chunk, uint32 size, uint kind, uint firstRow, uint rows) {
	if (kind < kChunkVectorsIntra || kind > kChunkVectorsOneOnly)
		return;

	FlagReader flags(chunk + kChunkHeaderSize, chunk + size);
	for (uint y = 0; y < rows && firstRow + y < _rows; y++) {
		for (uint x = 0; x < _columns; x++) {
			bool coded = true;
			bool fourVectors = false;
			if (kind != kChunkVectorsOneOnly) {
				if (kind == kChunkVectorsDelta && !flags.next(coded))
					return;

				if (coded && !flags.next(fourVectors))
					return;
			}

			if (!coded)
				continue;

			if (!flags.skip(fourVectors ? 4 : 1))
				return;

			_kinds[(firstRow + y) * _columns + x] = fourVectors ? kBlockFourVectors : (kind == kChunkVectorsDelta ? kBlockOneVectorDelta : kBlockOneVector);
		}
	}
}

} // End of namespace QuickTimeModern
