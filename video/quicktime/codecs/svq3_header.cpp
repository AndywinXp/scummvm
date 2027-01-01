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

#include "video/quicktime/codecs/svq3_decoder.h"

#include "common/endian.h"
#include "common/textconsole.h"

namespace QuickTime {

namespace {

// The picture sizes that the first three bits of the sequence header name; the code 7 is followed
// by the size.
const uint16 kStandardSizes[7][2] = {
	{160, 120}, {128, 96}, {176, 144}, {352, 288}, {704, 576}, {1152, 1408}, {320, 240}
};

const uint kSizeInHeader = 7;

} // End of anonymous namespace

bool Svq3Decoder::setSequenceHeader(const byte *record, uint32 size) {
	_ready = false;
	if (!_alignedWidth || !record || size < 8 || READ_BE_UINT32(record) != MKTAG('S', 'E', 'Q', 'H'))
		return false;

	uint32 length = READ_BE_UINT32(record + 4);
	if (length > size - 8)
		length = size - 8;

	Svq3BitReader bits;
	bits.reset(record + 8, length);

	const uint sizeCode = bits.readBits(3);
	if (sizeCode < kSizeInHeader) {
		_headerWidth = kStandardSizes[sizeCode][0];
		_headerHeight = kStandardSizes[sizeCode][1];
	} else {
		_headerWidth = bits.readBits(12);
		_headerHeight = bits.readBits(12);
	}

	const bool halfPixel = bits.readBit() != 0;
	const bool thirdPixel = bits.readBit() != 0;
	bits.skipBits(1);     // asks for smoothing of the picture, which some players did on output
	const bool hasAlpha = bits.readBit() != 0;
	bits.skipBits(2);

	// A stream with B pictures codes them after the picture they follow in time, and says so by not
	// claiming a low delay
	_reordered = bits.readBit() == 0;
	bits.skipBits(1);

	// A list of bytes that this decoder has no use for: a flag of 1 and a byte, for as long as the
	// flag is 1.
	while (bits.bitsLeft() > 0 && bits.readBit())
		bits.skipBits(8);

	const bool hasOverlay = bits.readBit() != 0;
	if (bits.overrun())
		return false;

	if (hasAlpha || hasOverlay) {
		warning("QuickTime: Sorenson Video 3 with %s is not supported", hasAlpha ? "an alpha channel" : "an overlay");
		return false;
	}

	// The precisions that a macroblock can choose from, by the number its code stands for
	_precisionCount = 1;
	_precisionCodes[0] = kFullPixel;
	if (halfPixel)
		_precisionCodes[_precisionCount++] = kHalfPixel;

	if (thirdPixel)
		_precisionCodes[_precisionCount++] = kThirdPixel;

	_ready = true;
	return true;
}

bool Svq3Decoder::readUnit(const byte *data, uint32 size, uint32 pos, Unit &unit) const {
	unit.kind = kUnitBad;
	unit.type = 0;
	unit.next = size;
	unit.payload.clear();

	if (pos >= size || data[pos] == 255) {
		unit.kind = kUnitEnd;
		return true;
	}

	const uint typeByte = data[pos];
	if (typeByte == 0) {
		// A unit of padding: the byte and 16 bits of zeros
		if (pos + 3 > size || data[pos + 1] || data[pos + 2])
			return false;

		unit.kind = kUnitSkipped;
		unit.next = pos + 3;
		return true;
	}

	// The units have a type in the low bits and the size of their length field in bits 5 and 6.
	const uint lengthBytes = (typeByte >> 5) & 3;
	const int type = typeByte & 0x9F;
	if (lengthBytes == 0 || pos + 1 + lengthBytes > size)
		return false;

	uint32 length = 0;
	for (uint i = 0; i < lengthBytes; i++)
		length = (length << 8) | data[pos + 1 + i];

	const uint32 start = pos + 1 + lengthBytes;
	const uint32 left = size - start;
	if (type == 1 || type == 2) {
		// The bits of a slice start with its last bytes (as many as the length field has bytes, but
		// one), which an encoder put there while it left the length at the front.
		const uint32 moved = lengthBytes - 1;
		if (length > left || length < moved)
			return false;

		unit.payload.resize(length);
		memcpy(unit.payload.data(), data + start + length - moved, moved);
		memcpy(unit.payload.data() + moved, data + start, length - moved);
		unit.kind = kUnitSlice;
		unit.type = type;
		unit.next = start + length;
		return true;
	}

	if (type & 0x80)
		return false;

	unit.kind = kUnitSkipped;
	unit.next = length < left ? start + length : size;
	return true;
}

int Svq3Decoder::pictureType(const byte *data, uint32 size) const {
	uint32 pos = 0;
	Unit unit;
	while (readUnit(data, size, pos, unit) && unit.kind != kUnitEnd) {
		if (unit.kind == kUnitSlice) {
			Svq3BitReader bits;
			bits.reset(unit.payload.data(), unit.payload.size());
			const uint32 type = bits.readCode();
			return type <= kSvq3Intra && !bits.overrun() ? (int)type : -1;
		}

		pos = unit.next;
	}

	return -1;
}

} // End of namespace QuickTime
