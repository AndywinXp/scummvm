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

#include "video/quicktime/codecs/svq3_decoder.h"

namespace QuickTime {

namespace {

/**
 * Sorenson Video 3 as a codec of the built-in set.
 *
 * The decoder gives planes of luma and chroma samples, which leave as 32 bit pixels the way
 * QuickTime converts them: the chroma planes are doubled in both directions, each colour is the
 * luma plus a number of levels that the chroma samples give (a product that drops its fraction),
 * and the sum goes through a table of the display gamma. That table is the identity but for 24
 * levels that come out one lower.
 */
class Svq3Qt : public QtCodec {
public:
	Svq3Qt(uint16 width, uint16 height) : _decoder(width, height), _width(width), _height(height) {
		// A size that the decoder cannot handle gets no surface; no frame will be decoded
		if (_decoder.output().y)
			_surface.create(width, height, getPixelFormat());

		buildTables();
	}

	~Svq3Qt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat::createFormatARGB32(); }
	void setDescriptionExtensions(const byte *extensions, uint32 size) override;

private:
	void buildTables();
	void convert(const Svq3Frame &frame);

	Svq3Decoder _decoder;
	uint16 _width;
	uint16 _height;
	Graphics::Surface _surface;
	Common::Array<byte> _frame;
	int16 _redFromCr[256];
	int16 _blueFromCb[256];
	int16 _greenFromCb[256];
	int16 _greenFromCr[256];
	byte _gamma[256];
};

void Svq3Qt::buildTables() {
	// A chroma sample is the byte minus 128. The factors are 1.402, 1.772, -0.34414 and -0.71414; a
	// product is rounded towards zero, which the integer division does.
	for (int i = 0; i < 256; i++) {
		const int chroma = i - 128;
		_redFromCr[i] = (int16)(1402 * chroma / 1000);
		_blueFromCb[i] = (int16)(1772 * chroma / 1000);
		_greenFromCb[i] = (int16)(-34414 * chroma / 100000);
		_greenFromCr[i] = (int16)(-71414 * chroma / 100000);
		_gamma[i] = (byte)i;
	}

	// QuickTime builds the table with floating point numbers, and rounding makes 24 of its entries
	// one lower than the level they stand for.
	static const byte kLowered[] = {33, 37, 41, 45, 49, 53, 57, 61, 66, 74, 82, 90, 98, 106, 114, 122, 132, 148, 164, 180, 196, 212, 228, 244};
	for (uint i = 0; i < ARRAYSIZE(kLowered); i++)
		_gamma[kLowered[i]]--;
}

void Svq3Qt::convert(const Svq3Frame &frame) {
	// The bytes of a pixel are alpha, red, green and blue in memory order, so the shifts depend on
	// the byte order of the host.
	const Graphics::PixelFormat &format = _surface.format;
	const uint32 opaque = (uint32)0xFF << format.aShift;
	for (int y = 0; y < _height; y++) {
		const byte *luma = frame.y + y * frame.lumaStride;
		const byte *cb = frame.cb + (y / 2) * frame.chromaStride;
		const byte *cr = frame.cr + (y / 2) * frame.chromaStride;
		uint32 *out = (uint32 *)_surface.getBasePtr(0, y);
		for (int x = 0; x < _width; x++) {
			const int level = luma[x];
			const int blue = cb[x / 2];
			const int red = cr[x / 2];
			const uint32 r = _gamma[CLIP(level + _redFromCr[red], 0, 255)];
			const uint32 g = _gamma[CLIP(level + _greenFromCb[blue] + _greenFromCr[red], 0, 255)];
			const uint32 b = _gamma[CLIP(level + _blueFromCb[blue], 0, 255)];
			out[x] = opaque | (r << format.rShift) | (g << format.gShift) | (b << format.bShift);
		}
	}
}

void Svq3Qt::setDescriptionExtensions(const byte *extensions, uint32 size) {
	// The extensions are atoms: a size, a type and the data. The sequence header is the data of an
	// atom of type 'SMI ' that starts with 'SEQH'.
	uint32 pos = 0;
	while (extensions && pos + 8 <= size) {
		const uint32 atomSize = READ_BE_UINT32(extensions + pos);
		if (atomSize < 8 || atomSize > size - pos)
			break;

		if (READ_BE_UINT32(extensions + pos + 4) == MKTAG('S', 'M', 'I', ' ') && atomSize >= 16 &&
				READ_BE_UINT32(extensions + pos + 8) == MKTAG('S', 'E', 'Q', 'H')) {
			_decoder.setSequenceHeader(extensions + pos + 8, atomSize - 8);
			return;
		}

		pos += atomSize;
	}
}

const Graphics::Surface *Svq3Qt::decodeFrame(Common::SeekableReadStream &stream) {
	if (!_decoder.isReady())
		return nullptr;

	const uint32 size = stream.size() - stream.pos();
	_frame.resize(size);
	if (size == 0 || stream.read(_frame.data(), size) != size)
		return nullptr;

	if (!_decoder.decodeFrame(_frame.data(), size))
		return nullptr;

	convert(_decoder.output());
	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createSvq3Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Svq3Qt(width, height);
}

} // End of namespace QuickTime
