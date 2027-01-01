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

#include "video/quicktime/vr/source.h"

namespace QuickTimeVr {

static const QuickTime::OSType kMediaVr = MKTAG('q', 't', 'v', 'r');
static const QuickTime::OSType kMediaPanorama1 = MKTAG('S', 'T', 'p', 'n');
static const QuickTime::OSType kUserControllerType = MKTAG('c', 't', 'y', 'p');
static const QuickTime::OSType kUserNavigation = MKTAG('N', 'A', 'V', 'G');
static const QuickTime::OSType kObjectController = MKTAG('s', 't', 'n', 'a');
static const QuickTime::OSType kMediaVideo = MKTAG('v', 'i', 'd', 'e');

const QuickTime::UserDataItem *findUserData(const QuickTime::MovieInfo &info, QuickTime::OSType type) {
	for (uint i = 0; i < info.userData.size(); i++) {
		if (info.userData[i].type == type)
			return &info.userData[i];
	}

	return nullptr;
}

MovieFormat detectFormat(const QuickTime::MovieInfo &info) {
	bool hasPanorama1 = false;
	bool hasVideo = false;

	for (uint i = 0; i < info.tracks.size(); i++) {
		QuickTime::OSType type = info.tracks[i].media.type;
		if (type == kMediaVr)
			return kFormatVr2;

		hasPanorama1 = hasPanorama1 || type == kMediaPanorama1;
		hasVideo = hasVideo || type == kMediaVideo;
	}

	if (hasPanorama1)
		return kFormatPanorama1;

	const QuickTime::UserDataItem *controller = findUserData(info, kUserControllerType);
	bool namedObject = controller && controller->data.size() >= 4 && READ_BE_UINT32(&controller->data[0]) == kObjectController;

	if (hasVideo && (namedObject || findUserData(info, kUserNavigation)))
		return kFormatObject1;

	return kFormatNone;
}

const QuickTime::TrackInfo *MovieSource::findTrack(QuickTime::OSType mediaType, uint nth) const {
	const QuickTime::MovieInfo &movie = info();

	for (uint i = 0; i < movie.tracks.size(); i++) {
		if (movie.tracks[i].media.type == mediaType && nth-- == 0)
			return &movie.tracks[i];
	}

	return nullptr;
}

const QuickTime::TrackInfo *MovieSource::referencedTrack(const QuickTime::TrackInfo &from, QuickTime::OSType referenceType, uint32 index) const {
	const QuickTime::TrackReference *reference = from.reference(referenceType);
	if (!reference || index == 0 || index > reference->trackIds.size())
		return nullptr;

	return info().trackById(reference->trackIds[index - 1]);
}

StreamMovieSource::StreamMovieSource(const QuickTime::MovieInfo &info, Common::SeekableReadStream *stream) : _info(info), _stream(stream) {
}

bool StreamMovieSource::readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) {
	QuickTime::SampleLocation location;
	if (!_stream || !track.media.samples.sampleLocation(sample, location))
		return false;

	const QuickTime::SampleDescription *description = track.media.samples.description(location.descriptionId);
	if (description && description->dataRefIndex != 0 && description->dataRefIndex <= track.media.dataRefs.size() &&
	    !track.media.dataRefs[description->dataRefIndex - 1].selfContained())
		return false;

	if (!_stream->seek((int64)location.offset))
		return false;

	data.resize(location.size);
	if (location.size == 0)
		return true;

	return _stream->read(&data[0], location.size) == location.size;
}

} // End of namespace QuickTimeVr
