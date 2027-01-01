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

/**
 * Apple Graphics through the ScummVM decoder.
 *
 * The decoder lays blocks out with the width of the image as the row length,
 * so the last blocks of an image whose width is not a multiple of four would
 * wrap into the next row. It decodes a canvas of whole blocks instead, and the
 * adapter shows the image part of it. The module ignores the length at the
 * start of the sample while the decoder warns when it differs from the size of
 * the sample, so the length is made to agree.
 */
class SmcQt : public QtCodec {
public:
	SmcQt(uint16 width, uint16 height) : _decoder(new Image::SMCDecoder((width + 3u) & ~3u, (height + 3u) & ~3u)) {}

	const Graphics::Surface *decodeFrame(Common::SeekableReadStream &stream) override;
	Graphics::PixelFormat getPixelFormat() const override { return _decoder->getPixelFormat(); }

private:
	Common::ScopedPtr<Image::SMCDecoder> _decoder;
};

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
	return _decoder->decodeFrame(sampleStream);
}

} // End of anonymous namespace

Image::Codec *createSmcCodec(const CodecProfile &profile, uint16 width, uint16 height, uint16 depth, Version version) {
	return new SmcQt(width, height);
}

} // End of namespace QuickTime
