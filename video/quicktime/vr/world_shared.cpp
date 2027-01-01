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

#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/vr/world_loader.h"

#include "common/str-enc.h"
#include "common/ustr.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

const QuickTime::OSType kAtomString = MKTAG('v', 'r', 's', 'g');
const QuickTime::OSType kAtomStringEncoding = MKTAG('v', 'r', 's', 'e');
const QuickTime::OSType kMediaVideo = MKTAG('v', 'i', 'd', 'e');

bool isFinite(float value) {
	return (value - value) == 0.0f;
}

// The text encodings of the Mac OS that a name can be written in
const uint32 kEncodingMacRoman = 0;
const uint32 kEncodingLatin1 = 0x0201;
const uint32 kEncodingWindowsLatin1 = 0x0500;
const uint32 kEncodingUtf8 = 0x08000100;

} // End of anonymous namespace

bool PanoramaAngles::finite() const {
	return isFinite(minPan) && isFinite(maxPan) && isFinite(minTilt) && isFinite(maxTilt) && isFinite(minFieldOfView) && isFinite(maxFieldOfView) &&
		isFinite(defaultPan) && isFinite(defaultTilt) && isFinite(defaultFieldOfView);
}

void settlePanoramaAngles(const PanoramaAngles &angles, bool folded, PanoramaSample &sample) {
	float minPan = angles.minPan;
	float maxPan = angles.maxPan;
	float minTilt = angles.minTilt;
	float maxTilt = angles.maxTilt;
	float minFov = angles.minFieldOfView;
	float maxFov = angles.maxFieldOfView;
	float defaultPan = angles.defaultPan;
	float defaultTilt = angles.defaultTilt;
	float defaultFov = angles.defaultFieldOfView;

	// The pan goes once around when it ends before it starts, twice when that is not enough
	for (int turn = 0; turn < 2; turn++) {
		if (!(maxPan > minPan))
			maxPan = (float)((double)maxPan + 360.0);
	}

	if (maxTilt < minTilt) {
		float swap = maxTilt;
		maxTilt = minTilt;
		minTilt = swap;
	}

	if (!(maxFov > 0.0f))
		maxFov = (float)((double)maxTilt - (double)minTilt);

	if (!(minFov > 0.0f))
		minFov = (float)((double)maxFov * (double)0.05f);

	if (!(defaultFov > 0.0f))
		defaultFov = (float)((double)maxFov * (double)0.75f);

	if (defaultFov < minFov)
		defaultFov = minFov;

	if (defaultFov > maxFov)
		defaultFov = maxFov;

	if (defaultPan < minPan)
		defaultPan = minPan;

	if (defaultPan > maxPan)
		defaultPan = maxPan;

	if (defaultTilt < minTilt)
		defaultTilt = minTilt;

	if (defaultTilt > maxTilt)
		defaultTilt = maxTilt;

	sample.minPan = degreesToRadians(minPan, folded);
	sample.maxPan = degreesToRadians(maxPan, folded);
	sample.minTilt = degreesToRadians(minTilt, folded);
	sample.maxTilt = degreesToRadians(maxTilt, folded);
	sample.minFieldOfView = degreesToRadians(minFov, folded);
	sample.maxFieldOfView = degreesToRadians(maxFov, folded);
	sample.defaultPan = degreesToRadians(defaultPan, folded);
	sample.defaultTilt = degreesToRadians(defaultTilt, folded);
	sample.defaultFieldOfView = degreesToRadians(defaultFov, folded);

	// A range that the sample does not narrow is the range of the sample
	sample.constraintMin[0] = sample.minPan;
	sample.constraintMax[0] = sample.maxPan;
	sample.constraintMin[1] = sample.minTilt;
	sample.constraintMax[1] = sample.maxTilt;
	sample.constraintMin[2] = sample.minFieldOfView;
	sample.constraintMax[2] = sample.maxFieldOfView;
}

Common::Rect hotSpotRect(int16 top, int16 left, int16 bottom, int16 right) {
	// The sides stay as the file gives them: a hot spot that crosses the seam of a panorama has its
	// left side to the right of its right side
	Common::Rect rect;
	rect.top = top;
	rect.left = left;
	rect.bottom = bottom;
	rect.right = right;
	return rect;
}

bool firstTileSize(const QuickTime::TrackInfo &track, uint32 firstSample, uint16 &width, uint16 &height) {
	if (track.media.type != kMediaVideo)
		return false;

	QuickTime::SampleLocation location;
	if (!track.media.samples.sampleLocation(firstSample, location))
		return false;

	const QuickTime::SampleDescription *description = track.media.samples.description(location.descriptionId);
	if (!description || description->video.width == 0 || description->video.height == 0)
		return false;

	width = description->video.width;
	height = description->video.height;
	return true;
}

bool describeTiles(const QuickTime::TrackInfo &track, uint32 firstSample, uint32 imageWidth, uint32 imageHeight, bool verticalFile, TileSetInfo &set) {
	uint16 tileWidth = 0;
	uint16 tileHeight = 0;
	if (!firstTileSize(track, firstSample, tileWidth, tileHeight))
		return false;

	uint32 across = imageWidth / tileWidth;
	uint32 down = imageHeight / tileHeight;
	if (across == 0 || down == 0 || across > 0xFFFF || down > 0xFFFF)
		return false;

	set.trackId = track.id;
	set.firstSample = firstSample;
	set.imageWidth = imageWidth;
	set.imageHeight = imageHeight;
	set.tileWidth = tileWidth;
	set.tileHeight = tileHeight;
	set.tilesAcross = (uint16)across;
	set.tilesDown = (uint16)down;
	set.verticalLayout = verticalFile;
	return true;
}

bool firstTileSample(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue nodeStart, uint32 &sample) {
	return sampleAtMovieTime(info, track, nodeStart, sample);
}

Common::String readStringAtom(const QuickTime::AtomContainer &container, QuickTime::AtomContainer::Atom first, QuickTime::AtomContainer::Atom second,
		int32 id) {
	if (id == 0)
		return Common::String();

	QuickTime::AtomContainer::Atom string = container.findChildById(first, kAtomString, id);
	if (!string)
		string = container.findChildById(second, kAtomString, id);

	uint32 size = 0;
	const byte *data = string ? container.dataOf(string, size) : nullptr;
	if (!data || size < 4)
		return Common::String();

	uint32 length = READ_BE_UINT16(data + 2);
	if (length > size - 4)
		length = size - 4;

	// A text that ends early is cut at its end
	for (uint32 i = 0; i < length; i++) {
		if (data[4 + i] == 0) {
			length = i;
			break;
		}
	}

	uint32 encoding = kEncodingMacRoman;
	QuickTime::AtomContainer::Atom encodingAtom = container.findChildById(first, kAtomStringEncoding, id);
	if (!encodingAtom)
		encodingAtom = container.findChildById(second, kAtomStringEncoding, id);

	uint32 encodingSize = 0;
	const byte *encodingData = encodingAtom ? container.dataOf(encodingAtom, encodingSize) : nullptr;
	if (encodingData && encodingSize >= 4)
		encoding = READ_BE_UINT32(encodingData);

	const char *text = (const char *)data + 4;
	switch (encoding) {
	case kEncodingUtf8:
		return Common::String(text, length);
	case kEncodingLatin1:
		return Common::U32String(text, length, Common::kISO8859_1).encode(Common::kUtf8);
	case kEncodingWindowsLatin1:
		return Common::U32String(text, length, Common::kWindows1252).encode(Common::kUtf8);
	default:
		return Common::U32String(text, length, Common::kMacRoman).encode(Common::kUtf8);
	}
}

} // End of namespace QuickTimeVr
