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

#include "common/endian.h"

#include "video/quicktime/common/resource_fork.h"

namespace QuickTime {

namespace {

// The header of a fork: the offsets and the lengths of the data and of the map
const uint32 kForkHeaderSize = 16;
// The head of a map: a copy of the header, the handle of the next map, the file reference number,
// the attributes and the offsets of the type list and of the name list
const uint32 kMapHeaderSize = 28;
const uint32 kTypeEntrySize = 8;
const uint32 kReferenceSize = 12;

} // End of anonymous namespace

ResourceFork::ResourceFork() : _stream(nullptr), _size(0) {
}

bool ResourceFork::load(Common::SeekableReadStream &stream) {
	_stream = nullptr;
	_entries.clear();

	const int64 streamSize = stream.size();
	if (streamSize < (int64)(kForkHeaderSize + kMapHeaderSize) || streamSize > 0x7FFFFFFF)
		return false;

	_size = (uint32)streamSize;

	byte header[kForkHeaderSize];
	if (!stream.seek(0) || stream.read(header, kForkHeaderSize) != kForkHeaderSize)
		return false;

	const uint32 dataOffset = READ_BE_UINT32(header);
	const uint32 mapOffset = READ_BE_UINT32(header + 4);
	const uint32 dataLength = READ_BE_UINT32(header + 8);
	const uint32 mapLength = READ_BE_UINT32(header + 12);

	if (mapLength < kMapHeaderSize || mapOffset > _size || mapLength > _size - mapOffset || dataOffset > _size ||
			dataLength > _size - dataOffset)
		return false;

	Common::Array<byte> map;
	map.resize(mapLength);
	if (!stream.seek(mapOffset) || stream.read(map.data(), mapLength) != mapLength)
		return false;

	const uint32 typeListOffset = READ_BE_UINT16(map.data() + 24);
	if (typeListOffset + 2 > mapLength)
		return false;

	// The type list starts with the number of types less one, and a fork without resources says
	// 0xFFFF
	const uint16 storedTypeCount = READ_BE_UINT16(map.data() + typeListOffset);
	const uint32 typeCount = storedTypeCount == 0xFFFF ? 0 : (uint32)storedTypeCount + 1;
	for (uint32 i = 0; i < typeCount; i++) {
		const uint32 entryAt = typeListOffset + 2 + i * kTypeEntrySize;
		if (entryAt + kTypeEntrySize > mapLength)
			return false;

		const OSType type = READ_BE_UINT32(map.data() + entryAt);
		const uint32 resourceCount = (uint32)READ_BE_UINT16(map.data() + entryAt + 4) + 1;
		const uint32 listAt = typeListOffset + READ_BE_UINT16(map.data() + entryAt + 6);

		for (uint32 j = 0; j < resourceCount; j++) {
			const uint32 referenceAt = listAt + j * kReferenceSize;
			if (referenceAt + kReferenceSize > mapLength)
				return false;

			Entry entry;
			entry.type = type;
			entry.id = (int16)READ_BE_UINT16(map.data() + referenceAt);
			// One byte of attributes and three of offset into the data part
			entry.offset = dataOffset + (READ_BE_UINT32(map.data() + referenceAt + 4) & 0xFFFFFF);
			_entries.push_back(entry);
		}
	}

	_stream = &stream;
	return true;
}

uint32 ResourceFork::count(OSType type) const {
	uint32 total = 0;
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].type == type)
			total++;
	}

	return total;
}

bool ResourceFork::idAt(OSType type, uint32 index, int16 &id) const {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].type != type)
			continue;

		if (index == 0) {
			id = _entries[i].id;
			return true;
		}

		index--;
	}

	return false;
}

bool ResourceFork::read(OSType type, int16 id, Common::Array<byte> &data) const {
	if (!_stream)
		return false;

	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].type != type || _entries[i].id != id)
			continue;

		const uint32 at = _entries[i].offset;
		if (at > _size || _size - at < 4)
			return false;

		byte length[4];
		if (!_stream->seek(at) || _stream->read(length, 4) != 4)
			return false;

		const uint32 size = READ_BE_UINT32(length);
		if (size > _size - at - 4)
			return false;

		data.resize(size);
		return size == 0 || _stream->read(data.data(), size) == size;
	}

	return false;
}

bool readMovieResource(Common::SeekableReadStream &fork, Common::Array<byte> &moov) {
	ResourceFork resources;
	int16 id = 0;
	if (!resources.load(fork) || !resources.idAt(MKTAG('m', 'o', 'o', 'v'), 0, id))
		return false;

	return resources.read(MKTAG('m', 'o', 'o', 'v'), id, moov);
}

} // End of namespace QuickTime
