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

#include "video/quicktime/modern/sound_qdm2_internal.h"

#include "common/util.h"

namespace QuickTimeModern {

namespace {

uint32 qdm2BitsByte(const Qdm2BitReader *reader, int32 position) {
	return reader->data + position < reader->end ? reader->data[position] : 0;
}

} // End of anonymous namespace

// The mask table of the original has 34 words, the words from index 17 on are not masks; counts above 16
// are not used.
int32 qdm2BitsGetBits(Qdm2BitReader *reader, int32 bitCount) {
	uint32 buffer;
	int32 count;
	int32 position;
	uint32 result;

	if (reader->bitCount < bitCount) {
		do {
			position = reader->bytePosition;
			count = reader->bitCount;
			buffer = ((uint32)qdm2BitsByte(reader, position) << count) | reader->bitBuffer;
			reader->bytePosition = position + 1;
			reader->bitBuffer = buffer;
			reader->bitCount = count + 8;
		} while (count + 8 < bitCount);
	}

	buffer = reader->bitBuffer;
	result = buffer & kQdm2BitMask[bitCount];
	reader->bitCount -= bitCount;
	reader->bitBuffer = buffer >> bitCount;

	return (int32)result;
}

int32 qdm2BitsGetBit(Qdm2BitReader *reader) {
	uint32 buffer;
	int32 bit;

	if (!reader->bitCount) {
		buffer = qdm2BitsByte(reader, reader->bytePosition);
		reader->bytePosition = reader->bytePosition + 1;
		reader->bitCount = 8;
		reader->bitBuffer = buffer;
	}

	buffer = reader->bitBuffer;
	bit = (int32)(buffer & 1);
	reader->bitBuffer = buffer >> 1;
	reader->bitCount = reader->bitCount - 1;

	return bit;
}

// A second compiled copy of qdm2BitsGetBit, used by the variable length code reader.
int32 qdm2BitsSkipBit(Qdm2BitReader *reader) {
	uint32 buffer;
	int32 bit;

	if (!reader->bitCount) {
		buffer = qdm2BitsByte(reader, reader->bytePosition);
		reader->bytePosition = reader->bytePosition + 1;
		reader->bitCount = 8;
		reader->bitBuffer = buffer;
	}

	buffer = reader->bitBuffer;
	bit = (int32)(buffer & 1);
	reader->bitCount = reader->bitCount - 1;
	reader->bitBuffer = buffer >> 1;

	return bit;
}

int32 qdm2BitsGetBytePosition(const Qdm2BitReader *reader) {
	return reader->bytePosition - (reader->bitCount >> 3);
}

int32 qdm2GetEscapedValue(Qdm2BitReader *reader) {
	int32 bitCount;

	bitCount = qdm2BitsGetBits(reader, 3) + 1;
	if (bitCount <= 0)
		return 0;

	return qdm2BitsGetBits(reader, bitCount);
}

int32 qdm2GetVlc(const Qdm2VlcNode *table, int32 extended, Qdm2BitReader *reader) {
	int32 node;
	int32 previous;
	int32 bit;
	int32 value;

	node = 0;
	if (table[0].value < 0) {
		previous = 0;
		do {
			bit = qdm2BitsSkipBit(reader);
			node = table[previous].child[bit];
			previous = node;
		} while (table[node].value < 0);
	}

	if (table[node].value)
		value = table[node].value - 1;
	else
		value = qdm2GetEscapedValue(reader);

	if (!extended)
		return value;

	if (value < 0 || (value & ~3) == 0)
		return kQdm2VlcBase[value];

	return kQdm2VlcBase[value] + qdm2BitsGetBits(reader, value >> 2);
}

int32 qdm2ReadChunkHeader(Qdm2BitReader *reader, Qdm2SubPacket *packet) {
	uint32 size;

	packet->type = qdm2BitsGetBits(reader, 8);
	if (packet->type) {
		packet->size = qdm2BitsGetBits(reader, 8);
		if ((int8)packet->type < 0) {
			packet->size = packet->size << 8;
			size = (uint32)qdm2BitsGetBits(reader, 8) | (uint32)packet->size;
			packet->type = packet->type & 0x7F;
			packet->size = (int32)size;
		}

		if (packet->type == 127)
			packet->type = packet->type | (qdm2BitsGetBits(reader, 8) << 8);

		packet->data = reader->data + qdm2BitsGetBytePosition(reader);
		return 0;
	}

	packet->size = 0;
	packet->data = nullptr;
	return 0;
}

} // End of namespace QuickTimeModern
