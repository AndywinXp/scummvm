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

#include "common/memstream.h"
#include "common/textconsole.h"
#include "graphics/surface.h"
#include "image/png.h"

#include "gk3/graphics/png_writer.h"
#include "gk3/resources/g_output_stream.h"

namespace Gk3 {

PngWriter::PngWriter(int32 width, int32 height, int bitsPerPixel) : ImageWriter(width, height), _bitsPerPixel(bitsPerPixel), _rowsWritten(0) {
	_pixels.resize(3 * width * height);
}

int32 PngWriter::getMaxFileSize() {
	int32 size = 3 * _width * _height + 184;
	return size + size / 2;
}

bool PngWriter::open(SaveFileStream *stream) {
	return true;
}

bool PngWriter::writeRow(SaveFileStream *stream, const void *row) {
	if (_rowsWritten >= _height) {
		warning("PngWriter::writeRow(): row %d is past the end of the image", _rowsWritten);
		return false;
	}

	const byte *source = (const byte *)row;
	byte *destination = &_pixels[3 * _width * _rowsWritten];

	for (int32 x = 0; x < _width; x++) {
		byte blue = source[3 * x];
		byte green = source[3 * x + 1];
		byte red = source[3 * x + 2];

		if (_bitsPerPixel == 16) {
			blue &= 0xF8;
			green &= 0xFC;
			red &= 0xF8;
		}

		destination[3 * x] = red;
		destination[3 * x + 1] = green;
		destination[3 * x + 2] = blue;
	}

	_rowsWritten++;
	return true;
}

bool PngWriter::close(SaveFileStream *stream) {
	Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
	Graphics::Surface surface;

	surface.init(_width, _height, 3 * _width, &_pixels[0], Graphics::PixelFormat::createFormatRGB24());

	if (!Image::writePNG(out, surface))
		return false;

	stream->write(out.getData(), 1, out.size());
	return true;
}

} // End of namespace Gk3
