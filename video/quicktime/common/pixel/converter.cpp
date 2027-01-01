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

#include "video/quicktime/common/pixel/converter.h"

#include "common/endian.h"
#include "common/util.h"

namespace QuickTime {

void PixelChannel::init(const Graphics::PixelFormat &format, int which) {
	const uint8 shiftOf[4] = {format.aShift, format.rShift, format.gShift, format.bShift};
	const uint bitsOf[4] = {format.aBits(), format.rBits(), format.gBits(), format.bBits()};
	shift = shiftOf[which];
	bits = (uint8)bitsOf[which];

	if (bits >= 8)
		return;

	for (uint v = 0; v < (1u << bits); v++) {
		byte a, r, g, b;
		format.colorToARGB((uint32)v << shift, a, r, g, b);
		table[v] = which == 0 ? a : (which == 1 ? r : (which == 2 ? g : b));
	}
}

namespace {

const uint16 kBlackCell = 0;
const uint16 kWhiteCell = DitherTable::kCells - 1;

// The 4x4 ordered dither of the 1 bit display: for each of the 17 levels of grey, the bits of four
// rows, the first pixel of a row in the top bit
const byte kMonoPatterns[17][4] = {
	{ 0x00, 0x00, 0x00, 0x00 }, { 0x00, 0x80, 0x00, 0x00 }, { 0x00, 0x80, 0x00, 0x20 }, { 0x00, 0xA0, 0x00, 0x20 },
	{ 0x00, 0xA0, 0x00, 0xA0 }, { 0x40, 0xA0, 0x00, 0xA0 }, { 0x40, 0xA0, 0x10, 0xA0 }, { 0x50, 0xA0, 0x10, 0xA0 },
	{ 0x50, 0xA0, 0x50, 0xA0 }, { 0x50, 0xE0, 0x50, 0xA0 }, { 0x50, 0xE0, 0x50, 0xB0 }, { 0x50, 0xF0, 0x50, 0xB0 },
	{ 0x50, 0xF0, 0x50, 0xF0 }, { 0xD0, 0xF0, 0x50, 0xF0 }, { 0xD0, 0xF0, 0x70, 0xF0 }, { 0xF0, 0xF0, 0x70, 0xF0 },
	{ 0xF0, 0xF0, 0xF0, 0xF0 }
};

// The pattern row that the pixel rows 0 to 3 take
const byte kMonoPatternRow[4] = { 1, 0, 3, 2 };

inline uint32 readPixel(const byte *p, uint bytesPerPixel) {
	switch (bytesPerPixel) {
	case 1:
		return *p;
	case 2:
		return READ_UINT16(p);
	case 3:
		return READ_UINT24(p);
	default:
		return READ_UINT32(p);
	}
}

inline void writePixel(byte *p, uint bytesPerPixel, uint32 value) {
	switch (bytesPerPixel) {
	case 1:
		*p = (byte)value;
		break;
	case 2:
		WRITE_UINT16(p, value);
		break;
	case 3:
		WRITE_UINT24(p, value);
		break;
	default:
		WRITE_UINT32(p, value);
		break;
	}
}

// The grey that the 1 bit display makes of a colour: nine parts of green, five of red and two of
// blue
inline byte monoGrey(byte red, byte green, byte blue) {
	return (byte)((9 * green + 5 * red + 2 * blue) / 16);
}

// The level of grey, 0 to 16, of a colour cell: it selects the pattern of the ordered dither
uint monoLevel(uint16 cell) {
	uint red = ((cell >> 9) & 0x1F) << 3;
	uint green = ((cell >> 4) & 0x1F) << 3;
	uint blue = (cell & 0x0F) << 4;
	uint weighted = 3 * (2 * (green | (green >> 5)) + (red | (red >> 5))) + (blue | (blue >> 4));
	uint level = weighted / 150;

	if (level != 0 && weighted % 150 == 0)
		level--;

	return level;
}

// The 2 bit display has no colours: the driver of the original picks the nearest of four greys by
// the luminance
inline byte greyLevel(byte red, byte green, byte blue) {
	uint luminance = (red * 299 + green * 587 + blue * 114) / 1000;
	return (byte)((luminance + 42) / 85);
}

// The key of the dither table for a pixel of 1 bit data: set bits are black, clear bits white
inline uint16 oneBitCell(uint bit) {
	return bit ? kBlackCell : kWhiteCell;
}

// Data of 16 bits is a word of 5-5-5 colours and a top bit that the colour does not use
inline bool isWordData(const Graphics::PixelFormat &format) {
	return format.bytesPerPixel == 2 && format.rBits() == 5 && format.gBits() == 5 && format.bBits() == 5;
}

} // End of anonymous namespace

FrameConverter::FrameConverter(const DisplayModel &display, Version version) :
		_display(display), _version(version), _dither(0), _output(kOutputDirect), _tableSize(0), _tableDepth(0), _tableValid(false) {
	memset(_tablePalette, 0, sizeof(_tablePalette));
	memset(_phaseTable, 0, sizeof(_phaseTable));
	memset(_colorTable, 0, sizeof(_colorTable));
	memset(_greyTable, 0, sizeof(_greyTable));

	switch (display.depth) {
	case 1:
		_output = kOutputMono;
		break;
	case 2:
		_output = kOutputGrey;
		break;
	case 4:
	case 8:
		_output = kOutputDithered;
		buildDither();
		break;
	default:
		_output = kOutputDirect;
		break;
	}
}

FrameConverter::~FrameConverter() {
	delete _dither;
}

void FrameConverter::buildDither() {
	if (!_dither)
		_dither = new DitherTable();

	_dither->build(_display.palette, _display.paletteSize(), _version);
}

void FrameConverter::displayPaletteChanged() {
	if (_output == kOutputDithered)
		buildDither();

	_tableValid = false;
}

const byte *FrameConverter::outputPalette() const {
	if (_output == kOutputDithered && _display.depth == 8 && _display.paletteMode == DisplayModel::kPaletteMovie && _tableValid)
		return _tablePalette;

	return _display.palette;
}

void FrameConverter::convert(const Graphics::Surface &src, const byte *srcPalette, Graphics::Surface &dst, int top, int bottom) {
	SourceInfo info;
	info.palette = srcPalette;
	convert(src, info, dst, top, bottom);
}

void FrameConverter::convert(const Graphics::Surface &src, const SourceInfo &info, Graphics::Surface &dst, int top, int bottom) {
	bottom = MIN<int>(bottom, MIN(src.h, dst.h));
	top = MAX(top, 0);
	int width = MIN(src.w, dst.w);
	if (width <= 0 || top >= bottom)
		return;

	if (src.format.bytesPerPixel == 1)
		prepareTables(info);

	// The error diffusion of the 1 bit display carries from band to band and starts again with the
	// first row
	if (_output == kOutputMono) {
		if (_errors.size() < (uint)(2 * (width + 2)) || top == 0) {
			_errors.resize(2 * (width + 2));
			for (uint i = 0; i < _errors.size(); i++)
				_errors[i] = 0;
		}
	}

	for (int y = top; y < bottom; y++)
		convertRow((const byte *)src.getBasePtr(0, y), (byte *)dst.getBasePtr(0, y), y, width, src, info);
}

void FrameConverter::convertRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info) {
	switch (_output) {
	case kOutputMono:
		convertMonoRow(in, out, y, width, src, info);
		break;
	case kOutputGrey:
		convertGreyRow(in, out, width, src, info);
		break;
	case kOutputDithered:
		convertDitheredRow(in, out, y, width, src, info);
		break;
	default:
		convertDirectRow(in, out, width, src, info);
		break;
	}
}

void FrameConverter::prepareTables(const SourceInfo &info) {
	byte grey[256 * 3];
	const byte *palette = info.palette;
	uint size = MIN<uint>(info.paletteSize, 256);

	if (!palette) {
		// Without a colour table the indices are the levels of a grey ramp
		uint entries = 1u << MIN<uint>(info.depth, 8);
		for (uint i = 0; i < 256; i++)
			grey[i * 3] = grey[i * 3 + 1] = grey[i * 3 + 2] = (byte)(entries > 1 ? (i * 255 / (entries - 1)) : 0);

		palette = grey;
		size = entries;
	}

	if (_tableValid && _tableSize == size && _tableDepth == info.depth && memcmp(_tablePalette, palette, size * 3) == 0)
		return;

	memset(_tablePalette, 0, sizeof(_tablePalette));
	memcpy(_tablePalette, palette, size * 3);
	_tableSize = size;
	_tableDepth = info.depth;
	_tableValid = true;

	// How many entries of the table the display converts: most converters of the original leave out
	// the last one
	uint entries = size > 0 ? size - 1 : 0;
	bool oneBit = info.depth == 1;

	switch (_output) {
	case kOutputMono:
		for (uint i = 0; i < 256; i++)
			_greyTable[i] = (i < entries) ? monoGrey(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]) : 0;

		break;
	case kOutputGrey:
		for (uint i = 0; i < 256; i++)
			_greyTable[i] = (i < entries) ? greyLevel(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]) : 0;

		// Data of one bit is black and white whatever its table says: a set bit is black
		if (oneBit) {
			_greyTable[0] = 3;
			_greyTable[1] = 0;
		}

		break;
	case kOutputDithered:
		if (_version >= kVersion2_12)
			entries = size;

		for (uint i = 0; i < 256; i++) {
			uint16 cell = oneBit ? oneBitCell(i) : DitherTable::cell(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]);
			for (uint phase = 0; phase < DitherTable::kPhases; phase++)
				_phaseTable[phase][i] = (i < entries || oneBit) ? _dither->lookup(phase, cell) : 0;
		}

		break;
	default:
		if (_display.depth == 32 && _version >= kVersion2_12)
			entries = size;

		for (uint i = 0; i < 256; i++) {
			_colorTable[i] = (i < entries) ? _display.format.RGBToColor(palette[i * 3], palette[i * 3 + 1], palette[i * 3 + 2]) : 0;
			if (oneBit)
				_colorTable[i] = (i == 0) ? _display.format.RGBToColor(255, 255, 255) : _display.format.RGBToColor(0, 0, 0);
		}

		break;
	}
}

void FrameConverter::convertMonoRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info) {
	bool indexed = src.format.bytesPerPixel == 1;

	if (indexed && info.depth == 1) {
		// A set bit is black, and the display shows a set bit as white
		for (int x = 0; x < width; x++)
			out[x] = (byte)(in[x] ? 0 : 1);
	} else if (indexed) {
		// Error diffusion: rows go left to right and right to left in turn. Half of the error of a
		// pixel goes to the next one in the row and half to the one below.
		int8 *above = &_errors[0];
		int8 *below = &_errors[width + 2];
		bool forward = (y & 1) == 0;

		for (int step = 0; step < width; step++) {
			int x = forward ? step : width - 1 - step;
			int sum = _greyTable[in[x]] + (forward ? above[x + 1] + below[x] : below[x + 1] + above[x + 2]);
			int8 error = 0;
			bool white = true;

			if (sum >= 0 && sum <= 255) {
				int signedSum = (sum >= 128) ? sum - 256 : sum;
				error = (int8)((signedSum >> 1) + (sum & 1));
				white = sum >= 128;
			}

			if (_display.dither == DisplayModel::kDitherOff) {
				white = _greyTable[in[x]] >= 128;
				error = 0;
			}

			out[x] = white ? 1 : 0;
			if (forward)
				below[x + 1] = error;
			else
				above[x + 1] = error;
		}

		// The original stores the last, partial group of 16 pixels of the rows that go left to
		// right with its two bytes exchanged. The unused pixels are white.
		if (isLegacy(_version) && forward && info.depth == 4 && (width & 15) != 0) {
			int base = width & ~15;
			int count = width & 15;
			byte group[16];
			for (int q = 0; q < 16; q++)
				group[q] = (q < count) ? out[base + q] : 1;

			for (int q = 0; q < count; q++)
				out[base + q] = group[(q + 8) & 15];
		}
	} else {
		// The pattern of the level of grey of the pixel, row by row
		uint bytesPerPixel = src.format.bytesPerPixel;
		bool wordKey = isLegacy(_version) && isWordData(src.format);
		for (int x = 0; x < width; x++) {
			byte red, green, blue;
			uint32 value = readPixel(in + x * bytesPerPixel, bytesPerPixel);
			src.format.colorToRGB(value, red, green, blue);
			uint level = monoLevel(DitherTable::cell(red, green, blue));

			// The top bit of a word reaches into the patterns of the next row, and the last row has
			// none after it
			uint row = (y & 3) + (wordKey ? (value >> 15) & 1 : 0);
			bool white = row < 4 && ((kMonoPatterns[level][kMonoPatternRow[row]] >> (7 - (x & 3))) & 1);

			if (_display.dither == DisplayModel::kDitherOff)
				white = level >= 8;

			out[x] = white ? 1 : 0;
		}
	}
}

void FrameConverter::convertGreyRow(const byte *in, byte *out, int width, const Graphics::Surface &src, const SourceInfo &info) const {
	if (src.format.bytesPerPixel == 1) {
		for (int x = 0; x < width; x++)
			out[x] = _greyTable[in[x]];

		return;
	}

	uint bytesPerPixel = src.format.bytesPerPixel;
	for (int x = 0; x < width; x++) {
		byte red, green, blue;
		src.format.colorToRGB(readPixel(in + x * bytesPerPixel, bytesPerPixel), red, green, blue);
		out[x] = greyLevel(red, green, blue);
	}
}

void FrameConverter::convertDitheredRow(const byte *in, byte *out, int y, int width, const Graphics::Surface &src, const SourceInfo &info) const {
	bool indexed = src.format.bytesPerPixel == 1;
	bool dither = _display.dither != DisplayModel::kDitherOff;

	if (indexed && _display.depth == 8 && _display.paletteMode == DisplayModel::kPaletteMovie) {
		// The palette of the display is the one of the movie: the indices go through
		for (int x = 0; x < width; x++)
			out[x] = in[x];

		return;
	}

	// The converter of 4 bit displays takes the two pixels of a byte of 2 and 4 bit data in the
	// opposite order, so their phases are exchanged
	bool swapPairs = _display.depth == 4 && indexed && (info.depth == 2 || info.depth == 4);
	uint bytesPerPixel = src.format.bytesPerPixel;
	bool wordKey = isLegacy(_version) && isWordData(src.format);

	for (int x = 0; x < width; x++) {
		uint phase = dither ? DitherTable::plane(y, swapPairs ? (x ^ 1) : x) : 0;

		if (indexed) {
			out[x] = _phaseTable[phase][in[x]];
		} else if (wordKey) {
			out[x] = _dither->lookupWordKey(phase, readPixel(in + x * bytesPerPixel, bytesPerPixel) >> 1);
		} else {
			byte red, green, blue;
			src.format.colorToRGB(readPixel(in + x * bytesPerPixel, bytesPerPixel), red, green, blue);
			out[x] = _dither->lookup(phase, DitherTable::cell(red, green, blue));
		}
	}
}

void FrameConverter::convertDirectRow(const byte *in, byte *out, int width, const Graphics::Surface &src, const SourceInfo &info) const {
	uint inBytes = src.format.bytesPerPixel;
	uint outBytes = _display.format.bytesPerPixel;

	for (int x = 0; x < width; x++) {
		uint32 value;
		if (inBytes == 1) {
			value = _colorTable[in[x]];
		} else {
			byte red, green, blue;
			src.format.colorToRGB(readPixel(in + x * inBytes, inBytes), red, green, blue);
			value = _display.format.RGBToColor(red, green, blue);
		}

		writePixel(out + x * outBytes, outBytes, value);
	}

	if (inBytes == 1 && info.depth == 1 && isLegacy(_version))
		applyOneBitDefects(in, out, width);
}

void FrameConverter::applyOneBitDefects(const byte *in, byte *out, int width) const {
	uint outBytes = _display.format.bytesPerPixel;
	uint32 white = _display.format.RGBToColor(255, 255, 255);
	uint32 black = _display.format.RGBToColor(0, 0, 0);

	for (int base = 0; base < width; base += 32) {
		// The converter takes the bits in groups of 32. A group that is all clear or all set is
		// filled whole, and the pixels past the end of the row count as clear.
		int set = 0;
		for (int i = 0; i < 32 && base + i < width; i++)
			set += in[base + i] ? 1 : 0;

		if (set == 0 || set == 32)
			continue;

		if (_display.depth == 24) {
			// The pixels are stored with four byte stores at a step of three, the bytes of a group
			// from the last to the first: the first pixel of the bytes 1 to 3 gets the first byte
			// of its colour overwritten by the fourth byte of the pixel before it.
			for (int i = 8; i < 32 && base + i < width; i += 8)
				out[(base + i) * outBytes] = in[base + i - 1] ? 0x00 : 0xFF;
		} else if (_display.depth == 32 && _version >= kVersion2_12) {
			// Only the first bit of the last byte of the group is looked at, and the other 31
			// pixels turn black.
			for (int i = 0; i < 32 && base + i < width; i++)
				writePixel(out + (base + i) * outBytes, outBytes, (i == 24 && !in[base + 24]) ? white : black);
		}
	}
}

void FrameConverter::stretch(const Graphics::Surface &src, const Common::Rect &srcRect, Graphics::Surface &dst, const Common::Rect &dstRect) {
	int dstWidth = dstRect.width();
	int dstHeight = dstRect.height();
	if (dstWidth <= 0 || dstHeight <= 0 || srcRect.width() <= 0 || srcRect.height() <= 0)
		return;

	uint bytesPerPixel = src.format.bytesPerPixel;
	assert(bytesPerPixel == dst.format.bytesPerPixel);

	uint32 xStep = ((uint32)srcRect.width() << 16) / dstWidth;
	uint32 yStep = ((uint32)srcRect.height() << 16) / dstHeight;

	for (int y = 0; y < dstHeight; y++) {
		int dy = dstRect.top + y;
		if (dy < 0 || dy >= dst.h)
			continue;

		const byte *in = (const byte *)src.getBasePtr(0, srcRect.top + (int)((yStep * (uint32)y) >> 16));
		byte *out = (byte *)dst.getBasePtr(0, dy);

		for (int x = 0; x < dstWidth; x++) {
			int dx = dstRect.left + x;
			if (dx < 0 || dx >= dst.w)
				continue;

			int sx = srcRect.left + (int)((xStep * (uint32)x) >> 16);
			memcpy(out + dx * bytesPerPixel, in + sx * bytesPerPixel, bytesPerPixel);
		}
	}
}

void FrameConverter::stretchOneBit(const Graphics::Surface &src, const Common::Rect &srcRect, Graphics::Surface &dst, int dstWidth, int dstHeight) const {
	if (dstWidth <= 0 || dstHeight <= 0 || srcRect.width() <= 0 || srcRect.height() <= 0)
		return;

	uint32 xStep = ((uint32)srcRect.width() << 16) / dstWidth;
	uint32 yStep = ((uint32)srcRect.height() << 16) / dstHeight;

	// The source columns that every destination column merges are the ones after the column of the
	// previous pixel up to its own. The original reads the bits in words of 32: when a step crosses
	// into the next word, the pixels right after the previous column (as many as the new column is
	// far into its word, plus one) are left out of the merge.
	Common::Array<int> firstColumn(dstWidth), lastColumn(dstWidth), extraFirst(dstWidth), extraLast(dstWidth);
	for (int x = 0; x < dstWidth; x++) {
		int column = (int)((xStep * (uint32)x) >> 16);
		int previous = (x > 0) ? (int)((xStep * (uint32)(x - 1)) >> 16) : column - 1;

		firstColumn[x] = (previous == column) ? column : previous + 1;
		lastColumn[x] = column;
		extraFirst[x] = 0;
		extraLast[x] = -1;

		if (isLegacy(_version) && x > 0 && (previous >> 5) != (column >> 5)) {
			int count = (column & 31) + 1;
			firstColumn[x] = previous + count + 1;
			lastColumn[x] = ((previous >> 5) + 1) * 32 - 1;
			extraFirst[x] = (column >> 5) * 32;
			extraLast[x] = column;
		}
	}

	for (int y = 0; y < dstHeight; y++) {
		// The rows from the one of this row up to the one before the row of the next
		int firstRow = srcRect.top + (int)((yStep * (uint32)y) >> 16);
		int endRow = (y + 1 < dstHeight) ? srcRect.top + (int)((yStep * (uint32)(y + 1)) >> 16) : firstRow + 1;
		endRow = MAX(endRow, firstRow + 1);
		byte *out = (byte *)dst.getBasePtr(0, y);

		for (int x = 0; x < dstWidth; x++) {
			byte set = 0;

			for (int row = firstRow; row < endRow && row < src.h; row++) {
				const byte *in = (const byte *)src.getBasePtr(srcRect.left, row);
				for (int c = firstColumn[x]; c <= lastColumn[x]; c++)
					set |= in[c];

				for (int c = extraFirst[x]; c <= extraLast[x]; c++)
					set |= in[c];
			}

			out[x] = set;
		}
	}
}

void FrameConverter::convertScaled(const Graphics::Surface &src, const Common::Rect &srcRect, const SourceInfo &info,
		Graphics::Surface &dst, const Common::Rect &dstRect) {
	Common::Rect target = dstRect;
	target.clip(Common::Rect(dst.w, dst.h));
	if (target.isEmpty())
		return;

	// The stretched image covers the whole destination rectangle, and the part that falls on the
	// destination is converted
	Graphics::Surface stretched;
	stretched.create(dstRect.width(), dstRect.height(), src.format);
	if (info.depth == 1 && src.format.bytesPerPixel == 1)
		stretchOneBit(src, srcRect, stretched, dstRect.width(), dstRect.height());
	else
		stretch(src, srcRect, stretched, Common::Rect(dstRect.width(), dstRect.height()));

	int left = target.left - dstRect.left;
	int top = target.top - dstRect.top;
	Graphics::Surface visible = stretched.getSubArea(Common::Rect(left, top, left + target.width(), top + target.height()));
	Graphics::Surface view = dst.getSubArea(target);
	convert(visible, info, view, 0, visible.h);
	stretched.free();
}

bool convertDirectPixels(byte *dst, uint dstPitch, const Graphics::PixelFormat &dstFormat, const byte *src, uint srcPitch, const Graphics::PixelFormat &srcFormat,
		uint width, uint height) {
	const uint dstBytes = dstFormat.bytesPerPixel;
	const uint srcBytes = srcFormat.bytesPerPixel;

	if (srcBytes < 2 || dstBytes < 2)
		return false;

	PixelChannel channel[4];
	for (int i = 0; i < 4; i++)
		channel[i].init(srcFormat, i);

	// the pixel of a colour is made of the words of its channels, which the format stores apart
	const bool alpha = srcFormat.aBits() != 0;
	uint32 words[4][256];
	for (uint v = 0; v < 256; v++) {
		// the alpha comes from the source only when it has some
		words[0][v] = alpha || v == 255 ? dstFormat.ARGBToColor((uint8)v, 0, 0, 0) : 0;
		words[1][v] = dstFormat.ARGBToColor(0, (uint8)v, 0, 0);
		words[2][v] = dstFormat.ARGBToColor(0, 0, (uint8)v, 0);
		words[3][v] = dstFormat.ARGBToColor(0, 0, 0, (uint8)v);
	}

	const uint32 opaque = words[0][255];

	for (uint y = 0; y < height; y++) {
		const byte *in = src + (size_t)y * srcPitch;
		byte *out = dst + (size_t)y * dstPitch;

		// The original copies pixels of 32 bits to pixels of 32 bits with a loop over the rows and the columns that has no test of the
		// pixel size in it, which the swizzles of the decoders use the most. The channel tables are the same as below
		if (srcBytes == 4 && dstBytes == 4) {
			for (uint x = 0; x < width; x++) {
				const uint32 value = READ_UINT32(in + x * 4);
				const uint32 word = words[1][channel[1].of(value)] | words[2][channel[2].of(value)] | words[3][channel[3].of(value)] |
					(alpha ? words[0][channel[0].of(value)] : opaque);
				WRITE_UINT32(out + x * 4, word);
			}

			continue;
		}

		for (uint x = 0; x < width; x++) {
			const uint32 value = readPixel(in + x * srcBytes, srcBytes);
			const uint32 word = words[1][channel[1].of(value)] | words[2][channel[2].of(value)] | words[3][channel[3].of(value)] |
				(alpha ? words[0][channel[0].of(value)] : opaque);
			writePixel(out + x * dstBytes, dstBytes, word);
		}
	}

	return true;
}

} // End of namespace QuickTime
