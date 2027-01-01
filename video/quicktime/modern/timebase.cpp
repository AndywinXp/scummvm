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

#include "video/quicktime/modern/timebase.h"

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/modern/errors.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The range of a time base that nobody bounded: far beyond what a clock in microseconds counts in a session
const int64 kTimeLimit = (int64)1 << 62;

} // End of anonymous namespace

int64 convertTimeScale(int64 value, TimeScale from, TimeScale to) {
	if (from == 0)
		return 0;

	const int64 product = value * to;
	int64 result = product / from;
	if (to > from && product % from != 0)
		result++;

	return result;
}

TimeValue clampTime(int64 value) {
	if (value > 0x7FFFFFFF)
		return 0x7FFFFFFF;

	if (value < -(int64)0x80000000)
		return (TimeValue)0x80000000u;

	return (TimeValue)value;
}

int64 scaleByRate(int64 value, Fixed rate) {
	return value * rate / 0x10000;
}

QuickTime::ComponentResult CallBack::callMeWhen(CallBackProc proc, void *refCon, int32 trigger, int64 value, TimeScale scale) {
	if (!proc || _armed)
		return kParamErr;

	_proc = proc;
	_refCon = refCon;
	_trigger = trigger;
	_value = value;
	_scale = scale;
	_armed = true;
	return kNoErr;
}

void CallBack::cancel() {
	_armed = false;
	_due = false;
}

TimeBase::TimeBase(TimeBaseSet &set, ClockSource *source) : _set(set), _clock(source), _master(nullptr), _timeScale(source ? kClockTimeScale : 0),
		_rate(0), _masterAnchor(0), _localAnchor(0), _value(0), _startTime(-kTimeLimit), _stopTime(kTimeLimit), _flags(0) {
	warning("QuickTimeModern: a time base does not follow its clock yet");
}

TimeBase::~TimeBase() {
	for (uint i = 0; i < _callbacks.size(); i++)
		delete _callbacks[i];
}

void TimeBase::setMasterClock(ClockSource *source, const TimeRecord *slaveZero) {
	_clock.reset(source);
	_master = nullptr;
	_masterAnchor = 0;
	_localAnchor = 0;
}

void TimeBase::setMasterTimeBase(TimeBase *master, const TimeRecord *slaveZero) {
	if (master != this)
		_master = master;
}

TimeValue TimeBase::getTime(TimeScale scale, TimeRecord *record) {
	const TimeScale resultScale = scale ? scale : _timeScale;
	const int64 value = convertTimeScale(_value, _timeScale, resultScale);

	if (record) {
		record->value = value;
		record->scale = resultScale;
		record->base = this;
	}

	return clampTime(value);
}

int64 TimeBase::getTime64(TimeScale scale) {
	return convertTimeScale(_value, _timeScale, scale ? scale : _timeScale);
}

void TimeBase::setTime(const TimeRecord &time) {
	_value = convertTimeScale(time.value, time.scale, _timeScale ? _timeScale : time.scale);
}

void TimeBase::setValue(TimeValue value, TimeScale scale) {
	setTime(TimeRecord(value, scale));
}

Fixed TimeBase::effectiveRate() const {
	return _rate;
}

void TimeBase::setRate(Fixed rate) {
	_rate = rate;
}

TimeValue TimeBase::getStartTime(TimeScale scale, TimeRecord *record) const {
	return clampTime(convertTimeScale(_startTime, _timeScale, scale ? scale : _timeScale));
}

TimeValue TimeBase::getStopTime(TimeScale scale, TimeRecord *record) const {
	return clampTime(convertTimeScale(_stopTime, _timeScale, scale ? scale : _timeScale));
}

void TimeBase::setStartTime(const TimeRecord &time) {
	_startTime = convertTimeScale(time.value, time.scale, _timeScale ? _timeScale : time.scale);
}

void TimeBase::setStopTime(const TimeRecord &time) {
	_stopTime = convertTimeScale(time.value, time.scale, _timeScale ? _timeScale : time.scale);
}

void TimeBase::setFlags(uint16 flags) {
	_flags = flags;
}

int16 TimeBase::status(TimeRecord *unpinned) {
	return 0;
}

CallBack *TimeBase::newCallBack(uint16 type) {
	if (!_clock)
		return nullptr;

	CallBack *callback = new CallBack(*this, type);
	_callbacks.push_back(callback);
	return callback;
}

void TimeBase::disposeCallBack(CallBack *callback) {
	for (uint i = 0; i < _callbacks.size(); i++) {
		if (_callbacks[i] == callback) {
			_callbacks.remove_at(i);
			delete callback;
			return;
		}
	}
}

void TimeBase::poll() {
}

TimeBaseSet::TimeBaseSet(QuickTime::ComponentManager &components, Version version) : _components(components), _version(version) {
}

TimeBaseSet::~TimeBaseSet() {
	for (uint i = 0; i < _timeBases.size(); i++)
		delete _timeBases[i];
}

TimeBase *TimeBaseSet::create() {
	ClockSource *source = ClockSource::openDefault(_components);
	if (!source)
		return nullptr;

	TimeBase *timeBase = new TimeBase(*this, source);
	_timeBases.push_back(timeBase);
	return timeBase;
}

void TimeBaseSet::dispose(TimeBase *timeBase) {
	for (uint i = 0; i < _timeBases.size(); i++) {
		if (_timeBases[i] == timeBase) {
			_timeBases.remove_at(i);
			delete timeBase;
			return;
		}
	}
}

void TimeBaseSet::dispatchPending(uint8 dispatchClass) {
}

void TimeBaseSet::poll() {
	for (uint i = 0; i < _timeBases.size(); i++)
		_timeBases[i]->poll();

	dispatchPending(0);
}

} // End of namespace QuickTimeModern
