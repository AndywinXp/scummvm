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

#include "video/quicktime/legacy/timeline.h"

#include "video/quicktime/legacy/errors.h"

namespace QuickTimeLegacy {

using QuickTime::FrameSchedule;

namespace {

// The original keeps the number of shown records per block of this many records
const uint32 kBlockRecords = 128;

// The frames of the whole track: the shown records before the closing one
uint32 totalFrames(const FrameSchedule &schedule) {
	return schedule.displayableInRange(0, schedule.count() - 1);
}

// Every record that is not the closing one is shown: the count is then a plain difference of
// positions
bool everyRecordShown(const FrameSchedule &schedule) {
	return totalFrames(schedule) + 1 >= schedule.count();
}

// The closing record is current or ends a range only for a movie of no duration, whose records all
// start together. The original counts it like a shown record, except where its number is a multiple
// of the block size: the counts of whole blocks that it adds up stop before the closing record
bool closingIsCounted(uint32 closing) {
	return (closing + 1) % kBlockRecords != 0;
}

uint32 firstStartingAtOrAfter(const FrameSchedule &schedule, TimeValue time) {
	uint32 index = schedule.recordAtTime(time);

	if (schedule.startTime(index) < time) {
		while (index < schedule.count() && schedule.startTime(index) < time)
			index++;
	} else {
		while (index > 0 && schedule.startTime(index - 1) >= time)
			index--;
	}

	return index;
}

} // End of anonymous namespace

int32 framesBefore(const FrameSchedule &schedule, TimeValue time) {
	if (schedule.count() < 2)
		return 0;

	uint32 current = schedule.recordAtTime(time);
	if (everyRecordShown(schedule))
		return (int32)current + 1;

	uint32 frames = schedule.displayableInRange(0, current);

	if (schedule.isLast(current) && closingIsCounted(current))
		frames++;

	return (int32)frames;
}

int32 framesInRange(const FrameSchedule &schedule, TimeValue time, TimeValue duration, TimeValue movieDuration, int32 &error) {
	error = 0;
	if (schedule.count() < 2)
		return 0;

	if (time == -1)
		return (int32)totalFrames(schedule);

	if (time < 0 || time > movieDuration) {
		error = kInvalidTime;
		return -1;
	}

	TimeValue end = (TimeValue)((uint32)time + (uint32)duration);
	if (duration < 0 || duration > movieDuration || end > movieDuration) {
		error = kInvalidDuration;
		return -1;
	}

	// The last time of a range inside the movie belongs to the next range
	if (duration == 0) {
		if (end < movieDuration)
			return 0;
	} else if (end < movieDuration) {
		end--;
	}

	uint32 first = firstStartingAtOrAfter(schedule, time);
	uint32 last = schedule.recordAtTime(end);
	if (first > last)
		return 0;

	if (everyRecordShown(schedule))
		return (int32)(last - first) + 1;

	uint32 frames = schedule.displayableInRange(first, last);

	if (schedule.isLast(last) && closingIsCounted(last))
		frames++;

	return (int32)frames;
}

} // End of namespace QuickTimeLegacy
