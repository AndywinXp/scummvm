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
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "image/codecs/cinepak.h"

#include "video/quicktime/codecs/cinepak_half.h"

namespace QuickTime {

namespace {

void writeUint24(byte *p, uint32 value) {
	p[0] = (byte)(value >> 16);
	p[1] = (byte)(value >> 8);
	p[2] = (byte)value;
}

/**
 * Cinepak through the ScummVM decoder, with the frame structure the module accepts.
 *
 * The sample is cut into the frame that the module accepts, and a frame the
 * module refuses is refused here. The strip array of the ScummVM decoder is
 * sized by the first frame, so a priming frame sizes it for the largest frame
 * the module takes before the first real one.
 */
class CinepakQt : public QtCodec {
public:
	CinepakQt(uint16 width, uint16 height, uint16 depth) : _width(width), _height(height), _surfaceWidth(0), _surfaceHeight(0), _primed(false), _last(nullptr) {
		// The indexes of a palette video go through the colour table of the description. The
		// codebooks of the grey depth (40) hold the luminance, which is the grey level itself.
		const bool indexed = depth == 8;
		_decoder.reset(new Image::CinepakDecoder(indexed ? 8 : 24));
		if (!indexed)
			_decoder->setOutputPixelFormat(Graphics::PixelFormat::createFormatRGBA32());
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _decoder->getPixelFormat(); }
	bool setOutputPixelFormat(const Graphics::PixelFormat &format) override { return _decoder->setOutputPixelFormat(format); }

private:
	void prime(uint width, uint rows);

	Common::ScopedPtr<Image::CinepakDecoder> _decoder;
	uint16 _width;
	uint16 _height;
	uint _surfaceWidth;
	uint _surfaceHeight;
	bool _primed;
	const Graphics::Surface *_last;
};

// A frame that sizes the strip array for the most strips the module takes and the surface for the
// frame.
void CinepakQt::prime(uint width, uint rows) {
	Common::Array<byte> frame;
	frame.resize(kCinepakFrameHeaderSize + kCinepakMaxStrips * kCinepakStripHeaderSize);
	byte *p = frame.data();
	memset(p, 0, frame.size());
	writeUint24(p + 1, frame.size());
	WRITE_BE_UINT16(p + 4, (uint16)width);
	WRITE_BE_UINT16(p + 6, (uint16)rows);
	WRITE_BE_UINT16(p + 8, (uint16)kCinepakMaxStrips);
	for (uint i = 0; i < kCinepakMaxStrips; i++) {
		byte *strip = p + kCinepakFrameHeaderSize + i * kCinepakStripHeaderSize;
		strip[0] = 0x10;
		WRITE_BE_UINT16(strip + 2, kCinepakStripHeaderSize);
		WRITE_BE_UINT16(strip + 10, (uint16)width);
	}

	Common::MemoryReadStream stream(frame.data(), frame.size());
	_decoder->decodeFrame(stream);
	_surfaceWidth = width;
	_surfaceHeight = rows;
	_primed = true;
}

const Graphics::Surface *CinepakQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (size == 0 || stream.read(sample.data(), size) != size)
		return _primed ? _last : nullptr;

	Common::Array<byte> frame;
	uint rows = 0;
	if (!cutCinepakFrame(sample.data(), size, _width, _height, frame, nullptr, rows))
		return nullptr;

	const uint width = READ_BE_UINT16(frame.data() + 4);
	if (frame.size() == kCinepakFrameHeaderSize) {
		// no strips: nothing is drawn
		return _primed ? _last : nullptr;
	}

	// the strips never cover more rows than the image has, so the image sizes the surface
	if (!_primed)
		prime(width, (_height + 3u) & ~3u);

	if (width != _surfaceWidth || rows > _surfaceHeight)
		return nullptr;

	WRITE_BE_UINT16(frame.data() + 6, (uint16)_surfaceHeight);

	Common::MemoryReadStream frameStream(frame.data(), frame.size());
	_last = _decoder->decodeFrame(frameStream);
	return _last;
}

} // End of anonymous namespace

Image::Codec *createCinepakCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new CinepakQt(width, height, depth);
}

} // End of namespace QuickTime
