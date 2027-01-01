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
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/stream.h"
#include "image/codecs/smc.h"

namespace QuickTime {

namespace {

// The bytes at the start of a row of the display that the last block of the row above can reach.
const uint kHeadBytes = 12;

/**
 * Apple Graphics through the ScummVM decoder.
 *
 * The decoder lays blocks out with the width of the image as the row length,
 * so the last blocks of an image whose width is not a multiple of four would
 * wrap into the next row. It decodes a canvas of whole blocks instead, and the
 * adapter shows the image part of it. The module ignores the length at the
 * start of the sample while the decoder warns when it differs from the size of
 * the sample, so the length is made to agree.
 *
 * The module writes the bitmap of a display with rows that are not a whole number of
 * blocks long, so the part of the last block of a row that lies past the end of the row
 * lands on the first pixels of the next row. It saves the heads of the rows that its
 * last block reaches, and puts them back after the block row, only when the last block
 * is the start of a code; a code that reaches the end of the row from further back leaves
 * those pixels as they landed, and the samples that follow keep them wherever they do not
 * draw the first block of the row again. The pixels that landed are remembered here
 * and put on the display after the converter made it.
 */
class SmcQt : public QtCodec {
public:
	SmcQt(uint16 width, uint16 height);

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _decoder->getPixelFormat(); }

	void setOutput(OutputType type, uint8 bitmapType) override;
	void adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) override;

private:
	// A byte of the head of a row that a pixel of the last block of the row above wrote: the pixel of
	// the canvas, where the pattern of the dither sat at it, and which byte of the converted pixel it is
	struct Head {
		bool landed;
		byte index;
		byte column;
		byte row;
		byte part;

		Head() : landed(false), index(0), column(0), row(0), part(0) {}
	};

	bool layOut(uint32 &rowBytes, uint32 &restoreBytes) const;
	void followBlocks(const byte *sample, uint32 size, const Graphics::Surface &canvas);
	void clearHead(uint row);
	void land(const Graphics::Surface &canvas, uint blockRow, uint row, uint32 rowBytes);
	byte convertedByte(const Head &head, const Graphics::Surface &display, const SourceInfo &info, FrameConverter &converter) const;

	Common::ScopedPtr<Image::SMCDecoder> _decoder;
	uint16 _width;
	uint16 _height;
	uint _blockRows;
	uint _blocksPerRow;
	uint _pixelBytes; // of the bitmap that the module writes, 0 for raw output
	Common::Array<Head> _heads;
};

SmcQt::SmcQt(uint16 width, uint16 height) : _decoder(new Image::SMCDecoder((width + 3u) & ~3u, (height + 3u) & ~3u)), _width(width), _height(height),
		_blockRows((height + 3u) >> 2), _blocksPerRow((width + 3u) >> 2), _pixelBytes(0) {
	_heads.resize((_blockRows * 4 + 5) * kHeadBytes);
}

void SmcQt::setOutput(OutputType type, uint8 bitmapType) {
	_pixelBytes = 0;
	if (type != kOutputBitmap)
		return;

	switch (bitmapType) {
	case kBitmapIndex8:
		_pixelBytes = 1;
		break;
	case kBitmapRgb555:
	case kBitmapRgb565:
	case kBitmapRgb565Swapped:
		_pixelBytes = 2;
		break;
	case kBitmapRgb888:
	case kBitmapBgr888:
		_pixelBytes = 3;
		break;
	default:
		break;
	}
}

// The length of a row of the bitmap of the module, and how many bytes of the heads it puts back. False when the last
// block of a row stays inside the row, or the module does not look at it.
bool SmcQt::layOut(uint32 &rowBytes, uint32 &restoreBytes) const {
	uint32 blockBytes = 0;
	bool looks = false;

	switch (_pixelBytes) {
	case 1:
		rowBytes = ((uint32)_width + 1) & ~1u;
		restoreBytes = 2;
		looks = (((uint32)_width + 1) & 2) != 0;
		break;
	case 2:
		rowBytes = 2u * _width;
		restoreBytes = 6;
		looks = (_width & 3) != 0;
		break;
	case 3:
		rowBytes = (3u * _width + 1) & ~1u;
		restoreBytes = 9;
		looks = (_width & 3) != 0;
		break;
	default:
		return false;
	}

	blockBytes = 4 * _pixelBytes;
	return looks && _blocksPerRow * blockBytes > rowBytes;
}

// Follow the codes of a sample the way the module does, to know which pixels of the rows below the last
// block of a row it left on the display.
void SmcQt::followBlocks(const byte *sample, uint32 size, const Graphics::Surface &canvas) {
	uint32 rowBytes, restoreBytes;
	if (!layOut(rowBytes, restoreBytes))
		return;

	uint32 pos = 4;
	for (uint blockRow = 0; blockRow < _blockRows; blockRow++) {
		uint blocksLeft = _blocksPerRow;
		bool saved = false;
		Common::Array<Head> before;

		for (;;) {
			if (pos >= size)
				return;

			const uint opcode = sample[pos++];
			const uint kind = opcode >> 4;
			uint count = (opcode & 0xF) + 1;
			if (((kind & 1) != 0 && kind < 8) || kind == 0xF) {
				if (pos >= size)
					return;

				count = sample[pos++] + 1u;
			}

			const uint first = _blocksPerRow - blocksLeft;
			switch (kind) {
			case 0x4:
			case 0x5:
				count *= 2;
				break;
			case 0x6:
			case 0x7:
				pos += 1;
				break;
			case 0x8:
			case 0x9:
				pos += (kind == 0x8 ? 2 : 1) + 2 * count;
				break;
			case 0xA:
			case 0xB:
				pos += (kind == 0xA ? 4 : 1) + 4 * count;
				break;
			case 0xC:
			case 0xD:
				pos += (kind == 0xC ? 8 : 1) + 6 * count;
				break;
			case 0xE:
			case 0xF:
				pos += 16 * count;
				break;
			default:
				break;
			}

			if (kind >= 2) {
				if (blocksLeft == 1) {
					// the heads of the four rows under the first row of the block row are saved
					saved = true;
					before.clear();
					for (uint r = 1; r <= 4; r++) {
						for (uint b = 0; b < kHeadBytes; b++)
							before.push_back(_heads[(blockRow * 4 + r) * kHeadBytes + b]);
					}
				}

				const bool reachesLast = first + count >= _blocksPerRow;
				if (kind <= 0x7) {
					// repeats and fills write a row of the whole run before the next row
					for (uint r = 0; r < 4; r++) {
						if (first == 0)
							clearHead(blockRow * 4 + r);

						if (reachesLast)
							land(canvas, blockRow, r, rowBytes);
					}
				} else {
					// the other codes write a block at a time, a row of it after the other
					for (uint block = first; block < first + count; block++) {
						for (uint r = 0; r < 4; r++) {
							if (block == 0)
								clearHead(blockRow * 4 + r);

							if (block == _blocksPerRow - 1)
								land(canvas, blockRow, r, rowBytes);
						}
					}
				}
			}

			if (blocksLeft <= count)
				break;

			blocksLeft -= count;
		}

		if (saved) {
			for (uint r = 1; r <= 4; r++) {
				for (uint b = 0; b < restoreBytes && b < kHeadBytes; b++)
					_heads[(blockRow * 4 + r) * kHeadBytes + b] = before[(r - 1) * kHeadBytes + b];
			}
		}
	}
}

// A row is written from its first pixel: what an earlier row left on its head is drawn over.
void SmcQt::clearHead(uint row) {
	for (uint b = 0; b < kHeadBytes; b++)
		_heads[row * kHeadBytes + b] = Head();
}

// A row of the last block of a block row was written: what it holds past the end of its row lands on the head of the next row.
void SmcQt::land(const Graphics::Surface &canvas, uint blockRow, uint row, uint32 rowBytes) {
	const uint blockBytes = 4 * _pixelBytes;
	const uint start = (_blocksPerRow - 1) * blockBytes;
	const uint y = blockRow * 4 + row;

	for (uint k = 0; k < blockBytes; k++) {
		if (start + k < rowBytes)
			continue;

		const uint offset = start + k - rowBytes;
		if (offset >= kHeadBytes)
			continue;

		const uint x = (_blocksPerRow - 1) * 4 + k / _pixelBytes;
		Head &head = _heads[(y + 1) * kHeadBytes + offset];
		head.landed = true;
		head.index = *(const byte *)canvas.getBasePtr(x, y);
		head.column = x & 3;
		head.row = y & 3;
		head.part = k % _pixelBytes;
	}
}

byte SmcQt::convertedByte(const Head &head, const Graphics::Surface &display, const SourceInfo &info, FrameConverter &converter) const {
	// a tile of four rows and four columns that has the index where the pattern of the dither stood
	Graphics::Surface tile;
	tile.create(4, 4, Graphics::PixelFormat::createFormatCLUT8());
	memset(tile.getPixels(), 0, (size_t)tile.pitch * tile.h);
	*(byte *)tile.getBasePtr(head.column, head.row) = head.index;

	Graphics::Surface made;
	made.create(4, 4, display.format);
	converter.convert(tile, info, made, head.row, head.row + 1);
	const byte value = *((const byte *)made.getBasePtr(head.column, head.row) + head.part);
	made.free();
	tile.free();
	return value;
}

void SmcQt::adjustDisplay(Graphics::Surface &display, const Graphics::Surface &frame, const SourceInfo &info, FrameConverter &converter, int top, int bottom) {
	if (_pixelBytes == 0 || display.format.bytesPerPixel != _pixelBytes)
		return;

	for (int y = MAX(top, 0); y < bottom && y < (int)_height && y < display.h; y++) {
		for (uint b = 0; b < kHeadBytes && b < (uint)display.w * _pixelBytes; b++) {
			const Head &head = _heads[(uint)y * kHeadBytes + b];
			if (head.landed)
				*((byte *)display.getBasePtr(0, y) + b) = convertedByte(head, display, info, converter);
		}
	}
}

const Graphics::Surface *SmcQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	if (size < 4)
		return nullptr;

	Common::Array<byte> sample;
	sample.resize(size);
	if (stream.read(sample.data(), size) != size)
		return nullptr;

	sample[1] = (byte)(size >> 16);
	sample[2] = (byte)(size >> 8);
	sample[3] = (byte)size;

	Common::MemoryReadStream sampleStream(sample.data(), size);
	const Graphics::Surface *canvas = _decoder->decodeFrame(sampleStream);
	if (canvas)
		followBlocks(sample.data(), size, *canvas);

	return canvas;
}

} // End of anonymous namespace

Image::Codec *createSmcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new SmcQt(width, height);
}

} // End of namespace QuickTime
