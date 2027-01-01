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

namespace QuickTime {

namespace {

/**
 * Uncompressed video as QuickTime stores it.
 *
 * The bitmap decoder of ScummVM reads the layout of a Windows bitmap: rows from
 * the bottom, blue first, 16 bit words little endian. This is another layout.
 * The rows run top down, the colours are red, green, blue (alpha first at 32
 * bits), the 16 bit words are big endian 5:5:5, and the rows of the packed
 * depths are padded to four bytes while the 24 bit rows are not. The module
 * copies the sample into its buffer and so does this decoder, which leaves the
 * rows that a short sample does not reach as the sample before left them.
 */
class RawQt : public QtCodec {
public:
	RawQt(uint16 width, uint16 height, uint16 depth) : _width(width), _height(height), _depth(depth > 32 ? depth - 32 : depth) {
		if (_depth == 24)
			_rowBytes = (uint32)width * 3;
		else
			_rowBytes = ((((uint32)_depth * width + 7) >> 3) + 3) & ~3u;

		_rows = height;
		_data.resize(_rowBytes * height);
		memset(_data.data(), 0, _data.size());
		_surface.create(width, height, getPixelFormat());
	}

	~RawQt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override;
	int rowsDecoded() const override { return _rows; }

private:
	void convert();

	uint16 _width;
	uint16 _height;
	uint16 _depth;
	uint32 _rowBytes;
	int _rows;
	Common::Array<byte> _data;
	Graphics::Surface _surface;
};

Graphics::PixelFormat RawQt::getPixelFormat() const {
	switch (_depth) {
	case 16:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case 24:
		return Graphics::PixelFormat::createFormatRGB24();
	case 32:
		return Graphics::PixelFormat::createFormatARGB32();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

const Graphics::Surface *RawQt::decodeFrame(Common::SeekableReadStream &stream) {
	uint32 count = stream.size() - stream.pos();
	if (count > _data.size())
		count = _data.size();

	_rows = _rowBytes ? MIN<uint32>(count / _rowBytes, _height) : _height;

	if (_depth == 16) {
		// the module swaps the bytes of every word; an odd last byte is not copied
		for (uint32 i = 0; i + 1 < count; i += 2) {
			const byte high = stream.readByte();
			const byte low = stream.readByte();
			_data[i] = low;
			_data[i + 1] = high;
		}
	} else if (count != 0) {
		stream.read(_data.data(), count);
	}

	convert();
	return &_surface;
}

void RawQt::convert() {
	for (uint y = 0; y < _height; y++) {
		const byte *src = _data.data() + y * _rowBytes;
		byte *dst = (byte *)_surface.getBasePtr(0, y);
		switch (_depth) {
		case 1:
		case 2:
		case 4: {
			const uint perByte = 8 / _depth;
			const uint mask = (1 << _depth) - 1;
			for (uint x = 0; x < _width; x++)
				dst[x] = (src[x / perByte] >> (8 - _depth * (1 + x % perByte))) & mask;
			break;
		}
		case 16: {
			// the swapped words are in the memory order of the host: the bytes were stored low
			// first
			uint16 *words = (uint16 *)dst;
			for (uint x = 0; x < _width; x++)
				words[x] = (uint16)(src[2 * x] | (src[2 * x + 1] << 8));
			break;
		}
		case 24:
			memcpy(dst, src, _width * 3u);
			break;
		case 32:
			memcpy(dst, src, _width * 4u);
			break;
		default:
			memcpy(dst, src, _width);
			break;
		}
	}
}

} // End of anonymous namespace

Image::Codec *createRawCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	// a depth that is not one of the depths of QuickTime has no layout of rows: nothing is drawn
	switch (depth) {
	case 1:
	case 2:
	case 4:
	case 8:
	case 16:
	case 24:
	case 32:
	case 33:
	case 34:
	case 36:
	case 40:
		return new RawQt(width, height, depth);
	default:
		return nullptr;
	}
}

} // End of namespace QuickTime
