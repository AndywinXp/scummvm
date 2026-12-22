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

#ifndef GK3_GRAPHICS_PNG_WRITER_H
#define GK3_GRAPHICS_PNG_WRITER_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/graphics/image_writer.h"

namespace Gk3 {

class PngWriter : public ImageWriter {
public:
	PngWriter(int32 width, int32 height, int bitsPerPixel);

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

private:
	int _bitsPerPixel;
	int32 _rowsWritten;
	Common::Array<byte> _pixels;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_PNG_WRITER_H
