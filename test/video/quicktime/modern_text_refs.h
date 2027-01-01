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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TEXT_REFS_H
#define TEST_VIDEO_QUICKTIME_MODERN_TEXT_REFS_H

// The tables of what the original QuickTime engine answered for the text movies: tab separated
// files in the folder that QUICKTIME_TEXT_REFS names (the states and the scrolls, and the pictures
// of the movies). A test that needs one passes at once when the variable is not set or the file is
// not there.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/array.h"
#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimeModernTextRefs {

/** The folder of the tables, empty when the variable is not set. */
inline Common::String folder() {
	const char *text = getenv("QUICKTIME_TEXT_REFS");
	return text && *text ? Common::String(text) : Common::String();
}

/**
 * The folder of the movies of the corpus, empty when the variable is not set.
 */
inline Common::String corpusFolder() {
	const char *text = getenv("QUICKTIME_TEST_MOVIES");
	return text && *text ? Common::String(text) : Common::String();
}

/** The whole of a file; false when it cannot be read. */
inline bool readFile(const Common::String &path, Common::Array<byte> &bytes) {
	Common::FSNode node{Common::Path(path)};
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	const int64 size = stream->size();
	bytes.resize((uint32)size);
	const uint32 got = size ? stream->read(bytes.data(), (uint32)size) : 0;
	delete stream;
	return got == (uint32)size;
}

/**
 * Installs the null system for the life of the object, when the tables are to
 * be read (the file system needs one).
 */
class System {
public:
	System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!folder().empty()) {
			Common::install_null_g_system();
			_installed = true;
		}
#endif
	}

	~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_installed)
			Common::uninstall_null_g_system();
#endif
	}

private:
	bool _installed;
};

/**
 * The rows of a table: the fields of each as numbers where they are numbers.
 * Lines that start with # are skipped.
 */
class Rows {
public:
	/** Read a table of the folder; false when it is not there. */
	bool open(const char *name) {
		const Common::String where = folder();
		if (where.empty())
			return false;

		Common::Array<byte> bytes;
		if (!readFile(where + "/" + name, bytes))
			return false;

		uint start = 0;
		while (start < bytes.size()) {
			uint end = start;
			while (end < bytes.size() && bytes[end] != '\n')
				end++;

			if (end > start && bytes[start] != '#') {
				Common::Array<Common::String> fields;
				uint field = start;
				for (uint i = start; i <= end; i++) {
					if (i == end || bytes[i] == '\t') {
						fields.push_back(Common::String((const char *)&bytes[field], i - field));
						field = i + 1;
					}
				}

				_rows.push_back(fields);
			}

			start = end + 1;
		}

		return !_rows.empty();
	}

	uint count() const { return _rows.size(); }
	const Common::String &text(uint row, uint field) const { return _rows[row][field]; }
	int32 number(uint row, uint field) const { return (int32)strtol(_rows[row][field].c_str(), nullptr, 10); }

private:
	Common::Array<Common::Array<Common::String> > _rows;
};

} // End of namespace QuickTimeModernTextRefs

#endif
