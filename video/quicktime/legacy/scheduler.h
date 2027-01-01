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

#ifndef VIDEO_QUICKTIME_LEGACY_SCHEDULER_H
#define VIDEO_QUICKTIME_LEGACY_SCHEDULER_H

#include "common/array.h"

#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

class LegacyMovie;
class LegacyRuntime;

using QuickTime::Fixed;

/**
 * What keeps movies running in the original: the table of scheduled movies
 * with their alarms, MoviesTask, and the rate paths of 1.1 and 2.x.
 *
 * The host's Runtime::task() stands for the timer thread: every call updates
 * every scheduled movie in slot order. The alarms are kept and visible (the
 * next update a movie wants), they do not gate task(); an alarm that has run
 * out is consumed by the task, as the timer of the original consumes it when
 * it posts the idle event. The budget of the release is the longest a movie is
 * left alone, not an amount of work.
 */
class LegacyScheduler {
public:
	explicit LegacyScheduler(LegacyRuntime &runtime);
	~LegacyScheduler();

	/**
	 * Schedule a movie.
	 *
	 * The movie takes the first free slot; task() visits the slots in index
	 * order. A movie is scheduled once.
	 */
	bool add(LegacyMovie *movie);

	/** Free the slot of a movie; its alarm is gone. */
	void remove(LegacyMovie *movie);
	bool isScheduled(const LegacyMovie *movie) const;

	/**
	 * Say when a movie wants its next update.
	 *
	 * An earlier alarm that is already set stays.
	 *
	 * @return false if the movie is not scheduled.
	 */
	bool setAlarm(LegacyMovie *movie, uint32 clockMs);
	uint32 alarm(const LegacyMovie *movie) const;

	/**
	 * Return the earliest alarm of all scheduled movies, 0 when there is none.
	 */
	uint32 nextAlarm() const;

	/**
	 * Runtime::task(): one clock reading, then moviesTask() of every scheduled
	 * movie in slot order, each followed by what the controller of the release
	 * does when the movie ran past its active segment.
	 */
	void task();

	/**
	 * MoviesTask of one movie at the clock reading @p now.
	 *
	 * An inactive movie does nothing. The players run in kOpTask order, then
	 * the alarm is set.
	 */
	void moviesTask(LegacyMovie *movie, uint32 now);

	/**
	 * MoviesTask on a movie that is not active.
	 *
	 * The movie runs for the call only, without the effects of SetMovieActive.
	 * Movie::render() uses it.
	 */
	void forceTask(LegacyMovie *movie, uint32 now);

	/**
	 * SetMovieRate, in the sequence of the release.
	 *
	 * Nothing happens when the rate is the one that the movie has.
	 */
	void setRate(LegacyMovie *movie, Fixed rate);

	/**
	 * The host entries: start sets the preferred rate and then makes the movie
	 * active; stop makes it inactive and then sets rate 0.
	 */
	void start(LegacyMovie *movie);
	void stop(LegacyMovie *movie);

	/** Return the budget of the release, or the override of the host. */
	uint32 budgetMs() const;

private:
	struct Slot {
		LegacyMovie *movie;
		uint32 alarm;
		Slot() : movie(nullptr), alarm(0) {}
	};

	int findSlot(const LegacyMovie *movie) const;

	LegacyRuntime &_runtime;
	Common::Array<Slot> _slots;
};

} // End of namespace QuickTimeLegacy

#endif
