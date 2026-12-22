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
#include "common/textconsole.h"

#include "gk3/graphics/mn16_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

Mn16Writer::Mn16Writer(int32 width, int32 height, bool writeMagic) : ImageWriter(width, height), _writeMagic(writeMagic), _rowBuffer(nullptr) {
}

Mn16Writer::~Mn16Writer() {
	delete[] _rowBuffer;
}

int32 Mn16Writer::getMaxFileSize() {
	return _height * ((2 * _width + 3) & ~3) + (_writeMagic ? 4 : 0) + 4;
}

bool Mn16Writer::open(SaveFileStream *stream) {
	byte buffer[4];

	if (_writeMagic) {
		WRITE_LE_UINT32(buffer, 1299067190);

		if (stream->write(buffer, 4, 1) != 1)
			return false;
	}

	WRITE_LE_UINT16(buffer, _height);
	WRITE_LE_UINT16(buffer + 2, _width);

	if (stream->write(buffer, 4, 1) != 1)
		return false;

	_rowBuffer = new uint16[_width];
	return true;
}

bool Mn16Writer::writeRow(SaveFileStream *stream, const void *row) {
	if (!_rowBuffer) {
		warning("Mn16Writer::writeRow(): the writer is not open");
		return false;
	}

	const byte *source = (const byte *)row;

	for (int32 x = 0; x < _width; x++) {
		_rowBuffer[x] = (uint16)((source[3 * x] >> 3) | ((source[3 * x + 1] & 0xFC) << 3) | ((source[3 * x + 2] & 0xF8) << 8));
	}

	return stream->write(_rowBuffer, 2, _width) == _width && stream->seek(((2 * _width + 3) & ~3) - 2 * _width, 1) == 0;
}

bool Mn16Writer::close(SaveFileStream *stream) {
	delete[] _rowBuffer;
	_rowBuffer = nullptr;
	return true;
}

} // End of namespace Gk3
