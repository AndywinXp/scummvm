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

#include "gk3/graphics/png_reader.h"

namespace Gk3 {

PngReader::PngReader(const byte *data, uint32 size, const char *name) : _decoder(new Image::PNGDecoder()), _nextRow(0) {
	Common::MemoryReadStream stream(data, size);

	if (!_decoder->loadStream(stream))
		error("Error occurred while processing PNG '%s' (error is 'invalid format')", name);

	const Graphics::Surface *surface = _decoder->getSurface();

	if (!surface || surface->format.bytesPerPixel != 3)
		error("Error occurred while processing PNG '%s' (error is 'invalid format')", name);

	_width = surface->w;
	_height = surface->h;
	_bitsPerPixel = 24;
	_formatId = 1;
}

PngReader::~PngReader() {
	delete _decoder;
}

bool PngReader::isPng(const byte *data, uint32 size) {
	static const byte signature[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };
	return size >= 8 && memcmp(data, signature, 8) == 0;
}

const byte *PngReader::readRow(byte *buffer) {
	const Graphics::Surface *surface = _decoder->getSurface();

	if (_nextRow >= _height) {
		warning("PngReader::readRow(): row %d is past the end of the image", _nextRow);
		return buffer;
	}

	const byte *row = (const byte *)surface->getBasePtr(0, _nextRow);

	for (int32 x = 0; x < _width; x++) {
		buffer[3 * x] = row[3 * x + 2];
		buffer[3 * x + 1] = row[3 * x + 1];
		buffer[3 * x + 2] = row[3 * x];
	}

	_nextRow++;
	return buffer;
}

} // End of namespace Gk3
