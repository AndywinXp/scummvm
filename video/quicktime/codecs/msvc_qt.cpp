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

#include "video/quicktime/codecs/qt_codecs.h"

#include "common/array.h"
#include "common/endian.h"
#include "common/stream.h"
#include "common/util.h"

namespace QuickTime {

namespace {

const byte kFirstSkipCode = 0x84;
const byte kLastSkipCode = 0x87;
const byte kOneColorCode = 0x80;
const byte kEightColorCode = 0x90;

/**
 * Microsoft Video 1 in its QuickTime form.
 *
 * The picture is made of blocks of 4 by 4 pixels, the first block of the sample
 * being the one at the bottom left. Every block starts with two bytes: a block
 * of the second kind is a run of blocks that stay as they were (the pictures
 * before them are kept, so the codec holds the picture that it decodes), one
 * of the first kinds is one colour, two colours with a bit for each pixel, or
 * eight colours (two for each quadrant) with the same bits. The 8 bit form
 * names palette indices, the 16 bit one 15 bit colours.
 *
 * The picture is a canvas of whole blocks: the module writes the pixels of the
 * blocks that stick out of the image as well.
 */
class MsvcQt : public QtCodec {
public:
	MsvcQt(uint16 width, uint16 height, uint16 depth) : _width(width), _height(height), _eightBit(depth == 8) {
		const int canvasWidth = (width + 3) & ~3;
		_surface.create(canvasWidth, height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
	}

	~MsvcQt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;

	Graphics::PixelFormat getPixelFormat() const override {
		return _eightBit ? Graphics::PixelFormat::createFormatCLUT8() : Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	}

private:
	void put(int x, int y, uint32 color);
	void fillBlock(int x, int bottom, uint32 color);
	void drawBlock(int x, int bottom, uint16 flags, const uint32 *colors, bool quadrants);

	uint16 _width;
	uint16 _height;
	bool _eightBit;
	Graphics::Surface _surface;
};

void MsvcQt::put(int x, int y, uint32 color) {
	if (y < 0 || y >= _surface.h || x < 0 || x >= _surface.w)
		return;

	if (_eightBit)
		*(byte *)_surface.getBasePtr(x, y) = (byte)color;
	else
		*(uint16 *)_surface.getBasePtr(x, y) = (uint16)color;
}

void MsvcQt::fillBlock(int x, int bottom, uint32 color) {
	for (int line = 0; line < 4; line++) {
		for (int column = 0; column < 4; column++)
			put(x + column, bottom - line, color);
	}
}

// The bits of the flags are the pixels of the block, the lowest line first and the left pixel of a
// line first; a set bit takes the first colour of its pair. With the eight colours of the quadrants
// every quadrant of two by two pixels has its own pair.
void MsvcQt::drawBlock(int x, int bottom, uint16 flags, const uint32 *colors, bool quadrants) {
	for (int line = 0; line < 4; line++) {
		for (int column = 0; column < 4; column++, flags >>= 1) {
			const uint pair = quadrants ? (uint)(((line & 2) << 1) + (column & 2)) : 0;
			put(x + column, bottom - line, colors[pair + ((flags & 1) ^ 1)]);
		}
	}
}

const Graphics::Surface *MsvcQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (size == 0 || stream.read(sample.data(), size) != size)
		return nullptr;

	const byte *data = sample.data();
	const int blocksWide = (_width + 3) / 4;
	const int blocksHigh = (_height + 3) / 4;
	uint32 position = 0;
	uint32 skipped = 0;

	for (int blockRow = 0; blockRow < blocksHigh; blockRow++) {
		const int bottom = _height - 1 - 4 * blockRow;

		for (int blockColumn = 0; blockColumn < blocksWide; blockColumn++) {
			if (skipped) {
				skipped--;
				continue;
			}

			if (size - position < 2)
				return &_surface;

			const byte low = data[position];
			const byte high = data[position + 1];
			position += 2;
			const int x = blockColumn * 4;

			if (high >= kFirstSkipCode && high <= kLastSkipCode) {
				// a run of blocks that keep their pixels, this one included
				skipped = (uint32)low + ((uint32)(high - kFirstSkipCode) << 8) - 1;
				continue;
			}

			uint32 colors[8];
			const uint16 flags = (uint16)(low | (high << 8));

			if (_eightBit) {
				if (high >= kEightColorCode) {
					if (size - position < 8)
						return &_surface;

					for (uint i = 0; i < 8; i++)
						colors[i] = data[position + i];

					position += 8;
					drawBlock(x, bottom, flags, colors, true);
				} else if (high >= kOneColorCode) {
					fillBlock(x, bottom, low);
				} else {
					if (size - position < 2)
						return &_surface;

					colors[0] = data[position];
					colors[1] = data[position + 1];
					position += 2;
					drawBlock(x, bottom, flags, colors, false);
				}
			} else if (high & 0x80) {
				fillBlock(x, bottom, flags & 0x7FFF);
			} else {
				if (size - position < 4)
					return &_surface;

				colors[0] = READ_LE_UINT16(data + position);
				colors[1] = READ_LE_UINT16(data + position + 2);
				position += 4;

				// a first colour with its top bit set announces the eight colours
				const bool eight = (colors[0] & 0x8000) != 0;
				if (eight) {
					if (size - position < 12)
						return &_surface;

					for (uint i = 2; i < 8; i++)
						colors[i] = READ_LE_UINT16(data + position + (i - 2) * 2);

					position += 12;
				}

				for (uint i = 0; i < (eight ? 8u : 2u); i++)
					colors[i] &= 0x7FFF;

				drawBlock(x, bottom, flags, colors, eight);
			}
		}
	}

	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createMsvcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new MsvcQt(width, height, depth);
}

} // End of namespace QuickTime
