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

namespace Gk3 {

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

} // End of namespace Gk3
