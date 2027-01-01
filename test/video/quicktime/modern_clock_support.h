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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CLOCK_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_MODERN_CLOCK_SUPPORT_H

// What the tests of the clocks of the modern engine share: a host clock that moves when the test
// says so, and the system clock and the sound clock on top of it.

#include "video/quicktime/modern/clock.h"

namespace QuickTimeModernClockTest {

class HostClock : public QuickTime::Clock {
public:
	explicit HostClock(uint32 start = 1000) : _millis(start) {}

	uint32 millis() override { return _millis; }

	// Moves the host on; the host counts milliseconds, so only whole ones
	void advance(int64 microseconds) { _millis += (uint32)(microseconds / 1000); }

	uint32 _millis;
};

// The two clocks over a host clock. The first reading of the system clock is its origin, so a test
// that wants it at a known instant reads it once before anything else (start()).
class Clocks {
public:
	explicit Clocks(uint32 hostStart = 1000) : _host(hostStart), _system(_host), _sound(_system) {}

	HostClock &host() { return _host; }
	QuickTimeModern::SystemClockComponent &systemClock() { return _system; }
	QuickTimeModern::SoundClockComponent &soundClock() { return _sound; }

	// The system clock starts counting now
	void start() { _system.microseconds(); }

	// What the sound clock says, in microseconds
	int64 read() {
		QuickTime::ClockTime time;
		_sound.getTime(nullptr, time);
		return time.value;
	}

private:
	HostClock _host;
	QuickTimeModern::SystemClockComponent _system;
	QuickTimeModern::SoundClockComponent _sound;
};

// An output that reports `frames` at `rate` and waits `step` microseconds of host time after each
// report
struct Output {
	Clocks &clocks;
	uint32 frames;
	QuickTime::Fixed rate;
	int64 step;

	Output(Clocks &c, uint32 f, QuickTime::Fixed r, int64 s) : clocks(c), frames(f), rate(r), step(s) {}

	// One report; answers what the sound clock reads right after it, then lets the host time pass
	int64 report() {
		clocks.soundClock().recordOutputProgress(frames, rate);
		const int64 reading = clocks.read();
		clocks.host().advance(step);
		return reading;
	}
};

// 44100 Hz as the 16.16 number the output reports
static const QuickTime::Fixed k44100Hz = (QuickTime::Fixed)(uint32)(44100u << 16);

} // End of namespace QuickTimeModernClockTest

#endif
