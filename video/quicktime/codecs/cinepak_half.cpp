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

#include "video/quicktime/codecs/cinepak_half.h"

#include "common/endian.h"
#include "common/stream.h"
#include "common/util.h"

namespace QuickTime {

namespace {

uint32 readUint24(const byte *p) {
	return ((uint32)p[0] << 16) | ((uint32)p[1] << 8) | p[2];
}

void writeUint24(byte *p, uint32 value) {
	p[0] = (byte)(value >> 16);
	p[1] = (byte)(value >> 8);
	p[2] = (byte)value;
}

} // End of anonymous namespace

bool cutCinepakFrame(const byte *data, uint32 size, uint16 width, uint16 height, Common::Array<byte> &frame, Common::Array<CinepakStrip> *strips,
		uint &rows) {
	if (strips)
		strips->clear();

	// Blocks whose first byte is above 1 are not frames: they are skipped by their size.
	uint32 offset = 0;
	uint32 frameSize = 0;
	byte flags = 0;
	for (;;) {
		if (size - offset < 4)
			return false;

		flags = data[offset];
		frameSize = readUint24(data + offset + 1);
		if (frameSize > size - offset)
			return false;

		if (flags > 1) {
			// the module never leaves a block of size 0: it would loop on it for ever
			if (frameSize == 0)
				return false;

			offset += frameSize;
			if (offset < size)
				continue;

			return false;
		}

		break;
	}

	if (frameSize < kCinepakFrameHeaderSize)
		return false;

	const byte *header = data + offset;
	const int16 blocksWidth = (int16)READ_BE_UINT16(header + 4);
	const int16 stripCount = (int16)READ_BE_UINT16(header + 8);
	if (stripCount > (int)kCinepakMaxStrips)
		return false;

	if ((int16)(width + 3) / 4 != blocksWidth / 4)
		return false;

	frame.clear();
	frame.resize(kCinepakFrameHeaderSize);
	memcpy(frame.data(), header, kCinepakFrameHeaderSize);
	rows = 0;
	if (stripCount <= 0)
		return true;

	// the blocks of a row are those of the description; ScummVM needs a width that is a multiple of
	// four
	const uint16 codedWidth = (uint16)((width + 3u) & ~3u);

	int32 remaining = (int32)frameSize;
	const byte *strip = header + kCinepakFrameHeaderSize;
	const byte *end = data + size;
	uint stripsKept = 0;
	uint totalRows = 0;
	while (remaining > 0) {
		if (end - strip < (int)kCinepakStripHeaderSize)
			return false;

		const byte id = strip[0];
		const uint32 stripSize = readUint24(strip + 1);
		// the frame length counts its own header: a strip must also end inside the sample
		if (stripSize > (uint32)remaining || stripSize < kCinepakStripHeaderSize || stripSize > (uint32)(end - strip))
			return false;

		if (id == 0x10 || id == 0x11) {
			const int16 top = (int16)READ_BE_UINT16(strip + 4);
			const int16 left = (int16)READ_BE_UINT16(strip + 6);
			const int16 bottom = (int16)READ_BE_UINT16(strip + 8);
			const int16 right = (int16)READ_BE_UINT16(strip + 10);
			if (right - blocksWidth != left)
				return false;

			const int stripRows = (uint16)(bottom - top);
			if (stripRows % 4 != 0)
				return false;

			// the chunks: the unknown kinds are left out, a chunk that is too big for its strip
			// refuses the frame
			Common::Array<byte> chunks;
			uint32 chunkOffset = kCinepakStripHeaderSize;
			while (chunkOffset < stripSize) {
				if (stripSize - chunkOffset < kCinepakChunkHeaderSize)
					return false;

				const byte chunkId = strip[chunkOffset];
				const uint32 chunkSize = readUint24(strip + chunkOffset + 1);
				if (chunkSize < kCinepakChunkHeaderSize || chunkSize > stripSize - chunkOffset)
					return false;

				if ((chunkId >= 0x20 && chunkId <= 0x27) || (chunkId >= 0x30 && chunkId <= 0x32)) {
					const uint32 at = chunks.size();
					chunks.resize(at + chunkSize);
					memcpy(chunks.data() + at, strip + chunkOffset, chunkSize);
				}

				chunkOffset += chunkSize;
			}

			const uint32 newSize = kCinepakStripHeaderSize + chunks.size();
			const uint32 at = frame.size();
			frame.resize(at + kCinepakStripHeaderSize);
			byte *out = frame.data() + at;
			out[0] = id;
			writeUint24(out + 1, newSize);
			WRITE_BE_UINT16(out + 4, 0);
			WRITE_BE_UINT16(out + 6, 0);
			WRITE_BE_UINT16(out + 8, (uint16)stripRows);
			WRITE_BE_UINT16(out + 10, codedWidth);
			// ScummVM reads the strip length in 16 bits after a two byte id
			out[1] = 0;
			WRITE_BE_UINT16(out + 2, (uint16)MIN<uint32>(newSize, 0xFFFF));
			frame.resize(frame.size() + chunks.size());
			if (!chunks.empty())
				memcpy(frame.data() + at + kCinepakStripHeaderSize, chunks.data(), chunks.size());

			if (strips) {
				CinepakStrip kept;
				kept.id = id;
				kept.rows = (uint)stripRows;
				kept.chunks = at + kCinepakStripHeaderSize;
				kept.size = chunks.size();
				strips->push_back(kept);
			}

			stripsKept++;
			totalRows += stripRows;

			// the strips of a frame never cover more rows than the image has: the module would
			// write past its buffer
			if (totalRows > ((height + 3u) & ~3u))
				return false;
		}

		strip += stripSize;
		remaining -= (int32)stripSize;
		if (stripsKept >= (uint)stripCount)
			break;
	}

	WRITE_BE_UINT16(frame.data() + 8, (uint16)stripsKept);
	writeUint24(frame.data() + 1, frame.size());
	WRITE_BE_UINT16(frame.data() + 4, codedWidth);
	rows = totalRows;
	return true;
}

/**
 * The bytes of a frame; what is read past its end is 0.
 */
struct CinepakHalfCodec::Source {
	const byte *data;
	uint32 size;

	Source(const byte *bytes, uint32 count) : data(bytes), size(count) {}

	byte at(uint32 position) const { return position < size ? data[position] : 0; }

	uint32 be32(uint32 position) const {
		return ((uint32)at(position) << 24) | ((uint32)at(position + 1) << 16) | ((uint32)at(position + 2) << 8) | at(position + 3);
	}
};

/**
 * The mask bits of the vectors and of the codebook updates: a word of 32 bits is read when the bits
 * of the last one are used up, and its bits are taken from the top.
 */
struct CinepakHalfCodec::MaskReader {
	uint32 word;
	int countdown;

	MaskReader() : word(0), countdown(0) {}

	bool next(const Source &source, uint32 &position) {
		if (countdown-- <= 1) {
			word = source.be32(position);
			countdown = 32;
			position += 4;
		}

		const bool bit = (word & 0x80000000u) != 0;
		word <<= 1;
		return bit;
	}
};

namespace {

// Clamp to the range of a colour, as the table of the module does
inline byte clampColor(int value) {
	return (byte)CLIP<int>(value, 0, 255);
}

} // End of anonymous namespace

CinepakHalfCodec::CinepakHalfCodec(uint16 width, uint16 height) : _width(width), _height(height), _layout(kLayoutNone), _dither(nullptr), _rowBytes(0),
		_rows(0), _drawn(false) {
	memset(_books, 0, sizeof(_books));
}

void CinepakHalfCodec::setOutput(OutputType type, uint8 bitmapType) {
	Layout layout = kLayoutNone;
	if (type == kOutputBitmap) {
		switch (bitmapType) {
		case kBitmapIndex8:
			layout = kLayoutIndex8;
			break;
		case kBitmapRgb555:
			layout = kLayoutRgb555;
			break;
		case kBitmapRgb565:
			layout = kLayoutRgb565;
			break;
		case kBitmapRgb565Swapped:
			layout = kLayoutRgb565Swapped;
			break;
		case kBitmapRgb888:
			layout = kLayoutRgb888;
			break;
		case kBitmapBgr888:
			layout = kLayoutBgr888;
			break;
		default:
			break;
		}
	}

	if (layout != _layout || _picture.empty()) {
		_layout = layout;
		setUpPicture();
	}
}

Graphics::PixelFormat CinepakHalfCodec::getPixelFormat() const {
	switch (_layout) {
	case kLayoutRgb555:
		return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0);
	case kLayoutRgb565:
	case kLayoutRgb565Swapped:
		return Graphics::PixelFormat(2, 5, 6, 5, 0, 11, 5, 0, 0);
	case kLayoutRgb888:
		return Graphics::PixelFormat::createFormatRGB24();
	case kLayoutBgr888:
		return Graphics::PixelFormat::createFormatBGR24();
	default:
		return Graphics::PixelFormat::createFormatCLUT8();
	}
}

uint CinepakHalfCodec::pixelBytes() const {
	switch (_layout) {
	case kLayoutRgb555:
	case kLayoutRgb565:
	case kLayoutRgb565Swapped:
		return 2;
	case kLayoutRgb888:
	case kLayoutBgr888:
		return 3;
	default:
		return 1;
	}
}

void CinepakHalfCodec::setUpPicture() {
	_drawn = false;
	_surface.setPixels(nullptr);
	_picture.clear();
	if (_layout == kLayoutNone)
		return;

	// The module writes the rows with the stride below and the display reads them with the one of a
	// bitmap, a multiple of two bytes. The two agree unless the half of the width is odd, which
	// makes the picture slant.
	switch (_layout) {
	case kLayoutIndex8:
		_rowBytes = (_width + 1u) / 2;
		break;
	case kLayoutRgb888:
	case kLayoutBgr888:
		_rowBytes = (3u * _width + 1u) / 2;
		break;
	default:
		_rowBytes = _width;
		break;
	}

	const uint halfWidth = (_width + 1u) / 2;
	const uint displayStride = ((halfWidth * 8 * pixelBytes() + 15) & ~15u) / 8;
	_rows = (_height + 1u) / 2;

	// the surface counts in 16 bits
	if (halfWidth > 0x7FFF || displayStride > 0x7FFF || _rows > 0x7FFF)
		return;

	// The last block of a row writes up to a block past the end of the row, and the last block row
	// three rows past the picture
	const uint codedRows = ((_height + 3u) & ~3u) / 2;
	_picture.resize(MAX(_rowBytes, displayStride) * (codedRows + 3) + 16);
	memset(_picture.data(), 0, _picture.size());
	_surface.init(halfWidth, _rows, displayStride, _picture.data(), getPixelFormat());
}

void CinepakHalfCodec::buildEntry(Entry &entry, const Source &source, uint32 at, bool v1, bool grey) const {
	int luma[4];
	for (uint k = 0; k < 4; k++)
		luma[k] = source.at(at + k);

	const int u = grey ? 0 : (int8)source.at(at + 4);
	const int v = grey ? 0 : (int8)source.at(at + 5);

	// The colour of each of the four pixels of an entry of the larger codebook, or of the one pixel
	// of an entry of the smaller codebook, which takes the average of the four luminance values
	byte red[4], green[4], blue[4];
	const uint pixels = v1 ? 4 : 1;
	for (uint k = 0; k < pixels; k++) {
		const int y = v1 ? luma[k] : (luma[0] + luma[1] + luma[2] + luma[3]) >> 2;
		if (grey) {
			red[k] = green[k] = blue[k] = (byte)y;
		} else {
			red[k] = clampColor(y + 2 * v);
			green[k] = clampColor(y - (v + (u >> 1)));
			blue[k] = clampColor(y + 2 * u);
		}
	}

	// The writer of red, green and blue makes the blue of the first pixel of the larger codebook
	// from the second luminance value
	if (v1 && !grey && _layout == kLayoutRgb888)
		blue[0] = clampColor(luma[1] + 2 * u);

	memset(entry.pixels, 0, sizeof(entry.pixels));
	if (_layout == kLayoutIndex8) {
		// One pixel for each place of a block in the pattern of the dither: the planes are the rows
		// 0 and 1 or 2 and 3 of the pattern and the columns 0 and 1 or 2 and 3
		for (uint plane = 0; plane < 4; plane++) {
			const int rowBase = 2 * (plane >> 1);
			const int columnBase = 2 * (plane & 1);
			for (uint quadrant = 0; quadrant < 4; quadrant++) {
				const uint k = v1 ? quadrant : 0;
				const uint phase = DitherTable::plane(rowBase + (quadrant >> 1), columnBase + (quadrant & 1));
				entry.pixels[plane * 4 + quadrant] = _dither ? _dither->lookup(phase, DitherTable::cell(red[k], green[k], blue[k])) : 0;
			}
		}

		return;
	}

	for (uint k = 0; k < pixels; k++) {
		byte *out = entry.pixels + k * pixelBytes();
		switch (_layout) {
		case kLayoutRgb555:
			WRITE_UINT16(out, (uint16)(((red[k] >> 3) << 10) | ((green[k] >> 3) << 5) | (blue[k] >> 3)));
			break;
		case kLayoutRgb565:
			WRITE_UINT16(out, (uint16)(((red[k] >> 3) << 11) | ((green[k] >> 2) << 5) | (blue[k] >> 3)));
			break;
		case kLayoutRgb565Swapped: {
			const uint16 word = (uint16)(((red[k] >> 3) << 11) | ((green[k] >> 2) << 5) | (blue[k] >> 3));
			WRITE_UINT16(out, (uint16)((word << 8) | (word >> 8)));
			break;
		}
		case kLayoutRgb888:
			out[0] = red[k];
			out[1] = green[k];
			out[2] = blue[k];
			break;
		default:
			out[0] = blue[k];
			out[1] = green[k];
			out[2] = red[k];
			break;
		}
	}
}

void CinepakHalfCodec::buildEntries(Codebook &book, const Source &source, uint32 chunk, uint32 size) {
	const byte id = source.at(chunk);
	const bool inter = (id & 1) != 0;
	const bool v1 = (id & 2) != 0;
	const bool grey = (id & 4) != 0;
	const uint entrySize = grey ? 4 : 6;
	Entry *entries = v1 ? book.v1 : book.v4;
	uint32 position = chunk + kCinepakChunkHeaderSize;

	if (!inter) {
		// The entries of a key chunk replace the first ones; the module always builds at least one
		int count = (int)((size - kCinepakChunkHeaderSize) / entrySize);
		uint slot = 0;
		do {
			if (slot < 256)
				buildEntry(entries[slot], source, position, v1, grey);

			slot++;
			position += entrySize;
		} while (count-- > 1);

		return;
	}

	// The entries of an update chunk replace the ones that the mask names; a chunk of no entries
	// changes nothing
	if (size <= kCinepakChunkHeaderSize)
		return;

	MaskReader mask;
	for (uint slot = 0; slot < 256; slot++) {
		if (mask.next(source, position)) {
			buildEntry(entries[slot], source, position, v1, grey);
			position += entrySize;
		}
	}
}

void CinepakHalfCodec::putV4(uint32 block, const byte index[4], uint plane, const Codebook &book) {
	const uint size = pixelBytes();
	for (uint quadrant = 0; quadrant < 4; quadrant++) {
		const uint32 at = block + (quadrant & 1) * size + (quadrant >> 1) * _rowBytes;
		if (at + size > _picture.size())
			continue;

		const Entry &entry = book.v4[index[quadrant]];
		if (_layout == kLayoutIndex8)
			_picture[at] = entry.pixels[plane * 4 + quadrant];
		else
			memcpy(&_picture[at], entry.pixels, size);
	}
}

void CinepakHalfCodec::putV1(uint32 block, byte index, uint plane, const Codebook &book) {
	const uint size = pixelBytes();
	const Entry &entry = book.v1[index];
	for (uint row = 0; row < 2; row++) {
		const uint32 at = block + row * _rowBytes;
		if (at + 2 * size > _picture.size())
			continue;

		memcpy(&_picture[at], entry.pixels + (_layout == kLayoutIndex8 ? plane * 4 + row * 2 : row * 2 * size), 2 * size);
	}
}

void CinepakHalfCodec::drawVectors(const Source &source, uint32 chunk, uint32 firstRow, uint rows, const Codebook &book) {
	const byte id = source.at(chunk);
	const uint blocksPerRow = (_width + 3u) >> 2;
	const uint blockRows = (rows + 3u) >> 2;
	const uint step = 2 * pixelBytes();
	// The module tests the lowest bit of the width, not the remainder of the blocks, to find out
	// whether the last block of a row writes past the end of the row
	const bool overhang = (_width & 1) != 0;
	const uint restored = _layout == kLayoutIndex8 ? 2 : (pixelBytes() == 3 ? 3 : 1);

	MaskReader mask;
	uint32 position = chunk + kCinepakChunkHeaderSize;
	uint32 blockRow = firstRow * _rowBytes;
	// A strip that starts on a row of the pattern of the dither that is not the first one of a
	// group of four starts with the planes of the rows 2 and 3
	uint firstPlane = (firstRow & 3) == 0 ? 0 : 2;
	for (uint row = 0; row < blockRows; row++) {
		byte saved[2][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}};
		bool lastSkipped = false;
		uint32 block = blockRow;
		for (uint column = 0; column < blocksPerRow; column++) {
			if (overhang && column + 1 == blocksPerRow) {
				// the last block reaches into the first pixels of the two rows below: they are kept
				for (uint k = 0; k < 2; k++) {
					for (uint b = 0; b < 4; b++) {
						const uint32 at = blockRow + (k + 1) * _rowBytes + b;
						saved[k][b] = at < _picture.size() ? _picture[at] : 0;
					}
				}
			}

			const uint plane = firstPlane + (column & 1);
			lastSkipped = false;
			bool coded = true;
			bool four = false;
			if (id == 0x31) {
				coded = mask.next(source, position);
				if (coded)
					four = mask.next(source, position);
			} else if (id == 0x30) {
				four = mask.next(source, position);
			}

			if (!coded) {
				lastSkipped = true;
			} else if (four) {
				const byte index[4] = {source.at(position), source.at(position + 1), source.at(position + 2), source.at(position + 3)};
				putV4(block, index, plane, book);
				position += 4;
			} else {
				putV1(block, source.at(position), plane, book);
				position += 1;
			}

			block += step;
		}

		if (overhang && !lastSkipped) {
			for (uint k = 0; k < 2; k++) {
				for (uint b = 0; b < restored; b++) {
					const uint32 at = blockRow + (k + 1) * _rowBytes + b;
					if (at < _picture.size())
						_picture[at] = saved[k][b];
				}
			}
		}

		blockRow += 2 * _rowBytes;
		firstPlane ^= 2;
	}
}

void CinepakHalfCodec::drawStrip(const Source &source, const CinepakStrip &strip, uint32 firstRow, Codebook &book) {
	uint32 at = strip.chunks;
	const uint32 end = strip.chunks + strip.size;
	while (at + kCinepakChunkHeaderSize <= end) {
		const byte id = source.at(at);
		const uint32 size = ((uint32)source.at(at + 1) << 16) | ((uint32)source.at(at + 2) << 8) | source.at(at + 3);
		if (size < kCinepakChunkHeaderSize || size > end - at)
			break;

		if (id >= 0x20 && id <= 0x27)
			buildEntries(book, source, at, size);
		else if (id >= 0x30 && id <= 0x32)
			drawVectors(source, at, firstRow, strip.rows, book);

		at += size;
	}
}

const Graphics::Surface *CinepakHalfCodec::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (size == 0 || stream.read(sample.data(), size) != size)
		return _drawn ? &_surface : nullptr;

	Common::Array<byte> frame;
	Common::Array<CinepakStrip> strips;
	uint rows = 0;
	if (!cutCinepakFrame(sample.data(), size, _width, _height, frame, &strips, rows))
		return nullptr;

	// no strips: nothing is drawn
	if (strips.empty())
		return _drawn ? &_surface : nullptr;

	// no picture: the module writes no half size pictures for the layout, or the picture is too
	// large to hold; an indexed display needs the table to dither with
	if (_layout == kLayoutNone || _picture.empty() || (_layout == kLayoutIndex8 && !_dither))
		return nullptr;

	const Source source(frame.data(), frame.size());
	const bool key = frame[0] == 0;
	uint32 firstRow = 0;
	for (uint i = 0; i < strips.size(); i++) {
		// a strip of a key frame that continues the one before it starts from its codebooks
		if (key && strips[i].id == 0x11 && i > 0)
			_books[i] = _books[i - 1];

		drawStrip(source, strips[i], firstRow, _books[i]);
		firstRow += strips[i].rows / 2;
	}

	_drawn = true;
	return &_surface;
}

} // End of namespace QuickTime
