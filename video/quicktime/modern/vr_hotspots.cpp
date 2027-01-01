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

#include "video/quicktime/modern/vr_hotspots.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/codec_formats.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/icm.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

VrObjectHotSpots::VrObjectHotSpots(ModernMovie &movie) : _movie(movie), _drawnTrackId(0), _valid(false) {
}

uint32 VrObjectHotSpots::idAt(uint32 hotSpotTrackId, uint32 imageTrackId, const Common::Point &point) {
	ModernTrack *hotSpots = _movie.trackById(hotSpotTrackId);
	ModernTrack *image = _movie.trackById(imageTrackId);

	if (!hotSpots || !image || !refresh(*hotSpots, *image))
		return 0;

	const int x = point.x - _drawn.box.left;
	const int y = point.y - _drawn.box.top;

	if (x < 0 || y < 0 || x >= _picture.w || y >= _picture.h)
		return 0;

	return *(const byte *)_picture.getBasePtr(x, y);
}

// Whether what the picture shows is what it would show now
bool VrObjectHotSpots::isCurrent(const ModernTrack &hotSpots, int32 sample, const ModernTrack &image, const Common::Rect &box) const {
	if (!_valid || hotSpots.id() != _drawnTrackId || sample != _drawn.sample || box != _drawn.box)
		return false;

	if (!matrixEqual(image.matrix(), _drawn.imageMatrix) || !matrixEqual(_movie.matrix(), _drawn.movieMatrix))
		return false;

	return image.clip() ? (_drawn.hasClip && *image.clip() == _drawn.clip) : !_drawn.hasClip;
}

// The picture is the one that the movie has drawn last: the frame of the hot spot track that shows at the
// time of the movie, put where the image track is
bool VrObjectHotSpots::refresh(ModernTrack &hotSpots, const ModernTrack &image) {
	const int32 sample = hotSpots.sampleShownAt(_movie.getCurrentTime());
	const Common::Rect box = _movie.box();

	if (sample < 0 || box.isEmpty())
		return false;

	if (isCurrent(hotSpots, sample, image, box))
		return true;

	Source wanted;
	wanted.sample = sample;
	wanted.imageMatrix = image.matrix();
	wanted.movieMatrix = _movie.matrix();
	wanted.box = box;

	if (image.clip()) {
		wanted.hasClip = true;
		wanted.clip = *image.clip();
	}

	_valid = false;
	draw(hotSpots, wanted);
	return _valid;
}

void VrObjectHotSpots::draw(ModernTrack &hotSpots, const Source &source) {
	SampleSource *samples = hotSpots.media().samples();
	const uint32 sample = (uint32)source.sample;

	if (!samples || sample >= samples->sampleCount())
		return;

	const SampleDescription *description = samples->description(sample);
	DescriptionPalette palette;

	// The pictures of the hot spots are made on a device of 8 bits with the table that such a device has; a track of no size
	// shows nothing
	if (!description || description->video.width == 0 || description->video.height == 0 || !displayPalette(8, palette))
		return;

	if (fixRound(hotSpots.width()) <= 0 || fixRound(hotSpots.height()) <= 0)
		return;

	// A frame that is not a key frame changes the picture that the frames before it made
	const uint32 descriptionId = samples->descriptionId(sample);
	uint32 first = sample;

	if (!samples->isSync(sample) && samples->syncAtOrBefore(sample, first) && samples->descriptionId(first) != descriptionId)
		first = sample;

	_picture.create(source.box.width(), source.box.height(), Graphics::PixelFormat::createFormatCLUT8());
	_picture.clear(0);

	IcmDestination destination;
	destination.surface = _picture.surfacePtr();
	destination.rect = source.box;
	destination.palette = palette.rgb;
	destination.paletteSize = palette.colors;
	destination.depth = 8;

	// The picture of a sample goes to the rectangle of the track, and the track goes where the image track is
	Matrix toMovie = source.imageMatrix;
	matrixConcat(source.movieMatrix, toMovie);

	Matrix toTrack;
	matrixFromRects(toTrack, Common::Rect(0, 0, description->video.width, description->video.height),
		Common::Rect(0, 0, fixRound(hotSpots.width()), fixRound(hotSpots.height())));
	matrixConcat(toMovie, toTrack);

	Region mask;
	Common::Array<byte> bytes;

	if (samples->read(first, bytes) != kNoErr)
		return;

	SequenceSetup setup;
	setup.matrix = toTrack;
	setup.data = bytes.data();
	setup.dataSize = bytes.size();

	if (source.hasClip) {
		mask = transformRegion(source.clip, toMovie);
		setup.mask = &mask;
	}

	ComponentResult error = kNoErr;
	Common::ScopedPtr<DecompressionSequence> sequence(_movie.runtime().icm().beginSequence(*description, destination, _movie.compositor(), setup, error));

	if (!sequence)
		return;

	for (uint32 current = first; current <= sample; current++) {
		if (current != first && samples->read(current, bytes) != kNoErr)
			return;

		FrameOutcome outcome;
		const uint32 flags = current == sample ? 0 : (uint32)kFrameNoScreenUpdate;
		const ComponentResult result = sequence->decompressFrame(bytes.data(), bytes.size(), flags, outcome);

		// A frame that changes nothing that can be seen is not a failure
		if (result != kNoErr && result != kCodecNothingToBlitErr)
			return;
	}

	_drawn = source;
	_drawnTrackId = hotSpots.id();
	_valid = true;
}

} // End of namespace QuickTimeModern
