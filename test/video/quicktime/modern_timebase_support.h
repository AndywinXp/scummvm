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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_TIMEBASE_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_TIMEBASE_SUPPORT_H

// What the tests of the time bases of the modern engine share: a clock that reads what the test
// says, and a component manager with the set of time bases on top of it.

#include "common/array.h"
#include "common/ptr.h"

#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/timebase.h"

namespace QuickTimeModernTimeBaseTest {

class ManualClock : public QuickTime::ClockComponent {
public:
	ManualClock() : _now(0), _reads(0), _rate(0x10000) {}

	QuickTime::ComponentResult getTime(QuickTime::ComponentInstance *instance, QuickTime::ClockTime &time) override {
		time.value = _now;
		time.scale = QuickTimeModern::kClockTimeScale;
		_reads++;
		return QuickTime::kNoErr;
	}

	QuickTime::ComponentResult getRate(QuickTime::ComponentInstance *instance, QuickTime::Fixed &rate) override {
		rate = _rate;
		return QuickTime::kNoErr;
	}

	int64 _now;
	uint _reads;
	QuickTime::Fixed _rate;
};

// A release of the engine with a manual clock registered as the system clock and an empty set of
// time bases
class Fixture {
public:
	explicit Fixture(QuickTime::Version version) : _version(version), _manager(_version) {
		QuickTime::ComponentInfo info;
		info.name = "ManualClock";
		_manager.registerComponent(QuickTime::ComponentDescription(QuickTime::kClockComponentType, QuickTimeModern::kClockMicroseconds,
			MKTAG('a', 'p', 'p', 'l'), QuickTime::kClockRateIsLinear, QuickTime::kClockRateIsLinear), info, &_clock);
		_set.reset(new QuickTimeModern::TimeBaseSet(_manager, _version));
	}

	QuickTimeModern::TimeBaseSet &set() { return *_set; }
	QuickTime::ComponentManager &manager() { return _manager; }
	QuickTime::Version version() const { return _version; }
	ManualClock &manual() { return _clock; }

	QuickTimeModern::TimeBase *make() { return _set->create(); }
	void advance(int64 microseconds) { _clock._now += microseconds; }

	// An instance of the clock for a time base to take over
	QuickTimeModern::ClockSource *newClock() { return QuickTimeModern::ClockSource::openDefault(_manager); }

	// Move the clock, then poll the set: what a task does
	void step(int64 microseconds) {
		advance(microseconds);
		_set->poll();
	}

private:
	QuickTime::Version _version;
	ManualClock _clock;
	QuickTimeModern::ComponentManager _manager;
	Common::ScopedPtr<QuickTimeModern::TimeBaseSet> _set;
};

// What the procedures of the callbacks leave behind: which callback ran, in the order of the runs
struct Log {
	Common::Array<int> events;
	Common::Array<int64> times;

	void add(int event, int64 time = 0) {
		events.push_back(event);
		times.push_back(time);
	}

	uint count() const { return events.size(); }
};

// The refcon of a procedure: the log, what to write and the time base to read the time of
struct Ping {
	Log *log;
	int id;
	QuickTimeModern::TimeBase *timeBase;

	Ping(Log *l, int i, QuickTimeModern::TimeBase *t = nullptr) : log(l), id(i), timeBase(t) {}
};

inline void logProc(QuickTimeModern::CallBack *callback, void *refCon) {
	Ping *ping = static_cast<Ping *>(refCon);
	ping->log->add(ping->id, ping->timeBase ? ping->timeBase->getTime64(0) : 0);
}

} // End of namespace QuickTimeModernTimeBaseTest

#endif
