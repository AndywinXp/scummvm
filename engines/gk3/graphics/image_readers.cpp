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
#include "gk3/graphics/image_reader.h"
#include "gk3/graphics/image_reader_proxy.h"
#include "gk3/graphics/mn16_reader.h"
#include "gk3/graphics/mn24_reader.h"
#include "gk3/graphics/png_reader.h"

namespace Gk3 {

ImageReader::ImageReader() : _width(0), _height(0), _bitsPerPixel(0), _formatId(0) {
}

ImageReader::~ImageReader() {
}

ImageReaderProxy::ImageReaderProxy(const byte *data, uint32 size, const char *name) : _reader(nullptr) {
	if (PngReader::isPng(data, size)) {
		_reader = new PngReader(data, size, name);
	} else if (Bmp24Reader::matches(data, size)) {
		_reader = new Bmp24Reader(data, size, name);
	} else if (Bmp8Reader::matches(data, size)) {
		_reader = new Bmp8Reader(data, size, name);
	} else if (size >= 4 && READ_LE_UINT32(data) == 0x4D6E3136) {
		_reader = new Mn16Reader(data + 4);
	} else if (size >= 4 && READ_LE_UINT32(data) == 0x4D6E3234) {
		_reader = new Mn24Reader(data + 4);
	} else {
		error("%s is not a recognized bitmap file type", name);
	}

	_width = _reader->getWidth();
	_height = _reader->getHeight();
	_bitsPerPixel = _reader->getBitsPerPixel();
	_formatId = _reader->getFormatId();
}

ImageReaderProxy::~ImageReaderProxy() {
	delete _reader;
}

const byte *ImageReaderProxy::readRow(byte *buffer) {
	return _reader->readRow(buffer);
}

Mn16Reader::Mn16Reader(const byte *data) {
	uint16 height = READ_LE_UINT16(data);

	_width = READ_LE_UINT16(data + 2);
	_row = data + 4;
	_height = height;
	_bitsPerPixel = 16;
	_formatId = 5;
	_stride = (2 * READ_LE_UINT16(data + 2) + 3) & ~3;
}

const byte *Mn16Reader::readRow(byte *buffer) {
	const byte *source = _row;

	for (int32 x = 0; x < _width; x++) {
		uint32 pixel = READ_LE_UINT16(source);

		source += 2;
		buffer[3 * x] = (byte)(pixel << 3);
		buffer[3 * x + 1] = (byte)((pixel >> 3) & 0xFC);
		buffer[3 * x + 2] = (byte)((pixel >> 8) & 0xF8);
	}

	_row += _stride;
	return buffer;
}

Mn24Reader::Mn24Reader(const byte *data) {
	uint16 height = READ_LE_UINT16(data);

	_width = READ_LE_UINT16(data + 2);
	_row = data + 4;
	_height = height;
	_bitsPerPixel = 24;
	_formatId = 4;
	_stride = (3 * (READ_LE_UINT16(data + 2) + 1)) & ~3;
}

const byte *Mn24Reader::readRow(byte *buffer) {
	const byte *result = _row;

	_row = result + _stride;
	return result;
}

} // End of namespace Gk3
