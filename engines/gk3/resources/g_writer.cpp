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

#include "gk3/gk3.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_writer.h"

namespace Gk3 {

GWriter::~GWriter() {
}

GStringWriter::GStringWriter(Common::String *target) : _target(target) {
}

int32 GStringWriter::write(const void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0) {
		warning("GStringWriter::write(): invalid size");
		return count;
	}

	if (length == 0)
		return count;

	*_target += Common::String((const char *)buffer, length);
	return count;
}

GFileWriter::GFileWriter(int fileHandle) : _fileHandle(fileHandle) {
}

int32 GFileWriter::write(const void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->write(_fileHandle, buffer, size, count);
}

} // End of namespace Gk3
