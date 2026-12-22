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

#include "common/endian.h"

#include "gk3/graphics/mn24_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

Mn24Writer::Mn24Writer(int32 width, int32 height, bool writeMagic) : ImageWriter(width, height), _writeMagic(writeMagic) {
}

int32 Mn24Writer::getMaxFileSize() {
	return _height * ((3 * _width + 3) & ~3) + (_writeMagic ? 4 : 0) + 4;
}

bool Mn24Writer::open(SaveFileStream *stream) {
	byte buffer[4];

	if (_writeMagic) {
		WRITE_LE_UINT32(buffer, 1299067444);

		if (stream->write(buffer, 4, 1) != 1)
			return false;
	}

	WRITE_LE_UINT16(buffer, _height);
	WRITE_LE_UINT16(buffer + 2, _width);
	return stream->write(buffer, 4, 1) == 1;
}

bool Mn24Writer::writeRow(SaveFileStream *stream, const void *row) {
	return stream->write(row, 3, _width) == _width && stream->seek(((3 * _width + 3) & ~3) - 3 * _width, 1) == 0;
}

bool Mn24Writer::close(SaveFileStream *stream) {
	return true;
}

} // End of namespace Gk3
