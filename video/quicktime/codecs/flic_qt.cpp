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

namespace QuickTime {

namespace {

enum ChunkType {
	kChunkColor256 = 4,
	kChunkDeltaWords = 7,
	kChunkColor64 = 11,
	kChunkDeltaBytes = 12,
	kChunkBlack = 13,
	kChunkByteRun = 15,
	kChunkCopy = 16
};

const uint kFrameHeaderSize = 16;
const uint kChunkHeaderSize = 6;

// The bits of the first word of a line of word deltas: a negative word with both bits set skips lines, a word with the top bit alone holds the
// colour of the last pixel of the line.
const uint16 kOpcodeMask = 0xC000;
const uint16 kOpcodeSkipLines = 0xC000;
const uint16 kOpcodeLastPixel = 0x8000;

/**
 * An Autodesk Animator picture (FLI and FLC).
 *
 * The decoder keeps the pixels of the picture with the colours that the table had when they were drawn, because a frame that changes the table
 * leaves the pixels that it does not draw as they were. A frame is a header and chunks: one of the two colour kinds updates the colour table
 * (the first of them in the frame is the one that counts, and it is applied before the pixels), one of the pixel kinds draws the lines.
 */
class FlicQt : public QtCodec {
public:
	FlicQt(uint16 width, uint16 height) : _width(width), _height(height) {
		_surface.create(width, height, getPixelFormat());
		memset(_surface.getPixels(), 0, (size_t)_surface.pitch * _surface.h);
		memset(_colors, 0, sizeof(_colors));
	}

	~FlicQt() override { _surface.free(); }

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;

	Graphics::PixelFormat getPixelFormat() const override { return Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0); }

private:
	// A cursor over the bytes of a chunk that never goes past the end of them
	struct Reader {
		const byte *data;
		uint32 size;
		uint32 position;

		Reader(const byte *bytes, uint32 count, uint32 start) : data(bytes), size(count), position(start) {}

		bool has(uint32 count) const { return size - position >= count; }
		byte byteAt() { return data[position++]; }
		uint16 word() {
			const uint16 value = READ_LE_UINT16(data + position);
			position += 2;
			return value;
		}
	};

	void setPalette(const byte *chunk, uint32 size, bool sixBit);
	void put(int x, int y, byte index);
	void clear();
	bool byteRunLine(Reader &reader, int y);
	void byteRun(Reader &reader);
	void copy(Reader &reader);
	void deltaBytes(Reader &reader);
	void deltaWords(Reader &reader);

	uint16 _width;
	uint16 _height;
	Graphics::Surface _surface;
	byte _colors[256][3];
};

void FlicQt::setPalette(const byte *chunk, uint32 size, bool sixBit) {
	// packets of a number of entries to skip, a number of colours (none means all 256) and their red, green and blue values
	Reader reader(chunk, size, 0);
	if (!reader.has(2))
		return;

	uint packets = reader.word();
	uint index = 0;
	for (; packets && reader.has(2); packets--) {
		index += reader.byteAt();
		uint count = reader.byteAt();
		if (count == 0)
			count = 256;

		for (; count && reader.has(3); count--, index++) {
			byte components[3];
			for (uint i = 0; i < 3; i++) {
				components[i] = reader.byteAt();
				if (sixBit)
					components[i] = (byte)((components[i] >> 4) | (components[i] << 2));
			}

			if (index < 256)
				memcpy(_colors[index], components, 3);
		}
	}
}

void FlicQt::put(int x, int y, byte index) {
	if (x < 0 || x >= _width || y < 0 || y >= _height)
		return;

	*(uint32 *)_surface.getBasePtr(x, y) = _surface.format.RGBToColor(_colors[index][0], _colors[index][1], _colors[index][2]);
}

void FlicQt::clear() {
	for (int y = 0; y < _height; y++)
		memset(_surface.getBasePtr(0, y), 0, (size_t)_width * 4);
}

// A line of runs: the first byte is a number of packets that the line does not need, then the runs go on until the line is full. A run of a
// positive length repeats the next colour, a negative one copies that many colours.
bool FlicQt::byteRunLine(Reader &reader, int y) {
	if (!reader.has(1))
		return false;

	reader.position++;
	int x = 0;
	while (x < _width) {
		if (!reader.has(1))
			return false;

		const int8 count = (int8)reader.byteAt();
		if (count >= 0) {
			if (!reader.has(1))
				return false;

			const byte index = reader.byteAt();
			for (int i = 0; i < count && x < _width; i++)
				put(x++, y, index);
		} else {
			for (int i = 0; i < -count; i++) {
				if (!reader.has(1))
					return false;

				const byte index = reader.byteAt();
				if (x < _width)
					put(x, y, index);

				x++;
			}
		}
	}

	return true;
}

void FlicQt::byteRun(Reader &reader) {
	for (int y = 0; y < _height; y++) {
		if (!byteRunLine(reader, y))
			return;
	}
}

void FlicQt::copy(Reader &reader) {
	for (int y = 0; y < _height; y++) {
		if (!reader.has(_width))
			return;

		for (int x = 0; x < _width; x++)
			put(x, y, reader.byteAt());
	}
}

// Lines that start at a line and hold packets of a number of pixels to skip, then either a run of one colour (a negative count) or a number of colours.
void FlicQt::deltaBytes(Reader &reader) {
	if (!reader.has(4))
		return;

	int y = reader.word();
	uint lines = reader.word();
	for (; lines; lines--, y++) {
		if (!reader.has(1))
			return;

		uint packets = reader.byteAt();
		int x = 0;
		for (; packets; packets--) {
			if (!reader.has(2))
				return;

			x += reader.byteAt();
			const int8 count = (int8)reader.byteAt();
			if (count < 0) {
				if (!reader.has(1))
					return;

				const byte index = reader.byteAt();
				// a run of 128 is not a run: the byte of the colour is taken and nothing is drawn
				if (count == -128)
					continue;

				for (int i = 0; i < -count; i++)
					put(x + i, y, index);

				x += -count;
			} else {
				if (!reader.has((uint32)count))
					return;

				for (int i = 0; i < count; i++)
					put(x + i, y, reader.byteAt());

				x += count;
			}
		}
	}
}

// Lines of words: a line starts with words that skip lines (a negative number) or name the colour of the last pixel of the line, and ends with the
// word that counts its packets. A packet skips pixels, then repeats a pair of colours (a negative count) or gives pairs of colours.
void FlicQt::deltaWords(Reader &reader) {
	if (!reader.has(2))
		return;

	uint lines = reader.word();
	int y = 0;
	for (; lines; lines--) {
		int skip = 0;
		uint packets = 0;
		bool hasLastPixel = false;
		byte lastPixel = 0;

		for (;;) {
			if (!reader.has(2))
				return;

			const uint16 opcode = reader.word();
			const uint16 kind = opcode & kOpcodeMask;
			if (kind == kOpcodeSkipLines) {
				skip += (int)(0x10000 - opcode);
				continue;
			}

			if (kind == kOpcodeLastPixel) {
				if (!reader.has(2))
					return;

				lastPixel = (byte)opcode;
				hasLastPixel = true;
				packets = reader.word();
			} else if (kind == 0) {
				packets = opcode;
			} else {
				// the other opcodes have no meaning: every packet of the line is taken as one
				packets = _width;
			}

			break;
		}

		// a line that has more packets than pixels ends the chunk
		if (packets > _width)
			return;

		const int row = y + skip;
		int x = 0;
		for (; packets; packets--) {
			if (!reader.has(2))
				return;

			x += reader.byteAt();
			const int8 count = (int8)reader.byteAt();
			if (count < 0) {
				if (!reader.has(2))
					return;

				const byte first = reader.byteAt();
				const byte second = reader.byteAt();
				for (int i = 0; i < -count; i++) {
					put(x + 2 * i, row, first);
					put(x + 2 * i + 1, row, second);
				}

				x += 2 * -count;
			} else {
				if (!reader.has(2 * (uint32)count))
					return;

				for (int i = 0; i < count; i++) {
					put(x + 2 * i, row, reader.byteAt());
					put(x + 2 * i + 1, row, reader.byteAt());
				}

				x += 2 * count;
			}
		}

		if (hasLastPixel)
			put(_width - 1, row, lastPixel);

		y = row + 1;
	}
}

const Graphics::Surface *FlicQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 available = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(available);
	if (available < kFrameHeaderSize || stream.read(sample.data(), available) != available)
		return nullptr;

	// the frame is as long as its header says, and the chunks follow its first 16 bytes
	const uint32 frameSize = MIN<uint32>(READ_LE_UINT32(sample.data()), available);

	// the first chunk of the pixel kinds and the first of the colour kinds
	const byte *pixels = nullptr;
	uint32 pixelsSize = 0;
	uint pixelsType = 0;
	const byte *colors = nullptr;
	uint32 colorsSize = 0;
	bool sixBit = false;

	for (uint32 position = kFrameHeaderSize; position + kChunkHeaderSize <= frameSize;) {
		const uint32 chunkSize = READ_LE_UINT32(sample.data() + position);
		const uint type = READ_LE_UINT16(sample.data() + position + 4);
		if (chunkSize < kChunkHeaderSize || chunkSize > frameSize - position)
			break;

		const byte *body = sample.data() + position + kChunkHeaderSize;
		const uint32 bodySize = chunkSize - kChunkHeaderSize;
		switch (type) {
		case kChunkDeltaWords:
		case kChunkDeltaBytes:
		case kChunkBlack:
		case kChunkByteRun:
		case kChunkCopy:
			if (!pixels) {
				pixels = body;
				pixelsSize = bodySize;
				pixelsType = type;
			}
			break;
		case kChunkColor256:
		case kChunkColor64:
			if (!colors) {
				colors = body;
				colorsSize = bodySize;
				sixBit = type == kChunkColor64;
			}
			break;
		default:
			break;
		}

		position += chunkSize;
	}

	// the colours of the frame are the colours of the pixels that it draws
	if (colors)
		setPalette(colors, colorsSize, sixBit);

	Reader reader(pixels, pixelsSize, 0);
	switch (pixelsType) {
	case kChunkDeltaWords:
		deltaWords(reader);
		break;
	case kChunkDeltaBytes:
		deltaBytes(reader);
		break;
	case kChunkBlack:
		clear();
		break;
	case kChunkByteRun:
		byteRun(reader);
		break;
	case kChunkCopy:
		copy(reader);
		break;
	default:
		break;
	}

	return &_surface;
}

} // End of anonymous namespace

Image::Codec *createFlicCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new FlicQt(width, height);
}

} // End of namespace QuickTime
