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
#include "gk3/resources/g_stream.h"
#include "gk3/resources/memory_span.h"

namespace Gk3 {

GStream::~GStream() {
}

int GStream::rewind() {
	return seek(0, 0);
}

int32 GStream::getRemaining() {
	int32 position = getPosition();
	return getSize() - position;
}

GMemoryStream::GMemoryStream(const char *data, int32 size) : _data(data), _size(size), _position(0) {
}

GMemoryStream::~GMemoryStream() {
}

int32 GMemoryStream::getSize() {
	return _size;
}

int32 GMemoryStream::getPosition() {
	return _position;
}

int GMemoryStream::rewind() {
	_position = 0;
	return 0;
}

int32 GMemoryStream::read(void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0 || _position + length > _size)
		return -1;

	memcpy(buffer, &_data[_position], length);
	_position += length;
	return count;
}

int32 GMemoryStream::readLine(char *buffer, int32 maxCount) {
	MemorySpan span(&_data[_position], _size - _position);
	int32 length = span.readLine(buffer, maxCount);
	_position += length;
	return length;
}

int GMemoryStream::seek(int32 offset, int whence) {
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

GFileStream::GFileStream(int fileHandle) : _fileHandle(fileHandle) {
}

int32 GFileStream::read(void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->read(_fileHandle, buffer, size, count);
}

int32 GFileStream::readLine(char *buffer, int32 maxCount) {
	return g_engine->getFileMgr()->readLine(_fileHandle, buffer, maxCount);
}

int GFileStream::seek(int32 offset, int whence) {
	return g_engine->getFileMgr()->seek(_fileHandle, offset, whence);
}

int32 GFileStream::getSize() {
	return g_engine->getFileMgr()->getFileSize(_fileHandle);
}

int32 GFileStream::getPosition() {
	return g_engine->getFileMgr()->tell(_fileHandle);
}

} // End of namespace Gk3
