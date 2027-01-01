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

#include "video/quicktime/common/timemap.h"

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

namespace {

// value * multiplier / divisor with a 64 bit product, rounded to the nearest
int64 scaleTime(int64 value, int64 multiplier, int64 divisor) {
	if (divisor <= 0)
		return 0;

	int64 product = value * multiplier;
	int64 half = divisor / 2;
	return product >= 0 ? (product + half) / divisor : -((-product + half) / divisor);
}

void editsOfTrack(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, Common::Array<QuickTime::EditSegment> &segments) {
	QuickTime::TimeValue whole = track.duration ? (QuickTime::TimeValue)track.duration : (QuickTime::TimeValue)info.duration;
	QuickTime::makeEditSegments(track.edits, track.hasEditList, whole, segments);
}

} // End of anonymous namespace

QuickTime::TimeValue movieTimeToMediaTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime) {
	if (movieTime < 0 || info.timeScale <= 0)
		return -1;

	Common::Array<QuickTime::EditSegment> segments;
	editsOfTrack(info, track, segments);

	for (uint i = 0; i < segments.size(); i++) {
		const QuickTime::EditSegment &edit = segments[i];
		if (movieTime < edit.movieStart || movieTime >= edit.movieStart + edit.duration)
			continue;

		if (edit.mediaTime < 0)
			return -1;

		int64 offset = scaleTime(movieTime - edit.movieStart, track.media.timeScale, info.timeScale);
		offset = scaleTime(offset, edit.rate, 0x10000);

		int64 mediaTime = edit.mediaTime + offset;
		if (mediaTime >= (int64)track.media.duration)
			mediaTime = (int64)track.media.duration - 1;

		return mediaTime < 0 ? -1 : (QuickTime::TimeValue)mediaTime;
	}

	return -1;
}

QuickTime::TimeValue mediaTimeToMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue mediaTime) {
	if (mediaTime < 0 || track.media.timeScale <= 0)
		return -1;

	Common::Array<QuickTime::EditSegment> segments;
	editsOfTrack(info, track, segments);

	for (uint i = 0; i < segments.size(); i++) {
		const QuickTime::EditSegment &edit = segments[i];
		if (edit.mediaTime < 0 || edit.rate <= 0)
			continue;

		// the media time that the edit covers, from its start to the start of the next sample after
		// it
		int64 covered = scaleTime(scaleTime(edit.duration, edit.rate, 0x10000), track.media.timeScale, info.timeScale);
		if (mediaTime < edit.mediaTime || mediaTime >= (int64)edit.mediaTime + covered)
			continue;

		int64 offset = scaleTime(mediaTime - edit.mediaTime, 0x10000, edit.rate);
		return edit.movieStart + (QuickTime::TimeValue)scaleTime(offset, info.timeScale, track.media.timeScale);
	}

	return -1;
}

bool sampleAtMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue movieTime, uint32 &sample) {
	if (track.media.samples.sampleCount() == 0)
		return false;

	QuickTime::TimeValue mediaTime = movieTimeToMediaTime(info, track, movieTime);
	if (mediaTime < 0)
		return false;

	sample = track.media.samples.sampleAtTime(mediaTime);
	return true;
}

QuickTime::TimeValue nextSampleMovieTime(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, QuickTime::TimeValue from,
		QuickTime::TimeValue &duration) {
	duration = 0;

	const QuickTime::SampleTable &samples = track.media.samples;
	QuickTime::TimeValue found = -1;

	for (uint32 sample = 0; sample < samples.sampleCount(); sample++) {
		uint64 start = 0;
		uint32 length = 0;
		if (!samples.sampleTiming(sample, start, length))
			continue;

		QuickTime::TimeValue time = mediaTimeToMovieTime(info, track, (QuickTime::TimeValue)start);
		if (time < from || (found >= 0 && time >= found))
			continue;

		found = time;
		duration = (QuickTime::TimeValue)scaleTime((int64)length, info.timeScale, track.media.timeScale);
	}

	return found;
}

void syncSampleMovieTimes(const QuickTime::MovieInfo &info, const QuickTime::TrackInfo &track, Common::Array<QuickTime::TimeValue> &times) {
	times.clear();

	const QuickTime::SampleTable &samples = track.media.samples;
	for (uint32 sample = 0; sample < samples.sampleCount(); sample++) {
		uint64 start = 0;
		uint32 duration = 0;
		if (!samples.isSyncSample(sample) || !samples.sampleTiming(sample, start, duration))
			continue;

		QuickTime::TimeValue time = mediaTimeToMovieTime(info, track, (QuickTime::TimeValue)start);
		if (time >= 0)
			times.push_back(time);
	}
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
