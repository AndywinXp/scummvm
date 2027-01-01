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

#include "video/quicktime/modern/vr_tiles.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The biggest picture that a tile may have: a side that a 16 bit rectangle holds
const uint kMaxTileSide = 32767;

} // End of anonymous namespace

VrTileDecoder::VrTileDecoder(ModernMovie &movie) : _movie(movie) {
}

VrTileDecoder::~VrTileDecoder() {
}

VrTileDecoder::Slot *VrTileDecoder::slotFor(uint32 trackId, uint32 descriptionId, const SampleDescription &description, const Graphics::PixelFormat &format) {
	for (uint i = 0; i < _slots.size(); i++) {
		Slot &slot = *_slots[i];
		if (slot.trackId == trackId && slot.descriptionId == descriptionId && slot.format == format)
			return &slot;
	}

	const uint width = description.video.width;
	const uint height = description.video.height;
	if (width == 0 || height == 0 || width > kMaxTileSide || height > kMaxTileSide)
		return nullptr;

	Common::SharedPtr<Slot> slot(new Slot());
	slot->trackId = trackId;
	slot->descriptionId = descriptionId;
	slot->format = format;
	slot->picture.create(width, height, format);

	IcmDestination destination;
	destination.surface = slot->picture.surfacePtr();
	destination.rect = Common::Rect(width, height);

	// A picture of indices has the colour table of the description, so that the codec writes the
	// indices of the data as they are
	if (format.bytesPerPixel == 1) {
		if (!descriptionPalette(description, slot->palette) && !displayPalette(8, slot->palette))
			return nullptr;

		destination.palette = slot->palette.rgb;
		destination.paletteSize = slot->palette.colors;
		destination.depth = 8;
	}

	ComponentResult error = kNoErr;
	slot->sequence.reset(_movie.runtime().icm().beginSequence(description, destination, _movie.compositor(), error));
	if (!slot->sequence)
		return nullptr;

	_slots.push_back(slot);
	return slot.get();
}

bool VrTileDecoder::decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) {
	ModernTrack *track = _movie.trackById(trackId);
	SampleSource *samples = track ? track->media().samples() : nullptr;
	if (!samples || sample >= samples->sampleCount())
		return false;

	const SampleDescription *description = samples->description(sample);
	if (!description)
		return false;

	const uint32 descriptionId = samples->descriptionId(sample);
	Slot *slot = slotFor(trackId, descriptionId, *description, format);
	if (!slot)
		return false;

	// A frame that is not a key frame changes the picture that the frames before it made: they are
	// decoded first
	uint32 first = sample;
	if (!samples->isSync(sample) && samples->syncAtOrBefore(sample, first) && samples->descriptionId(first) != descriptionId)
		first = sample;

	if (first != sample)
		slot->sequence->flush();

	for (uint32 current = first; current <= sample; current++) {
		Common::Array<byte> bytes;
		if (samples->read(current, bytes) != kNoErr)
			return false;

		FrameOutcome outcome;
		const uint32 flags = current == sample ? 0 : (uint32)kFrameNoScreenUpdate;
		const ComponentResult error = slot->sequence->decompressFrame(bytes.data(), bytes.size(), flags, outcome);

		// A frame that changes nothing that can be seen is not a failure
		if (error != kNoErr && error != kCodecNothingToBlitErr)
			return false;
	}

	tile.copyFrom(slot->picture);
	return true;
}

} // End of namespace QuickTimeModern
