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

#include "video/quicktime/legacy/timebase.h"

namespace QuickTimeLegacy {

namespace {

// Times are 32 bit and wrap like the arithmetic of the original
TimeValue sum(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a + (uint32)b);
}

TimeValue difference(TimeValue a, TimeValue b) {
	return (TimeValue)((uint32)a - (uint32)b);
}

} // End of anonymous namespace

MovieTimeBase::MovieTimeBase(const FixMath &math) : _math(math), _timeScale(0), _duration(0), _preferredRate(0), _rate(0), _unitsPerMs(0), _msPerUnit(0),
		_activeStart(0), _activeEnd(0), _entire(true), _baseTime(0), _baseClock(0) {
}

void MovieTimeBase::init(TimeScale timeScale, TimeValue duration, Fixed preferredRate) {
	_timeScale = timeScale;
	_duration = duration;
	_preferredRate = preferredRate;
	_rate = 0;
	_unitsPerMs = 0;
	_msPerUnit = 0;
	_activeStart = 0;
	_activeEnd = duration;
	_entire = true;
	_baseTime = 0;
	_baseClock = 0;
}

void MovieTimeBase::setActiveSegment(TimeValue start, TimeValue end, bool entire) {
	_activeStart = start;
	_activeEnd = end;
	_entire = entire;
}

TimeValue MovieTimeBase::clip(TimeValue time) const {
	if (time < _activeStart)
		return _activeStart;

	if (time < _activeEnd)
		return time;

	if (_duration <= _activeEnd)
		return _duration;

	if (_activeStart < _activeEnd)
		return difference(_activeEnd, 1);

	return _activeStart;
}

TimeValue MovieTimeBase::timeAt(uint32 clock) const {
	int32 elapsed = (int32)(clock - _baseClock);
	return clip(sum(movieDelta(elapsed), _baseTime));
}

uint32 MovieTimeBase::clockOf(TimeValue time) const {
	return _baseClock + (uint32)clockDelta(difference(time, _baseTime));
}

int32 MovieTimeBase::clockDelta(TimeValue movieDelta) const {
	return _rate == 0 ? 0 : _math.fixedMul(movieDelta, _msPerUnit);
}

int32 MovieTimeBase::movieDelta(int32 clockDelta) const {
	return _rate == 0 ? 0 : _math.fixedMul(clockDelta, _unitsPerMs);
}

bool MovieTimeBase::isOutsideActiveSegment(uint32 clock) const {
	TimeValue current = timeAt(clock);

	if (_rate < 0)
		return _activeStart >= current;

	if (_duration > _activeEnd)
		return difference(_activeEnd, 1) <= current;

	return _activeEnd <= current;
}

void MovieTimeBase::restart(TimeValue start, uint32 clock) {
	_baseTime = clip(start);
	_baseClock = clock;
}

void MovieTimeBase::freezeAt(TimeValue time) {
	_baseTime = clip(time);
}

void MovieTimeBase::setRate(Fixed rate) {
	_rate = rate;

	if (rate == 0) {
		_unitsPerMs = 0;
		_msPerUnit = 0;
		return;
	}

	// Movie units per millisecond is timeScale * rate / 1000 and milliseconds per unit its inverse
	_unitsPerMs = _math.safeMulDiv(1000, _timeScale, rate);
	_msPerUnit = _math.timeScaleFactor(1000, (uint32)_timeScale, (uint32)rate);
}

uint32 MovieTimeBase::correctedBaseClock(uint32 baseClock, uint32 now) {
	int32 elapsed = (int32)(baseClock - now);
	return now + (uint32)(elapsed / 8);
}

uint32 MovieTimeBase::wantedClock(uint32 requested, uint32 now) {
	uint32 wanted = requested > now ? requested : now;
	return wanted > now + 500u ? now + 500u : wanted;
}

bool MovieTimeBase::hasSegmentAhead(TimeValue time) const {
	return _rate > 0 ? _activeEnd > time : _activeStart < time;
}

uint32 MovieTimeBase::alarmAt(TimeValue boundary, uint32 wanted) const {
	uint32 alarm = clockOf(clip(boundary)) + 1u;
	return alarm > wanted ? wanted : alarm;
}

} // End of namespace QuickTimeLegacy
