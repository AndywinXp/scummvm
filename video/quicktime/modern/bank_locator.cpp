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

#include "video/quicktime/modern/bank_locator.h"

#include "common/archive.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"

namespace QuickTimeModern {

namespace {

const char *const kBankNames[] = {
	"QuickTimeMusicalInstruments.qtx",
	"QuickTime/QuickTimeMusicalInstruments.qtx"
};

const uint kBankNameCount = ARRAYSIZE(kBankNames);

// The sections of a program image are listed after its headers; more than this is no program of
// ours
const uint kMaxSections = 96;

const uint kSectionEntrySize = 40;
const uint kTrailerSize = 12;

bool isDlsChunk(const byte *header) {
	return READ_BE_UINT32(header) == MKTAG('R', 'I', 'F', 'F') && READ_BE_UINT32(header + 8) == MKTAG('D', 'L', 'S', ' ');
}

bool readAt(Common::SeekableReadStream &stream, int64 position, byte *buffer, uint size) {
	if (position < 0 || (uint64)position + size > (uint64)stream.size())
		return false;

	return stream.seek(position, SEEK_SET) && stream.read(buffer, size) == size;
}

// Where the program image of a file ends: after the raw data of its last section
bool programImageEnd(Common::SeekableReadStream &stream, int64 &end) {
	byte dos[64];
	if (!readAt(stream, 0, dos, sizeof(dos)) || dos[0] != 'M' || dos[1] != 'Z')
		return false;

	const uint32 headerOffset = READ_LE_UINT32(dos + 0x3C);
	byte header[24];
	if (!readAt(stream, headerOffset, header, sizeof(header)) || memcmp(header, "PE\0\0", 4) != 0)
		return false;

	const uint sectionCount = READ_LE_UINT16(header + 6);
	const uint optionalSize = READ_LE_UINT16(header + 20);
	if (sectionCount == 0 || sectionCount > kMaxSections)
		return false;

	end = 0;
	const int64 table = (int64)headerOffset + sizeof(header) + optionalSize;
	for (uint i = 0; i < sectionCount; i++) {
		byte entry[kSectionEntrySize];
		if (!readAt(stream, table + (int64)i * kSectionEntrySize, entry, sizeof(entry)))
			return false;

		const int64 sectionEnd = (int64)READ_LE_UINT32(entry + 20) + READ_LE_UINT32(entry + 16);
		if (sectionEnd > end)
			end = sectionEnd;
	}

	return true;
}

bool hasResourceForkTrailer(Common::SeekableReadStream &stream) {
	byte trailer[kTrailerSize];
	return readAt(stream, stream.size() - kTrailerSize, trailer, sizeof(trailer)) && memcmp(trailer, "mkQuickTime\xAA", kTrailerSize) == 0;
}

class BankFinder {
public:
	BankFinder(BankFileSystem &files, BankKind wanted, BankLocation &found) : _files(files), _wanted(wanted), _found(found) {}

	bool tryFile(const Common::Path &path) {
		return accept(_files.openFile(path), path.toString());
	}

	bool tryNamesIn(const Common::Path &folder) {
		for (uint i = 0; i < kBankNameCount; i++) {
			if (tryFile(folder.join(kBankNames[i])))
				return true;
		}

		return false;
	}

	bool trySearchSet() {
		for (uint i = 0; i < kBankNameCount; i++) {
			if (accept(_files.openFromSearchSet(Common::Path(kBankNames[i])), Common::String(kBankNames[i])))
				return true;
		}

		return false;
	}

private:
	BankFileSystem &_files;
	BankKind _wanted;
	BankLocation &_found;

	// Takes the stream; keeps it when it is a bank of the kind that is wanted
	bool accept(Common::SeekableReadStream *file, const Common::String &origin) {
		if (!file)
			return false;

		Common::ScopedPtr<Common::SeekableReadStream> stream(file);
		const BankKind kind = detectBankKind(*stream);
		if (kind != _wanted) {
			if (kind != kBankNone)
				debug(1, "QuickTime music: %s is an instrument bank of another release", origin.c_str());

			return false;
		}

		stream->seek(0, SEEK_SET);
		_found.kind = kind;
		_found.origin = origin;
		_found.stream.reset(stream.release());
		return true;
	}
};

} // End of anonymous namespace

BankKind bankKindForRelease(QuickTime::Version version) {
	if (version == QuickTime::kVersion3_0 || version == QuickTime::kVersion4_12)
		return kBankSsai;

	if (version == QuickTime::kVersion5_02)
		return kBankDls;

	return kBankNone;
}

BankKind detectBankKind(Common::SeekableReadStream &stream) {
	byte header[12];
	if (readAt(stream, 0, header, sizeof(header)) && isDlsChunk(header))
		return kBankDls;

	int64 end = 0;
	if (programImageEnd(stream, end) && readAt(stream, end, header, sizeof(header)) && isDlsChunk(header))
		return kBankDls;

	if (hasResourceForkTrailer(stream))
		return kBankSsai;

	return kBankNone;
}

Common::SeekableReadStream *HostBankFileSystem::openFile(const Common::Path &path) {
	const Common::FSNode node(path);
	if (!node.exists() || node.isDirectory())
		return nullptr;

	return node.createReadStream();
}

bool HostBankFileSystem::isFolder(const Common::Path &path) {
	return Common::FSNode(path).isDirectory();
}

Common::SeekableReadStream *HostBankFileSystem::openFromSearchSet(const Common::Path &name) {
	return SearchMan.createReadStreamForMember(name);
}

bool locateBank(const BankSearch &search, QuickTime::Version version, BankLocation &found) {
	const BankKind wanted = bankKindForRelease(version);
	if (wanted == kBankNone)
		return false;

	HostBankFileSystem host;
	BankFileSystem &files = search.files ? *search.files : host;
	BankFinder finder(files, wanted, found);

	if (!search.configured.empty()) {
		const bool hit = files.isFolder(search.configured) ? finder.tryNamesIn(search.configured) : finder.tryFile(search.configured);
		if (hit)
			return true;
	}

	if (finder.trySearchSet())
		return true;

	if (!search.moviePath.empty()) {
		const Common::Path folder = files.isFolder(search.moviePath) ? search.moviePath : search.moviePath.getParent();
		const Common::Path above = folder.getParent();
		if (!folder.empty() && finder.tryNamesIn(folder))
			return true;

		if (!above.empty() && above != folder && finder.tryNamesIn(above))
			return true;
	}

	return false;
}

} // End of namespace QuickTimeModern
