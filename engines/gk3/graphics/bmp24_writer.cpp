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

#include "gk3/graphics/bmp24_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

Bmp24Writer::Bmp24Writer(int32 width, int32 height) : ImageWriter(width, height), _endPosition(0) {
}

uint32 Bmp24Writer::getRowStride() const {
	return (3 * _width + 3) & ~3;
}

int32 Bmp24Writer::getMaxFileSize() {
	return _height * ((3 * _width + 3) & ~3) + 54;
}

bool Bmp24Writer::open(SaveFileStream *stream) {
	byte fileHeader[14];
	byte infoHeader[40];
	uint32 imageSize = _height * ((3 * _width + 3) & ~3);

	memset(fileHeader, 0, sizeof(fileHeader));
	memset(infoHeader, 0, sizeof(infoHeader));

	WRITE_LE_UINT16(fileHeader, 19778);
	WRITE_LE_UINT32(fileHeader + 2, imageSize + 54);
	WRITE_LE_UINT32(fileHeader + 10, 54);

	WRITE_LE_UINT32(infoHeader, 40);
	WRITE_LE_UINT32(infoHeader + 4, _width);
	WRITE_LE_UINT32(infoHeader + 8, _height);
	WRITE_LE_UINT32(infoHeader + 12, 1572865);
	WRITE_LE_UINT32(infoHeader + 20, imageSize);

	if (stream->write(fileHeader, 14, 1) != 1)
		return false;

	if (stream->write(infoHeader, 40, 1) != 1)
		return false;

	if (stream->seek(imageSize, 1))
		return false;

	_endPosition = stream->getPosition();
	return true;
}

bool Bmp24Writer::writeRow(SaveFileStream *stream, const void *row) {
	if (stream->seek(-(int32)getRowStride(), 1))
		return false;

	return stream->write(row, 3, _width) == _width && stream->seek(-3 * _width, 1) == 0;
}

bool Bmp24Writer::close(SaveFileStream *stream) {
	return stream->seek(_endPosition, 0) == 0;
}

} // End of namespace Gk3
