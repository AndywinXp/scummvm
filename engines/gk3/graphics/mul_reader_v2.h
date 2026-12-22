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

#ifndef GK3_GRAPHICS_MUL_READER_V2_H
#define GK3_GRAPHICS_MUL_READER_V2_H

#include "common/scummsys.h"

#include "gk3/graphics/mul_reader.h"

namespace Gk3 {

class MulReaderV2 : public MulReader {
public:
	MulReaderV2(const byte *data, uint32 size);

	void readImage(GSurface *surface, const char *name, int format, int flags) override;

private:
	const byte *_fileBase;
	const byte *_tableCursor;
	const byte *_tableLast;
	uint32 _fileSize;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_MUL_READER_V2_H
