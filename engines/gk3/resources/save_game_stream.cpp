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

#include "common/savefile.h"
#include "common/system.h"

#include "gk3/resources/save_game_stream.h"

namespace Gk3 {

SaveGameStream::SaveGameStream() : _buffer(DisposeAfterUse::YES) {
}

SaveGameStream::~SaveGameStream() {
}

int32 SaveGameStream::write(const void *buffer, int32 size, int32 count) {
	int32 length = size * count;

	if (length < 0)
		return -1;

	if (length > 0 && _buffer.write(buffer, length) != (uint32)length)
		return -1;

	return count;
}

int SaveGameStream::seek(int32 offset, int whence) {
	int64 target;

	if (whence == 0) {
		target = offset;
	} else if (whence == 1) {
		target = _buffer.pos() + offset;
	} else if (whence == 2) {
		target = _buffer.size() + offset;
	} else {
		return -1;
	}

	if (target < 0 || target > _buffer.size())
		return -1;

	_buffer.seek(target, SEEK_SET);

	return 0;
}

int32 SaveGameStream::getPosition() {
	return _buffer.pos();
}

bool SaveGameStream::commit(const Common::String &fileName) {
	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(fileName, false);

	if (!file)
		return false;

	uint32 size = _buffer.size();
	bool result = size == 0 || file->write(_buffer.getData(), size) == size;

	file->finalize();
	result = result && !file->err();
	delete file;

	return result;
}

} // End of namespace Gk3
