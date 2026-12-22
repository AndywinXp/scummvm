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

#include "common/textconsole.h"

#include "gk3/graphics/bmp24_writer.h"
#include "gk3/graphics/image_writer_proxy.h"
#include "gk3/graphics/mn16_writer.h"
#include "gk3/graphics/mn24_writer.h"
#include "gk3/graphics/png_writer.h"

namespace Gk3 {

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

} // End of namespace Gk3
