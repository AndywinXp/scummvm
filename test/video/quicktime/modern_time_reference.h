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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TIME_REFERENCE_H
#define TEST_VIDEO_QUICKTIME_MODERN_TIME_REFERENCE_H

// The reference files of the time, clock and edit code of the modern engine: tab separated tables
// of what the functions of the original answered, in the folder that QUICKTIME_MTIME_REFS names. A
// test that needs one passes at once when the variable is not set or the file is not there.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/array.h"
#include "common/fs.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

namespace QuickTimeModernTimeReference {

inline bool available() {
	const char *folder = getenv("QUICKTIME_MTIME_REFS");
	return folder && *folder;
}

// How many differences a failing test writes in its message: 4, or what QUICKTIME_MTIME_SHOW says
inline uint showLimit() {
	const char *text = getenv("QUICKTIME_MTIME_SHOW");
	return text && *text ? (uint)atoi(text) : 4;
}

// The name of the one scenario to play, when QUICKTIME_MTIME_ONLY says so, else empty: every
// operation of it is then written in the message
inline Common::String onlyScenario() {
	const char *text = getenv("QUICKTIME_MTIME_ONLY");
	return text && *text ? Common::String(text) : Common::String();
}

// The release to play when QUICKTIME_MTIME_RELEASE names one (300, 412, 502), else 0 for all of
// them
inline int onlyRelease() {
	const char *text = getenv("QUICKTIME_MTIME_RELEASE");
	return text && *text ? atoi(text) : 0;
}

// Installs the null system for the life of the object, when the reference files are to be read (the
// file system needs one)
class System {
public:
	System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (available()) {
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

// The rows of a reference file, read one at a time. Blank lines and lines that start with # are
// skipped.
class Table {
public:
	Table() : _position(0) {}

	// Reads the file `name` of the reference folder; false when the folder is not set or the file
	// cannot be read
	bool open(const char *name) {
		if (!available())
			return false;

		Common::FSNode node(Common::Path(Common::String(getenv("QUICKTIME_MTIME_REFS"))).appendComponent(name));
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		int64 size = stream->size();
		_bytes.resize((uint32)size + 1);
		uint32 got = size ? stream->read(_bytes.data(), (uint32)size) : 0;
		_bytes[(uint32)size] = '\n';
		delete stream;
		_position = 0;
		return got == (uint32)size;
	}

	// Moves to the next row; false at the end of the file
	bool next() {
		while (_position < _bytes.size()) {
			uint start = _position;
			while (_position < _bytes.size() && _bytes[_position] != '\n')
				_position++;

			uint end = _position;
			_position++;
			if (end == start || _bytes[start] == '#')
				continue;

			_fields.clear();
			uint fieldStart = start;
			for (uint i = start; i <= end; i++) {
				if (i == end || _bytes[i] == '\t') {
					_fields.push_back(Field(fieldStart, i));
					fieldStart = i + 1;
				}
			}

			return true;
		}

		return false;
	}

	uint fieldCount() const { return _fields.size(); }

	Common::String text(uint index) const {
		if (index >= _fields.size())
			return Common::String();

		return Common::String((const char *)_bytes.data() + _fields[index].start, _fields[index].end - _fields[index].start);
	}

	bool is(uint index, const char *word) const { return text(index) == word; }

	// A number of the row, signed or unsigned, in 64 bits
	int64 number(uint index) const {
		if (index >= _fields.size())
			return 0;

		const char *p = (const char *)_bytes.data() + _fields[index].start;
		const char *end = (const char *)_bytes.data() + _fields[index].end;
		bool negative = false;
		if (p < end && *p == '-') {
			negative = true;
			p++;
		}

		uint64 value = 0;
		for (; p < end && *p >= '0' && *p <= '9'; p++)
			value = value * 10 + (uint64)(*p - '0');

		return negative ? (int64)((uint64)0 - value) : (int64)value;
	}

	int32 number32(uint index) const { return (int32)(uint32)number(index); }

private:
	struct Field {
		uint start;
		uint end;
		Field() : start(0), end(0) {}
		Field(uint s, uint e) : start(s), end(e) {}
	};

	Common::Array<byte> _bytes;
	Common::Array<Field> _fields;
	uint _position;
};

// A reference file read line by line, for the ones that are scripts and not tables
class Lines {
public:
	// Reads the file `name` of the reference folder; false when the folder is not set or the file
	// cannot be read
	bool open(const char *name) {
		_lines.clear();
		if (!available())
			return false;

		Common::FSNode node(Common::Path(Common::String(getenv("QUICKTIME_MTIME_REFS"))).appendComponent(name));
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		const int64 size = stream->size();
		Common::Array<byte> bytes;
		bytes.resize((uint32)size);
		const uint32 got = size ? stream->read(bytes.data(), (uint32)size) : 0;
		delete stream;
		if (got != (uint32)size)
			return false;

		uint start = 0;
		for (uint i = 0; i <= bytes.size(); i++) {
			if (i == bytes.size() || bytes[i] == '\n') {
				uint end = i;
				if (end > start && bytes[end - 1] == '\r')
					end--;

				if (i < bytes.size() || end > start)
					_lines.push_back(Common::String((const char *)bytes.data() + start, end - start));

				start = i + 1;
			}
		}

		return true;
	}

	uint count() const { return _lines.size(); }
	const Common::String &line(uint index) const { return _lines[index]; }

private:
	Common::Array<Common::String> _lines;
};

} // End of namespace QuickTimeModernTimeReference

#endif
