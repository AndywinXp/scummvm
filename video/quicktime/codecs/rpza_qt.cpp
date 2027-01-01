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

namespace QuickTime {

namespace {

/**
 * Apple Video as the module decodes it.
 *
 * The decoder of ScummVM blends the four colour blocks with other weights and
 * wraps runs over the end of a block row. The module blends a quarter and three
 * quarters in 5:5:5 and keeps its runs in the row: the blocks past the end of a
 * row land in the rows below, as they do in its buffer.
 *
 * The writers of 24 bit bitmaps blend the four colour blocks on 8 bit channels
 * instead of 5 bit ones. Those pixels are kept besides the 15 bit image and put
 * on the display after the image has been converted.
 *
 * The module of 2.12 has a defect in its raw decoder, which is what a display
 * that cannot take a bitmap type of the module gets: a four colour run
 * goes on after its last block while the last index of the first row of the
 * block is not 0, and reads the indexes of the data that follows as more
 * blocks. The bytes after the sample read as zeros.
 */
class RpzaQt : public QtCodec {
public:
	RpzaQt(uint16 width, uint16 height, bool rawRunDefect) : _width(width), _height(height), _rawRunDefect(rawRunDefect),
			_rawOutput(false), _indexedDisplay(false) {
		_stride = (2u * width + 3u) & ~3u;
		_image.resize(_stride * (((uint32)height + 3u) & ~3u));
		memset(_image.data(), 0, _image.size());
		_surface.init(width, height, _stride, _image.data(), getPixelFormat());
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0); }

	void setOutput(OutputType type, uint8 bitmapType) override {
		_rawOutput = type == kOutputRaw;
		_indexedDisplay = type == kOutputBitmap && bitmapType == kBitmapIndex8;
		const bool direct24 = type == kOutputBitmap && (bitmapType == kBitmapRgb888 || bitmapType == kBitmapBgr888);
		if (direct24 != !_blended.empty()) {
			_blended.clear();
			if (direct24)
				_blended.resize((uint32)_width * _height);
		}
	}

	void adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) override;

private:
	struct Sample {
		const byte *data;
		uint32 size;
		byte at(uint32 pos) const { return pos < size ? data[pos] : 0; }
		uint16 word(uint32 pos) const { return (uint16)((at(pos) << 8) | at(pos + 1)); }
	};

	bool isSafe(const Sample &sample) const;
	void decode(const Sample &sample, bool runDefect);
	void saveHeads(int64 blockRowStart, byte heads[4][4]) const;
	void restoreHeads(int64 blockRowStart, const byte heads[4][4]);
	void put(int64 offset, uint16 value);
	void putBlock(int64 out, const uint16 pixels[16], const uint32 *blended, bool bottomUp);
	void fill(int64 out, uint16 colour, uint32 run);
	void markBlended(int64 out, uint32 column, uint32 row, uint32 value);
	static void blend(uint16 a, uint16 b, uint16 colours[4]);
	static void blend24(uint16 a, uint16 b, uint32 blended[4]);

	uint16 _width;
	uint16 _height;
	uint32 _stride;
	bool _rawRunDefect;
	bool _rawOutput;
	bool _indexedDisplay;
	Common::Array<byte> _image;
	Common::Array<uint32> _blended; // 24 bit displays: 0x01000000 and the red, green and blue bytes of a blended pixel, or 0
	Graphics::Surface _surface;
};

// The colours of a four colour block: B, a quarter of the way from B to A, three quarters, A.
void RpzaQt::blend(uint16 a, uint16 b, uint16 colours[4]) {
	const uint16 highMask = 0x739C;
	const uint16 lowMask = 0x0C63;
	const uint16 aHigh = (uint16)((a & highMask) >> 2);
	const uint16 bHigh = (uint16)((b & highMask) >> 2);
	const uint16 highSum = (uint16)(aHigh + bHigh);
	const uint16 aHighMix = (uint16)(aHigh + aHigh + highSum);
	const uint16 bHighMix = (uint16)(bHigh + bHigh + highSum);
	const uint16 aLow = (uint16)(a & lowMask);
	const uint16 bLow = (uint16)(b & lowMask);
	const uint16 lowSum = (uint16)(aLow + bLow);
	colours[0] = b;
	colours[1] = (uint16)((((uint16)(bLow + bLow + lowSum) & highMask) >> 2) + bHighMix);
	colours[2] = (uint16)((((uint16)(aLow + aLow + lowSum) & highMask) >> 2) + aHighMix);
	colours[3] = a;
}

// The two blended colours of a four colour block on a 24 bit display, with a flag in the top byte,
// and 0 for the two colours of the data. Every channel is expanded to 8 bits, the quarter weights
// are taken on the high and the low nibble apart, and only the high nibble of the low part is kept.
void RpzaQt::blend24(uint16 a, uint16 b, uint32 blended[4]) {
	byte channelA[3], channelB[3];
	for (int i = 0; i < 3; i++) {
		const int shift = 10 - 5 * i;
		const uint ca = (a >> shift) & 0x1F;
		const uint cb = (b >> shift) & 0x1F;
		channelA[i] = (byte)((ca << 3) | (ca >> 2));
		channelB[i] = (byte)((cb << 3) | (cb >> 2));
	}

	uint32 nearA = 0, nearB = 0;
	for (int i = 0; i < 3; i++) {
		const uint ha = channelA[i] & 0xF0, hb = channelB[i] & 0xF0;
		const uint la = channelA[i] & 0x0F, lb = channelB[i] & 0x0F;
		nearA = (nearA << 8) | ((3 * ha + hb + ((3 * la + lb) & 0xF0)) >> 2);
		nearB = (nearB << 8) | ((3 * hb + ha + ((3 * lb + la) & 0xF0)) >> 2);
	}

	blended[0] = 0;
	blended[1] = 0x01000000 | nearB;
	blended[2] = 0x01000000 | nearA;
	blended[3] = 0;
}

// The first two pixels of the four rows under the first row of a block row.
void RpzaQt::saveHeads(int64 blockRowStart, byte heads[4][4]) const {
	for (int i = 0; i < 4; i++) {
		const int64 row = blockRowStart + (int64)(i + 1) * _stride;
		for (int b = 0; b < 4; b++)
			heads[i][b] = row + b >= 0 && row + b < (int64)_image.size() ? _image[row + b] : 0;
	}
}

void RpzaQt::restoreHeads(int64 blockRowStart, const byte heads[4][4]) {
	for (int i = 0; i < 4; i++) {
		const int64 row = blockRowStart + (int64)(i + 1) * _stride;
		for (int b = 0; b < 4; b++) {
			if (row + b >= 0 && row + b < (int64)_image.size())
				_image[row + b] = heads[i][b];
		}
	}
}

void RpzaQt::put(int64 offset, uint16 value) {
	if (offset >= 0 && offset + 2 <= (int64)_image.size())
		WRITE_UINT16(_image.data() + offset, value);
}

void RpzaQt::markBlended(int64 out, uint32 column, uint32 row, uint32 value) {
	if (_blended.empty() || out < 0)
		return;

	// only the pixels inside the image count: the ones past the end of a row are put back
	const uint32 x = (uint32)((out % _stride) / 2) + column;
	const uint32 y = (uint32)(out / _stride) + row;
	if (x < _width && y < _height)
		_blended[y * _width + x] = value;
}

void RpzaQt::putBlock(int64 out, const uint16 pixels[16], const uint32 *blended, bool bottomUp) {
	// the four colour blocks are written bottom up: the order matters where the rows of a block
	// overlap
	for (int i = 0; i < 4; i++) {
		const int r = bottomUp ? 3 - i : i;
		for (int c = 0; c < 4; c++) {
			put(out + (int64)r * _stride + 2 * c, pixels[r * 4 + c]);
			markBlended(out, c, r, blended ? blended[r * 4 + c] : 0);
		}
	}
}

void RpzaQt::fill(int64 out, uint16 colour, uint32 run) {
	for (uint r = 0; r < 4; r++) {
		for (uint32 i = 0; i < 4 * run; i++) {
			put(out + (int64)r * _stride + 2 * i, colour);
			markBlended(out, i, r, 0);
		}
	}
}

void RpzaQt::adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) {
	if (_blended.empty())
		return;

	for (int y = top; y < bottom && y < (int)_height && y < display.h; y++) {
		for (int x = 0; x < (int)_width && x < display.w; x++) {
			const uint32 value = _blended[(uint32)y * _width + x];
			if (value)
				display.setPixel(x, y, display.format.RGBToColor((byte)(value >> 16), (byte)(value >> 8), (byte)value));
		}
	}
}

// Walks the blocks the way the decoder does and says whether they stay inside the data and the
// image.
bool RpzaQt::isSafe(const Sample &sample) const {
	const uint32 blocksPerRow = ((uint32)_width + 3u) >> 2;
	const uint32 blockRows = ((uint32)_height + 3u) >> 2;
	uint32 pos = 0;
	if (blocksPerRow == 0 || blockRows == 0)
		return false;

	for (uint32 row = 0; row < blockRows; row++) {
		int32 left = (int32)blocksPerRow;
		while (left > 0) {
			if (pos >= sample.size)
				return false;

			const byte opcode = sample.data[pos];
			if ((opcode >> 5) < 4) {
				if (pos + 3 > sample.size)
					return false;

				const uint32 size = (sample.data[pos + 2] & 0x80u) ? 8 : 32;
				if (pos + size > sample.size)
					return false;

				pos += size;
				left--;
				continue;
			}

			const int32 run = (int32)(opcode & 0x1Fu) + 1;
			// a fill or four colour run in the last block row would write past the buffer
			const bool pastTheImage = run > left && row == blockRows - 1;
			switch (opcode >> 5) {
			case 4:
				pos += 1;
				left -= run;
				break;
			case 5:
				if (pos + 3 > sample.size || pastTheImage)
					return false;

				pos += 3;
				left -= run;
				break;
			case 6:
				if (pos + 5 + 4 * (uint32)run > sample.size || pastTheImage)
					return false;

				// the display of 256 colours indexes its table with the colour: it has to be below
				// 0x8000
				if (_indexedDisplay && (sample.data[pos + 1] & 0x80u))
					return false;

				pos += 5 + 4 * (uint32)run;
				left -= run;
				break;
			default:
				pos += 1;
				break;
			}
		}
	}

	return true;
}

void RpzaQt::decode(const Sample &sample, bool runDefect) {
	const uint32 blocksPerRow = ((uint32)_width + 3u) >> 2;
	const uint32 blockRows = ((uint32)_height + 3u) >> 2;
	const bool rowOverrun = (_width & 3u) != 0;
	// The writers of a display of 256 colours take a colour word of a block or a fill without its
	// top bit (the colours of a four colour run are refused when they have it); the other outputs
	// keep the word
	const uint16 wordMask = _indexedDisplay ? 0x7FFF : 0xFFFF;
	uint32 cursor = 0;
	int64 blockRowStart = 0;
	byte heads[4][4] = {{0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}};

	for (uint32 blockRow = 0; blockRow < blockRows; blockRow++) {
		int64 out = blockRowStart;
		int32 blocksLeft = (int32)blocksPerRow;

		do {
			const byte opcode = sample.at(cursor);
			if ((opcode >> 5) < 4) {
				// one block: the last block of a row may reach into the rows below, whose first
				// pixels are put back
				if (blocksLeft <= 1 && rowOverrun)
					saveHeads(blockRowStart, heads);

				uint16 pixels[16];
				if (sample.at(cursor + 2) & 0x80) {
					uint16 colours[4];
					uint32 blendedColours[4], blended[16];
					const uint16 colourA = sample.word(cursor);
					const uint16 colourB = (uint16)(sample.word(cursor + 2) & 0x7FFF);
					blend(colourA, colourB, colours);
					blend24(colourA, colourB, blendedColours);
					for (uint i = 0; i < 16; i++) {
						const uint index = (sample.at(cursor + 4 + i / 4) >> (6 - 2 * (i % 4))) & 3;
						pixels[i] = colours[index];
						blended[i] = blendedColours[index];
					}

					putBlock(out, pixels, blended, true);
					cursor += 8;
				} else {
					for (uint i = 0; i < 16; i++)
						pixels[i] = sample.word(cursor + 2 * i) & wordMask;

					putBlock(out, pixels, nullptr, false);
					cursor += 32;
				}

				out += 8;
				blocksLeft--;
				continue;
			}

			const uint32 run = (uint32)(opcode & 0x1F) + 1;
			if ((uint32)blocksLeft <= run && rowOverrun)
				saveHeads(blockRowStart, heads);

			uint32 advance = 0;
			switch (opcode >> 5) {
			case 4: // skip
				cursor += 1;
				advance = run;
				break;
			case 5: // one colour
				fill(out, sample.word(cursor + 1) & wordMask, run);
				cursor += 3;
				advance = run;
				break;
			case 6: { // four colours shared by the blocks of the run
				uint16 colours[4];
				uint32 blendedColours[4];
				const uint16 colourA = sample.word(cursor + 1);
				const uint16 colourB = (uint16)(sample.word(cursor + 3) & 0x7FFF);
				blend(colourA, colourB, colours);
				blend24(colourA, colourB, blendedColours);
				cursor += 5;
				int64 blockOut = out;
				for (uint32 i = 0;; i++) {
					uint16 pixels[16];
					uint32 blended[16];
					for (uint k = 0; k < 16; k++) {
						const uint index = (sample.at(cursor + k / 4) >> (6 - 2 * (k % 4))) & 3;
						pixels[k] = colours[index];
						blended[k] = blendedColours[index];
					}

					putBlock(blockOut, pixels, blended, true);
					const uint lastIndex = (sample.at(cursor) >> 0) & 3;
					cursor += 4;
					blockOut += 8;
					if (runDefect ? lastIndex == 0 : i + 1 >= run)
						break;
				}

				advance = run;
				break;
			}
			default: // 0xE0 and above: nothing but the opcode
				cursor += 1;
				break;
			}

			out += (int64)advance * 8;
			blocksLeft -= (int32)advance;
		} while (blocksLeft > 0);

		if (rowOverrun)
			restoreHeads(blockRowStart, heads);

		blockRowStart += 4 * (int64)_stride;
	}
}

const Graphics::Surface *RpzaQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> data;
	data.resize(size);
	if (size < 4 || stream.read(data.data(), size) != size || data[0] != 0xE1)
		return nullptr;

	const uint32 length = ((uint32)data[1] << 16) | ((uint32)data[2] << 8) | data[3];
	if (length == 0 || length > size)
		return nullptr;

	Sample sample;
	sample.data = data.data() + 4;
	sample.size = size - 4;

	const bool runDefect = _rawRunDefect && _rawOutput;
	if (!runDefect && !isSafe(sample))
		return nullptr;

	decode(sample, runDefect);
	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createRpzaCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new RpzaQt(width, height, (profile.releaseMask & kProfileRpzaRawRuns) != 0 && version >= kVersion2_12);
}

} // End of namespace QuickTime
