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
#include "image/codecs/qtrle.h"

namespace QuickTime {

namespace {

// Where the data of a sample starts and which lines it changes, as the module reads the headers.
struct RleHeader {
	uint32 dataOffset;
	uint16 startLine;
	uint16 lines;
	bool empty; // the sample changes nothing
	RleHeader() : dataOffset(0), startLine(0), lines(0), empty(true) {}
};

// The shape of the code units of a depth: the module reads a row as units of this many bytes.
struct RleUnits {
	uint unitBytes;
	uint unitsPerRow;
	uint pixelsPerUnit;
};

RleUnits unitsOf(uint depth, uint width) {
	RleUnits units;
	const uint32 packedRowBytes = (((uint32)depth * width + 31u) & 0xFFFFFFE7u) >> 3;
	switch (depth) {
	case 2:
		units.unitBytes = 4;
		units.unitsPerRow = packedRowBytes >> 2;
		units.pixelsPerUnit = 16;
		break;
	case 4:
		units.unitBytes = 4;
		units.unitsPerRow = packedRowBytes >> 2;
		units.pixelsPerUnit = 8;
		break;
	case 8:
		units.unitBytes = 4;
		units.unitsPerRow = packedRowBytes >> 2;
		units.pixelsPerUnit = 4;
		break;
	case 16:
		units.unitBytes = 2;
		units.unitsPerRow = packedRowBytes >> 1;
		units.pixelsPerUnit = 1;
		break;
	case 24:
		units.unitBytes = 3;
		units.unitsPerRow = width;
		units.pixelsPerUnit = 1;
		break;
	default: // 32 bits
		units.unitBytes = 4;
		units.unitsPerRow = width;
		units.pixelsPerUnit = 1;
		break;
	}
	return units;
}

/**
 * Animation (QuickTime RLE) through the ScummVM decoder for every depth but one bit.
 *
 * The module and the decoder read the headers differently and end a row
 * differently, so the sample is rewritten in the form the decoder takes (one
 * header, rows that end with the end-of-row code, only the rows the module
 * would draw) while it is checked the way the module checks it. The module has
 * a decoder of its own for the one bit depth, which the ScummVM one does not
 * follow.
 */
class RleQt : public QtCodec {
public:
	RleQt(uint16 width, uint16 height, uint16 depth, bool rawRunDefect, bool uncheckedRuns);
	~RleQt() override {
		_indexes.free();
		_picture.free();
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override;

	void setOutput(OutputType type, uint8 bitmapType) override;
	void setSegmentRows(uint rows) override { _segmentRows = rows; }
	void adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) override;

private:
	void markUnits(Common::Array<byte> &repeated, uint row, uint column, uint count, bool value) const;
	void markDither(Common::Array<byte> &offsets, uint row, uint column, uint count, uint startLine) const;
	void ditherFromOffsets(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) const;
	bool parseHeader(const byte *data, uint32 size, RleHeader &header) const;
	bool buildRows(const byte *data, uint32 size, const RleHeader &header, Common::Array<byte> &out, uint &rows, Common::Array<byte> &repeated,
			Common::Array<byte> &offsets) const;
	const Graphics::Surface *decodeOneBit(const byte *data, uint32 size, const RleHeader &header);
	const Graphics::Surface *decodeUnchecked(const byte *data, uint32 size, const RleHeader &header);
	void storePixel(int64 position, uint32 value);
	const Graphics::Surface *expandBits();

	uint16 _width;
	uint16 _height;
	uint16 _depth;
	bool _oneBit;
	bool _rawRunDefect;
	bool _unchecked;       // the decoder of QuickTime 3 and later: the codes are followed wherever they lead
	uint8 _bitmapOutput; // the bitmap type that the frames are written for, 0 for raw output
	RleUnits _units;
	Common::Array<byte> _repeated; // 8 bit data: the units that a run repeated, per row, until they are drawn again
	Common::Array<byte> _ditherOffsets; // 256 colour display: per pixel, the row of the sample that began the pattern of its dither, modulo 4
	bool _ditherOffsetsUsed;
	uint _segmentRows;   // the rows of a segment of 64 KiB of the bitmap, 0 for none
	Common::ScopedPtr<Image::QTRLEDecoder> _decoder;
	Common::Array<byte> _bits;  // one bit depth: the packed image
	Graphics::Surface _indexes; // one bit depth: the image as palette indexes
	Graphics::Surface _picture; // the image of the decoder that follows the codes unchecked
	const Graphics::Surface *_last;
};

RleQt::RleQt(uint16 width, uint16 height, uint16 depth, bool rawRunDefect, bool uncheckedRuns) : _width(width), _height(height), _depth(depth),
		_oneBit(depth == 1 || depth == 33), _rawRunDefect(rawRunDefect), _unchecked(false), _bitmapOutput(0), _ditherOffsetsUsed(false), _segmentRows(0), _last(nullptr) {
	_units.unitBytes = 0;
	_units.unitsPerRow = 0;
	_units.pixelsPerUnit = 1;
	const uint16 pixelDepth = depth > 32 ? depth - 32 : depth;
	if (_oneBit) {
		const uint rowBytes = ((width + 31u) & ~31u) >> 3;
		_bits.resize(rowBytes * height);
		memset(_bits.data(), 0, _bits.size());
		_indexes.create(width, height, Graphics::PixelFormat::createFormatCLUT8());
		return;
	}

	_depth = pixelDepth;
	_units = unitsOf(pixelDepth, width);
	if (pixelDepth == 8) {
		_repeated.resize(_units.unitsPerRow * height);
		memset(_repeated.data(), 0, _repeated.size());
	}

	// the decoder lays its rows out with whole units
	const uint codedWidth = _units.pixelsPerUnit > 1 ? _units.unitsPerRow * _units.pixelsPerUnit : width;
	_decoder.reset(new Image::QTRLEDecoder(codedWidth, height, pixelDepth));

	if (uncheckedRuns && (pixelDepth == 8 || pixelDepth == 16 || pixelDepth == 24 || pixelDepth == 32)) {
		_unchecked = true;
		_picture.create(width, height, _decoder->getPixelFormat());
		memset(_picture.getPixels(), 0, (size_t)_picture.pitch * height);
	}
}

Graphics::PixelFormat RleQt::getPixelFormat() const {
	return _oneBit ? Graphics::PixelFormat::createFormatCLUT8() : _decoder->getPixelFormat();
}

bool RleQt::parseHeader(const byte *data, uint32 size, RleHeader &header) const {
	if (size < 6)
		return false;

	// chunks with the top bit of their size set are not images: they are skipped
	uint32 offset = 0;
	uint32 remaining = size;
	uint32 chunkSize = 0;
	do {
		if (size - offset < 6)
			return false;

		const uint32 word = READ_BE_UINT32(data + offset);
		chunkSize = word & 0xFFFFFF;
		if ((int32)word >= 0)
			break;

		// the module never leaves a chunk of size 0: it would loop on it for ever
		if (chunkSize == 0 || chunkSize > remaining)
			return false;

		remaining -= chunkSize;
		offset += chunkSize;
	} while (remaining >= 6);

	if (size - offset < 6 || remaining < chunkSize)
		return false;

	const uint16 headerLength = READ_BE_UINT16(data + offset + 4);
	uint32 headerSize;
	if (headerLength < 8) {
		if (headerLength != 0)
			return false;

		headerSize = 6;
		header.startLine = 0;
		header.lines = _height;
	} else {
		headerSize = (uint32)headerLength + 6;
		if (size - offset < 12)
			return false;

		header.startLine = READ_BE_UINT16(data + offset + 6);
		if (header.startLine > _height)
			return false;

		const uint16 lineCount = READ_BE_UINT16(data + offset + 10);
		uint32 rowsLeft = _height - header.startLine;
		if (rowsLeft >= lineCount)
			rowsLeft = lineCount;

		header.lines = (uint16)rowsLeft;
	}

	if (offset + headerSize >= size)
		return false;

	header.dataOffset = offset + headerSize;
	header.empty = data[header.dataOffset] == 0 || header.lines == 0;
	return true;
}

// Copies the rows of the sample in the canonical form after checking that they stay inside the rows
// of the image.
bool RleQt::buildRows(const byte *data, uint32 size, const RleHeader &header, Common::Array<byte> &out, uint &rows, Common::Array<byte> &repeated,
		Common::Array<byte> &offsets) const {
	const uint unitBytes = _units.unitBytes;
	uint32 pos = header.dataOffset;
	rows = 0;

	while (rows < header.lines) {
		if (pos >= size)
			return false;

		uint code = data[pos++];
		if (code == 0)
			break; // the module stops here: the rows that follow are not changed

		out.push_back((byte)code);
		uint column = code - 1;
		for (;;) {
			if (column > _units.unitsPerRow || pos >= size)
				return false;

			code = data[pos++];
			if ((int8)code > 0) {
				if (column + code > _units.unitsPerRow || pos + code * unitBytes > size)
					return false;

				out.push_back((byte)code);
				for (uint i = 0; i < code * unitBytes; i++)
					out.push_back(data[pos + i]);

				markUnits(repeated, header.startLine + rows, column, code, false);
				markDither(offsets, header.startLine + rows, column, code, header.startLine);
				pos += code * unitBytes;
				column += code;
			} else if (code == 0) {
				if (pos >= size)
					return false;

				code = data[pos++];
				if (code == 0) {
					out.push_back(0xFF);
					break;
				}

				out.push_back(0);
				out.push_back((byte)code);
				column += code - 1;
			} else if (code == 0xFF) {
				out.push_back(0xFF);
				break;
			} else {
				const uint count = (uint8)(0 - code);
				if (column + count > _units.unitsPerRow || pos + unitBytes > size)
					return false;

				if (_depth == 2 || _depth == 4) {
					// the ScummVM decoder takes the repeated unit of these depths wrongly: it is
					// written out
					for (uint left = count; left != 0;) {
						const uint piece = MIN<uint>(left, 127);
						out.push_back((byte)piece);
						for (uint n = 0; n < piece; n++) {
							for (uint i = 0; i < unitBytes; i++)
								out.push_back(data[pos + i]);
						}

						left -= piece;
					}
				} else {
					out.push_back((byte)code);
					for (uint i = 0; i < unitBytes; i++)
						out.push_back(data[pos + i]);
				}

				markUnits(repeated, header.startLine + rows, column, count, true);
				markDither(offsets, header.startLine + rows, column, count, header.startLine);
				pos += unitBytes;
				column += count;
			}
		}

		rows++;
	}

	return true;
}

void RleQt::markUnits(Common::Array<byte> &repeated, uint row, uint column, uint count, bool value) const {
	if (repeated.empty() || row >= _height)
		return;

	for (uint unit = column; unit < column + count && unit < _units.unitsPerRow; unit++)
		repeated[row * _units.unitsPerRow + unit] = value;
}

void RleQt::setOutput(OutputType type, uint8 bitmapType) {
	_bitmapOutput = type == kOutputBitmap ? bitmapType : 0;
	if (_bitmapOutput == kBitmapIndex8 && !_oneBit && !_unchecked && _depth >= 8 && _ditherOffsets.empty()) {
		_ditherOffsets.resize((uint)_width * _height);
		memset(_ditherOffsets.data(), 0, _ditherOffsets.size());
	}
}

// A module that writes the bitmap of a display of 256 colours counts the four rows of the pattern of the dither from the first
// row of the sample, so the pixels that a sample draws take the pattern of the row where the sample starts. It decodes one
// segment of the bitmap per call, so the count starts again at the first row of every segment.
void RleQt::markDither(Common::Array<byte> &offsets, uint row, uint column, uint count, uint startLine) const {
	if (offsets.empty() || row >= _height)
		return;

	const uint offset = (_segmentRows ? MAX<uint>(startLine, row - row % _segmentRows) : startLine) & 3;

	const uint first = column * _units.pixelsPerUnit;
	const uint end = MIN<uint>((column + count) * _units.pixelsPerUnit, _width);
	for (uint x = first; x < end; x++)
		offsets[row * _width + x] = (byte)offset;
}

// The pixels that a sample drew are dithered again with the pattern that starts at the row of the sample: the display that the converter made
// took the pattern from the top of the picture.
void RleQt::ditherFromOffsets(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) const {
	for (uint offset = 1; offset < 4; offset++) {
		const int first = MAX<int>(top, offset);
		bool used = false;
		for (int y = first; y < bottom && y < (int)_height && !used; y++) {
			for (int x = 0; x < (int)_width && x < display.w && !used; x++)
				used = _ditherOffsets[(uint)y * _width + (uint)x] == offset;
		}

		if (!used)
			continue;

		// the rows from the offset on, converted as if they began the picture
		const Graphics::Surface lowered = frame.getSubArea(Common::Rect(0, offset, MIN<int>(frame.w, display.w), MIN<int>(frame.h, _height)));
		Graphics::Surface made;
		made.create(lowered.w, lowered.h, display.format);
		converter.convert(lowered, info, made, 0, made.h);

		for (int y = first; y < bottom && y < (int)_height && y - (int)offset < made.h; y++) {
			for (int x = 0; x < made.w && x < (int)_width; x++) {
				if (_ditherOffsets[(uint)y * _width + (uint)x] == offset)
					*(byte *)display.getBasePtr(x, y) = *(const byte *)made.getBasePtr(x, y - offset);
			}
		}

		made.free();
	}
}

// The module of 2.12 writes the bitmap of a display of red, green, blue bytes from 8 bit data with
// a repeated run of units through a register that only holds the low word of the third colour: the
// third pixel of every repeated unit keeps the blue byte of the first one.
void RleQt::adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) {
	if (_ditherOffsetsUsed && display.format.bytesPerPixel == 1) {
		ditherFromOffsets(display, frame, info, converter, top, bottom);
		return;
	}

	const bool direct24 = _bitmapOutput == kBitmapRgb888 || _bitmapOutput == kBitmapBgr888;
	if (!_rawRunDefect || _repeated.empty() || !direct24 || display.format.bytesPerPixel != 3)
		return;

	// the byte that is wrong is the third one of the pixel in memory: blue for RGB, red for BGR
	for (int y = top; y < bottom && y < (int)_height; y++) {
		for (uint unit = 0; unit < _units.unitsPerRow; unit++) {
			const int x = (int)(unit * 4);
			if (!_repeated[y * _units.unitsPerRow + unit] || x + 2 >= display.w)
				continue;

			byte *first = (byte *)display.getBasePtr(x, y);
			first[3 * 2 + 2] = first[2];
		}
	}
}

const Graphics::Surface *RleQt::decodeOneBit(const byte *data, uint32 size, const RleHeader &header) {
	// the data is made of words: the low byte starts a row (bit 7) and says how many words to leave
	// behind, the high byte is a count: up to 127 words are copied, 0xFF does nothing, the others
	// repeat the next word
	const uint rowBytes = ((_width + 31u) & ~31u) >> 3;
	const uint wordsPerRow = rowBytes / 2;
	uint32 pos = header.dataOffset;
	int64 row = (int64)header.startLine - 1;
	uint column = 0;
	uint started = 0;

	for (;;) {
		if (pos + 2 > size)
			return nullptr;

		const uint low = data[pos];
		const uint high = data[pos + 1];
		pos += 2;
		if (low & 0x80) {
			if ((low | (high << 8)) == 0x80)
				break;

			if (++started > header.lines)
				break;

			row++;
			column = 0;
		} else if (row < (int64)header.startLine) {
			return nullptr;
		}

		column += low & 0x7F;
		if (high & 0x80) {
			const uint count = (uint8)(0 - high);
			if (count == 1)
				continue;

			if (pos + 2 > size || column + count > wordsPerRow)
				return nullptr;

			byte *dst = _bits.data() + row * rowBytes + column * 2;

			const byte valueLow = data[pos];
			const byte valueHigh = data[pos + 1];
			pos += 2;
			// the module writes a repeated word through 32 bit stores: the second word of a pair is
			// the upper half of a register
			const byte upperLow = _rawRunDefect ? 0 : valueLow;
			const byte upperHigh = _rawRunDefect ? 0 : valueHigh;
			uint i = 0;
			if (count & 1) {
				dst[0] = valueLow;
				dst[1] = valueHigh;
				dst += 2;
				i = 1;
			}

			for (; i < count; i += 2) {
				dst[0] = valueLow;
				dst[1] = valueHigh;
				dst[2] = upperLow;
				dst[3] = upperHigh;
				dst += 4;
			}

			column += count;
		} else {
			if (pos + 2 * high > size || column + high > wordsPerRow)
				return nullptr;

			memcpy(_bits.data() + row * rowBytes + column * 2, data + pos, 2 * high);
			pos += 2 * high;
			column += high;
		}
	}

	return expandBits();
}

const Graphics::Surface *RleQt::expandBits() {
	const uint rowBytes = ((_width + 31u) & ~31u) >> 3;
	for (uint y = 0; y < _height; y++) {
		const byte *src = _bits.data() + y * rowBytes;
		byte *out = (byte *)_indexes.getBasePtr(0, y);
		for (uint x = 0; x < _width; x++)
			out[x] = (src[x >> 3] >> (7 - (x & 7))) & 1;
	}

	return &_indexes;
}

// The bytes that a sample does not have read as zeros.
static inline byte sampleByte(const byte *data, uint32 size, uint32 at) {
	return at < size ? data[at] : 0;
}

// A pixel of the image counted from its first one: what falls outside the image is not kept.
void RleQt::storePixel(int64 position, uint32 value) {
	if (position < 0 || position >= (int64)_width * _height)
		return;

	byte *pixel = (byte *)_picture.getBasePtr((int)(position % _width), (int)(position / _width));
	switch (_picture.format.bytesPerPixel) {
	case 1:
		*pixel = (byte)value;
		break;
	case 2:
		*(uint16 *)(void *)pixel = (uint16)value;
		break;
	case 3:
		pixel[0] = (byte)value;
		pixel[1] = (byte)(value >> 8);
		pixel[2] = (byte)(value >> 16);
		break;
	default:
		*(uint32 *)(void *)pixel = value;
		break;
	}
}

// QuickTime 3 and later follow the codes of a row wherever they lead: a run that goes past the end
// of its row goes on into the next one (the image is one run of memory) and the data that the
// sample does not have reads as zeros. The first byte of a row is the number of units to leave
// behind; then come runs, a count above 0 of units to copy, a count below -1 of one unit to
// repeat, 0 followed by more units to leave behind (0 ends the row), and -1 to end the row. A row
// that starts with 0 ends the sample.
const Graphics::Surface *RleQt::decodeUnchecked(const byte *data, uint32 size, const RleHeader &header) {
	const uint depth = _depth;
	const uint unitBytes = _units.unitBytes;
	const uint pixelsPerUnit = _units.pixelsPerUnit;
	const int64 width = _width;
	const int64 tailPixels = width & 3;
	const Graphics::PixelFormat &format = _picture.format;
	uint32 pos = header.dataOffset;

	int64 rowStart = (int64)header.startLine * width;
	for (uint row = 0; row < header.lines; row++) {
		if (sampleByte(data, size, pos) == 0)
			break;

		int64 destination = rowStart;
		const int64 tailStart = rowStart + (width & ~(int64)3);
		uint skip = sampleByte(data, size, pos);
		pos++;

		for (;;) {
			destination += (int64)pixelsPerUnit * ((int64)skip - 1);
			int code = (int8)sampleByte(data, size, pos);
			pos++;

			while (code != 0 && code != -1) {
				const uint units = code > 0 ? (uint)code : (uint)-code;
				uint32 repeated[4] = {0, 0, 0, 0};
				uint repeatedPixels = 0;

				for (uint unit = 0; unit < units; unit++) {
					uint32 pixels[4];
					uint count = 1;

					if (code < 0 && unit > 0) {
						memcpy(pixels, repeated, sizeof(pixels));
						count = repeatedPixels;
					} else {
						if (depth == 8) {
							for (uint i = 0; i < 4; i++)
								pixels[i] = sampleByte(data, size, pos + i);

							count = 4;
						} else if (depth == 16) {
							pixels[0] = ((uint32)sampleByte(data, size, pos) << 8) | sampleByte(data, size, pos + 1);
						} else if (depth == 24) {
							pixels[0] = format.RGBToColor(sampleByte(data, size, pos), sampleByte(data, size, pos + 1),
								sampleByte(data, size, pos + 2));
						} else {
							pixels[0] = format.ARGBToColor(sampleByte(data, size, pos), sampleByte(data, size, pos + 1),
								sampleByte(data, size, pos + 2), sampleByte(data, size, pos + 3));
						}

						pos += unitBytes;
						if (code < 0) {
							memcpy(repeated, pixels, sizeof(pixels));
							repeatedPixels = count;
						}
					}

					// the last unit of a run is cut at the end of a row that ends inside a unit
					// of 4 pixels
					if (unit + 1 == units && depth == 8 && destination == tailStart && tailPixels != 0)
						count = (uint)tailPixels;

					for (uint i = 0; i < count; i++)
						storePixel(destination + i, pixels[i]);

					destination += count;
				}

				code = (int8)sampleByte(data, size, pos);
				pos++;
			}

			if (code == -1)
				break;

			skip = sampleByte(data, size, pos);
			pos++;
			if (skip == 0)
				break;
		}

		rowStart += width;
	}

	return &_picture;
}

const Graphics::Surface *RleQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (stream.read(sample.data(), size) != size)
		return nullptr;

	RleHeader header;
	if (!parseHeader(sample.data(), size, header))
		return nullptr;

	if (_oneBit) {
		if (header.empty)
			return expandBits();

		_last = decodeOneBit(sample.data(), size, header);
		return _last;
	}

	if (_unchecked) {
		_last = header.empty ? &_picture : decodeUnchecked(sample.data(), size, header);
		return _last;
	}

	if (header.empty) {
		if (!_last) {
			// the first sample draws nothing: the decoder still has to make the image
			static const byte nothing[4] = {0, 0, 0, 0};
			Common::MemoryReadStream empty(nothing, sizeof(nothing));
			_last = _decoder->decodeFrame(empty);
		}

		return _last;
	}

	Common::Array<byte> frame;
	frame.resize(14);
	uint rows = 0;
	Common::Array<byte> repeated = _repeated;
	Common::Array<byte> offsets = _ditherOffsets;
	if (!buildRows(sample.data(), size, header, frame, rows, repeated, offsets))
		return nullptr;

	_repeated = repeated;
	_ditherOffsets = offsets;
	_ditherOffsetsUsed = false;
	for (uint i = 0; i < _ditherOffsets.size() && !_ditherOffsetsUsed; i++)
		_ditherOffsetsUsed = _ditherOffsets[i] != 0;

	WRITE_BE_UINT32(frame.data(), frame.size());
	WRITE_BE_UINT16(frame.data() + 4, 8);
	WRITE_BE_UINT16(frame.data() + 6, header.startLine);
	WRITE_BE_UINT16(frame.data() + 8, 0);
	WRITE_BE_UINT16(frame.data() + 10, (uint16)rows);
	WRITE_BE_UINT16(frame.data() + 12, 0);

	Common::MemoryReadStream frameStream(frame.data(), frame.size());
	_last = _decoder->decodeFrame(frameStream);
	return _last;
}

} // End of anonymous namespace

Image::Codec *createRleCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new RleQt(width, height, depth, (profile.releaseMask & kProfileRle32RawRuns) != 0 && version >= kVersion2_12, version >= kVersion3_0);
}

} // End of namespace QuickTime
