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

#include "video/quicktime/modern/video.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

// From 5.0.2, the track that gives its pictures to an effect and plays backwards keeps its last
// picture ready while the clock is still beyond its end, closer to it than the look-ahead of the
// queue: the pictures are taken at the last time of the track
bool VideoMediaHandler::keepsLastPictureReady() {
	if (_version < kVersion5_02 || rate() >= 0 || (activeStart() >= 0 && !timeOutsideTrack()))
		return false;

	TimeRecord unpinned;
	host().timeBase().status(&unpinned);
	const int32 time = (int32)convertTimeScale(unpinned.value, unpinned.scale, host().movieTimeScale());
	return (uint32)host().edits().duration() > (uint32)time - (uint32)_queueLead;
}

int32 VideoMediaHandler::FrameSource::frameAtMovieTime(TimeValue movieTime) const {
	if (_handler.keepsLastPictureReady())
		movieTime = _handler.host().edits().duration() - 1;

	const TimeValue mediaTime = _handler.host().movieToMediaTime(movieTime);
	if (mediaTime < 0)
		return -1;

	return _handler.sampleNumberAt(mediaTime) - 1;
}

ComponentResult VideoMediaHandler::FrameSource::readFrame(uint32 frame, Common::Array<byte> &data, uint32 &descriptionId) {
	SampleSource &samples = _handler.host().samples();
	descriptionId = samples.descriptionId(frame);
	return samples.read(frame, data);
}

const SampleDescription *VideoMediaHandler::FrameSource::frameDescription(uint32 descriptionId) const {
	return _handler.host().samples().table().description(descriptionId);
}

bool VideoMediaHandler::FrameSource::keyFrameAtOrBefore(uint32 frame, uint32 &key) const {
	return _handler.host().samples().syncAtOrBefore(frame, key);
}

bool VideoMediaHandler::FrameSource::frameDuration(uint32 frame, TimeValue &duration, TimeScale &scale) const {
	const SampleSource &samples = _handler.host().samples();
	TimeValue start = 0;
	if (!samples.sampleTiming(frame, start, duration))
		return false;

	scale = samples.timeScale();
	return true;
}

// A track whose sample descriptions name an effect is the track of one
bool VideoMediaHandler::findEffect(MediaHost &host) const {
	const SampleTable &table = host.samples().table();
	for (uint i = 0; i < table.descriptions.size(); i++) {
		if (host.icm().isEffectFormat(table.descriptions[i].format))
			return true;
	}

	return false;
}

// A track whose codec draws only the shapes that it shows hides nothing below it: the movie erases what it covers before the track draws again
bool VideoMediaHandler::findDrawsOver(MediaHost &host) const {
	const SampleTable &table = host.samples().table();
	for (uint i = 0; i < table.descriptions.size(); i++) {
		if (host.icm().formatHasFlag(table.descriptions[i].format, kCodecFormatDrawsOver))
			return true;
	}

	return false;
}

void VideoMediaHandler::getTrackOpaque(bool &opaque, bool &usesComposite) const {
	GenericMediaHandler::getTrackOpaque(opaque, usesComposite);
	if (_drawsOver)
		opaque = false;
}

// A track that the 'ssrc' reference of the track of an effect names is a source of the effect
bool VideoMediaHandler::findEffectSource(MediaHost &host) const {
	const MovieInfo &movie = host.movieInfo();
	const uint32 mine = host.trackInfo().id;
	for (uint t = 0; t < movie.tracks.size(); t++) {
		const TrackInfo &other = movie.tracks[t];
		const TrackReference *references = other.id != mine ? other.reference(MKTAG('s', 's', 'r', 'c')) : nullptr;
		if (!references)
			continue;

		bool refers = false;
		for (uint r = 0; r < references->trackIds.size() && !refers; r++)
			refers = references->trackIds[r] == mine;

		for (uint d = 0; refers && d < other.media.samples.descriptions.size(); d++) {
			// Only a track of pictures can be an effect
			const SampleDescription &description = other.media.samples.descriptions[d];
			if (description.kind == kMediaVideo && host.icm().isEffectFormat(description.format))
				return true;
		}
	}

	return false;
}

void VideoMediaHandler::trackReferencesChanged() {
	GenericMediaHandler::trackReferencesChanged();

	if (isInitialized())
		_isEffectSource = findEffectSource(host());

	if (_effectSources)
		_effectSources->rebuild();
}

// Where the time of the movie is in the sample of the effect: the movie time kept inside the sample
bool VideoMediaHandler::effectTime(TimeValue movieTime, int32 sample, EffectTime &time) const {
	EditSpan edit;
	if (!editInfo(editIndexAt(movieTime), edit))
		return false;

	TimeValue start = 0;
	TimeValue duration = 0;
	if (!sampleTime(sample, start, duration))
		return false;

	// The movie time at which the sample starts and ends if the edit played all of it
	const TimeScale mediaScale = host().samples().timeScale();
	const TimeScale movieScale = host().movieTimeScale();
	int64 first = convertTimeScale((int64)start - edit.mediaTime, mediaScale, movieScale);
	int64 last = convertTimeScale((int64)start + duration - edit.mediaTime, mediaScale, movieScale);
	if (_version >= kVersion4_12 && edit.rate != 0x10000) {
		first = mulDivTimeValue(first, invertRate(edit.rate));
		last = mulDivTimeValue(last, invertRate(edit.rate));
	}

	time.virtualStart = first < 0 ? edit.start : edit.start + (TimeValue)first;
	time.virtualDuration = (last < 0 ? edit.start : edit.start + (TimeValue)last) - time.virtualStart;
	time.scale = movieScale;
	time.rate = rate();
	time.frameNumber = sample;

	// The clock of the movie, kept inside the sample
	TimeValue now = host().timeBase().getTime(movieScale);
	if (rate() < 0) {
		if (now < time.virtualStart)
			now = time.virtualStart;
	} else if (now > time.virtualStart + time.virtualDuration) {
		now = time.virtualStart + time.virtualDuration - 1;
	}

	time.value = now;
	return true;
}

void VideoMediaHandler::effectPass(TaskPass &pass) {
	if (pass.resetQueue)
		_drawnSample = 0;

	const TimeValue mediaTime = host().movieToMediaTime(pass.movieTime - pass.timeOffset);
	if (mediaTime < 0) {
		_drawnSample = 0;
		_effectTime = -1;
		return;
	}

	const int32 sample = sampleNumberAt(mediaTime);
	EffectTime time;
	if (!sample || !effectTime(pass.movieTime - pass.timeOffset, sample, time))
		return;

	if (_drawnSample == sample && _effectTime == time.value)
		return;

	if (pass.flags & kTaskReportOnly) {
		pass.result |= kResultDue;
		return;
	}

	pass.decodedCurrentFrame = true;
	pass.error = drawEffect(sample, time);
	if (pass.error == kNoErr && _drawnSample == sample && _effectTime == time.value)
		pass.result |= kResultDrew;
}

ComponentResult VideoMediaHandler::drawEffect(int32 sample, const EffectTime &time) {
	if (!_effectSources) {
		_effectSources.reset(new EffectSources(host()));
		_effectSources->rebuild();
	}

	_effectSources->setTime(time);

	DecodedFrame frame;
	ComponentResult error = decompressSample(sample, 0, frame);

	// A source that has no picture now leaves the picture of the effect as it is
	if (error == kCodecNothingToBlitErr)
		return kNoErr;

	if (error == kNoErr) {
		_drawnSample = sample;
		_effectTime = time.value;
		_drawnTime = time.virtualStart;
	}

	return error;
}

} // End of namespace QuickTimeModern
