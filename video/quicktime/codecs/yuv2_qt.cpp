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
	Yuv2Qt(uint16 width, uint16 height, Version version) : _width(width), _height(height), _version(version), _grey(false), _converter(1.0) {
		_surface.create(width, height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
	}

	~Yuv2Qt() override {
		_surface.free();
		_indices.free();
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	const Graphics::Surface *decodeIndexed(Common::SeekableReadStream &stream, const DisplayEntries &display) override;
	bool drawScaled(Common::SeekableReadStream &stream, const ScaledDraw &draw, Graphics::Surface &destination) override;

	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

	// the display of one bit shows the levels of grey that the luma makes
	void setOutput(OutputType type, uint8 bitmapType) override { _grey = bitmapType == kBitmapMono; }

private:
	bool readSample(Common::SeekableReadStream &stream, Common::Array<byte> &sample) const;

	uint16 _width;
	uint16 _height;
	Version _version;
	bool _grey;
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
			if (_grey)
				red = green = blue = row[2 * x];
			else
				_converter.convert(row[2 * x], (int8)group[1], (int8)group[3], red, green, blue);

			*(uint32 *)(out + 4 * x) = _surface.format.RGBToColor(red, green, blue);
		}
	}

	return &_surface;
}

bool Yuv2Qt::drawScaled(Common::SeekableReadStream &stream, const ScaledDraw &draw, Graphics::Surface &destination) {
	Common::Array<byte> sample;
	if (!readSample(stream, sample))
		return false;

	return drawYuv2Scaled(sample.data(), sample.size(), _width, _height, draw, destination);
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

// The quotient of two numbers as a 16.16 number, rounded to the nearest and then cut to the sixteenth bit
int32 divideFixed(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return numerator >= 0 ? INT32_MAX : INT32_MIN;

	const bool negative = (((uint32)numerator ^ (uint32)denominator) & 0x80000000u) != 0;
	int32 top = numerator == INT32_MIN ? INT32_MAX : numerator;
	int32 bottom = denominator == INT32_MIN ? INT32_MAX : denominator;
	if (top < 0)
		top = -top;

	if (bottom < 0)
		bottom = -bottom;

	// the sum puts the quotient in the low bits of the mantissa, whose lowest bit is a 2^-17
	union {
		double value;
		uint64 bits;
	} converted;
	converted.value = (double)top / (double)bottom + 34359738368.0;
	if (((uint32)(converted.bits >> 32) & 0x000FFFFFu) != 0)
		return negative ? INT32_MIN : INT32_MAX;

	const uint32 magnitude = (uint32)converted.bits >> 1;
	return negative ? -(int32)magnitude : (int32)magnitude;
}

// The distance between two samples of the picture along an axis: the picture less its margin, over
// the whole of it, over the scale
int32 sampleStep(int32 scale, int32 length, int32 margin) {
	if (scale == 0x10000)
		return scale;

	const int32 whole = (int32)((uint32)length << 16);
	return divideFixed(divideFixed(whole - margin, whole), scale);
}

} // End of anonymous namespace

int32 fixedPointQuotient(int32 numerator, int32 denominator) {
	return divideFixed(numerator, denominator);
}

bool drawYuvScaled(const YuvSamples &samples, uint16 width, uint16 height, const Common::Rect &source, const Common::Rect &target,
		const Common::Rect &visible, Fixed xScale, Fixed yScale, Graphics::Surface &destination) {
	if ((destination.format.bytesPerPixel < 2 || destination.format.bytesPerPixel > 4) || xScale <= 0 || yScale <= 0 || visible.isEmpty() || height == 0)
		return false;

	static const YuvToRgb converter(1.0);

	// 16.16 positions of the first sample and the steps; the margins keep the last pixel inside the picture
	const int32 xStep = sampleStep(xScale, (int16)width, 98304);
	const int32 yStep = sampleStep(yScale, (int16)height, 0x10000);
	const int32 clipX = visible.left - target.left;
	const int32 clipY = visible.top - target.top;
	int32 startX = (int32)((uint32)source.left << 16) + clipX * xStep;
	int32 startY = (int32)((uint32)source.top << 16) + clipY * yStep;
	if (xScale != 0x10000)
		startX += 28672;

	if (yScale != 0x10000)
		startY += 28672;

	// the pixels are written in pairs that share a chroma sample, from the first one that lies on an
	// address that is a multiple of eight bytes (of four for the pixels of three bytes); a row of a few
	// pixels has no pairs. The pixels of 16 bits go in blocks of four, and the ones of 24 bits too, with
	// the ones that do not fill a block alone
	const int bytes = destination.format.bytesPerPixel;
	const int32 columns = visible.width();
	int32 head = columns;
	int32 pairs = 0;
	if (bytes == 4 && columns > 4) {
		head = (int32)(((uintptr)destination.getBasePtr(0, 0) >> 2) & 1);
		pairs = (columns - head) >> 1;
	} else if (bytes == 2 && columns > 10) {
		const int32 misalignment = (int32)(((uintptr)destination.getBasePtr(0, 0) >> 1) & 3);
		head = misalignment != 0 ? 4 - misalignment : 0;
		pairs = 2 * ((columns - head) >> 2);
	}

	const Graphics::PixelFormat &format = destination.format;
	int32 y = startY;
	for (int row = 0; row < visible.height() && row < destination.h; row++, y += yStep) {
		const int32 sourceRow = (int32)(int16)(y >> 16);
		byte *out = (byte *)destination.getBasePtr(0, row);
		int32 x = startX;

		// a row of 24 bits finds its own head: the pixels up to the first address of a multiple of four
		if (bytes == 3) {
			uintptr address = (uintptr)out;
			head = 0;
			while ((address & 3) != 0 && head != columns) {
				head++;
				address += 3;
			}

			pairs = 2 * ((columns - head) >> 2);
		}

		for (int column = 0; column < columns; column++, x += xStep) {
			// the second pixel of a pair has the chroma of the first
			const bool second = column >= head && column < head + 2 * pairs && ((column - head) & 1);
			const int32 chromaAt = second ? x - xStep : x;

			int luma, cb, cr;
			if (!samples.luma(sourceRow, x >> 16, luma) || !samples.chroma(sourceRow, chromaAt >> 17, cb, cr))
				continue;

			byte red, green, blue;
			converter.convert(luma, cb, cr, red, green, blue);
			if (bytes == 4) {
				*(uint32 *)(out + 4 * column) = format.RGBToColor(red, green, blue);
			} else if (bytes == 2) {
				*(uint16 *)(out + 2 * column) = (uint16)format.RGBToColor(red, green, blue);
			} else {
				out[3 * column] = blue;
				out[3 * column + 1] = green;
				out[3 * column + 2] = red;
			}
		}
	}

	return true;
}

namespace {

// The bytes of a picture of 'yuv2': the groups of four bytes hold the luma of a pixel, the blue
// chroma, the luma of the next pixel and the red chroma
class Yuv2Samples : public YuvSamples {
public:
	Yuv2Samples(const byte *data, uint32 size, int32 rowBytes) : _data(data), _size(size), _rowBytes(rowBytes) {}

	bool luma(int32 row, int32 column, int &value) const override {
		const int32 offset = row * _rowBytes + 2 * column;
		if (offset < 0 || (uint32)offset >= _size)
			return false;

		value = _data[offset];
		return true;
	}

	bool chroma(int32 row, int32 pair, int &cb, int &cr) const override {
		const int32 offset = row * _rowBytes + 4 * pair;
		if (offset < 0 || (uint32)offset + 3 >= _size)
			return false;

		cb = (int8)_data[offset + 1];
		cr = (int8)_data[offset + 3];
		return true;
	}

private:
	const byte *_data;
	uint32 _size;
	int32 _rowBytes;
};

} // End of anonymous namespace

bool drawYuv2Scaled(const byte *data, uint32 size, uint16 width, uint16 height, const ScaledDraw &draw, Graphics::Surface &destination) {
	if (height == 0)
		return false;

	// the rows hold the pairs of pixels in groups of four bytes
	const int32 evenWidth = width + (width & 1);
	const int32 rowBytes = (int16)(draw.dataSize ? draw.dataSize / (int16)height : 2 * evenWidth);
	return drawYuvScaled(Yuv2Samples(data, size, rowBytes), width, height, draw.source, draw.target, draw.visible, draw.xScale, draw.yScale, destination);
}

Image::Codec *createYuv2Codec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new Yuv2Qt(width, height, version);
}

} // End of namespace QuickTime
