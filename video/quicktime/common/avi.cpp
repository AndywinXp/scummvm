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

#include "video/quicktime/common/avi.h"

#include "common/endian.h"

namespace QuickTime {

bool parseAviMainHeader(const byte *data, uint32 size, AviMainHeader &header) {
	if (size != AviMainHeader::kSize)
		return false;

	header.microSecondsPerFrame = READ_LE_UINT32(data);
	header.maxBytesPerSecond = READ_LE_UINT32(data + 4);
	header.paddingGranularity = READ_LE_UINT32(data + 8);
	header.flags = READ_LE_UINT32(data + 12);
	header.totalFrames = READ_LE_UINT32(data + 16);
	header.initialFrames = READ_LE_UINT32(data + 20);
	header.streamCount = READ_LE_UINT32(data + 24);
	header.suggestedBufferSize = READ_LE_UINT32(data + 28);
	header.width = READ_LE_UINT32(data + 32);
	header.height = READ_LE_UINT32(data + 36);
	return true;
}

bool parseAviStreamHeader(const byte *data, uint32 size, AviStreamHeader &header) {
	if (size < AviStreamHeader::kSize)
		return false;

	header.type = READ_BE_UINT32(data);
	header.handler = READ_BE_UINT32(data + 4);
	header.flags = READ_LE_UINT32(data + 8);
	header.priorityAndLanguage = READ_LE_UINT32(data + 12);
	header.initialFrames = READ_LE_UINT32(data + 16);
	header.scale = READ_LE_UINT32(data + 20);
	header.rate = READ_LE_UINT32(data + 24);
	header.start = READ_LE_UINT32(data + 28);
	header.length = READ_LE_UINT32(data + 32);
	header.suggestedBufferSize = READ_LE_UINT32(data + 36);
	header.quality = READ_LE_UINT32(data + 40);
	header.sampleSize = READ_LE_UINT32(data + 44);
	return true;
}

bool parseAviBitmapInfo(const byte *data, uint32 size, AviBitmapInfo &info) {
	if (size < AviBitmapInfo::kSize)
		return false;

	info.size = READ_LE_UINT32(data);
	info.width = READ_LE_INT32(data + 4);
	info.height = READ_LE_INT32(data + 8);
	info.planes = READ_LE_UINT16(data + 12);
	info.bitCount = READ_LE_UINT16(data + 14);
	info.compression = READ_BE_UINT32(data + 16);
	info.sizeImage = READ_LE_UINT32(data + 20);
	info.xPixelsPerMeter = READ_LE_INT32(data + 24);
	info.yPixelsPerMeter = READ_LE_INT32(data + 28);
	info.colorsUsed = READ_LE_UINT32(data + 32);
	info.colorsImportant = READ_LE_UINT32(data + 36);
	return true;
}

bool parseAviWaveFormat(const byte *data, uint32 size, AviWaveFormat &format) {
	if (size < AviWaveFormat::kSize)
		return false;

	format.formatTag = READ_LE_UINT16(data);
	format.channels = READ_LE_UINT16(data + 2);
	format.samplesPerSecond = READ_LE_UINT32(data + 4);
	format.averageBytesPerSecond = READ_LE_UINT32(data + 8);
	format.blockAlign = READ_LE_UINT16(data + 12);
	format.bitsPerSample = READ_LE_UINT16(data + 14);
	return true;
}

AviFile::AviFile(Common::SeekableReadStream *stream) : _stream(stream), _size(stream ? (uint64)stream->size() : 0) {
}

bool AviFile::read(uint64 position, uint32 count, byte *buffer) const {
	if (!_stream || position > _size || (uint64)count > _size - position)
		return false;

	if (count == 0)
		return true;

	if (!_stream->seek((int64)position, SEEK_SET))
		return false;

	return _stream->read(buffer, count) == count;
}

bool AviFile::read(uint64 position, uint32 count, Common::Array<byte> &bytes) const {
	bytes.clear();
	if (position > _size || (uint64)count > _size - position)
		return false;

	bytes.resize(count);
	return count == 0 || read(position, count, bytes.data());
}

bool AviFile::readNumber(uint64 position, uint32 &value) const {
	byte bytes[4];
	if (!read(position, 4, bytes))
		return false;

	value = READ_LE_UINT32(bytes);
	return true;
}

bool AviFile::readTag(uint64 position, OSType &tag) const {
	byte bytes[4];
	if (!read(position, 4, bytes))
		return false;

	tag = READ_BE_UINT32(bytes);
	return true;
}

int32 AviFile::readChunk(uint64 position, AviChunk &chunk) const {
	byte header[8];
	if (!read(position, 8, header))
		return kAviEndOfFile;

	chunk.id = READ_BE_UINT32(header);
	chunk.size = READ_LE_UINT32(header + 4);
	chunk.position = position;
	return kAviOk;
}

int32 AviFile::findChunk(uint64 position, uint32 size, OSType id, uint64 &found) const {
	const uint64 end = position + size;
	if (position >= end)
		return kAviBadFile;

	uint64 cursor = position;
	for (;;) {
		AviChunk chunk;
		if (readChunk(cursor, chunk) != kAviOk)
			return kAviBadFile;

		if (chunk.id == id) {
			found = cursor;
			return kAviOk;
		}

		// the step is computed in 32 bits, so a size near the end of that range steps backwards
		cursor += (uint32)(chunk.size + 8);
		if (cursor >= end)
			return kAviBadFile;
	}
}

int32 AviFile::findList(uint64 position, uint32 size, OSType form, uint64 &found) const {
	int32 result = kAviOk;
	uint32 remaining = size;
	uint64 cursor = position;
	const uint64 end = position + size;

	while (cursor < end) {
		uint64 listPosition = 0;
		result = findChunk(cursor, remaining, kAviList, listPosition);
		if (result != kAviOk)
			return result;

		cursor = listPosition;
		AviChunk list;
		OSType type;
		if (readChunk(listPosition, list) != kAviOk || !readTag(listPosition + 8, type))
			return kAviEndOfFile;

		if (type == form) {
			found = listPosition;
			return kAviOk;
		}

		// not the list: the search goes on after it; when none is left the answer is the place
		// after the form type
		found = listPosition + 12;
		const uint32 step = list.size + 8;
		remaining -= step;
		cursor += step;
	}

	return result;
}

int32 AviFile::listChildren(uint64 formPosition, OSType form, Common::Array<AviChunk> &children) const {
	children.clear();
	if (formPosition < 8)
		return kAviBadFile;

	const uint64 listPosition = formPosition - 8;
	OSType tag;
	uint32 listSize;
	if (!readTag(listPosition, tag))
		return kAviEndOfFile;

	if (tag != kAviList)
		return kAviBadFile;

	if (!readNumber(listPosition + 4, listSize))
		return kAviEndOfFile;

	// the size of the list without its form type, in the 32 bit arithmetic that a size of a chunk
	// has
	int32 remaining = (int32)(listSize + (listSize & 1));
	remaining = (int32)((uint32)remaining - 4);

	if (!(formPosition + (uint64)(uint32)remaining < _size))
		return kAviNotEnoughData;

	if (!readTag(formPosition, tag))
		return kAviEndOfFile;

	if (tag != form)
		return kAviBadFile;

	uint64 position = formPosition + 4;
	while (remaining >= 8) {
		AviChunk child;
		if (readChunk(position, child) != kAviOk)
			return kAviEndOfFile;

		children.push_back(child);
		const uint32 padded = child.paddedSize();
		position += 8 + (uint64)padded;
		remaining = (int32)((uint32)remaining - 8 - padded);
	}

	return kAviOk;
}

} // End of namespace QuickTime
