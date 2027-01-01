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

#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

EditMap::EditMap() : _movieScale(0), _mediaScale(0), _mediaDuration(0), _duration(0) {
}

void EditMap::build(const Common::Array<EditEntry> &entries, bool hasEditList, TimeValue headerDuration, TimeScale movieScale, TimeScale mediaScale,
		TimeValue mediaDuration) {
	_movieScale = movieScale;
	_mediaScale = mediaScale;
	_mediaDuration = mediaDuration;
	_edits.clear();
	_duration = 0;

	if (!hasEditList) {
		Edit edit;
		edit.movieStart = 0;
		edit.duration = MIN(headerDuration, clampTime(convertTimeScale(mediaDuration, mediaScale, movieScale)));
		edit.mediaTime = 0;
		edit.rate = 0x10000;
		_edits.push_back(edit);
		_duration = edit.duration;
		return;
	}

	for (uint i = 0; i < entries.size(); i++) {
		Edit edit;
		edit.movieStart = _duration;
		edit.duration = entries[i].duration;
		edit.mediaTime = entries[i].mediaTime;
		edit.rate = entries[i].rate;
		_edits.push_back(edit);
		_duration += edit.duration;
	}
}

int EditMap::editIndexAt(TimeValue movieTime) const {
	if (movieTime < 0 || movieTime >= _duration)
		return -1;

	for (uint i = 0; i < _edits.size(); i++) {
		if (movieTime < _edits[i].movieStart + _edits[i].duration)
			return (int)i;
	}

	return -1;
}

TimeValue EditMap::mediaTimeAt(TimeValue movieTime) const {
	const int index = editIndexAt(movieTime);
	if (index < 0 || _edits[index].isEmpty())
		return -1;

	const Edit &edit = _edits[index];
	const TimeValue mediaTime = edit.mediaTime + movieToMediaDuration(movieTime - edit.movieStart, edit.rate);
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
	int64 duration = convertTimeScale(mediaDelta, _mediaScale, _movieScale);
	if (rate != 0 && rate != 0x10000)
		duration = duration * 0x10000 / rate;

	return (TimeValue)duration;
}

TimeValue EditMap::nextActivityChange(TimeValue movieTime, bool forward) const {
	return -1;
}

TimeValue EditMap::movieTimeOfMediaTime(TimeValue mediaTime, TimeValue from, bool forward) const {
	return -1;
}

} // End of namespace QuickTimeModern
