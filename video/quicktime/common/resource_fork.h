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

#ifndef VIDEO_QUICKTIME_COMMON_RESOURCE_FORK_H
#define VIDEO_QUICKTIME_COMMON_RESOURCE_FORK_H

#include "common/array.h"
#include "common/stream.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * The map of a Macintosh resource fork: which resources of which types it holds and where
 * their bytes are.
 *
 * A movie made by QuickTime for the Macintosh keeps its header in a 'moov' resource of the
 * resource fork and its samples in the data fork. The host hands the two forks over as two
 * streams; this class reads the second one.
 *
 * The class keeps the stream it was given and reads from it when a resource is asked for, so the
 * stream has to outlive the calls that read.
 */
class ResourceFork {
public:
	ResourceFork();

	/**
	 * Read the map of a fork.
	 *
	 * @return false when the stream is not a resource fork: the offsets of its header and of its
	 *         map do not fit in it.
	 */
	bool load(Common::SeekableReadStream &stream);

	/** Get the number of resources of a type. */
	uint32 count(OSType type) const;

	/**
	 * Get the id of a resource by its place among the resources of its type, in the order of the
	 * map (the first resource of a type is the one that Get1IndResource(type, 1) answers).
	 *
	 * @param index  the place, from 0
	 * @return false when there are no so many resources of the type.
	 */
	bool idAt(OSType type, uint32 index, int16 &id) const;

	/**
	 * Read the bytes of a resource.
	 *
	 * @return false when the fork has no such resource or its bytes are outside the fork.
	 */
	bool read(OSType type, int16 id, Common::Array<byte> &data) const;

private:
	struct Entry {
		OSType type;
		int16 id;
		uint32 offset;  // of the length word of the data, from the start of the fork
	};

	Common::SeekableReadStream *_stream;
	uint32 _size;
	Common::Array<Entry> _entries;
};

/**
 * Read the movie header of a movie whose header is a resource: the first 'moov' resource of the
 * fork, which holds a whole 'moov' atom.
 *
 * @param fork  the fork; it stays owned by the caller.
 * @param moov  receives the bytes of the resource.
 * @return false when the fork has no 'moov' resource.
 */
bool readMovieResource(Common::SeekableReadStream &fork, Common::Array<byte> &moov);

} // End of namespace QuickTime

#endif
