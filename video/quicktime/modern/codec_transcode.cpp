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

#include "video/quicktime/modern/codec_transcode.h"

#include "common/util.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"

namespace QuickTimeModern {

using namespace QuickTime;

bool ImageTranscoder::canDo(int16 selector) const {
	return selector >= kImageTranscoderConvertDescription && selector <= kImageTranscoderFlush;
}

ComponentResult ImageTranscoder::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kImageTranscoderConvertDescription: {
		ImageTranscoderDescriptionParams *block = static_cast<ImageTranscoderDescriptionParams *>(params);
		return convertDescription(instance, *block->source, *block->destination, block->data, block->size);
	}
	case kImageTranscoderTranscodeFrame: {
		ImageTranscoderFrameParams *block = static_cast<ImageTranscoderFrameParams *>(params);
		return transcodeFrame(instance, block->data, block->size, block->result, block->resultSize);
	}
	case kImageTranscoderDisposeFrame:
		disposeFrame(instance, static_cast<byte *>(params));
		return kNoErr;
	case kImageTranscoderFlush:
		flush(instance);
		return kNoErr;
	default:
		return kBadComponentSelector;
	}
}

ComponentResult ImageCodecManager::beginTranscode(const SampleDescription &source, OSType destination, ComponentInstance *&transcoder,
		SampleDescription &expanded, const byte *data, uint32 size) {
	transcoder = nullptr;
	ComponentDescription matching(kImageTranscoderComponentType, source.format, destination);

	// without a format to make, the first transcoder of the format that makes one that a codec
	// decodes is taken
	if (!destination) {
		for (ComponentID id = _components.findNext(0, matching); id != 0; id = _components.findNext(id, matching)) {
			ComponentDescription found;
			ComponentInfo info;
			if (!_components.describe(id, found, info))
				continue;

			ComponentInstance *probe = _components.openDefault(kImageCodecComponentType, found.manufacturer);
			if (probe) {
				_components.close(probe);
				destination = found.manufacturer;
				break;
			}
		}

		if (!destination)
			return kCantFindHandler;
	}

	matching.manufacturer = destination;
	ComponentResult result = kCantFindHandler;
	ComponentInstance *instance = nullptr;
	for (ComponentID id = _components.findNext(0, matching); id != 0; id = _components.findNext(id, matching)) {
		instance = _components.open(id);
		if (instance) {
			result = kNoErr;
			break;
		}

		result = kCantOpenHandler;
	}

	if (result != kNoErr)
		return result;

	ImageTranscoderDescriptionParams params;
	params.source = &source;
	params.destination = &expanded;
	params.data = data;
	params.size = size;
	result = _components.call(instance, kImageTranscoderConvertDescription, &params);
	if (result != kNoErr) {
		_components.call(instance, kImageTranscoderFlush, nullptr);
		_components.close(instance);
		return result;
	}

	// a description that the transcoder left with the name of the compressor that it came with takes
	// the name of the codec that decodes the new format
	if (source.video.compressorName == expanded.video.compressorName) {
		CodecCandidate candidate;
		if (selectCodec(destination, 0, candidate) == kNoErr)
			expanded.video.compressorName = candidate.info.typeName;
	}

	transcoder = instance;
	return kNoErr;
}

namespace {

/**
 * The uncompressed bitmaps of AVI files into 'raw ': the rows of the frame are turned upside down
 * and the colours of 16, 24 and 32 bits are written the other way round, which makes the pixels
 * of the bitmap the ones of QuickTime. The size of the picture that the description gave
 * is what the frames are cut by.
 */
class RgbUpsideDownTranscoder : public ImageTranscoder {
public:
	ComponentResult open(ComponentInstance *instance) override {
		setStorage(instance, new Picture());
		return kNoErr;
	}

	void close(ComponentInstance *instance) override {
		delete pictureOf(instance);
		setStorage(instance, nullptr);
	}

	ComponentResult convertDescription(ComponentInstance *instance, const SampleDescription &source, SampleDescription &destination,
		const byte *data, uint32 size) override;
	ComponentResult transcodeFrame(ComponentInstance *instance, const byte *data, uint32 size, byte *&result, uint32 &resultSize) override;
	void disposeFrame(ComponentInstance *instance, byte *frame) override { delete[] frame; }
	void flush(ComponentInstance *instance) override;

private:
	struct Picture {
		int16 height;
		int16 width;
		int16 depth;

		Picture() : height(0), width(0), depth(0) {}
	};

	static Picture *pictureOf(ComponentInstance *instance) { return static_cast<Picture *>(storage(instance)); }
};

ComponentResult RgbUpsideDownTranscoder::convertDescription(ComponentInstance *instance, const SampleDescription &source, SampleDescription &destination,
		const byte *data, uint32 size) {
	Picture *picture = pictureOf(instance);
	destination = source;
	destination.format = MKTAG('r', 'a', 'w', ' ');
	picture->height = (int16)source.video.height;
	picture->width = (int16)source.video.width;
	picture->depth = (int16)source.video.depth;
	return kNoErr;
}

// The pixels of a row of the bitmap, of a number of bytes each, with their bytes in the reverse order
void reversePixels(byte *row, uint32 pixels, uint bytes) {
	for (uint32 i = 0; i < pixels; i++, row += bytes) {
		for (uint b = 0; b < bytes / 2; b++)
			SWAP(row[b], row[bytes - 1 - b]);
	}
}

ComponentResult RgbUpsideDownTranscoder::transcodeFrame(ComponentInstance *instance, const byte *data, uint32 size, byte *&result, uint32 &resultSize) {
	const Picture *picture = pictureOf(instance);
	result = nullptr;
	resultSize = 0;

	// the rows of a frame are as many bytes as the frame has for each of them
	const int32 rows = picture->height;
	if (rows <= 0)
		return kCodecBadDataErr;

	const uint32 rowBytes = size / (uint32)rows;
	if (rowBytes == 0)
		return kCodecBadDataErr;

	byte *frame = new byte[size];
	memset(frame, 0, size);
	for (int32 row = 0; row < rows; row++)
		memcpy(frame + (uint32)row * rowBytes, data + (uint32)(rows - 1 - row) * rowBytes, rowBytes);

	// a row that has fewer pixels than the picture is wide is converted as far as it goes
	if (picture->depth == 16 || picture->depth == 24 || picture->depth == 32) {
		const uint bytes = (uint)picture->depth / 8;
		const uint32 pixels = MIN<uint32>((uint32)picture->width, rowBytes / bytes);
		for (int32 row = 0; row < rows; row++)
			reversePixels(frame + (uint32)row * rowBytes, pixels, bytes);
	}

	result = frame;
	resultSize = size;
	return kNoErr;
}

void RgbUpsideDownTranscoder::flush(ComponentInstance *instance) {
	Picture *picture = pictureOf(instance);
	picture->height = 0;
	picture->width = 0;
	picture->depth = 0;
}

// The version that GetComponentVersion answers
uint32 transcoderVersion(Version version) {
	if (version >= kVersion5_02)
		return 65546;

	return version >= kVersion4_12 ? 65542 : 65538;
}

} // End of anonymous namespace

uint registerModernTranscoders(QuickTime::ComponentManager &manager, Version version) {
	ComponentInfo info;
	info.name = "RGB Upside down to RGB";
	info.version = transcoderVersion(version);
	RgbUpsideDownTranscoder *transcoder = new RgbUpsideDownTranscoder();
	if (manager.registerComponent(ComponentDescription(kImageTranscoderComponentType, MKTAG('W', 'R', 'A', 'W'), MKTAG('r', 'a', 'w', ' ')), info,
			transcoder, kRegisterOwned))
		return 1;

	delete transcoder;
	return 0;
}

} // End of namespace QuickTimeModern
