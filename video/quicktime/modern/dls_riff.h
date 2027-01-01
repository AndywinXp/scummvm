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

#ifndef VIDEO_QUICKTIME_MODERN_DLS_RIFF_H
#define VIDEO_QUICKTIME_MODERN_DLS_RIFF_H

#include "common/array.h"
#include "common/str.h"
#include "common/stream.h"

namespace QuickTimeModern {

/**
 * The header of a chunk of a RIFF file, as the files of the instrument bank use
 * it: a four character code, a little endian size, the data, and a pad byte after
 * data of odd size. A RIFF or LIST chunk starts its data with the type of the list.
 */
struct DLSChunk {
	uint32 id;        // The four characters as one number (MKTAG).
	uint32 size;      // The size in the header; for a list it counts the list type.
	uint32 dataStart; // The stream position after the size field.
	uint32 listType;  // The type of a RIFF or LIST chunk, 0 for any other chunk.
	bool isList;

	/** The position of the first chunk inside a list. */
	uint32 firstChild() const { return dataStart + (isList ? 4 : 0); }

	/**
	 * The position after the data (no more than the largest position of a
	 * file).
	 */
	uint32 end() const { return saturate((uint64)dataStart + size); }

	/** The position of the chunk that follows, after the pad byte. */
	uint32 next() const { return saturate((uint64)dataStart + size + (size & 1)); }

private:
	static uint32 saturate(uint64 position) { return position > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32)position; }
};

/**
 * Read the header of the chunk at the position of the stream, and the type of the
 * list when it is a RIFF or LIST chunk. The stream stays after the header.
 *
 * @return false when the stream ends inside the header
 */
bool readDLSChunk(Common::SeekableReadStream *stream, DLSChunk &chunk);

/**
 * The chunks that follow one another between two positions of a stream. Every
 * call seeks to the chunk that comes after the one before, so a chunk can be read
 * partly or not at all.
 */
class DLSChunkIterator {
public:
	/**
	 * @param stream  The stream; it must outlive the iterator.
	 * @param start   The position of the first chunk.
	 * @param end     The position after the last byte that can hold a chunk.
	 */
	DLSChunkIterator(Common::SeekableReadStream *stream, uint32 start, uint32 end);

	/** The chunks inside a RIFF or LIST chunk. */
	DLSChunkIterator(Common::SeekableReadStream *stream, const DLSChunk &list);

	/**
	 * Go to the next chunk and read its header.
	 *
	 * @return false when there is none
	 */
	bool next(DLSChunk &chunk);

private:
	Common::SeekableReadStream *_stream;
	uint32 _position;
	uint32 _end;
};

/**
 * One entry of an INFO list: the id of the chunk (INAM, ICOP, ...) and its
 * text.
 */
struct DLSInfoEntry {
	uint32 id;
	Common::String text;
};

/**
 * The INFO list of a collection, an instrument or a region: texts by chunk id, in the
 * order in which they first appeared.
 */
class DLSInfo {
public:
	/** Read the texts of an INFO list. A text has at most 255 characters. */
	void read(Common::SeekableReadStream *stream, const DLSChunk &list);

	/** Set the text of an id, replacing an earlier one. */
	void setText(uint32 id, const Common::String &text);

	/** The text of an id, 0 when the list has none. */
	const Common::String *find(uint32 id) const;

	uint32 count() const { return _entries.size(); }
	const DLSInfoEntry &entry(uint32 index) const { return _entries[index]; }

private:
	Common::Array<DLSInfoEntry> _entries;
};

/** The identifier of a chunk of 16 bytes ('dlid'): a GUID. */
struct DLSId {
	uint32 data1;
	uint16 data2;
	uint16 data3;
	byte data4[8];

	DLSId() : data1(0), data2(0), data3(0) {
		for (int i = 0; i < 8; i++)
			data4[i] = 0;
	}

	void read(Common::SeekableReadStream *stream);
};

} // End of namespace QuickTimeModern

#endif
