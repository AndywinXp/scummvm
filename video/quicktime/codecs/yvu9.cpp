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

#include "video/quicktime/codecs/yvu9.h"

#include "video/quicktime/codecs/indeo3_tables.h"
#include "video/quicktime/codecs/qt_codecs.h"

namespace QuickTime {

IndeoDecoder::Result Yvu9Decoder::decode(const byte *data, uint32 size, uint width, uint height, int &planeSet) {
	const uint32 lumaSize = width * height;
	const uint32 chromaSize = lumaSize >> 4;
	if (_strips.count() == 0 || size < lumaSize + 2 * chromaSize)
		return kTrapped;

	const uint rowBytes = kYvu9Layout.rowBytes;
	const uint chromaRows = height >> 2;
	uint lumaColumn = 0;
	uint chromaColumn = 0;
	for (uint i = 0; i < _strips.count(); i++) {
		IndeoStrip &strip = _strips.strip(i);
		const uint stripWidth = (uint)strip.width;
		const uint quads = stripWidth >> 2;

		// the luma samples of the columns of the strip
		const byte *source = data + lumaColumn;
		byte *destination = strip.plane[0];
		for (uint row = 0; row < height; row++) {
			for (uint x = 0; x < quads * 4; x++)
				destination[x] = kYvu9LumaTranslation[source[x]];

			source += width;
			destination += rowBytes;
		}

		// V, then U
		for (int plane = 1; plane <= 2; plane++) {
			source = data + lumaSize + (plane - 1) * chromaSize + chromaColumn;
			destination = strip.plane[plane];
			for (uint row = 0; row < chromaRows; row++) {
				for (uint x = 0; x < quads; x++)
					destination[x] = kYvu9ChromaTranslation[source[x]];

				source += width >> 2;
				destination += rowBytes;
			}
		}

		chromaColumn += quads;
		lumaColumn += stripWidth;
	}

	planeSet = 0;
	return kDecoded;
}

Component *createYvu9Component(const CodecProfile &profile, Version version) {
	return new Yvu9Component();
}

} // End of namespace QuickTime
