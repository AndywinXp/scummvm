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
 * the converter of the display as they are, which interpolates the chroma and stretches the video range of the luma. For a
 * display of 15 or 16 bits it also adds noise to the luma, and the codec writes the words of the display itself.
 */
class Svq1Qt : public QtCodec {
public:
	Svq1Qt(uint16 width, uint16 height, bool planarOutput, bool lumaNoise) : _decoder(width, height), _imageWidth(width),
			_imageHeight(height), _planarOutput(planarOutput), _lumaNoise(lumaNoise), _output(kOutput32), _component(1.0) {
		makeSurface();
	}

	~Svq1Qt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _surface.format; }
	void setOutput(OutputType type, uint8 bitmapType) override;

private:
	enum Output {
		kOutput32,   // Pixels of 4 bytes with 8 bits for each component.
		kOutput555,  // Words of 16 bits with 5 bits for each component.
		kOutput565   // Words of 16 bits with 5, 6 and 5 bits.
	};

	static Graphics::PixelFormat formatOf(Output output);
	void makeSurface();
	void convertPacked(const Svq1Picture &picture);

	Svq1Decoder _decoder;
	int _imageWidth;
	int _imageHeight;
	bool _planarOutput;
	bool _lumaNoise;
	Output _output;
	YuvToRgb _component;
	Yuv9ToRgb _planar;
	Graphics::Surface _surface;
	Common::Array<byte> _sample;
};

Graphics::PixelFormat Svq1Qt::formatOf(Output output) {
	switch (output) {
	case kOutput555:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case kOutput565:
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	default:
		return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0);
	}
}

void Svq1Qt::makeSurface() {
	// The rows of a display of words are a multiple of 4 bytes apart, which decides how the converter cuts them into pieces
	const int width = _output == kOutput32 ? (_imageWidth + 3) & ~3 : (_imageWidth + 1) & ~1;
	_surface.free();
	_surface.create(width, (_imageHeight + 3) & ~3, formatOf(_output));
	memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
}

void Svq1Qt::setOutput(OutputType type, uint8 bitmapType) {
	// only the display of 15 and 16 bits takes words from the planes
	Output output = kOutput32;
	if (_planarOutput && _lumaNoise) {
		if (bitmapType == kBitmapRgb555)
			output = kOutput555;
		else if (bitmapType == kBitmapRgb565)
			output = kOutput565;
	}

	if (output == _output)
		return;

	// the picture is made again from the planes at the next frame
	_output = output;
	makeSurface();
}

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
	if (_output != kOutput32)
		_planar.convertDithered(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, _imageWidth, _imageHeight, _surface);
	else if (_planarOutput)
		_planar.convert(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, picture.width, picture.height, _surface);
	else
		convertPacked(picture);

	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createSvq1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Svq1Qt(width, height, version >= kVersion4_12, version >= kVersion4_12);
}

} // End of namespace QuickTime
