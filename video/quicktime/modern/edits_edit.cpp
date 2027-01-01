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

namespace QuickTimeModern {

using namespace QuickTime;

// The edits that the calls of the toolbox make to the edit list of a track. The edits are counted from 1 here, as the
// toolbox counts them, so that the loops keep the meaning that they have there.

void EditMap::refreshStarts() {
	TimeValue start = 0;
	for (uint i = 0; i < _edits.size(); i++) {
		_edits[i].movieStart = start;
		start = (TimeValue)((uint32)start + (uint32)_edits[i].duration);
	}
}

TimeValue EditMap::offset() const {
	if (!_edits.empty() && _edits[0].mediaTime == -1)
		return _edits[0].duration;

	return 0;
}

int EditMap::splitAt(TimeValue movieTime) {
	// A track that ends before the time gets an empty edit that reaches it
	if (_duration < movieTime) {
		Edit gap;
		gap.movieStart = 0;
		gap.duration = movieTime - _duration;
		gap.mediaTime = -1;
		gap.rate = 0x10000;
		_edits.push_back(gap);
	}

	const int count = (int)_edits.size();
	TimeValue editStart = 0;
	int index = 1;
	bool startsAtTime = false;

	for (; index <= count; index++) {
		if (editStart > movieTime)
			break;

		if (editStart == movieTime) {
			startsAtTime = true;
			break;
		}

		editStart += _edits[index - 1].duration;
	}

	if (startsAtTime)
		return index;

	// The edit that holds the time is cut in two
	const int splitIndex = index - 1;
	Edit &first = _edits[splitIndex - 1];
	const TimeValue firstDuration = movieTime - (editStart - first.duration);
	Edit second = first;
	const TimeValue originalDuration = first.duration;
	first.duration = firstDuration;
	second.duration = originalDuration - firstDuration;

	if (second.mediaTime != -1) {
		second.mediaTime += movieToMediaDuration(firstDuration, second.rate);
		if (_mediaDuration < second.mediaTime)
			second.mediaTime = -1;
	}

	_edits.insert_at(splitIndex, second);
	return splitIndex + 1;
}

void EditMap::compact() {
	// The edits of no length go
	Common::Array<Edit> kept;
	for (uint i = 0; i < _edits.size(); i++) {
		if (_edits[i].duration)
			kept.push_back(_edits[i]);
	}

	_edits = kept;

	// Two edits that are one run of media, or two empty ones, become one
	int index = 1;
	if (_edits.size() > 1) {
		do {
			const Edit &current = _edits[index - 1];
			const Edit &next = _edits[index];
			bool merge;

			if (current.mediaTime == -1)
				merge = next.mediaTime == -1;
			else
				merge = !(next.rate != current.rate || movieToMediaDuration(current.duration, current.rate) + current.mediaTime != next.mediaTime);

			if (!merge) {
				index++;
				continue;
			}

			_edits[index].duration += current.duration;
			_edits[index].mediaTime = current.mediaTime;
			_edits.remove_at(index - 1);
		} while (index < (int)_edits.size());
	}

	// An empty edit at the end is not part of the track
	if (!_edits.empty() && _edits.back().mediaTime == -1) {
		_duration -= _edits.back().duration;
		_edits.pop_back();
	}

	refreshStarts();
}

bool EditMap::setOffset(TimeValue movieOffset, bool alwaysWork) {
	if (!alwaysWork && offset() == movieOffset)
		return false;

	if (!_edits.empty() && _edits[0].mediaTime == -1) {
		const TimeValue firstDuration = _edits[0].duration;
		const TimeValue remaining = _duration - firstDuration;
		_duration = remaining;

		if (movieOffset) {
			_duration = movieOffset + remaining;
			_edits[0].duration = movieOffset;
		} else {
			_edits.remove_at(0);
		}

		refreshStarts();
		return true;
	}

	if (!movieOffset)
		return false;

	// An empty edit of the length of the offset goes in front of the others, when there is something to move
	if (_duration <= 0)
		return false;

	Edit gap;
	gap.movieStart = 0;
	gap.duration = movieOffset;
	gap.mediaTime = -1;
	gap.rate = 0x10000;
	_edits.insert_at(0, gap);
	_duration += movieOffset;
	compact();
	return true;
}

bool EditMap::insertMedia(TimeValue trackStart, TimeValue mediaTime, TimeValue duration, Fixed rate) {
	if (!duration || trackStart < 0)
		return false;

	const TimeValue oldDuration = _duration;
	const TimeValue newEnd = trackStart >= oldDuration ? trackStart + duration : oldDuration + duration;
	if (newEnd > oldDuration)
		_duration = newEnd;

	Edit entry;
	entry.movieStart = 0;
	entry.duration = duration;
	entry.mediaTime = mediaTime;
	entry.rate = rate;

	if (trackStart >= oldDuration) {
		// After the end of the track: an empty edit reaches the time when it is later than the end
		if (trackStart > oldDuration) {
			Edit gap;
			gap.movieStart = 0;
			gap.duration = trackStart - oldDuration;
			gap.mediaTime = -1;
			gap.rate = 0x10000;
			_edits.push_back(gap);
		}

		_edits.push_back(entry);
	} else {
		const int index = splitAt(trackStart);
		_edits.insert_at(index - 1, entry);
	}

	compact();
	return true;
}

bool EditMap::deleteSegment(TimeValue start, TimeValue duration) {
	if (duration < 0 || start < 0)
		return false;

	TimeValue end = duration + start;
	if (_edits.empty() || _duration <= start || !duration)
		return false;

	if (end > _duration)
		end = _duration;

	const int startIndex = splitAt(start);
	const int endIndex = splitAt(end);
	const int editCount = (int)_edits.size();

	// The edits from the first one of the stretch up to the one that starts at its end are taken out
	const int removed = endIndex - startIndex;
	if (endIndex <= editCount)
		_edits.erase(_edits.begin() + (startIndex - 1), _edits.begin() + (startIndex - 1 + removed));
	else
		_edits.resize(startIndex - 1);

	_duration += start - end;
	compact();
	return true;
}

bool EditMap::scaleSegment(TimeValue start, TimeValue oldDuration, TimeValue newDuration) {
	if (_edits.empty() || oldDuration <= 0 || newDuration <= 0 || start < 0 || newDuration == oldDuration)
		return false;

	TimeValue rangeEnd = start + oldDuration;
	TimeValue remaining;

	if (rangeEnd <= _duration) {
		remaining = newDuration;
	} else {
		const Fixed beyondEnd = rangeEnd - _duration;
		const Fixed ratio = fixDiv(newDuration, rangeEnd - start);
		remaining = newDuration - fixMul(ratio, beyondEnd);
		rangeEnd = _duration;
	}

	const int startIndex = splitAt(start);
	const int endIndex = splitAt(rangeEnd);
	const TimeValue divisor = remaining;
	_duration += start + remaining - rangeEnd;

	for (int index = startIndex; index < endIndex; index++) {
		Edit &edit = _edits[index - 1];

		if (endIndex - index == 1) {
			edit.rate = mulDiv(edit.rate, edit.duration, remaining, false);
			edit.duration = remaining;
		} else {
			const Fixed oldRate = edit.rate;
			const Fixed scaledRate = mulDiv(oldRate, rangeEnd - start, divisor, false);
			edit.rate = scaledRate;
			const TimeValue scaledDuration = mulDiv(edit.duration, oldRate, scaledRate, false);
			remaining -= scaledDuration;
			edit.duration = scaledDuration;
		}
	}

	compact();
	return true;
}

} // End of namespace QuickTimeModern
