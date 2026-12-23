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
#include "gk3/graphics/bmp8_reader.h"
#include "gk3/graphics/g_surface.h"
#include "gk3/graphics/mn16_reader.h"
#include "gk3/graphics/mn24_reader.h"
#include "gk3/graphics/mul_reader_v1.h"
#include "gk3/graphics/mul_reader_v2.h"
#include "gk3/graphics/png_reader.h"

namespace Gk3 {

MulReaderV1::MulReaderV1(const byte *data, uint32 size) {
	_imageCount = READ_LE_INT32(data + 4);
	_cursor = data + 8;
	_end = data + size + 8;
}

void MulReaderV1::readImage(GSurface *surface, const char *name, int format, int flags) {
	{
		Bmp24Reader reader(_cursor, _end - _cursor, name);

		surface->loadFromReader(&reader, name, format, flags, 2);
	}

	_cursor += READ_LE_UINT32(_cursor + 10) + READ_LE_INT32(_cursor + 22) * ((3 * (READ_LE_INT32(_cursor + 18) + 1)) & ~3);
}

MulReaderV2::MulReaderV2(const byte *data, uint32 size) {
	int32 count = READ_LE_INT32(data + 4);

	_fileBase = data;
	_fileSize = size;
	_imageCount = count;
	_tableCursor = data + 12;
	_tableLast = data + 4 * (count + 2);
}

void MulReaderV2::readImage(GSurface *surface, const char *name, int format, int flags) {
	uint32 offset = READ_LE_UINT32(_tableCursor);
	uint32 end = _tableCursor == _tableLast ? _fileSize : READ_LE_UINT32(_tableCursor + 4);

	if (offset > _fileSize || end < offset || end > _fileSize) {
		warning("MulReaderV2::readImage(): image table entry %u..%u is outside the %u byte file", offset, end, _fileSize);
		_tableCursor += 4;
		return;
	}

	const byte *data = _fileBase + offset;
	uint32 size = end - offset;

	switch (READ_LE_UINT32(_fileBase + 8)) {
	case 1: {
		PngReader reader(data, size, name);

		surface->loadFromReader(&reader, name, format, flags, 2);
		break;
	}
	case 2: {
		Bmp24Reader reader(data, size, name);

		surface->loadFromReader(&reader, name, format, flags, 2);
		break;
	}
	case 3: {
		Bmp8Reader reader(data, size, name);

		surface->loadFromReader(&reader, name, format, flags, 2);
		break;
	}
	case 4: {
		Mn24Reader reader(data);

		surface->loadFromReader(&reader, name, format, flags, 2);
		break;
	}
	case 5: {
		Mn16Reader reader(data);

		surface->loadFromReader(&reader, name, format, flags, 2);
		break;
	}
	default:
		break;
	}

	_tableCursor += 4;
}

} // End of namespace Gk3
