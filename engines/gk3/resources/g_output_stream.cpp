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

#include "gk3/gk3.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

GOutputStream::~GOutputStream() {
}

int GOutputStream::rewind() {
	return seek(0, 0);
}

SaveMemoryStream::SaveMemoryStream(byte *buffer, int32 size) : _buffer(buffer), _size(size), _position(0) {
}

int32 SaveMemoryStream::getPosition() {
	return _position;
}

int SaveMemoryStream::rewind() {
	_position = 0;
	return 0;
}

int32 SaveMemoryStream::write(const void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0 || _position + length > _size)
		return -1;

	memcpy(&_buffer[_position], buffer, length);
	_position += length;
	return count;
}

int SaveMemoryStream::seek(int32 offset, int whence) {
	int32 target;

	if (whence == 0) {
		target = offset;
	} else if (whence == 1) {
		target = _position + offset;
	} else if (whence == 2) {
		target = _size - offset;
	} else {
		return -1;
	}

	if (target >= 0 && target <= _size) {
		_position = target;
		return 0;
	}

	return -1;
}

SaveFileStream::SaveFileStream(int fileHandle) : _fileHandle(fileHandle) {
}

SaveFileStream::~SaveFileStream() {
}

int32 SaveFileStream::write(const void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->write(_fileHandle, buffer, size, count);
}

int SaveFileStream::seek(int32 offset, int whence) {
	return g_engine->getFileMgr()->seek(_fileHandle, offset, whence);
}

int32 SaveFileStream::getPosition() {
	return g_engine->getFileMgr()->tell(_fileHandle);
}

} // End of namespace Gk3
