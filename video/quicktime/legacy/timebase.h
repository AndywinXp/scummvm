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

#ifndef VIDEO_QUICKTIME_LEGACY_TIMEBASE_H
#define VIDEO_QUICKTIME_LEGACY_TIMEBASE_H

#include "video/quicktime/legacy/fixmath.h"
#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

using QuickTime::Fixed;
using QuickTime::TimeScale;
using QuickTime::TimeValue;

/**
 * The two clocks of a movie and what ties them together.
 *
 * The movie time and the clock of the host (milliseconds) are tied by the pair
 * (base time, base clock) written at every restart and by the rate. Everything
 * here is a pure function of the state and of the clock reading handed in;
 * nothing reads a clock. All sums wrap at 32 bits like the arithmetic of the
 * original. The movie owns one.
 */
class MovieTimeBase {
public:
	explicit MovieTimeBase(const FixMath &math);

	/**
	 * Set the values of the movie header.
	 *
	 * The active segment becomes the whole movie and the rate 0.
	 */
	void init(TimeScale timeScale, TimeValue duration, Fixed preferredRate);

	TimeScale timeScale() const { return _timeScale; }
	TimeValue duration() const { return _duration; }
	Fixed rate() const { return _rate; }
	Fixed preferredRate() const { return _preferredRate; }

	/**
	 * Set the segment that plays and that the movie time is clipped to.
	 *
	 * @param entire  The state that SetMovieActiveSegment(-1, -1) leaves.
	 */
	void setActiveSegment(TimeValue start, TimeValue end, bool entire);
	TimeValue activeStart() const { return _activeStart; }
	TimeValue activeEnd() const { return _activeEnd; }
	bool entireMovieActive() const { return _entire; }

	/**
	 * Clip a movie time to the active segment.
	 *
	 * A time at or past the end of the segment answers the duration when the
	 * segment reaches the end of the movie, and the last time before the end of
	 * the segment otherwise (the end of a segment inside the movie is
	 * exclusive).
	 */
	TimeValue clip(TimeValue time) const;

	/**
	 * Return the movie time at a clock reading: the base time plus the clock
	 * time elapsed since the base clock scaled by the rate, clipped.
	 */
	TimeValue timeAt(uint32 clock) const;

	/**
	 * Return the clock reading at which a movie time is reached (the scheduling
	 * time). The result is not clipped.
	 */
	uint32 clockOf(TimeValue time) const;

	/**
	 * Convert between a movie time delta and a delta of the host clock in
	 * milliseconds: clockDelta() goes from movie time to the clock,
	 * movieDelta() the other way.
	 *
	 * Both answer 0 while the rate is 0.
	 */
	int32 clockDelta(TimeValue movieDelta) const;
	int32 movieDelta(int32 clockDelta) const;

	/**
	 * Tell whether the movie has run past the active segment in the direction
	 * it plays (the done test) at a clock reading.
	 *
	 * Backwards the movie is outside when it has reached the start; forwards
	 * when it has reached the end, or the last time before the end when the
	 * segment ends inside the movie.
	 */
	bool isOutsideActiveSegment(uint32 clock) const;

	/**
	 * Make the movie time @p start (clipped) the time of a clock reading.
	 *
	 * This writes the base pair of a restart; the correction that the original
	 * applies afterwards is correctedBaseClock().
	 */
	void restart(TimeValue start, uint32 clock);

	/**
	 * Rate 0 of the 2.x releases: the base time becomes the clipped @p time and
	 * the base clock stays.
	 */
	void freezeAt(TimeValue time);

	/**
	 * Store the rate and its two 16.16 factors, the movie units per millisecond
	 * and the milliseconds per movie unit.
	 */
	void setRate(Fixed rate);
	Fixed unitsPerMillisecond() const { return _unitsPerMs; }
	Fixed millisecondsPerUnit() const { return _msPerUnit; }

	TimeValue baseTime() const { return _baseTime; }
	uint32 baseClock() const { return _baseClock; }
	void setBaseClock(uint32 clock) { _baseClock = clock; }

	/**
	 * Return the base clock after the correction that follows a restart.
	 *
	 * The restarts of the tracks take time. The original moves the base clock
	 * toward @p now by seven eighths of what the restarts took: the new base is
	 * @p now plus one eighth of (base clock - @p now), a signed division that
	 * cuts toward zero.
	 *
	 * @param baseClock  The base clock written by restart().
	 * @param now        The clock reading after the restarts.
	 */
	static uint32 correctedBaseClock(uint32 baseClock, uint32 now);

	/**
	 * Return the latest clock reading that the next update of the movie may ask
	 * for: not before @p now and at most 500 ms after it.
	 */
	static uint32 wantedClock(uint32 requested, uint32 now);

	/**
	 * Tell whether the active segment has time left in the direction of the
	 * rate.
	 *
	 * Forwards the segment must end after @p time, backwards it must start
	 * before it.
	 */
	bool hasSegmentAhead(TimeValue time) const;

	/**
	 * Return the clock reading of the alarm for a sample boundary: one
	 * millisecond after the clipped boundary is reached, never later than
	 * @p wanted.
	 */
	uint32 alarmAt(TimeValue boundary, uint32 wanted) const;

protected:
	const FixMath &_math;
	TimeScale _timeScale;
	TimeValue _duration;
	Fixed _preferredRate;
	Fixed _rate;
	Fixed _unitsPerMs;
	Fixed _msPerUnit;
	TimeValue _activeStart;
	TimeValue _activeEnd;
	bool _entire;
	TimeValue _baseTime;
	uint32 _baseClock;
};

} // End of namespace QuickTimeLegacy

#endif
