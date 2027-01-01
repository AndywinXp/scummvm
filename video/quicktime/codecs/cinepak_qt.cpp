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
#include "image/codecs/cinepak.h"

namespace QuickTime {

namespace {

const uint kMaxStrips = 3;
const uint kFrameHeaderSize = 10;
const uint kStripHeaderSize = 12;
const uint kChunkHeaderSize = 4;

uint32 readUint24(const byte *p) {
	return ((uint32)p[0] << 16) | ((uint32)p[1] << 8) | p[2];
}

void writeUint24(byte *p, uint32 value) {
	p[0] = (byte)(value >> 16);
	p[1] = (byte)(value >> 8);
	p[2] = (byte)value;
}

/**
 * Cinepak through the ScummVM decoder, with the frame structure the module accepts.
 *
 * The leading blocks that are not frames are skipped, the strips of other kinds
 * and the chunks of unknown kinds are left out, the height of a strip is its
 * bottom minus its top, and a frame the module refuses is refused here. The
 * strip array of the ScummVM decoder is sized by the first frame, so a priming
 * frame sizes it for the largest frame the module takes before the first real
 * one.
 */
class CinepakQt : public QtCodec {
public:
	CinepakQt(uint16 width, uint16 height, uint16 depth) : _width(width), _height(height), _surfaceWidth(0), _surfaceHeight(0), _primed(false), _last(nullptr) {
		// The indexes of a palette video go through the colour table of the description. The codebooks
		// of the grey depth (40) hold the luminance, which is the grey level itself.
		const bool indexed = depth == 8;
		_decoder.reset(new Image::CinepakDecoder(indexed ? 8 : 24));
		if (!indexed)
			_decoder->setOutputPixelFormat(Graphics::PixelFormat::createFormatRGBA32());
	}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _decoder->getPixelFormat(); }
	bool setOutputPixelFormat(const Graphics::PixelFormat &format) override { return _decoder->setOutputPixelFormat(format); }

private:
	bool buildFrame(const byte *data, uint32 size, Common::Array<byte> &frame, uint &rows);
	void prime(uint width, uint rows);

	Common::ScopedPtr<Image::CinepakDecoder> _decoder;
	uint16 _width;
	uint16 _height;
	uint _surfaceWidth;
	uint _surfaceHeight;
	bool _primed;
	const Graphics::Surface *_last;
};

// Finds the frame inside the sample and copies it in the canonical form. rows gets the rows the strips cover.
bool CinepakQt::buildFrame(const byte *data, uint32 size, Common::Array<byte> &frame, uint &rows) {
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

	if (frameSize < kFrameHeaderSize)
		return false;

	const byte *header = data + offset;
	const int16 blocksWidth = (int16)READ_BE_UINT16(header + 4);
	const int16 stripCount = (int16)READ_BE_UINT16(header + 8);
	if (stripCount > (int)kMaxStrips)
		return false;

	if ((int16)(_width + 3) / 4 != blocksWidth / 4)
		return false;

	frame.clear();
	frame.resize(kFrameHeaderSize);
	memcpy(frame.data(), header, kFrameHeaderSize);
	rows = 0;
	if (stripCount <= 0)
		return true;

	// the blocks of a row are those of the description; ScummVM needs a width that is a multiple of four
	const uint16 codedWidth = (uint16)((_width + 3u) & ~3u);

	int32 remaining = (int32)frameSize;
	const byte *strip = header + kFrameHeaderSize;
	const byte *end = data + size;
	uint stripsKept = 0;
	uint totalRows = 0;
	while (remaining > 0) {
		if (end - strip < (int)kStripHeaderSize)
			return false;

		const byte id = strip[0];
		const uint32 stripSize = readUint24(strip + 1);
		// the frame length counts its own header: a strip must also end inside the sample
		if (stripSize > (uint32)remaining || stripSize < kStripHeaderSize || stripSize > (uint32)(end - strip))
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

			// the chunks: the unknown kinds are left out, a chunk that is too big for its strip refuses the frame
			Common::Array<byte> chunks;
			uint32 chunkOffset = kStripHeaderSize;
			while (chunkOffset < stripSize) {
				if (stripSize - chunkOffset < kChunkHeaderSize)
					return false;

				const byte chunkId = strip[chunkOffset];
				const uint32 chunkSize = readUint24(strip + chunkOffset + 1);
				if (chunkSize < kChunkHeaderSize || chunkSize > stripSize - chunkOffset)
					return false;

				if ((chunkId >= 0x20 && chunkId <= 0x27) || (chunkId >= 0x30 && chunkId <= 0x32)) {
					const uint32 at = chunks.size();
					chunks.resize(at + chunkSize);
					memcpy(chunks.data() + at, strip + chunkOffset, chunkSize);
				}

				chunkOffset += chunkSize;
			}

			const uint32 newSize = kStripHeaderSize + chunks.size();
			const uint32 at = frame.size();
			frame.resize(at + kStripHeaderSize);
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
				memcpy(frame.data() + at + kStripHeaderSize, chunks.data(), chunks.size());

			stripsKept++;
			totalRows += stripRows;

			// the strips of a frame never cover more rows than the image has: the module would write past its buffer
			if (totalRows > ((_height + 3u) & ~3u))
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

// A frame that sizes the strip array for the most strips the module takes and the surface for the frame.
void CinepakQt::prime(uint width, uint rows) {
	Common::Array<byte> frame;
	frame.resize(kFrameHeaderSize + kMaxStrips * kStripHeaderSize);
	byte *p = frame.data();
	memset(p, 0, frame.size());
	writeUint24(p + 1, frame.size());
	WRITE_BE_UINT16(p + 4, (uint16)width);
	WRITE_BE_UINT16(p + 6, (uint16)rows);
	WRITE_BE_UINT16(p + 8, (uint16)kMaxStrips);
	for (uint i = 0; i < kMaxStrips; i++) {
		byte *strip = p + kFrameHeaderSize + i * kStripHeaderSize;
		strip[0] = 0x10;
		WRITE_BE_UINT16(strip + 2, kStripHeaderSize);
		WRITE_BE_UINT16(strip + 10, (uint16)width);
	}

	Common::MemoryReadStream stream(frame.data(), frame.size());
	_decoder->decodeFrame(stream);
	_surfaceWidth = width;
	_surfaceHeight = rows;
	_primed = true;
}

const Graphics::Surface *CinepakQt::decodeFrame(Common::SeekableReadStream &stream) {
	const uint32 size = stream.size() - stream.pos();
	Common::Array<byte> sample;
	sample.resize(size);
	if (size == 0 || stream.read(sample.data(), size) != size)
		return _primed ? _last : nullptr;

	Common::Array<byte> frame;
	uint rows = 0;
	if (!buildFrame(sample.data(), size, frame, rows))
		return nullptr;

	const uint width = READ_BE_UINT16(frame.data() + 4);
	if (frame.size() == kFrameHeaderSize) {
		// no strips: nothing is drawn
		return _primed ? _last : nullptr;
	}

	// the strips never cover more rows than the image has, so the image sizes the surface
	if (!_primed)
		prime(width, (_height + 3u) & ~3u);

	if (width != _surfaceWidth || rows > _surfaceHeight)
		return nullptr;

	WRITE_BE_UINT16(frame.data() + 6, (uint16)_surfaceHeight);

	Common::MemoryReadStream frameStream(frame.data(), frame.size());
	_last = _decoder->decodeFrame(frameStream);
	return _last;
}

} // End of anonymous namespace

Image::Codec *createCinepakCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new CinepakQt(width, height, depth);
}

} // End of namespace QuickTime
