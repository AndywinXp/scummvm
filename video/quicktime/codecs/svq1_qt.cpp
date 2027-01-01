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
#include "common/compression/deflate.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/codecs/svq1_decoder.h"
#include "video/quicktime/codecs/yuv9_entries.h"
#include "video/quicktime/codecs/yuv9_scaled.h"
#include "video/quicktime/codecs/yuv_entries.h"
#include "video/quicktime/common/pixel/yuv.h"
#include "video/quicktime/common/pixel/yuv9.h"

namespace QuickTime {

namespace {

// The largest watermark that is taken: a picture of 4096 by 4096 pixels and its header.
const unsigned long kMaxWatermarkPayload = 4096 * 4096 + 24;

/**
 * Sorenson Video 1 as a codec of the built-in set.
 *
 * The decoder gives planes with one chroma sample for each 4x4 luma samples, which leave as 32 bit
 * pixels the way the release converts them. QuickTime 3.0 writes the picture as packed 4:2:2
 * component video, with the chroma of every 4x4 block repeated, which the converter of component
 * video makes red, green and blue. The later releases hand the planes to the converter of the
 * display as they are, which interpolates the chroma and stretches the video range of the luma. For
 * a display of 15 or 16 bits it also adds noise to the luma, and the codec writes the words of the
 * display itself.
 */
class Svq1Qt : public QtCodec {
public:
	Svq1Qt(uint16 width, uint16 height, Version version) : _decoder(width, height), _version(version), _imageWidth(width),
			_imageHeight(height), _planarOutput(version >= kVersion4_12), _lumaNoise(version >= kVersion4_12),
			_quietsDoubles(version >= kVersion5_02), _wordLayout(0), _output(kOutput32),
			_component(1.0) {
		makeSurface();
	}

	~Svq1Qt() override {
		_surface.free();
		_indices.free();
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	const Graphics::Surface *decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) override;
	bool drawScaled(Common::SeekableReadStream &stream, const ScaledDraw &draw, Graphics::Surface &destination) override;
	void setDescriptionExtensions(const byte *extensions, uint32 size) override;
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
	void quietWordPairs();

	Svq1Decoder _decoder;
	Version _version;
	int _imageWidth;
	int _imageHeight;
	bool _planarOutput;
	bool _lumaNoise;
	bool _quietsDoubles;
	uint8 _wordLayout;
	Output _output;
	YuvToRgb _component;
	Yuv9ToRgb _planar;
	Yuv9Scaler _scaler;
	Graphics::Surface _surface;
	Graphics::Surface _indices;
	Common::ScopedPtr<YuvEntries> _entries;
	Common::ScopedPtr<Yuv9Entries> _planarEntries;
	Common::Array<byte> _sample;
	Common::Array<byte> _rows;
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
	// The rows of a display of words are a multiple of 4 bytes apart, which decides how the
	// converter cuts them into pieces
	const int width = _output == kOutput32 ? (_imageWidth + 3) & ~3 : (_imageWidth + 1) & ~1;
	_surface.free();
	_surface.create(width, (_imageHeight + 3) & ~3, formatOf(_output));
	memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
}

void Svq1Qt::setOutput(OutputType type, uint8 bitmapType) {
	_wordLayout = bitmapType;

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

// 5.0.2 moves the pixels of the formats of 32 bits that have the alpha in front two at a time, as the
// 64 bits of a floating point number. A number that is not a number comes out of the move with the
// first bit of its fraction set, which changes the second pixel of a pair when the exponent bits of
// the 64 bits are all ones and the fraction is not empty. The pairs are cut from the row as the
// converter does: a pixel up to an address of a multiple of 8 bytes, the pairs, and the rest, which is
// written one by one.
void Svq1Qt::quietWordPairs() {
	const bool blueFirst = _wordLayout == kBitmapArgb32;
	if (!_quietsDoubles || (_wordLayout != kBitmapArgb32 && _wordLayout != kBitmapAbgr32) || _imageWidth <= 2)
		return;

	for (int y = 0; y < _surface.h; y++) {
		uint32 *row = (uint32 *)_surface.getBasePtr(0, y);
		const int head = (int)((0u - (uint32)((uintptr)row / 4)) & 1);
		const int pairs = (_imageWidth - head) / 2;
		for (int i = 0; i < pairs; i++) {
			uint32 *pixel = row + head + 2 * i;
			uint8 red, green, blue;
			uint32 words[2];
			for (int k = 0; k < 2; k++) {
				_surface.format.colorToRGB(pixel[k], red, green, blue);
				words[k] = blueFirst ? (((uint32)red << 8) | ((uint32)green << 16) | ((uint32)blue << 24)) :
					(((uint32)blue << 8) | ((uint32)green << 16) | ((uint32)red << 24));
			}

			if ((words[1] & 0x7FF80000u) == 0x7FF00000u && ((words[1] & 0x000FFFFFu) | words[0]) != 0) {
				_surface.format.colorToRGB(pixel[1], red, green, blue);
				pixel[1] = _surface.format.RGBToColor(red, (uint8)(green | 0x08), blue);
			}
		}
	}
}

void Svq1Qt::convertPacked(const Svq1Picture &picture) {
	// The chroma samples of the picture are the numbers 0 to 255 with 128 for no colour; the
	// converter takes them signed.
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

void Svq1Qt::setDescriptionExtensions(const byte *extensions, uint32 size) {
	// The watermark is the data of an atom of type 'SVQ1': the number 1, the size of the payload
	// plus 8 and the payload compressed with zlib, the numbers little endian.
	uint32 pos = 0;
	while (extensions && pos + 8 <= size) {
		const uint32 atomSize = READ_BE_UINT32(extensions + pos);
		if (atomSize < 8 || atomSize > size - pos)
			break;

		const byte *data = extensions + pos + 8;
		const uint32 dataSize = atomSize - 8;
		if (READ_BE_UINT32(extensions + pos + 4) == MKTAG('S', 'V', 'Q', '1') && dataSize >= 8 && READ_LE_UINT32(data) == 1) {
			unsigned long length = READ_LE_UINT32(data + 4) - 8;
			if (length == 0 || length > kMaxWatermarkPayload)
				return;

			Common::Array<byte> payload;
			payload.resize((uint)length);
			if (Common::inflateZlib(payload.data(), &length, data + 8, dataSize - 8))
				_decoder.setWatermark(payload.data(), (uint32)length, _version < kVersion4_12);

			return;
		}

		pos += atomSize;
	}
}

namespace {

// The picture that QuickTime 3.0 writes as packed 4:2:2 component video: the chroma of a block of
// 4x4 pixels is the chroma of every pair of pixels in it
class Svq1Samples : public YuvSamples {
public:
	explicit Svq1Samples(const Svq1Picture &picture) : _picture(picture) {}

	bool luma(int32 row, int32 column, int &value) const override {
		if (row < 0 || row >= _picture.height || column < 0 || column >= _picture.width)
			return false;

		value = _picture.y[row * _picture.lumaPitch + column];
		return true;
	}

	bool chroma(int32 row, int32 pair, int &cb, int &cr) const override {
		const int32 column = 2 * pair;
		if (row < 0 || row >= _picture.height || column < 0 || column >= _picture.width)
			return false;

		const int32 at = (row >> 2) * _picture.chromaPitch + (column >> 2);
		cb = (int)_picture.u[at] - 128;
		cr = (int)_picture.v[at] - 128;
		return true;
	}

private:
	const Svq1Picture &_picture;
};

} // End of anonymous namespace

bool Svq1Qt::drawScaled(Common::SeekableReadStream &stream, const ScaledDraw &draw, Graphics::Surface &destination) {
	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return false;

	if (!_decoder.decodeFrame(_sample.data(), size))
		return false;

	const Svq1Picture picture = _decoder.picture();

	// the later releases convert the planes to the rectangle in one step
	if (_planarOutput) {
		return _scaler.convert(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, picture.width, picture.height, draw.source,
			draw.target, draw.visible, draw.xScale, draw.yScale, _quietsDoubles, destination);
	}

	return drawYuvScaled(Svq1Samples(picture), (uint16)_imageWidth, (uint16)_imageHeight, draw.source, draw.target, draw.visible, draw.xScale, draw.yScale,
		destination);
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
	else if (_planarOutput) {
		_planar.convert(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, picture.width, picture.height, _surface);
		quietWordPairs();
	} else
		convertPacked(picture);

	return &_surface;
}

// 3.0 writes the picture as component video, with the chroma sample of every 4x4 block repeated and
// its sign bit inverted, and the converter of component video makes the entries of a display of 256
// colours from it. The later releases hand over the planes, and a converter of their own makes
// them.
const Graphics::Surface *Svq1Qt::decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) {
	if (!display.palette || display.colors == 0)
		return nullptr;

	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	if (!_decoder.decodeFrame(_sample.data(), size))
		return nullptr;

	const Svq1Picture picture = _decoder.picture();
	if (_planarOutput) {
		if (!_planarEntries || !_planarEntries->isFor(display.palette, display.colors))
			_planarEntries.reset(new Yuv9Entries(_version, display.palette, display.colors));

		if (!_indices.getPixels() || _indices.w != _imageWidth || _indices.h != _imageHeight) {
			_indices.free();
			_indices.create(_imageWidth, _imageHeight, Graphics::PixelFormat::createFormatCLUT8());
			memset(_indices.getPixels(), 0, (size_t)_indices.pitch * _indices.h);
		}

		_planarEntries->convert(picture.y, picture.lumaPitch, picture.u, picture.v, picture.chromaPitch, _imageWidth, _imageHeight,
			(byte *)_indices.getPixels(), _indices.pitch, display.misalignment);
		return &_indices;
	}

	const int rowBytes = 2 * picture.width;
	_rows.resize((size_t)rowBytes * picture.height);
	for (int y = 0; y < picture.height; y++) {
		const byte *luma = picture.y + y * picture.lumaPitch;
		const byte *blue = picture.u + (y >> 2) * picture.chromaPitch;
		const byte *red = picture.v + (y >> 2) * picture.chromaPitch;
		byte *row = _rows.data() + (size_t)y * rowBytes;
		for (int x = 0; x < picture.width; x += 2) {
			row[2 * x] = luma[x];
			row[2 * x + 1] = blue[x >> 2] ^ 0x80;
			row[2 * x + 2] = luma[x + 1];
			row[2 * x + 3] = red[x >> 2] ^ 0x80;
		}
	}

	if (!_entries || !_entries->isFor(display.palette, display.colors))
		_entries.reset(new YuvEntries(_version, display.palette, display.colors));

	// the converter sees the picture that was written for it, which is a multiple of 4 pixels wide
	YuvEntries::Sampling sampling = YuvEntries::of(display, picture.width, picture.height);
	if (display.columns <= 0 || display.rows <= 0) {
		sampling.columns = MIN<int>(_imageWidth, picture.width);
		sampling.rows = MIN<int>(_imageHeight, picture.height);
	}

	if (!_indices.getPixels() || _indices.w != sampling.columns || _indices.h != sampling.rows) {
		_indices.free();
		_indices.create(sampling.columns, sampling.rows, Graphics::PixelFormat::createFormatCLUT8());
		memset(_indices.getPixels(), 0, (size_t)_indices.pitch * _indices.h);
	}

	_entries->convert(_rows.data(), rowBytes, picture.height, sampling, (byte *)_indices.getPixels(), _indices.pitch, display.misalignment);
	return &_indices;
}

} // End of anonymous namespace

Image::Codec *createSvq1Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Svq1Qt(width, height, version);
}

} // End of namespace QuickTime
