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

#include "video/quicktime/modern/dls_resource.h"

#include "common/endian.h"

namespace QuickTimeModern {

namespace {

// The id of the resource 'dlsz' in the file of the instruments.
const int16 kBankOffsetResourceId = -2000;

const uint32 kTrailerSize = 512;
const uint32 kTrailerMinimum = 24;
const uint32 kSignatureSize = 12;
const uint32 kEntrySize = 12;
const byte kTrailerSignature[kSignatureSize] = {'m', 'k', 'Q', 'u', 'i', 'c', 'k', 'T', 'i', 'm', 'e', 0xAA};

// The trailer lists the forks of the file as entries of a fork type, an offset and a
// length (all big endian) before its signature, with a zero type before the first one.
bool findFork(Common::SeekableReadStream *file, uint32 forkType, uint32 &offset, uint32 &length) {
	int64 fileSize = file->size();
	if (fileSize < (int64)kTrailerMinimum)
		return false;

	uint32 tailSize = (uint32)MIN<int64>(fileSize, kTrailerSize);
	Common::Array<byte> tail;
	tail.resize(tailSize);
	if (!file->seek(fileSize - tailSize) || file->read(tail.data(), tailSize) != tailSize)
		return false;

	for (uint32 i = 0; i < kSignatureSize; i++) {
		if (tail[tailSize - kSignatureSize + i] != kTrailerSignature[i])
			return false;
	}

	int32 position = (int32)tailSize - (int32)kTrailerMinimum;
	while (position >= 0) {
		uint32 type = READ_BE_UINT32(&tail[position]);
		if (type == 0)
			return false;

		if (type == forkType) {
			offset = READ_BE_UINT32(&tail[position + 4]);
			length = READ_BE_UINT32(&tail[position + 8]);
			return (uint64)offset + length <= (uint64)fileSize;
		}

		position -= (int32)kEntrySize;
	}

	return false;
}

// The data of a resource in the bytes of a resource fork: a header with the offsets and
// sizes of the data and of the map, and in the map the list of types with, for each type,
// the list of the resources with their offsets in the data.
bool findResource(const Common::Array<byte> &fork, uint32 type, int16 id, Common::Array<byte> &data) {
	if (fork.size() < 16)
		return false;

	uint32 dataOffset = READ_BE_UINT32(&fork[0]);
	uint32 mapOffset = READ_BE_UINT32(&fork[4]);
	if ((uint64)mapOffset + 30 > fork.size())
		return false;

	uint32 typeList = mapOffset + READ_BE_UINT16(&fork[mapOffset + 24]);
	if ((uint64)typeList + 2 > fork.size())
		return false;

	uint32 typeCount = (uint32)(READ_BE_UINT16(&fork[typeList]) + 1) & 0xFFFF;

	for (uint32 i = 0; i < typeCount; i++) {
		uint32 entry = typeList + 2 + i * 8;
		if ((uint64)entry + 8 > fork.size())
			return false;

		if (READ_BE_UINT32(&fork[entry]) != type)
			continue;

		uint32 resourceCount = (uint32)(READ_BE_UINT16(&fork[entry + 4]) + 1) & 0xFFFF;
		uint32 references = typeList + READ_BE_UINT16(&fork[entry + 6]);

		for (uint32 k = 0; k < resourceCount; k++) {
			uint32 reference = references + k * 12;
			if ((uint64)reference + 12 > fork.size())
				return false;

			if ((int16)READ_BE_UINT16(&fork[reference]) != id)
				continue;

			uint32 start = dataOffset + (READ_BE_UINT32(&fork[reference + 4]) & 0x00FFFFFF);
			if ((uint64)start + 4 > fork.size())
				return false;

			uint32 size = READ_BE_UINT32(&fork[start]);
			if ((uint64)start + 4 + size > fork.size())
				return false;

			data.resize(size);
			for (uint32 j = 0; j < size; j++)
				data[j] = fork[start + 4 + j];

			return true;
		}
	}

	return false;
}

} // End of anonymous namespace

bool dlsReadForkResource(Common::SeekableReadStream *file, uint32 type, int16 id, Common::Array<byte> &data) {
	uint32 offset, length;
	if (!findFork(file, MKTAG('r', 's', 'r', 'c'), offset, length))
		return false;

	Common::Array<byte> fork;
	fork.resize(length);
	if (!file->seek(offset) || file->read(fork.data(), length) != length)
		return false;

	return findResource(fork, type, id, data);
}

bool dlsFindBankOffset(Common::SeekableReadStream *file, uint32 &offset) {
	offset = 0;

	Common::Array<byte> size;
	if (dlsReadForkResource(file, MKTAG('d', 'l', 's', 'z'), kBankOffsetResourceId, size) && size.size() >= 4)
		offset = READ_BE_UINT32(size.data());

	return file->size() > (int64)offset + 12;
}

} // End of namespace QuickTimeModern
