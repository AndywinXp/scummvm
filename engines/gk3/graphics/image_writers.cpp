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

#include "gk3/graphics/bmp24_writer.h"
#include "gk3/graphics/image_writer.h"
#include "gk3/graphics/image_writer_proxy.h"
#include "gk3/graphics/mn16_writer.h"
#include "gk3/graphics/mn24_writer.h"
#include "gk3/graphics/png_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

ImageWriter::ImageWriter(int32 width, int32 height) : _width(width), _height(height) {
}

ImageWriter::~ImageWriter() {
}

ImageWriterProxy::ImageWriterProxy(int32 width, int32 height, int format, bool writeMagic) : ImageWriter(width, height), _writer(nullptr) {
	switch (format) {
	case 1:
		_writer = new PngWriter(width, height, 24);
		break;
	case 2:
		_writer = new Bmp24Writer(width, height);
		break;
	case 4:
		_writer = new Mn24Writer(width, height, writeMagic);
		break;
	case 5:
		_writer = new Mn16Writer(width, height, writeMagic);
		break;
	default:
		break;
	}
}

ImageWriterProxy::~ImageWriterProxy() {
	delete _writer;
}

int32 ImageWriterProxy::getMaxFileSize() {
	if (!_writer) {
		warning("ImageWriterProxy::getMaxFileSize(): no writer for this format");
		return 0;
	}

	return _writer->getMaxFileSize();
}

bool ImageWriterProxy::open(SaveFileStream *stream) {
	if (!_writer) {
		warning("ImageWriterProxy::open(): no writer for this format");
		return false;
	}

	return _writer->open(stream);
}

bool ImageWriterProxy::writeRow(SaveFileStream *stream, const void *row) {
	if (!_writer) {
		warning("ImageWriterProxy::writeRow(): no writer for this format");
		return false;
	}

	return _writer->writeRow(stream, row);
}

bool ImageWriterProxy::close(SaveFileStream *stream) {
	if (!_writer) {
		warning("ImageWriterProxy::close(): no writer for this format");
		return false;
	}

	return _writer->close(stream);
}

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
