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

#include "video/quicktime/modern/effect_sources.h"

#include "common/endian.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagReference = MKTAG('s', 's', 'r', 'c');
const OSType kTagInput = 0x0000696E;   // An input of the input map.
const OSType kTagSourceName = MKTAG('d', 't', 's', 't');

// The mode of the track of a video: a copy that dithers, with the colour at half
GraphicsMode copyMode() {
	GraphicsMode mode;
	mode.mode = kModeDitherCopy;
	mode.opColor[0] = mode.opColor[1] = mode.opColor[2] = 0x8000;
	return mode;
}

} // End of anonymous namespace

EffectSources::EffectSources(MediaHost &host) : _host(host) {
}

EffectSources::~EffectSources() {
	forget();
}

void EffectSources::release(Source &source) {
	source.sequence.reset();
	if (source.layer) {
		_host.compositor().releaseLayer(source.layer);
		source.layer = nullptr;
	}

	source.description = nullptr;
	source.decoded = -1;
	source.bytes.clear();
	source.view.setPixels(nullptr);
	source.view.w = source.view.h = source.view.pitch = 0;
	source.unconverted = false;
}

void EffectSources::forget() {
	for (uint i = 0; i < _sources.size(); i++)
		release(_sources[i]);
}

void EffectSources::rebuild() {
	forget();
	_sources.clear();

	const TrackInfo &track = _host.trackInfo();
	const TrackReference *references = track.reference(kTagReference);
	if (!references)
		return;

	AtomContainer inputs;
	if (!inputs.load(track.media.inputMap.data(), track.media.inputMap.size()))
		return;

	// The input that has the number of a reference names the source that the track of the reference is
	for (uint i = 0; i < references->trackIds.size(); i++) {
		const AtomContainer::Atom input = inputs.findChildById(0, kTagInput, (int32)i + 1);
		const AtomContainer::Atom name = input ? inputs.findChildById(input, kTagSourceName, 1) : 0;
		uint32 size = 0;
		const byte *data = name ? inputs.dataOf(name, size) : nullptr;
		if (!data || size < 4)
			continue;

		Source source;
		source.name = READ_BE_UINT32(data);
		source.trackId = references->trackIds[i];
		_sources.push_back(source);
	}
}

ComponentResult EffectSources::decode(Source &source, FrameDataSource &frames, uint32 frame, int width, int height) {
	Common::Array<byte> data;
	uint32 descriptionId = 0;
	ComponentResult error = frames.readFrame(frame, data, descriptionId);
	if (error != kNoErr)
		return error;

	const SampleDescription *description = frames.frameDescription(descriptionId);
	if (!description || description->video.width == 0 || description->video.height == 0)
		return kBadImageDescription;

	// 3.0 does not convert a 'raw ' picture that is not in 32 bits: the effect reads its bytes as the pixels of its own size
	if (_host.version() < kVersion4_12 && description->format == MKTAG('r', 'a', 'w', ' ') && description->video.depth != 32)
		return showAsPixels(source, data, *description, width, height);

	// The picture is made again when the size of the effect or the description of the frame changed
	if (!source.sequence || source.width != width || source.height != height || source.description != description) {
		release(source);

		Graphics::PixelFormat format;
		pixelFormatOfTag(kPixel32BGRA, format);
		source.layer = _host.compositor().newLayer(Common::Rect(width, height), format);
		if (!source.layer)
			return kMemFullErr;

		IcmDestination destination;
		destination.surface = source.layer->surface().surfacePtr();
		destination.rect = Common::Rect(width, height);

		// The picture of the source is stretched to the size of the effect
		SequenceSetup setup;
		matrixFromRects(setup.matrix, Common::Rect(description->video.width, description->video.height), Common::Rect(width, height));
		setup.mode = copyMode();
		setup.data = data.data();
		setup.dataSize = data.size();

		DecompressionSequence *sequence = _host.icm().beginSequence(*description, destination, _host.compositor(), setup, error);
		if (!sequence) {
			release(source);
			return error;
		}

		source.sequence.reset(sequence);
		source.description = description;
		source.width = width;
		source.height = height;
		source.decoded = -1;
	}

	// A frame that is not a key frame goes on from the one before it, which is decoded first when the picture is not there
	uint32 first = frame;
	if (source.decoded < 0 || (int32)frame != source.decoded + 1) {
		if (!frames.keyFrameAtOrBefore(frame, first))
			first = frame;
	}

	for (uint32 current = first; current <= frame; current++) {
		if (current != frame || first != frame) {
			error = frames.readFrame(current, data, descriptionId);
			if (error != kNoErr)
				return error;
		}

		FrameOutcome outcome;
		const bool last = current == frame;
		error = source.sequence->decompressFrame(data.data(), data.size(), last ? 0 : (uint32)(kFrameNoScreenUpdate | kFrameCatchUp), outcome);
		if (error != kNoErr && error != kCodecNothingToBlitErr)
			return error;
	}

	source.decoded = (int32)frame;
	return kNoErr;
}

// The rows are as far apart as the data says, so that a row of pixels reaches into the next row of the picture and the last ones go past
// the data, where there is nothing to read
ComponentResult EffectSources::showAsPixels(Source &source, const Common::Array<byte> &data, const SampleDescription &description, int width,
		int height) {
	release(source);

	const int pitch = (int)data.size() / height;
	const uint32 needed = (uint32)(height - 1) * pitch + (uint32)width * 4;
	source.bytes.resize(MAX<uint32>(needed, data.size()));
	memcpy(source.bytes.data(), data.data(), data.size());

	Graphics::PixelFormat format;
	pixelFormatOfTag(kPixel32BGRA, format);
	source.view.init(width, height, pitch, source.bytes.data(), format);
	source.description = &description;
	source.width = width;
	source.height = height;
	source.unconverted = true;
	return kNoErr;
}

const Graphics::Surface *EffectSources::source(OSType name, int width, int height) {
	for (uint i = 0; i < _sources.size(); i++) {
		Source &source = _sources[i];
		if (source.name != name)
			continue;

		MediaHandler *handler = _host.trackHandler(source.trackId);
		FrameDataSource *frames = handler ? handler->frameDataSource() : nullptr;
		if (!frames)
			return nullptr;

		const int32 frame = frames->frameAtMovieTime(_time.value);
		if (frame < 0)
			return nullptr;

		if (source.decoded != frame || (!source.layer && !source.unconverted) || source.width != width || source.height != height) {
			if (decode(source, *frames, (uint32)frame, width, height) != kNoErr)
				return nullptr;

			source.decoded = frame;
		}

		return source.unconverted ? &source.view : source.layer->surface().surfacePtr();
	}

	return nullptr;
}

} // End of namespace QuickTimeModern
