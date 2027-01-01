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
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/common/pixel/yuv.h"

namespace QuickTime {

namespace {

/**
 * Packed 4:2:2 pictures as the 'yuv2' decompressor shows them.
 *
 * A row is a run of groups of four bytes, the first luma sample of two pixels, the blue chroma sample they share, the second luma sample and
 * the red chroma sample. The chroma samples are signed bytes and the luma samples are the full range of a byte. The picture leaves as red,
 * green and blue, with the conversion of the module (a gamma of 1).
 */
class Yuv2Qt : public QtCodec {
public:
	Yuv2Qt(uint16 width, uint16 height) : _width(width), _height(height), _converter(1.0) {
		_surface.create(width, height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
	}

	~Yuv2Qt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;

	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

private:
	uint16 _width;
	uint16 _height;
	YuvToRgb _converter;
	Graphics::Surface _surface;
};

const Graphics::Surface *Yuv2Qt::decodeFrame(Common::SeekableReadStream &stream) {
	// a row has the groups of the pixels in pairs, and a picture of an odd width has its last pixel alone in a group
	const uint32 rowBytes = 2 * (((uint32)_width + 1) & ~1u);
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (size == 0 || stream.read(sample.data(), size) != size)
		return nullptr;

	// the rows that a short sample does not reach keep what they had
	const uint rows = MIN<uint>(_height, size / rowBytes);
	for (uint y = 0; y < rows; y++) {
		const byte *row = sample.data() + (size_t)y * rowBytes;
		byte *out = (byte *)_surface.getBasePtr(0, y);
		for (uint x = 0; x < _width; x++) {
			const byte *group = row + 4 * (x >> 1);
			byte red, green, blue;
			_converter.convert(row[2 * x], (int8)group[1], (int8)group[3], red, green, blue);
			*(uint32 *)(out + 4 * x) = _surface.format.RGBToColor(red, green, blue);
		}
	}

	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createYuv2Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Yuv2Qt(width, height);
}

} // End of namespace QuickTime
