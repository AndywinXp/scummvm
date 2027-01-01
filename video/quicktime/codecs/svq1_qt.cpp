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

#include "video/quicktime/codecs/svq1_decoder.h"
#include "video/quicktime/common/pixel/yuv.h"
#include "video/quicktime/common/pixel/yuv9.h"

namespace QuickTime {

namespace {

/**
 * Sorenson Video 1 as a codec of the built-in set.
 *
 * The decoder gives planes with one chroma sample for each 4x4 luma samples, which leave as 32 bit pixels the way the
 * release converts them. QuickTime 3.0 writes the picture as packed 4:2:2 component video, with the chroma of every 4x4
 * block repeated, which the converter of component video makes red, green and blue. The later releases hand the planes to
 * the converter of the display as they are, which interpolates the chroma and stretches the video range of the luma.
 */
class Svq1Qt : public QtCodec {
public:
	Svq1Qt(uint16 width, uint16 height, bool planarOutput) : _decoder(width, height), _planarOutput(planarOutput), _component(1.0) {
		_surface.create((width + 3) & ~3, (height + 3) & ~3, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
	}

	~Svq1Qt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

private:
	void convertPacked(const Svq1Picture &picture);

	Svq1Decoder _decoder;
	bool _planarOutput;
	YuvToRgb _component;
	Yuv9ToRgb _planar;
	Graphics::Surface _surface;
	Common::Array<byte> _sample;
};

void Svq1Qt::convertPacked(const Svq1Picture &picture) {
	// The chroma samples of the picture are the numbers 0 to 255 with 128 for no colour; the converter takes them signed.
	for (int y = 0; y < picture.height; y++) {
		const byte *luma = picture.y + y * picture.lumaPitch;
		const byte *blue = picture.u + (y >> 2) * picture.chromaPitch;
		const byte *red = picture.v + (y >> 2) * picture.chromaPitch;
		uint32 *out = (uint32 *)_surface.getBasePtr(0, y);
		for (int x = 0; x < picture.width; x++) {
			byte r, g, b;
			_component.convert(luma[x], (int)blue[x >> 2] - 128, (int)red[x >> 2] - 128, r, g, b);
			out[x] = _surface.format.RGBToColor(r, g, b);
		}
	}
}

const Graphics::Surface *Svq1Qt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	if (!_decoder.decodeFrame(_sample.data(), size))
		return nullptr;

	const Svq1Picture picture = _decoder.picture();
	if (_planarOutput)
		_planar.convert(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, picture.width, picture.height, _surface);
	else
		convertPacked(picture);

	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createSvq1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Svq1Qt(width, height, version >= kVersion4_12);
}

} // End of namespace QuickTime
