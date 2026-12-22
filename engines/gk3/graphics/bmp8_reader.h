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

#ifndef GK3_GRAPHICS_BMP8_READER_H
#define GK3_GRAPHICS_BMP8_READER_H

#include "common/scummsys.h"

#include "gk3/graphics/image_reader.h"

namespace Gk3 {

class Bmp8Reader : public ImageReader {
public:
	Bmp8Reader(const byte *data, uint32 size, const char *name);

	static bool matches(const byte *data, uint32 size);

	const byte *readRow(byte *buffer) override;
	const byte *readRowRaw(byte *buffer);
	void getPalette(uint32 *colors) const;

	int32 getPaletteCount() const { return _paletteCount; }

private:
	uint32 _palette[256];
	int32 _paletteCount;
	const byte *_row;
	int32 _stride;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_BMP8_READER_H
