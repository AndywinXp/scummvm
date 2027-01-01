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

#include "video/quicktime/codecs/indeo3_convert.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/codecs/indeo3_tables.h"

namespace QuickTime {

const IndeoLayout kIndeo3Layout = {176, 88, {0, 0, 88, 0, 44, 132}, 172, 352, 700, 2, 8, 168, 396, 27200};
const IndeoLayout kYvu9Layout = {160, 40, {0, 0, 40, 0, 80, 120}, 128, 288, 480, 1, 0, 0, 360, 23408};

namespace {

const byte kNeutral = 0x40;
const int kStripColumns = 160;

// The pixel of a block that shares the four colours of its chroma: each row takes them in an order
// of its own
const byte kColorShift[4] = {2, 1, 3, 0};

}

void IndeoStrips::setUp(const IndeoLayout &layout, uint width, uint height) {
	_layout = &layout;
	_count = MIN<uint>((width + kStripColumns - 1) / kStripColumns, kMaxStrips);
	for (uint i = 0; i < _count; i++) {
		IndeoStrip &strip = _strips[i];
		strip.memory.clear();
		strip.memory.resize(layout.arenaPerRow * height + layout.arenaFixed);
		memset(strip.memory.data(), 0, strip.memory.size());
		byte *base = strip.memory.data();

		memset(base + layout.chromaBorder, kNeutral, layout.rowBytes);
		byte *chroma = base + layout.chromaStart;
		for (int p = 1; p < 6; p++) {
			if (p != 3)
				strip.plane[p] = chroma + layout.chromaColumn[p];
		}

		const uint aboveRows = layout.rowsAbove * layout.rowBytes;
		byte *above = chroma + layout.rowBytes / 4 * height + layout.chromaTail;
		memset(above, kNeutral, aboveRows);
		strip.plane[0] = above + aboveRows + layout.lumaLeft;
		above = strip.plane[0] + layout.rowBytes * height + layout.lumaGap;
		memset(above, kNeutral, aboveRows);
		strip.plane[3] = above + aboveRows + layout.lumaLeft;
		strip.height = (int)height;
		strip.width = (int)MIN<uint>(width - i * kStripColumns, kStripColumns);
		strip.isLast = i + 1 == _count;
	}
}

IndeoConverter::IndeoConverter(const IndeoLayout &layout) : _layout(layout) {
	memset(&_tables, 0, sizeof(_tables));
	memset(_masks, 0, sizeof(_masks));
}

namespace {

uint32 chromaHead(uint32 high, uint32 low) {
	return (low + (high << 8)) << 9;
}

uint32 chromaNext(uint32 previous, uint32 sample) {
	return 2 * (sample + (previous << 7));
}

int16 clampComponent(int16 value) {
	if (value >= 0)
		return value > 255 ? 255 : value;

	return 0;
}

}

// The tables that turn the samples of one pixel into the three bytes of its colour. The two bytes
// that the module keeps for a sample of chroma are the contributions to the lanes of the sum; which
// lane is which depends on the order of the colours of the pixels that are written.
void IndeoConverter::buildSampleTables(bool blueFirst) {
	memset(&_tables, 0, sizeof(_tables));
	for (int i = 127; i >= 8; i--) {
		const uint32 luma = kIndeoLumaSource[i];
		_tables.lumaByte[i] = (byte)luma;
		_tables.lumaLanes[i] = 2 * (luma * 0x01010101u);
	}

	byte limit = 254;
	for (int i = 127; i >= 0; i--) {
		_tables.clamp[i] = 0;
		_tables.clamp[128 + i] = 0;
		_tables.clamp[256 + i] = limit;
		_tables.clamp[384 + i] = 0xFF;
		_tables.clamp[512 + i] = 0xFF;
		limit = (byte)(limit - 2);
	}

	for (int i = 127; i >= 0; i--) {
		const uint32 vFirst = (uint32)(int32)(int8)kIndeoChromaSourceV[2 * i];
		const uint32 vSecond = (uint32)(int32)(int8)kIndeoChromaSourceV[2 * i + 1];
		const uint32 uFirst = (uint32)(int32)(int8)kIndeoChromaSourceU[2 * i];
		const uint32 uSecond = (uint32)(int32)(int8)kIndeoChromaSourceU[2 * i + 1];
		if (blueFirst) {
			const uint32 vHead = chromaHead(vFirst, vSecond);
			_tables.chromaVGreen[2 * i + 1] = vHead;
			const uint32 vMiddle = chromaNext(vHead, vFirst);
			_tables.chromaVGreen[2 * i] = vMiddle;
			_tables.chromaV[i] = chromaNext(vMiddle, vSecond);
			const uint32 uHead = chromaHead(uFirst, uSecond);
			_tables.chromaU[i] = uHead;
			const uint32 uMiddle = chromaNext(uHead, uFirst);
			_tables.chromaUGreen[2 * i + 1] = uMiddle;
			_tables.chromaUGreen[2 * i] = chromaNext(uMiddle, uSecond);
		} else {
			const uint32 vHead = chromaHead(vSecond, vFirst);
			_tables.chromaV[i] = vHead;
			const uint32 vMiddle = chromaNext(vHead, vSecond);
			_tables.chromaVGreen[2 * i + 1] = vMiddle;
			_tables.chromaVGreen[2 * i] = chromaNext(vMiddle, vFirst);
			const uint32 uHead = chromaHead(uSecond, uFirst);
			_tables.chromaUGreen[2 * i + 1] = uHead;
			const uint32 uMiddle = chromaNext(uHead, uSecond);
			_tables.chromaUGreen[2 * i] = uMiddle;
			_tables.chromaU[i] = chromaNext(uMiddle, uFirst);
		}
	}
}

// Two tables of 512 words: the red and blue parts of the pixel that the sample of U adds, then the
// green part that the sample of V adds, four words for each sample, one for each phase of the
// pattern. Mode 0 is the layout of 5, 5 and 5 bits, 1 the one of 5, 6 and 5 bits, 2 the one of 5, 5
// and 4 bits that the displays of 256 colours look up.
void IndeoConverter::buildMasks(int mode) {
	const uint16 greenOffset = mode < 2 ? 1536 : 1024;
	const uint16 middleOffset = mode < 2 ? 48 : 32;
	uint16 *high = _masks;
	uint16 *middle = _masks + 512;
	for (int i = 0; i < 4; i++) {
		*high++ = 0;
		*middle++ = 0;
	}

	uint16 step = 512;
	for (uint16 i = 16; i <= 0x7D0u; i = (uint16)(i + 16)) {
		*high++ = (uint16)(step & 0xF800);
		*high++ = (uint16)((step + greenOffset) & 0xF800);
		*high++ = (uint16)((step + 1024) & 0xF800);
		*high++ = (uint16)((step + 512) & 0xF800);
		*middle++ = (uint16)((i + middleOffset) & 0x7C0);
		*middle++ = (uint16)(i & 0x7C0);
		*middle++ = (uint16)((i + 16) & 0x7C0);
		*middle++ = (uint16)((i + 32) & 0x7C0);
		step = (uint16)(step + 512);
	}

	for (int i = 0; i < 8; i++) {
		*high++ = 0xF800;
		*middle++ = 0x07C0;
	}
}

// The pixel of a triple of 5 bits of the first index, 5 of the second and 6 of the third (the
// chroma and the luma): fixed point sums of the three, rounded, as the three components that go to
// the fields of the pixel.
void IndeoConverter::buildPixelTable(int mode) {
	int redShift = 0, greenFieldShift = 0, greenShift = 0, blueShift = 0;
	int16 greenBias = 0, blueBias = 0;
	if (mode == 0) {
		redShift = 10;
		greenFieldShift = 5;
		greenShift = 3;
		blueShift = 3;
		greenBias = 4;
		blueBias = 4;
	} else if (mode == 1) {
		redShift = 11;
		greenFieldShift = 5;
		greenShift = 2;
		blueShift = 3;
		greenBias = 2;
		blueBias = 4;
	} else {
		redShift = 9;
		greenFieldShift = 4;
		greenShift = 3;
		blueShift = 4;
		greenBias = 4;
		blueBias = 8;
	}

	_pixelTable.resize(65536);
	uint16 *table = _pixelTable.data();
	uint32 first = 8448;
	uint32 second = 3280000;
	uint32 third = (uint32)-16919808;
	for (int i = 0; i < 32; i++) {
		uint32 firstMiddle = (uint32)-13388160;
		uint32 secondMiddle = 6819968;
		uint32 thirdMiddle = (uint32)-8448;
		for (int j = 0; j < 32; j++) {
			uint32 inner = (uint32)-1220544;
			for (int k = 0; k < 64; k++) {
				const int16 c1 = clampComponent((int16)(((firstMiddle + inner + first + 0x8000u) >> 16) + 4));
				const int16 c2 = clampComponent((int16)(greenBias + ((secondMiddle + inner + second + 0x8000u) >> 16)));
				const int16 c3 = clampComponent((int16)(blueBias + ((thirdMiddle + inner + third + 0x8000u) >> 16)));
				inner += 305136;
				*table++ = (uint16)((c3 >> blueShift) | ((c1 >> 3) << redShift) | ((c2 >> greenShift) << greenFieldShift));
			}

			firstMiddle += 836760;
			secondMiddle -= 426248;
			thirdMiddle += 528;
		}

		first -= 528;
		second -= 205000;
		third += 1057488;
	}
}

void IndeoConverter::prepare(IndeoWriter writer, bool is565) {
	buildSampleTables(writer == kIndeoBitmap8 || writer == kIndeoBitmap24);
	if (writer == kIndeoBitmap8) {
		buildMasks(2);
		buildPixelTable(2);
	} else if (writer == kIndeoBitmap16) {
		buildMasks(is565 ? 1 : 0);
		buildPixelTable(is565 ? 1 : 0);
	}
}

// The four colours that the pixels of a block share: the contributions of its two chroma samples,
// one word for every phase
void IndeoConverter::blockColors(uint v, uint u, BlockColors &colors) const {
	const uint16 *fromU = &_masks[4 * u];
	const uint16 *fromV = &_masks[512 + 4 * v];
	for (int i = 0; i < 4; i++)
		colors.word[i] = (uint16)(fromU[i] | fromV[i]);
}

uint16 IndeoConverter::lumaBitsOf(uint32 samples, int column) {
	return (uint16)((((samples & 0x7E7E7E7Eu) >> 1) >> (8 * column)) & 0xFF);
}

uint16 IndeoConverter::pixel16(uint16 colorWord, uint lumaBits) const {
	const uint index = (uint)(colorWord & 0xFF00) | ((colorWord | lumaBits) & 0xFF);
	return _pixelTable[index];
}

// The 4x4 pixels of a block with the sums of the four lanes of its samples: three components, and
// the overflow of them in the fourth. A row whose sums overflow, and the rows below it, are made
// again with every component clamped.
void IndeoConverter::normalBlock24(const byte *luma, uint v, uint u, byte pixels[4][4][3]) const {
	const uint32 chromaSum = chromaVLanes(u) + _tables.chromaU[v];
	for (int row = 0; row < 4; row++) {
		const byte *samples = luma + _layout.rowBytes * row;
		uint32 sum[4];
		for (int i = 0; i < 4; i++)
			sum[i] = lumaLanes(samples[i]) + chromaSum;

		for (int i = 0; i < 4; i++) {
			pixels[row][i][0] = (byte)sum[i];
			pixels[row][i][1] = (byte)(sum[i] >> 8);
			pixels[row][i][2] = (byte)(sum[i] >> 16);
		}

		if (((sum[0] | sum[1] | sum[2] | sum[3]) & 0x01010100u) == 0)
			continue;

		const int32 half = (int32)chromaSum >> 1;
		const int32 first = (int8)(byte)half;
		const uint32 rest = (uint32)(half - first) >> 8;
		const int32 second = (int8)(byte)rest;
		const int32 third = (int8)(byte)((rest - (uint32)second) >> 8);
		for (int r = row; r < 4; r++) {
			const byte *s = luma + _layout.rowBytes * r;
			for (int x = 0; x < 4; x++) {
				const int y = (int)lumaValue(s[x]);
				pixels[r][x][0] = _tables.clamp[256 + first + y];
				pixels[r][x][1] = _tables.clamp[256 + second + y];
				pixels[r][x][2] = _tables.clamp[256 + third + y];
			}
		}

		break;
	}
}

// A block whose pixels share the luma of its first sample: one row of four pixels, made of three
// sums
void IndeoConverter::solidBlock24(const byte *luma, uint v, uint u, byte row[12]) const {
	const uint32 base0 = _tables.chromaU[v] + _tables.chromaV[u];
	const uint32 base1 = _tables.chromaUGreen[2 * v] + _tables.chromaVGreen[2 * u];
	const uint32 base2 = _tables.chromaUGreen[2 * v + 1] + _tables.chromaVGreen[2 * u + 1];
	const uint32 lane = lumaLanes(luma[0]);
	WRITE_LE_UINT32(row, lane + base0);
	WRITE_LE_UINT32(row + 4, lane + base1);
	WRITE_LE_UINT32(row + 8, lane + base2);
}

void IndeoConverter::convertStrip(IndeoWriter writer, int scale, IndeoStrip &strip, int planeSet, byte *destination, int pitch,
		const DitherTable *dither) {
	const byte *luma = strip.plane[planeSet];
	byte *chroma = strip.plane[planeSet + 1];
	const int width = strip.width;
	const int rowBytes = (int)_layout.rowBytes;
	const int uOffset = (int)_layout.uOffset;
	const int pixelBytes = writer == kIndeoBitmap8 ? 1 : (writer == kIndeoBitmap16 ? 2 : 3);

	for (int blockRow = strip.height >> 2; blockRow > 0; blockRow--) {
		byte *row = destination;
		for (int x = 0; x < width; x += 4, luma += 4, chroma++, row += 4 * scale * pixelBytes) {
			const uint v = chroma[0];
			const uint u = chroma[uOffset];

			if (writer == kIndeoRaw || writer == kIndeoBitmap24) {
				if ((v & 0x80) == 0) {
					byte pixels[4][4][3];
					normalBlock24(luma, v, u, pixels);
					for (int r = 0; r < 4; r++) {
						if (scale == 1) {
							memcpy(row + r * pitch, pixels[r], 12);
							continue;
						}

						for (int i = 0; i < 2; i++) {
							byte *out = row + (2 * r + i) * pitch;
							for (int p = 0; p < 4; p++) {
								memcpy(out + 6 * p, pixels[r][p], 3);
								memcpy(out + 6 * p + 3, pixels[r][p], 3);
							}
						}
					}
				} else if ((u & 0x80) == 0) {
					const uint vSample = v & 0x7F;
					chroma[0] = (byte)vSample;
					if (scale == 1) {
						byte solid[12];
						solidBlock24(luma, vSample, u, solid);
						for (int r = 0; r < 4; r++)
							memcpy(row + r * pitch, solid, 12);
					} else {
						// the sum is moved down a byte for every row of the block, which leaves the
						// later rows with what is left of it
						uint32 pixel = chromaVLanes(u) + _tables.chromaU[vSample] + lumaLanes(luma[0]);
						for (int r = 0; r < 4; r++) {
							for (int i = 0; i < 2; i++) {
								byte *out = row + (2 * r + i) * pitch;
								for (int p = 0; p < 8; p++) {
									out[3 * p] = (byte)pixel;
									out[3 * p + 1] = (byte)(pixel >> 8);
									out[3 * p + 2] = (byte)(pixel >> 16);
								}
							}

							pixel >>= 8;
						}
					}
				}

				continue;
			}

			// the pixels of 8 and 16 bits: a block of which the sample of U is marked is the one of
			// the frame before
			if (u & 0x80)
				continue;

			BlockColors colors;
			blockColors(v & 0x7F, u, colors);
			for (int r = 0; r < 4; r++) {
				const uint32 samples = READ_LE_UINT32(luma + rowBytes * r);
				for (int c = 0; c < 4; c++) {
					const uint16 pixel = pixel16(colors.word[(c + kColorShift[r]) & 3], lumaBitsOf(samples, c));
					for (int i = 0; i < scale; i++) {
						for (int j = 0; j < scale; j++) {
							byte *out = row + (scale * r + i) * pitch + (scale * c + j) * pixelBytes;
							if (writer == kIndeoBitmap16)
								WRITE_UINT16(out, pixel);
							else
								*out = dither->lookup(DitherTable::plane(scale * r + i, scale * c + j), pixel);
						}
					}
				}
			}
		}

		destination += 4 * scale * pitch;
		luma += 4 * rowBytes - width;
		chroma += rowBytes - (width >> 2);
	}
}

void IndeoConverter::convert(IndeoWriter writer, int scale, IndeoStrips &strips, int planeSet, byte *destination, int pitch,
		const DitherTable *dither) {
	const int pixelBytes = writer == kIndeoBitmap8 ? 1 : (writer == kIndeoBitmap16 ? 2 : 3);
	for (uint i = 0; i < strips.count(); i++)
		convertStrip(writer, scale, strips.strip(i), planeSet, destination + i * kStripColumns * scale * pixelBytes, pitch, dither);
}

} // End of namespace QuickTime
