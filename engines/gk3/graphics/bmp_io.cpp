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

#include "gk3/graphics/bmp24_reader.h"
#include "gk3/graphics/bmp24_writer.h"
#include "gk3/graphics/bmp8_reader.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

Bmp8Reader::Bmp8Reader(const byte *data, uint32 size, const char *name) {
	if (size < 54 || READ_LE_UINT32(data + 14) != 40 || READ_LE_UINT16(data + 26) != 1 || READ_LE_UINT32(data + 30) != 0 || READ_LE_UINT16(data + 28) != 8)
		error("%s is not a valid 8-bit BMP file", name);

	_width = READ_LE_INT32(data + 18);
	_height = READ_LE_INT32(data + 22);
	_bitsPerPixel = READ_LE_UINT16(data + 28);
	_formatId = 3;
	_paletteCount = READ_LE_INT32(data + 46);

	if (!_paletteCount)
		_paletteCount = 256;

	if (_paletteCount < 0 || _paletteCount > 256 || (uint32)(54 + 4 * _paletteCount) > size) {
		warning("Bmp8Reader::Bmp8Reader(): %s has %d palette entries in %u bytes", name, _paletteCount, size);
		_paletteCount = 256;
	}

	memset(_palette, 0, sizeof(_palette));

	for (int32 i = 0; i < _paletteCount && (uint32)(58 + 4 * i) <= size; i++)
		_palette[i] = READ_LE_UINT32(data + 54 + 4 * i);

	_stride = (READ_LE_INT32(data + 18) + 3) & ~3;
	_row = data + READ_LE_UINT32(data + 10) + _stride * (READ_LE_INT32(data + 22) - 1);
}

bool Bmp8Reader::matches(const byte *data, uint32 size) {
	if (size < 14 || READ_LE_UINT16(data) != 19778)
		return false;

	if (size < 30) {
		warning("Bmp8Reader::matches(): data of %u bytes is too short for a BMP header", size);
		return false;
	}

	return READ_LE_UINT16(data + 28) == 8;
}

const byte *Bmp8Reader::readRow(byte *buffer) {
	const byte *source = _row;

	for (int32 x = 0; x < _width; x++) {
		uint32 color = _palette[source[x]];

		buffer[3 * x] = (byte)color;
		buffer[3 * x + 1] = (byte)(color >> 8);
		buffer[3 * x + 2] = (byte)(color >> 16);
	}

	_row -= _stride;
	return buffer;
}

const byte *Bmp8Reader::readRowRaw(byte *buffer) {
	const byte *result = _row;

	_row = result - _stride;
	return result;
}

void Bmp8Reader::getPalette(uint32 *colors) const {
	for (int32 i = 0; i < _paletteCount; i++) {
		uint32 color = _palette[i];

		colors[i] = ((color >> 16) & 0xFF) | (color & 0xFF00) | ((color & 0xFF) << 16);
	}
}

Bmp24Reader::Bmp24Reader(const byte *data, uint32 size, const char *name) {
	if (size < 54 || READ_LE_UINT32(data + 14) != 40 || READ_LE_UINT16(data + 26) != 1 || READ_LE_UINT32(data + 30) != 0 || READ_LE_UINT16(data + 28) != 24)
		error("%s is not a valid 24-bit BMP file", name);

	_width = READ_LE_INT32(data + 18);
	_height = READ_LE_INT32(data + 22);
	_bitsPerPixel = READ_LE_UINT16(data + 28);
	_formatId = 2;
	_stride = (3 * (READ_LE_INT32(data + 18) + 1)) & ~3;
	_row = data + READ_LE_UINT32(data + 10) + _stride * (READ_LE_INT32(data + 22) - 1);
}

bool Bmp24Reader::matches(const byte *data, uint32 size) {
	if (size < 14 || READ_LE_UINT16(data) != 19778)
		return false;

	if (size < 30) {
		warning("Bmp24Reader::matches(): data of %u bytes is too short for a BMP header", size);
		return false;
	}

	return READ_LE_UINT16(data + 28) == 24;
}

const byte *Bmp24Reader::readRow(byte *buffer) {
	const byte *result = _row;

	_row = result - _stride;
	return result;
}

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
