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

#include "video/quicktime/modern/dls_riff.h"

namespace QuickTimeModern {

namespace {

const uint32 kListTag = MKTAG('L', 'I', 'S', 'T');
const uint32 kRiffTag = MKTAG('R', 'I', 'F', 'F');

// A text longer than this is cut.
const uint32 kMaxInfoText = 255;

} // End of anonymous namespace

bool readDLSChunk(Common::SeekableReadStream *stream, DLSChunk &chunk) {
	chunk.id = stream->readUint32BE();
	chunk.size = stream->readUint32LE();
	chunk.dataStart = (uint32)stream->pos();
	chunk.listType = 0;
	chunk.isList = false;
	if (stream->eos() || stream->err())
		return false;

	if (chunk.id == kRiffTag || chunk.id == kListTag) {
		chunk.listType = stream->readUint32BE();
		chunk.isList = true;
		if (stream->eos() || stream->err())
			return false;
	}

	return true;
}

DLSChunkIterator::DLSChunkIterator(Common::SeekableReadStream *stream, uint32 start, uint32 end)
		: _stream(stream), _position(start), _end(end) {
}

DLSChunkIterator::DLSChunkIterator(Common::SeekableReadStream *stream, const DLSChunk &list)
		: _stream(stream), _position(list.firstChild()), _end(list.end()) {
}

bool DLSChunkIterator::next(DLSChunk &chunk) {
	// A chunk header is eight bytes: what is left over is a pad byte or damage.
	if ((uint64)_position + 8 > _end)
		return false;

	if (!_stream->seek(_position))
		return false;

	if (!readDLSChunk(_stream, chunk))
		return false;

	_position = chunk.next();
	return true;
}

void DLSInfo::read(Common::SeekableReadStream *stream, const DLSChunk &list) {
	DLSChunkIterator children(stream, list);
	DLSChunk child;

	while (children.next(child)) {
		uint32 length = MIN<uint32>(child.size, kMaxInfoText);
		Common::String text;

		for (uint32 i = 0; i < length; i++) {
			byte character = stream->readByte();
			if (character == 0)
				break;

			text += (char)character;
		}

		setText(child.id, text);
	}
}

void DLSInfo::setText(uint32 id, const Common::String &text) {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].id == id) {
			_entries[i].text = text;
			return;
		}
	}

	DLSInfoEntry entry;
	entry.id = id;
	entry.text = text;
	_entries.push_back(entry);
}

const Common::String *DLSInfo::find(uint32 id) const {
	for (uint i = 0; i < _entries.size(); i++) {
		if (_entries[i].id == id)
			return &_entries[i].text;
	}

	return nullptr;
}

void DLSId::read(Common::SeekableReadStream *stream) {
	data1 = stream->readUint32LE();
	data2 = stream->readUint16LE();
	data3 = stream->readUint16LE();
	stream->read(data4, 8);
}

} // End of namespace QuickTimeModern
