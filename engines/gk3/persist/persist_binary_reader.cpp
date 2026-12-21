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

#include "common/textconsole.h"

#include "gk3/persist/persist_binary_reader.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

PersistBinaryReader::PersistBinaryReader(PersistLoadDb *owner, GStream *stream) : PersistReader(owner, false, stream) {
}

PersistBinaryReader::~PersistBinaryReader() {
}

bool PersistBinaryReader::persistString(const char *name, Common::String *value, bool multiLine) {
	if (getStreamError() != -1)
		return false;

	int32 length;

	if (_stream->read(&length, 4, 1) != 1) {
		setStreamError(kPersistReadError);
		return false;
	}

	if (length < 0) {
		warning("PersistBinaryReader::persistString(): negative string length %d for key '%s'", length, name);
		setStreamError(kPersistReadError);
		return false;
	}

	char *buffer = new char[length + 1];

	if (_stream->read(buffer, length + 1, 1) != 1) {
		delete[] buffer;
		setStreamError(kPersistReadError);
		return false;
	}

	*value = Common::String(buffer, length);
	delete[] buffer;
	return true;
}

bool PersistBinaryReader::persistCString(const char *name, char **value, bool multiLine) {
	if (getStreamError() != -1)
		return false;

	int32 length;

	if (_stream->read(&length, 4, 1) != 1) {
		setStreamError(kPersistReadError);
		return false;
	}

	if (length < 0) {
		warning("PersistBinaryReader::persistCString(): negative string length %d for key '%s'", length, name);
		setStreamError(kPersistReadError);
		return false;
	}

	delete[] *value;
	*value = new char[length + 1];

	if (_stream->read(*value, length + 1, 1) != 1) {
		(*value)[0] = '\0';
		setStreamError(kPersistReadError);
		return false;
	}

	return true;
}

bool PersistBinaryReader::persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) {
	if (getStreamError() != -1)
		return false;

	int32 length;

	if (_stream->read(&length, 4, 1) != 1) {
		setStreamError(kPersistReadError);
		return false;
	}

	if (length > size - 1)
		length = size - 1;

	if (length < 0) {
		warning("PersistBinaryReader::persistCharBuffer(): negative string length %d for key '%s'", length, name);
		setStreamError(kPersistReadError);
		return false;
	}

	if (_stream->read(buffer, length + 1, 1) != 1) {
		setStreamError(kPersistReadError);
		return false;
	}

	return true;
}

bool PersistBinaryReader::persistBinary(const char *name, void *data, int32 size) {
	if (getStreamError() != -1)
		return false;

	if (_stream->read(data, size, 1) != 1) {
		setStreamError(kPersistReadError);
		return false;
	}

	return true;
}

} // End of namespace Gk3
