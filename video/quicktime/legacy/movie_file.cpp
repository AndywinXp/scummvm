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

#include "video/quicktime/legacy/movie_file.h"

#include "video/quicktime/legacy/errors.h"

#include "common/array.h"
#include "common/endian.h"
#include "common/stream.h"
#include "common/util.h"

namespace QuickTimeLegacy {

namespace {

const uint32 kTagMdat = MKTAG('m', 'd', 'a', 't');
const uint32 kTagMoov = MKTAG('m', 'o', 'o', 'v');
const uint32 kTagMvhd = MKTAG('m', 'v', 'h', 'd');
const uint32 kTagTrak = MKTAG('t', 'r', 'a', 'k');
const uint32 kTagTkhd = MKTAG('t', 'k', 'h', 'd');
const uint32 kTagCtab = MKTAG('c', 't', 'a', 'b');
const uint32 kTagEdts = MKTAG('e', 'd', 't', 's');
const uint32 kTagMdia = MKTAG('m', 'd', 'i', 'a');
const uint32 kTagDinf = MKTAG('d', 'i', 'n', 'f');
const uint32 kTagMinf = MKTAG('m', 'i', 'n', 'f');
const uint32 kTagStbl = MKTAG('s', 't', 'b', 'l');
const uint32 kTagImag = MKTAG('i', 'm', 'a', 'g');

const uint32 kMpegPackHeader = 0x000001BA;
const uint32 kAtomHeaderSize = 8;
const uint32 kMovieHeaderSize = 108;     // the bytes of 'mvhd' that are read, header included
const uint32 kMovieTimeScaleOffset = 20; // in the bytes of 'mvhd' that are read
const uint32 kTrackHeaderSize = 84;      // the least that a 'tkhd' holds

class MovieFileCheck {
public:
	MovieFileCheck(Common::SeekableReadStream *stream, QuickTime::Version version) : _stream(stream), _version(version), _fileSize(0), _timeScale(0),
			_movieAtomsAdd(false) {
		const int64 size = stream->size();
		_fileSize = size < 0 ? 0 : (uint32)MIN<int64>(size, 0x7FFFFFFF);
	}

	bool accepts() {
		if (_fileSize < kAtomHeaderSize)
			return false;

		// The first release walks every atom of the file; the others stop at 'moov', whatever
		// follows
		if (_version == QuickTime::kVersion1_1)
			return walk(0, _fileSize, kFileLevel);

		return walk(0, _fileSize, kFileLevel) || _movieAtomsAdd;
	}

private:
	enum Level {
		kFileLevel,
		kMovieLevel
	};

	// The unsigned sizes of 2.12 are signed in the 16-bit releases, so that 2 GB or more is below
	// every limit
	bool isBelow(uint32 size, uint32 limit) const {
		if (_version >= QuickTime::kVersion2_12)
			return size < limit;

		return (int32)size < (int32)limit;
	}

	bool isContainer(uint32 type) const {
		switch (type) {
		case kTagMoov:
		case kTagTrak:
		case kTagEdts:
		case kTagMdia:
		case kTagDinf:
		case kTagMinf:
		case kTagStbl:
			return true;
		case kTagImag:
			return _version >= QuickTime::kVersion2_12;
		default:
			return false;
		}
	}

	bool isInFile(uint32 offset, uint32 size) const {
		return offset <= _fileSize && size <= _fileSize - offset;
	}

	bool read(uint32 offset, byte *buffer, uint32 size) {
		return isInFile(offset, size) && _stream->seek(offset) && _stream->read(buffer, size) == size;
	}

	// The atoms that lie in `size` bytes from `offset`, each one handed to the function of the
	// level: their sizes have to add up to `size`, and no atom is below the least size.
	bool walk(uint32 offset, uint32 size, Level level) {
		int32 remaining = (int32)size;
		if (remaining <= 0)
			return remaining == 0;

		for (;;) {
			byte header[kAtomHeaderSize];
			if (remaining < (int32)kAtomHeaderSize || !read(offset, header, kAtomHeaderSize))
				return false;

			const uint32 atomSize = READ_BE_UINT32(header);
			if (isBelow(atomSize, kAtomHeaderSize) || !visit(level, READ_BE_UINT32(header + 4), offset + kAtomHeaderSize, atomSize - kAtomHeaderSize))
				return false;

			offset += atomSize;
			remaining = (int32)((uint32)remaining - atomSize);
			if (remaining <= 0)
				return remaining == 0;
		}
	}

	bool visit(Level level, uint32 type, uint32 offset, uint32 size) {
		if (level == kFileLevel) {
			if (type != kTagMoov)
				return true;

			if (_version == QuickTime::kVersion1_1)
				return walk(offset, size, kMovieLevel);

			// The walk of the file ends here whatever came of the atoms of 'moov', which decide the
			// movie
			_movieAtomsAdd = walk(offset, size, kMovieLevel);
			return false;
		}

		switch (type) {
		case kTagMvhd:
			return movieHeaderIsAccepted(offset);
		case kTagTrak:
			return trackIsAccepted(offset, size);
		case kTagCtab:
			// The table is read whole from 2.01 on
			return _version < QuickTime::kVersion2_01 || isInFile(offset, size);
		default:
			return true;
		}
	}

	// The first one decides the time scale of the movie
	bool movieHeaderIsAccepted(uint32 offset) {
		if (_timeScale != 0)
			return true;

		byte header[kMovieHeaderSize];
		if (!read(offset - kAtomHeaderSize, header, kMovieHeaderSize))
			return false;

		_timeScale = READ_BE_UINT32(header + kMovieTimeScaleOffset);
		return _timeScale != 0;
	}

	// The atoms of the track are read from the file whole before any is looked at
	bool trackIsAccepted(uint32 offset, uint32 size) {
		if (!isInFile(offset, size))
			return false;

		Common::Array<byte> track;
		track.resize(size);
		if (size != 0 && !read(offset, track.data(), size))
			return false;

		return sizesAdd(track.data(), size) && trackHeaderIsLongEnough(track.data(), size);
	}

	// The atoms of the containers that a track holds, down to the sample tables
	bool sizesAdd(const byte *atoms, uint32 size) const {
		int32 remaining = (int32)size;
		if (remaining <= 0)
			return remaining == 0;

		for (;;) {
			if (remaining < (int32)kAtomHeaderSize)
				return false;

			const uint32 atomSize = READ_BE_UINT32(atoms);
			if (isBelow(atomSize, kAtomHeaderSize) || atomSize > (uint32)remaining)
				return false;

			if (isContainer(READ_BE_UINT32(atoms + 4)) && !sizesAdd(atoms + kAtomHeaderSize, atomSize - kAtomHeaderSize))
				return false;

			atoms += atomSize;
			remaining -= (int32)atomSize;
			if (remaining <= 0)
				return remaining == 0;
		}
	}

	bool trackHeaderIsLongEnough(const byte *atoms, uint32 size) const {
		int32 remaining = (int32)size;
		while (remaining > 0) {
			const uint32 atomSize = READ_BE_UINT32(atoms);
			if (READ_BE_UINT32(atoms + 4) == kTagTkhd && isBelow(atomSize - kAtomHeaderSize, kTrackHeaderSize))
				return false;

			atoms += atomSize;
			remaining -= (int32)atomSize;
		}

		return true;
	}

	Common::SeekableReadStream *_stream;
	QuickTime::Version _version;
	uint32 _fileSize;
	uint32 _timeScale;
	bool _movieAtomsAdd; // the atoms of the first 'moov' add up and were accepted
};

} // End of anonymous namespace

bool movieFileIsAccepted(Common::SeekableReadStream *stream, QuickTime::Version version) {
	MovieFileCheck check(stream, version);
	const bool accepted = check.accepts();
	stream->seek(0);
	return accepted;
}

int32 movieFileError(Common::SeekableReadStream *stream, QuickTime::Version version, bool structureAccepted) {
	if (structureAccepted)
		return kInvalidMovie;

	if (version == QuickTime::kVersion1_1)
		return kNoMovieInDataFork;

	byte header[kAtomHeaderSize] = {0};
	stream->seek(0);
	stream->read(header, kAtomHeaderSize);
	stream->seek(0);
	if (READ_BE_UINT32(header + 4) == kTagMdat || READ_BE_UINT32(header) == kMpegPackHeader)
		return kNoMovieInDataFork;

	return kInvalidMovie;
}

} // End of namespace QuickTimeLegacy
