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

#include "video/quicktime/modern/movie_media.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModern {

using namespace QuickTime;

// How the time of the movie that has the track and the time of the movie that plays in it are counted against each other.
// The movie that plays starts where its sample starts in the movie that has the track, at the rate of the edit that holds
// the sample.

// The time of the movie in the time scale of the movie
TimeValue MovieMediaHandler::parentMovieTime() const {
	return host().timeBase().getTime(host().movieTimeScale());
}

TimeValue MovieMediaHandler::parentToChildTime(const MovieChild &child, TimeValue parentTime) const {
	if (!child.movie)
		return parentTime;

	return (TimeValue)convertTimeScale(parentTime - child.segmentStart, host().movieTimeScale(), child.movie->timeScale());
}

TimeValue MovieMediaHandler::childToParentTime(const MovieChild &child, TimeValue childTime) const {
	const int64 converted = convertTimeScale(childTime, child.movie->timeScale(), host().movieTimeScale());
	return (TimeValue)(uint32)(child.segmentStart + converted);
}

// The rate at which the movie follows the time of the track: the rate of the edit, slowed so that the movie does not
// outlast the sample that it plays in
void MovieMediaHandler::computeChildRate(MovieChild &child) const {
	const TimeScale childScale = child.movie->timeScale();
	const TimeScale parentScale = host().movieTimeScale();
	const TimeScale commonScale = childScale > parentScale ? childScale : parentScale;

	child.rate = child.editRate;
	const TimeValue childDuration = (TimeValue)convertTimeScale(fixMul(child.durationLimit, child.editRate), childScale, commonScale);
	const TimeValue parentDuration = (TimeValue)convertTimeScale(child.trackEnd - child.trackStart, parentScale, commonScale);

	if (childDuration < parentDuration)
		child.rate = (Fixed)((double)childDuration / (double)parentDuration * 65536.0);
}

// Put the time base of the movie where the sample says: a movie that follows the track has the time base of the movie as
// its master, a movie that plays alone stands at its start
void MovieMediaHandler::setupChildTimeBase(MovieChild &child) {
	TimeBase &parentTimeBase = host().timeBase();
	TimeBase &childTimeBase = child.movie->timeBase();
	const EditMap &edits = host().edits();
	const int editIndex = edits.editIndexAt(child.trackStart);

	// A sample that no edit of the track holds plays nothing
	if (editIndex < 0 || edits.edit((uint)editIndex).mediaTime == -1) {
		child.segmentChanged = true;
		setPlaySelection(child, 0, 0);
		return;
	}

	const Edit &edit = edits.edit((uint)editIndex);
	TimeRecord time;
	time.scale = host().movieTimeScale();
	time.base = &parentTimeBase;
	time.value = convertTimeScale(child.mediaStart - edit.mediaTime, host().samples().timeScale(), host().movieTimeScale());
	time.value += edit.movieStart;

	child.segmentStart = time.value;
	child.editRate = edit.rate;

	if (child.followsParentTime) {
		computeChildRate(child);
		childTimeBase.setFlags((uint16)(childTimeBase.flags() | kMaintainTimeBaseZero));
		if (_version < kVersion5_02)
			childTimeBase.setRate(child.rate);

		time.value = wideScale(time.value, child.rate, 0x10000);
		childTimeBase.setMasterTimeBase(&parentTimeBase, &time);
		if (_version >= kVersion5_02) {
			child.movie->setRate(child.rate);
			childTimeBase.setMasterTimeBase(&parentTimeBase, &time);
		}

		applyActiveSegment(child);
	} else {
		childTimeBase.setRate(0);
		setPlaySelection(child, -1, 0);
		child.movie->setCurrentTime(0);
	}
}

// The part of the movie that plays is the part that the sample and the active segment of the track leave of it
void MovieMediaHandler::applyActiveSegment(MovieChild &child) {
	const EditMap &edits = host().edits();
	const int editIndex = edits.editIndexAt(child.trackStart);

	if (editIndex < 0 || edits.edit((uint)editIndex).mediaTime == -1) {
		setPlaySelection(child, 0, 0);
		return;
	}

	const Edit &edit = edits.edit((uint)editIndex);
	TimeValue editStart = edit.movieStart;
	TimeValue editEnd = editStart + edit.duration;
	TimeValue activeStart;
	TimeValue activeEnd;

	if (_activeSegmentStart == -1) {
		activeStart = 0;
		activeEnd = edits.duration();
	} else {
		activeStart = _activeSegmentStart;
		activeEnd = _activeSegmentDuration + activeStart;
	}

	if (activeStart > editStart)
		editStart = activeStart;

	if (child.trackStart > editStart)
		editStart = child.trackStart;

	if (editEnd > activeEnd)
		editEnd = activeEnd;

	if (editEnd > child.trackEnd)
		editEnd = child.trackEnd;

	const TimeValue selectionStart = parentToChildTime(child, editStart);
	setPlaySelection(child, selectionStart, parentToChildTime(child, editEnd) - selectionStart);
}

// The controller of the movie plays the part that it is told (a start of -1 is the whole movie)
void MovieMediaHandler::setPlaySelection(MovieChild &child, TimeValue start, TimeValue duration) {
	StandardController *controller = child.movie->wiredController();

	if (start == -1) {
		controller->doAction(kActionSetPlaySelection, (intptr)0);
		return;
	}

	const TimeScale scale = child.movie->timeScale();
	ControllerTime begin(start, scale);
	controller->doAction(kActionSetSelectionBegin, &begin);
	ControllerTime length(duration, scale);
	controller->doAction(kActionSetSelectionDuration, &length);
	controller->doAction(kActionSetPlaySelection, (intptr)1);
}

// What is loaded of a movie that is read whole is all of it
TimeValue MovieMediaHandler::maxLoadedTime(const MovieChild &child) const {
	return child.movie ? child.movie->duration() : 0x7FFFFFFF;
}

// A movie that is slaved stays loaded while the time is close to its part of the track
void MovieMediaHandler::disposeChildIfFarFromTime(Common::ScopedPtr<MovieChild> &slot, TimeValue movieTime) {
	if (!slot)
		return;

	const MovieChild &child = *slot;
	TimeValue margin;
	if (_version >= kVersion5_02)
		margin = (TimeValue)((uint32)host().movieTimeScale() * (uint32)child.prerollSeconds);
	else
		margin = 15 * host().movieTimeScale();

	TimeValue lowest = child.trackStart - margin;
	if (lowest < 0)
		lowest = 0;

	TimeValue highest = child.trackEnd + margin;
	if (highest < 0)
		highest = 0x7FFFFFFF;

	if (_version >= kVersion5_02) {
		if ((movieTime < lowest && !_instantiated) || movieTime > highest)
			dropChild(slot);
	} else if (movieTime < lowest || movieTime > highest) {
		dropChild(slot);
	}
}

// Whether the sample that the movie was loaded for is not the one that the track has at its time any more
bool MovieMediaHandler::isChildSegmentChanged(const MovieChild &child) const {
	if (host().edits().mediaTimeAt(child.trackStart) == child.mediaStart) {
		const TimeValue nextTime = host().trackNextInterestingTime(kNextTimeTrackEdit | kNextTimeIgnoreActiveSegment, child.trackStart, 1);
		if (nextTime != -1 && nextTime >= child.trackEnd)
			return false;
	}

	return true;
}

} // End of namespace QuickTimeModern
