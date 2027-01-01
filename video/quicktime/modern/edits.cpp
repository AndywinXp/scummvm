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

#include "video/quicktime/modern/edits.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The times of the edits are 32 bit numbers that wrap, like the ones of the toolbox
TimeValue add32(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a + (uint32)b);
}

TimeValue sub32(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a - (uint32)b);
}

} // End of anonymous namespace

EditMap::EditMap() : _movieScale(0), _mediaScale(0), _mediaDuration(0), _duration(0) {
}

void EditMap::build(const Common::Array<EditEntry> &entries, bool hasEditList, TimeValue headerDuration, TimeScale movieScale, TimeScale mediaScale,
		TimeValue mediaDuration) {
	_movieScale = movieScale;
	_mediaScale = mediaScale;
	_mediaDuration = mediaDuration;
	_edits.clear();
	_duration = headerDuration;

	if (!entries.empty()) {
		TimeValue start = 0;
		for (uint i = 0; i < entries.size(); i++) {
			Edit edit;
			edit.movieStart = start;
			edit.duration = (TimeValue)entries[i].duration;
			edit.mediaTime = entries[i].mediaTime;
			edit.rate = entries[i].rate;
			_edits.push_back(edit);
			start = add32(start, edit.duration);
		}

		return;
	}

	// No edits: the media plays in the time of the track, at the rate that makes it fit
	if (mediaDuration == 0)
		return;

	TimeValue duration = mediaToMovieDuration(mediaDuration, 0);
	if (duration > headerDuration)
		duration = headerDuration;

	if (duration == 0)
		return;

	const TimeValue covered = (TimeValue)convertTimeScale(duration, movieScale, mediaScale);
	const Fixed rate = fixDiv(mediaDuration, covered);
	if (rate <= 0)
		return;

	Edit edit;
	edit.movieStart = 0;
	edit.duration = mediaToMovieDuration(mediaDuration, rate);
	if (edit.duration == 0)
		edit.duration = 1;

	edit.mediaTime = 0;
	edit.rate = rate;
	_edits.push_back(edit);
	_duration = edit.duration;
}

int EditMap::editIndexAt(TimeValue movieTime) const {
	if (movieTime < 0 || movieTime >= _duration || _edits.empty())
		return -1;

	TimeValue end = 0;
	for (uint i = 0; i < _edits.size(); i++) {
		end = add32(end, _edits[i].duration);
		if (end > movieTime)
			return (int)i;
	}

	return (int)_edits.size() - 1;
}

TimeValue EditMap::mediaTimeAt(TimeValue movieTime) const {
	const int index = editIndexAt(movieTime);
	if (index < 0 || _edits[index].isEmpty())
		return -1;

	const Edit &edit = _edits[index];
	const TimeValue mediaTime = add32(edit.mediaTime, movieToMediaDuration(sub32(movieTime, edit.movieStart), edit.rate));
	return mediaTime >= _mediaDuration ? _mediaDuration - 1 : mediaTime;
}

Fixed EditMap::rateAt(TimeValue movieTime) const {
	const int index = editIndexAt(movieTime);
	return index < 0 ? 0 : _edits[index].rate;
}

TimeValue EditMap::movieToMediaDuration(TimeValue movieDelta, Fixed rate) const {
	int64 duration = convertTimeScale(movieDelta, _movieScale, _mediaScale);
	if (rate != 0 && rate != 0x10000)
		duration = scaleByRate(duration, rate);

	return (TimeValue)duration;
}

TimeValue EditMap::mediaToMovieDuration(TimeValue mediaDelta, Fixed rate) const {
	int64 duration = mediaDelta;
	if (rate != 0 && rate != 0x10000)
		duration = wideScale(duration, 0x10000, rate);

	return (TimeValue)convertTimeScale(duration, _mediaScale, _movieScale);
}

// The boundary that the movie looks for when it works out its tracks: where the run of edits of one
// kind (showing media or empty) that the time is in ends, in the direction of play. The walk adds
// the durations of the edits up as it goes, as the original does, and so a run that goes back over
// edits of different lengths ends where that sum says.
TimeValue EditMap::nextChange(TimeValue movieTime, bool forward, TimeValue movieEnd) const {
	const int count = (int)_edits.size();
	int index = editIndexAt(movieTime) + 1;
	TimeValue start = -1;
	TimeValue edge = 0;
	bool shows = false;

	if (index != 0) {
		start = _edits[index - 1].movieStart;
		shows = !_edits[index - 1].isEmpty();
	} else if (forward) {
		return -1;
	} else {
		// Before the start or past the end of the track, going backward: the track counts as empty
		// there
		index = count;
		start = _duration;
	}

	if (!forward) {
		while (index > 0) {
			const Edit &edit = _edits[index - 1];
			if (edit.isEmpty() == shows)
				return add32(start, edge);

			edge = edit.duration;
			index--;
			start = sub32(start, edit.duration);
		}

		return -1;
	}

	bool atEnd = true;
	while (index <= count) {
		const Edit &edit = _edits[index - 1];
		edge = edit.duration;
		if (edit.isEmpty() == shows) {
			atEnd = false;
			break;
		}

		index++;
		start = add32(start, edge);
	}

	if (atEnd && movieEnd >= 0 && movieEnd <= start)
		return -1;

	return start;
}

TimeValue EditMap::movieTimeOfMediaTime(TimeValue mediaTime, TimeValue from, bool forward) const {
	const int count = (int)_edits.size();
	if (count == 0)
		return -1;

	int index = editIndexAt(from);
	if (index < 0) {
		if (forward && from < 0)
			index = 0;
		else if (!forward && from >= _duration)
			index = count - 1;
		else
			return -1;
	}

	for (; index >= 0 && index < count; index += forward ? 1 : -1) {
		const Edit &edit = _edits[index];
		if (edit.isEmpty())
			continue;

		// The media that the edit shows: from its media time for as long as its duration lasts at
		// its rate
		TimeValue span = movieToMediaDuration(edit.duration, edit.rate);
		if (span == 0)
			span = 1;

		const TimeValue low = span > 0 ? edit.mediaTime : add32(add32(edit.mediaTime, span), 1);
		const TimeValue high = span > 0 ? add32(edit.mediaTime, span) : add32(edit.mediaTime, 1);
		if (mediaTime < low || mediaTime >= high)
			continue;

		const TimeValue movieTime = add32(edit.movieStart, mediaToMovieDuration(sub32(mediaTime, edit.mediaTime), edit.rate));
		if (forward ? movieTime >= from : movieTime <= from)
			return movieTime;
	}

	return -1;
}

} // End of namespace QuickTimeModern
