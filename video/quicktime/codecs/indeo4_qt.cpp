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
#include "common/ptr.h"
#include "common/memstream.h"
#include "common/stream.h"
#include "common/util.h"

#include "image/codecs/indeo4.h"

#include "video/quicktime/codecs/codec_component.h"
#include "video/quicktime/common/pixel/yvu9_rgb.h"

namespace QuickTime {

namespace {

// The module makes pictures of at least this many pixels in both directions.
const int kMinSide = 32;

// The start of every frame: 18 bits of code, then a type of 3 bits; the types from 5 on have
// nothing else.
const uint32 kStartCode = 0x3FFF8;
const uint kFirstEmptyType = 5;

// The sizes that the code of a size names, besides the code 7 that is followed by the size.
const uint16 kCommonSizes[7][2] = {{640, 480}, {320, 240}, {160, 120}, {704, 480}, {352, 240}, {352, 288}, {176, 144}};

struct FrameHeader {
	uint type;
	bool hasSize;
	uint32 dataSize;      // The bytes of the frame, 0 when the header does not say.
	uint16 width;
	uint16 height;
};

// Reads the start of a frame the way the decoder does, to know what it is going to be asked to do
// before it does it.
bool readHeader(const byte *data, uint32 size, FrameHeader &header) {
	if (size < 12)
		return false;

	Image::Indeo::GetBits bits(data, size);
	if (bits.getBits<18>() != kStartCode)
		return false;

	header.type = bits.getBits<3>();
	header.hasSize = false;
	header.dataSize = 0;
	header.width = header.height = 0;
	if (header.type == 7)
		return false;

	bits.getBit(); // transparency
	if (bits.getBit())
		return false; // the bit that has to be 0

	if (bits.getBit())
		header.dataSize = bits.getBits<24>();

	if (header.type >= kFirstEmptyType)
		return true;

	if (bits.getBit())
		bits.skip(32); // the lock word

	const uint index = bits.getBits<3>();
	if (index == 7) {
		header.height = (uint16)bits.getBits<16>();
		header.width = (uint16)bits.getBits<16>();
	} else {
		header.width = kCommonSizes[index][0];
		header.height = kCommonSizes[index][1];
	}

	header.hasSize = true;
	return true;
}

/**
 * The decoder of the image library, which keeps its planes in a place that a
 * derived class can reach.
 */
class Indeo4Planes : public Image::Indeo4Decoder {
public:
	Indeo4Planes(uint16 width, uint16 height) : Image::Indeo4Decoder(width, height, 32) {}

	// The decoded plane of an index (0 luma, 1 V, 2 U) as samples of 8 bits, in a plane of its own
	// size.
	void samples(int index, Common::Array<byte> &out, int &width, int &height) const {
		const Image::Indeo::IVIPlaneDesc &plane = _ctx._planes[index];
		width = plane._width;
		height = plane._height;
		out.resize(width * height);
		const int16 *source = plane._bands[0]._buf;
		const int pitch = plane._bands[0]._pitch;
		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++)
				out[y * width + x] = (byte)CLIP<int>(source[y * pitch + x] + 128, 0, 255);
		}
	}

	bool isScalable() const { return _ctx._isScalable != 0; }

	// Forgets the tables of codes of a frame that the decoder could not decode.
	//
	// A table that is freed to be made again and cannot be made stays in its place as freed, and
	// the decoder frees it a second time when it makes a table or ends. A table that is whole and
	// forgotten is lost, which costs a few kilobytes.
	void forgetTables() {
		_ctx._mbVlc._custTab._table = nullptr;
		_ctx._transVlc._custTab._table = nullptr;
		for (int p = 0; p < 3; p++) {
			if (!_ctx._planes[p]._bands)
				continue;

			for (int b = 0; b < _ctx._planes[p]._numBands; b++)
				_ctx._planes[p]._bands[b]._blkVlc._custTab._table = nullptr;
		}
	}
};

/**
 * Intel Indeo Video 4 as a codec of the built-in set.
 *
 * The decoder of the image library gives the planes of the picture, with 4:1:0 chroma, and the
 * module of QuickTime turns them into red, green and blue with the converter of the pixel size of
 * the display: 32 and 24 bits, and the two kinds of 16 bits. Any other display gets 32 bit pixels.
 */
class Indeo4Qt : public QtCodec {
public:
	Indeo4Qt(uint16 width, uint16 height) : _width(MAX<int>((width + 3) & ~3, kMinSide)), _height(MAX<int>((height + 3) & ~3, kMinSide)),
			_decoder(_width, _height), _output(Yvu9ToRgb::kOutput32), _converter(new Yvu9ToRgb(_output)), _hasPicture(false) {
		makeSurface();
	}

	~Indeo4Qt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _surface.format; }
	void setOutput(OutputType type, uint8 bitmapType) override;

private:
	static Graphics::PixelFormat formatOf(Yvu9ToRgb::Output output);
	void makeSurface();

	int _width;
	int _height;
	Indeo4Planes _decoder;
	Yvu9ToRgb::Output _output;
	Common::ScopedPtr<Yvu9ToRgb> _converter;
	Graphics::Surface _surface;
	Common::Array<byte> _sample;
	Common::Array<byte> _y, _v, _u;
	bool _hasPicture;
};

Graphics::PixelFormat Indeo4Qt::formatOf(Yvu9ToRgb::Output output) {
	switch (output) {
	case Yvu9ToRgb::kOutput24:
		return Graphics::PixelFormat::createFormatBGR24();
	case Yvu9ToRgb::kOutput555:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case Yvu9ToRgb::kOutput565:
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	default:
		return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0);
	}
}

void Indeo4Qt::makeSurface() {
	_surface.free();
	_surface.create(_width, _height, formatOf(_output));
	memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
}

void Indeo4Qt::setOutput(OutputType type, uint8 bitmapType) {
	Yvu9ToRgb::Output output = Yvu9ToRgb::kOutput32;
	if (bitmapType == kBitmapRgb555)
		output = Yvu9ToRgb::kOutput555;
	else if (bitmapType == kBitmapRgb565)
		output = Yvu9ToRgb::kOutput565;
	else if (bitmapType == kBitmapBgr888)
		output = Yvu9ToRgb::kOutput24;

	if (output == _output)
		return;

	// the picture is made again from the planes at the next frame, which the display of the new
	// size shows in full
	_output = output;
	_converter.reset(new Yvu9ToRgb(output));
	makeSurface();
	_hasPicture = false;
}

const Graphics::Surface *Indeo4Qt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	_sample.resize(size);
	if (size == 0 || stream.read(_sample.data(), size) != size)
		return nullptr;

	FrameHeader header;
	if (!readHeader(_sample.data(), size, header))
		return nullptr;

	// a frame that is empty leaves the picture as it was
	if (header.type >= kFirstEmptyType)
		return _hasPicture ? &_surface : nullptr;

	// the decoder stops the program for a picture that does not fit what it was made for, and for a
	// frame that is followed by another
	if (header.width > _width || header.height > _height)
		return nullptr;

	if (header.type < 2 && header.dataSize && header.dataSize + 4 <= size && (READ_BE_UINT32(_sample.data() + header.dataSize) >> 14) == kStartCode)
		return nullptr;

	Common::MemoryReadStream frame(_sample.data(), size);
	if (!_decoder.decodeFrame(frame)) {
		_decoder.forgetTables();
		return nullptr;
	}

	if (_decoder.isScalable())
		return nullptr;

	int lumaWidth, lumaHeight, chromaWidth, chromaHeight, blueWidth, blueHeight;
	_decoder.samples(0, _y, lumaWidth, lumaHeight);
	_decoder.samples(1, _v, chromaWidth, chromaHeight);
	_decoder.samples(2, _u, blueWidth, blueHeight);

	// a plane that is smaller than the picture of the description leaves the rest of the surface as
	// it was
	if (lumaWidth > _width || lumaHeight > _height || chromaWidth < (lumaWidth + 3) / 4 || chromaHeight < (lumaHeight + 3) / 4 ||
			blueWidth != chromaWidth || blueHeight != chromaHeight)
		return nullptr;

	_converter->convert(_y.data(), lumaWidth, _v.data(), _u.data(), chromaWidth, lumaWidth, lumaHeight, _surface);
	_hasPicture = true;
	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createIndeo4Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Indeo4Qt(width, height);
}

} // End of namespace QuickTime
