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
#include "common/ptr.h"
#include "common/stream.h"
#include "common/util.h"

#include "video/quicktime/codecs/yuv_entries.h"
#include "video/quicktime/common/pixel/yuv.h"

namespace QuickTime {

namespace {

/**
 * Packed 4:2:2 pictures as the 'yuv2' decompressor shows them.
 *
 * A row is a run of groups of four bytes, the first luma sample of two pixels, the blue chroma
 * sample they share, the second luma sample and the red chroma sample. The chroma samples are
 * signed bytes and the luma samples are the full range of a byte. The picture leaves as red, green
 * and blue, with the conversion of the module (a gamma of 1).
 */
class Yuv2Qt : public QtCodec {
public:
	Yuv2Qt(uint16 width, uint16 height, Version version) : _width(width), _height(height), _version(version), _converter(1.0) {
		_surface.create(width, height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
	}

	~Yuv2Qt() override {
		_surface.free();
		_indices.free();
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	const Graphics::Surface *decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) override;

	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

private:
	bool readSample(Common::SeekableReadStream &stream, Common::Array<byte> &sample) const;

	uint16 _width;
	uint16 _height;
	Version _version;
	YuvToRgb _converter;
	Graphics::Surface _surface;
	Graphics::Surface _indices;
	Common::ScopedPtr<YuvEntries> _entries;
};

// a row has the groups of the pixels in pairs, and a picture of an odd width has its last pixel
// alone in a group
uint32 rowBytesOf(uint16 width) {
	return 2 * (((uint32)width + 1) & ~1u);
}

bool Yuv2Qt::readSample(Common::SeekableReadStream &stream, Common::Array<byte> &sample) const {
	const uint32 size = stream.size() - stream.pos();
	sample.resize(size);
	return size != 0 && stream.read(sample.data(), size) == size;
}

const Graphics::Surface *Yuv2Qt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 rowBytes = rowBytesOf(_width);
	Common::Array<byte> sample;
	if (!readSample(stream, sample))
		return nullptr;

	// the rows that a short sample does not reach keep what they had
	const uint rows = MIN<uint>(_height, sample.size() / rowBytes);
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

const Graphics::Surface *Yuv2Qt::decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) {
	if (!display.palette || display.colors == 0)
		return nullptr;

	const uint32 rowBytes = rowBytesOf(_width);
	Common::Array<byte> sample;
	if (!readSample(stream, sample))
		return nullptr;

	if (!_entries || !_entries->isFor(display.palette, display.colors))
		_entries.reset(new YuvEntries(_version, display.palette, display.colors));

	// a picture that is drawn in a rectangle of another size is made at that size
	const YuvEntries::Sampling sampling = YuvEntries::of(display, _width, _height);
	if (!_indices.getPixels() || _indices.w != sampling.columns || _indices.h != sampling.rows) {
		_indices.free();
		_indices.create(sampling.columns, sampling.rows, Graphics::PixelFormat::createFormatCLUT8());
		memset(_indices.getPixels(), 0, (size_t)_indices.pitch * _indices.h);
	}

	// the rows that a short sample does not reach keep what they had
	_entries->convert(sample.data(), rowBytes, MIN<uint>(_height, sample.size() / rowBytes), sampling, (byte *)_indices.getPixels(), _indices.pitch,
		display.misalignment);
	return &_indices;
}

} // End of anonymous namespace

Image::Codec *createYuv2Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Yuv2Qt(width, height, version);
}

} // End of namespace QuickTime
