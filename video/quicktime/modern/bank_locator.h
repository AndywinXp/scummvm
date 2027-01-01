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

#ifndef VIDEO_QUICKTIME_MODERN_BANK_LOCATOR_H
#define VIDEO_QUICKTIME_MODERN_BANK_LOCATOR_H

#include "common/path.h"
#include "common/ptr.h"
#include "common/str.h"
#include "common/stream.h"

#include "video/quicktime/types.h"

namespace QuickTimeModern {

/** The kind of file that an instrument bank is. */
enum BankKind {
	kBankNone,
	kBankSsai,   // QuickTime 3.0 and 4.1.2: the instruments are in the resource fork of the file.
	kBankDls     // QuickTime 5.0.2: a DLS collection that follows the program image of the file.
};

/**
 * The kind of bank that the software synthesizer of a release plays, none for
 * the releases that have no synthesizer.
 */
BankKind bankKindForRelease(QuickTime::Version version);

/**
 * Tell which kind of bank a file is from its first bytes: a few hundred at most, never the
 * instruments.
 *
 * A DLS collection is a file that starts with a RIFF chunk of that type or a program file whose
 * image is followed by one; a file of the older kind is a program file with the resource fork of
 * the Macintosh appended. This is no proof that the file can be read: the reader of the kind says
 * that.
 *
 * @param stream  The file; its position is moved.
 */
BankKind detectBankKind(Common::SeekableReadStream &stream);

/**
 * The files that the search looks in: the host's, or the files of a test.
 */
class BankFileSystem {
public:
	virtual ~BankFileSystem() {}

	/** @return a stream that the caller owns, 0 when there is no such file */
	virtual Common::SeekableReadStream *openFile(const Common::Path &path) = 0;

	virtual bool isFolder(const Common::Path &path) = 0;

	/** Open a file by its name in the search set of the host. */
	virtual Common::SeekableReadStream *openFromSearchSet(const Common::Path &name) = 0;
};

/** The file system of the host and its search set. */
class HostBankFileSystem : public BankFileSystem {
public:
	Common::SeekableReadStream *openFile(const Common::Path &path) override;
	bool isFolder(const Common::Path &path) override;
	Common::SeekableReadStream *openFromSearchSet(const Common::Path &name) override;
};

/**
 * Where to look for the bank, in this order: the path that the user configured
 * (a file, or a folder that holds the file), the search set of the host, the folder
 * of the movie and the one above it.
 */
struct BankSearch {
	Common::Path configured;
	Common::Path moviePath;      // The movie, or its folder.
	BankFileSystem *files;       // 0: the host's.

	BankSearch() : files(nullptr) {}
};

struct BankLocation {
	BankKind kind;
	Common::String origin;       // Where it was found, for the messages.
	Common::ScopedPtr<Common::SeekableReadStream> stream;

	BankLocation() : kind(kBankNone) {}
};

/**
 * Find the bank of a release.
 *
 * A file of the other kind is passed over: a bank of QuickTime 3.0 and 4.1.2 is
 * never given to the synthesizer of 5.0.2 and the other way round.
 *
 * @return true when a bank of the kind of the release was found; found has it
 */
bool locateBank(const BankSearch &search, QuickTime::Version version, BankLocation &found);

} // End of namespace QuickTimeModern

#endif
