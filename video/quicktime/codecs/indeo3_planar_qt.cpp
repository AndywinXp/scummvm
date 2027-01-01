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

#include "video/quicktime/codecs/indeo3_planes.h"
#include "video/quicktime/common/pixel/yuv_video_range.h"

namespace QuickTime {

namespace {

const uint kMinSide = 16;
const uint kMaxWidth = 640;
const uint kMaxHeight = 480;

// the sample that a plane holds where nothing was decoded yet
const byte kNeutral = 0x40;

/**
 * Indeo 3 as a codec of the built-in set, the way the modern releases have it.
 *
 * The decoder gives samples of 7 bits: a luma sample for every pixel and a pair of chroma samples
 * for each 4x4 block. The module makes packed component video of them, with every sample doubled,
 * which the engine turns into red, green and blue with the tables of the range of video. The module
 * decodes a frame in the planes that it holds from the frame before, which leaves a block that did
 * not change as it was; the planes of the decoder mark such a block and the codec keeps the blocks.
 */
class Indeo3PlanarQt : public QtCodec {
public:
	Indeo3PlanarQt(uint16 width, uint16 height) : _planes(false), _width((width + 3) & ~3u), _height((height + 3) & ~3u), _ready(false) {
		_ready = _width >= kMinSide && _width <= kMaxWidth && _height >= kMinSide && _height <= kMaxHeight;
		if (!_ready)
			return;

		_planes.setUp(_width, _height);
		_luma.resize(_width * _height);
		_blue.resize((_width / 4) * (_height / 4));
		_red.resize((_width / 4) * (_height / 4));
		memset(_luma.data(), kNeutral, _luma.size());
		memset(_blue.data(), kNeutral, _blue.size());
		memset(_red.data(), kNeutral, _red.size());

		_surface.create(_width, _height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
		convert();
	}

	~Indeo3PlanarQt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

private:
	void keepBlocks();
	void convert();

	Indeo3Planes _planes;
	uint _width;
	uint _height;
	bool _ready;
	VideoRangeYuvToRgb _converter;
	Common::Array<byte> _luma;
	Common::Array<byte> _blue;   // The sample of U of each 4x4 block.
	Common::Array<byte> _red;    // The sample of V of each 4x4 block.
	Graphics::Surface _surface;
	Common::Array<byte> _sample;
};

void Indeo3PlanarQt::keepBlocks() {
	const int set = _planes.planeSet();
	const IndeoLayout &layout = _planes.strips().layout();
	const uint columns = _width / 4;
	for (uint s = 0; s < _planes.strips().count(); s++) {
		const IndeoStrip &strip = _planes.strips().strip(s);
		const byte *luma = strip.plane[set];
		const byte *chroma = strip.plane[set + 1];
		for (int blockRow = 0; blockRow < strip.height / 4; blockRow++) {
			for (int blockColumn = 0; blockColumn < strip.width / 4; blockColumn++) {
				const byte *block = luma + (blockRow * 4) * layout.rowBytes + blockColumn * 4;
				const uint v = chroma[blockRow * layout.rowBytes + blockColumn];
				const uint u = chroma[blockRow * layout.rowBytes + blockColumn + layout.uOffset];
				const uint x = s * 160 + blockColumn * 4;
				const uint y = blockRow * 4;

				// a marked sample of V says that the block did not change, unless the sample of U
				// is not marked: then all the pixels have the first sample
				if (v & 0x80) {
					if (u & 0x80)
						continue;

					for (int j = 0; j < 4; j++)
						memset(&_luma[(y + j) * _width + x], block[0], 4);
				} else {
					for (int j = 0; j < 4; j++)
						memcpy(&_luma[(y + j) * _width + x], block + j * layout.rowBytes, 4);
				}

				_red[(y / 4) * columns + x / 4] = (byte)(v & 0x7F);
				_blue[(y / 4) * columns + x / 4] = (byte)u;
			}
		}
	}
}

void Indeo3PlanarQt::convert() {
	const uint columns = _width / 4;
	for (uint y = 0; y < _height; y++) {
		uint32 *out = (uint32 *)_surface.getBasePtr(0, y);
		for (uint x = 0; x < _width; x++) {
			byte red, green, blue;
			_converter.convert(2 * _luma[y * _width + x], 2 * _blue[(y / 4) * columns + x / 4], 2 * _red[(y / 4) * columns + x / 4], red, green, blue);
			out[x] = _surface.format.RGBToColor(red, green, blue);
		}
	}
}

const Graphics::Surface *Indeo3PlanarQt::decodeFrame(Common::SeekableReadStream &stream) {
	if (!_ready)
		return nullptr;

	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	switch (_planes.decodeFrame(_sample.data(), size)) {
	case Indeo3Planes::kDecoded:
		keepBlocks();
		convert();
		return &_surface;
	case Indeo3Planes::kEmpty:
		return &_surface;
	default:
		return nullptr;
	}
}

} // End of anonymous namespace

Image::Codec *createIndeo3Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Indeo3PlanarQt(width, height);
}

} // End of namespace QuickTime
