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

#include "gk3/persist/persist_binary_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

PersistBinaryWriter::PersistBinaryWriter(PersistSaveDb *owner, GOutputStream *stream) : PersistWriter(owner, false, stream) {
}

PersistBinaryWriter::~PersistBinaryWriter() {
}

bool PersistBinaryWriter::persistString(const char *name, Common::String *value, bool multiLine) {
	writeString(value->c_str());
	return true;
}

bool PersistBinaryWriter::persistCString(const char *name, char **value, bool multiLine) {
	if (*value == nullptr) {
		warning("PersistBinaryWriter::persistCString(): null string for key '%s'", name);
		writeString("");
		return true;
	}

	writeString(*value);
	return true;
}

bool PersistBinaryWriter::persistCharBuffer(const char *name, char *buffer, int32 size, bool multiLine) {
	writeString(buffer);
	return true;
}

bool PersistBinaryWriter::persistBinary(const char *name, void *data, int32 size) {
	if (getStreamError() != -1)
		return true;

	if (_stream->write(data, size, 1) != 1)
		setStreamError(kPersistWriteError);

	return true;
}

bool PersistBinaryWriter::writeString(const char *text) {
	if (getStreamError() != -1)
		return false;

	int32 length = (int32)strlen(text);

	if (_stream->write(&length, 4, 1) != 1) {
		setStreamError(kPersistWriteError);
		return false;
	}

	if (_stream->write(text, length + 1, 1) != 1) {
		setStreamError(kPersistWriteError);
		return false;
	}

	return true;
}

} // End of namespace Gk3
