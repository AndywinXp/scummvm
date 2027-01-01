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

#include <cxxtest/TestSuite.h>

#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/clock.h"
#include "video/quicktime/modern/timebase.h"

#include "test/video/quicktime/modern_clock_support.h"

// The clocks of the modern engine. The sound clock tests follow an output that reports 4410 frames
// at 44100 Hz (0.1 s of sound, 100000 microseconds) at a steady pace: ten reports fill one entry of
// the ring, the entry that the eleventh closes. The first entry that closes counts as perfect, the
// second one is the first to measure the pace, so the first correction is requested by report 21,
// which is the 20th one that the second entry holds, and the clock starts to move toward it at
// report 22.
class QuickTimeModernClockTestSuite : public CxxTest::TestSuite {
public:
	void test_the_system_clock_counts_the_host_milliseconds_as_microseconds_from_its_first_reading() {
		using namespace QuickTimeModernClockTest;
		HostClock host(5000);
		QuickTimeModern::SystemClockComponent systemClock(host);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 0);
		host._millis = 5025;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 25000);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 25000);
		host._millis = 6025;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 1025000);

		QuickTime::ClockTime time;
		TS_ASSERT_EQUALS(systemClock.getTime(nullptr, time), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(time.value, 1025000);
		TS_ASSERT_EQUALS(time.scale, 1000000);
	}

	void test_the_system_clock_goes_on_when_the_host_counter_wraps_around() {
		using namespace QuickTimeModernClockTest;
		HostClock host(0xFFFFFFF0u);
		QuickTimeModern::SystemClockComponent systemClock(host);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 0);
		host._millis = 0xFFFFFFFFu;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 15000);
		host._millis = 0x10;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 32000);
		host._millis = 0x40000000u;
		TS_ASSERT_EQUALS(systemClock.microseconds(), (int64)(0x40000000 + 0x10) * 1000);
	}

	void test_the_system_clock_holds_its_reading_for_a_task_and_the_live_reading_goes_on() {
		using namespace QuickTimeModernClockTest;
		HostClock host(100);
		QuickTimeModern::SystemClockComponent systemClock(host);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 0);
		host._millis = 125;
		systemClock.hold(host._millis);
		host._millis = 1125;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 25000);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 25000);
		TS_ASSERT_EQUALS(systemClock.liveMicroseconds(), 1025000);
		systemClock.release();
		TS_ASSERT_EQUALS(systemClock.microseconds(), 1025000);
	}

	void test_a_held_reading_that_is_older_than_the_live_one_does_not_move_the_clock_back() {
		using namespace QuickTimeModernClockTest;
		HostClock host(0);
		QuickTimeModern::SystemClockComponent systemClock(host);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 0);
		host._millis = 50;
		TS_ASSERT_EQUALS(systemClock.liveMicroseconds(), 50000);
		systemClock.hold(20);
		TS_ASSERT_EQUALS(systemClock.microseconds(), 20000);
		systemClock.release();
		host._millis = 60;
		TS_ASSERT_EQUALS(systemClock.microseconds(), 60000);
	}

	void test_the_sound_clock_without_reports_is_the_system_clock() {
		using namespace QuickTimeModernClockTest;
		Clocks clocks;
		clocks.start();
		TS_ASSERT_EQUALS(clocks.read(), 0);
		clocks.host().advance(25000);
		TS_ASSERT_EQUALS(clocks.read(), 25000);
		clocks.host().advance(3000000);
		TS_ASSERT_EQUALS(clocks.read(), 3025000);

		QuickTime::ClockTime time;
		TS_ASSERT_EQUALS(clocks.soundClock().getTime(nullptr, time), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(time.scale, 1000000);
	}

	void test_a_reading_of_the_sound_clock_is_at_least_one_past_the_last() {
		using namespace QuickTimeModernClockTest;
		Clocks clocks;
		clocks.start();
		clocks.host().advance(25000);
		TS_ASSERT_EQUALS(clocks.read(), 25000);
		TS_ASSERT_EQUALS(clocks.read(), 25001);
		TS_ASSERT_EQUALS(clocks.read(), 25002);
		clocks.host().advance(1000);
		TS_ASSERT_EQUALS(clocks.read(), 26000);
		TS_ASSERT_EQUALS(clocks.read(), 26001);
	}

	void test_an_output_that_keeps_the_pace_of_the_host_never_moves_the_sound_clock() {
		using namespace QuickTimeModernClockTest;
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 100000);
		for (int report = 0; report < 700; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)report * 100000);
	}

	void test_an_output_that_runs_ahead_of_the_host_speeds_the_clock_up_a_little_at_a_time() {
		using namespace QuickTimeModernClockTest;
		// 99 ms of host time for every 100 ms of sound. Report 21 closes the second entry, 990000
		// microseconds of host time for 1000000 of sound: the error of the ring is 10000, a
		// fiftieth of it (rounded) is 200. The clock takes that over the second that follows, in
		// proportion to the time that passed: 200 * 99000 / 1000000 = 19 for report 22, 200 *
		// 198000 / 1000000 = 39 for report 23, and so on, the whole 200 once a second has passed
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 99000);
		static const int64 expected[] = {19, 39, 59, 79, 99, 118, 138, 158, 178, 198};
		for (int report = 1; report <= 21; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)(report - 1) * 99000);

		for (int report = 22; report <= 31; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)(report - 1) * 99000 + expected[report - 22]);

		// Report 31 closed the third entry, whose error adds to the correction that is still to be
		// made: (20000 + 25) / 50 = 400, and 200 - 198 = 2 are left from the first request, so 402
		// is requested; the clock goes on from the 198 that it has gained: 402 * 99000 / 1000000 =
		// 39 more at report 32, 402 * 198000 / 1000000 = 79 at report 33
		TS_ASSERT_EQUALS(output.report(), (int64)31 * 99000 + 198 + 39);
		TS_ASSERT_EQUALS(output.report(), (int64)32 * 99000 + 198 + 79);
	}

	void test_an_output_that_runs_behind_the_host_slows_the_clock_down() {
		using namespace QuickTimeModernClockTest;
		// 101 ms of host time for every 100 ms of sound: the error of the ring is -10000 at report
		// 21, and the request is (-10000 + 25) / 50 = -199, cut toward zero. The clock gives up 199 *
		// 101000 / 1000000 = 20 at report 22, 40 at report 23, 60 and 80 at the next two
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 101000);
		for (int report = 1; report <= 21; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)(report - 1) * 101000);

		for (int report = 22; report <= 25; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)(report - 1) * 101000 - (report - 21) * 20);
	}

	void test_the_sound_clock_never_goes_back_when_a_correction_would_take_it_there() {
		using namespace QuickTimeModernClockTest;
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 101000);
		for (int report = 1; report <= 21; report++)
			output.report();

		// The host is at report 22: the clock reads the host time, and the report takes 20
		// microseconds off it; the next reading is still one past the one before
		const int64 before = clocks.read();
		TS_ASSERT_EQUALS(before, (int64)21 * 101000);
		clocks.soundClock().recordOutputProgress(4410, k44100Hz);
		TS_ASSERT_EQUALS(clocks.read(), before + 1);
		TS_ASSERT_EQUALS(clocks.read(), before + 2);
		clocks.host().advance(101000);
		TS_ASSERT_EQUALS(clocks.read(), (int64)22 * 101000 - 20);
	}

	void test_the_first_report_after_a_reset_only_anchors_the_clock() {
		using namespace QuickTimeModernClockTest;
		Clocks clocks;
		clocks.start();
		clocks.host().advance(8000);
		clocks.soundClock().recordOutputProgress(0, k44100Hz);
		TS_ASSERT_EQUALS(clocks.read(), 8000);
		clocks.host().advance(8000);
		clocks.soundClock().reset();
		clocks.soundClock().recordOutputProgress(0, k44100Hz);
		TS_ASSERT_EQUALS(clocks.read(), 16000);
		clocks.host().advance(40000);
		TS_ASSERT_EQUALS(clocks.read(), 56000);
	}

	void test_a_reset_makes_the_whole_pending_correction_at_once() {
		using namespace QuickTimeModernClockTest;
		// The fast output of the test above: 200 are requested at report 21 and 19 of them are made
		// at report 22. A reset before report 23 makes the remaining 181 when the next report
		// anchors the clock again
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 99000);
		for (int report = 1; report <= 22; report++)
			output.report();

		clocks.soundClock().reset();
		TS_ASSERT_EQUALS(output.report(), (int64)22 * 99000 + 19 + 181);

		// The history starts over: nothing is left to correct until its first entry closes, with
		// report 33. That entry is measured like any other, so it asks for 200 again and the clock
		// gains 19 more at report 34
		for (int report = 24; report <= 33; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)(report - 1) * 99000 + 200);

		TS_ASSERT_EQUALS(output.report(), (int64)33 * 99000 + 200 + 19);
		TS_ASSERT_EQUALS(output.report(), (int64)34 * 99000 + 200 + 39);
	}

	void test_the_ring_of_fifty_entries_goes_around_without_losing_the_pace() {
		using namespace QuickTimeModernClockTest;
		// More than a thousand reports: fifty entries of ten reports are used up twice, and an
		// output that keeps the pace is not corrected at any time
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, k44100Hz, 100000);
		for (int report = 0; report < 1200; report++)
			TS_ASSERT_EQUALS(output.report(), (int64)report * 100000);
	}

	void test_the_sound_clock_follows_an_output_that_is_a_little_fast_for_ten_minutes() {
		using namespace QuickTimeModernClockTest;
		// The host reports 4410 frames every 100 ms, and the output says its rate is 44056 Hz: each
		// report covers 100100 microseconds of sound, 0.1 % more than the host time that passes. In
		// ten minutes the sound is 0.6 s ahead, and the clock has made up for most of it, never for
		// more than there is
		Clocks clocks;
		clocks.start();
		Output output(clocks, 4410, (QuickTime::Fixed)(uint32)(44056u << 16), 100000);
		int64 gain = 0;
		for (int report = 0; report < 6000; report++)
			gain = output.report() - (int64)report * 100000;

		TS_ASSERT_LESS_THAN(500000, gain);
		TS_ASSERT_LESS_THAN(gain, 600600);
	}

	void test_the_sound_clock_answers_its_own_selectors_and_those_of_a_clock() {
		using namespace QuickTimeModernClockTest;
		HostClock host;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		QuickTimeModern::RuntimeClocks registered = QuickTimeModern::registerClocks(manager, host);
		TS_ASSERT(registered.systemClock);
		TS_ASSERT(registered.soundClock);

		QuickTime::ComponentInstance *microClock = manager.openDefault(QuickTime::kClockComponentType, QuickTimeModern::kClockMicroseconds);
		QuickTime::ComponentInstance *soundInstance = manager.openDefault(QuickTime::kClockComponentType, QuickTimeModern::kClockSound);
		TS_ASSERT(microClock);
		TS_ASSERT(soundInstance);

		QuickTime::ClockTime time;
		TS_ASSERT_EQUALS(manager.call(microClock, QuickTime::kClockGetTime, &time), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(time.value, 0);
		host.advance(40000);
		TS_ASSERT_EQUALS(manager.call(soundInstance, QuickTime::kClockGetTime, &time), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(time.value, 40000);
		TS_ASSERT_EQUALS(time.scale, 1000000);

		QuickTime::Fixed rate = 0;
		TS_ASSERT_EQUALS(manager.call(soundInstance, QuickTime::kClockGetRate, &rate), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rate, 0x10000);

		TS_ASSERT_EQUALS(manager.canDo(soundInstance, QuickTimeModern::kSoundClockRecordOutputProgress), 1);
		TS_ASSERT_EQUALS(manager.canDo(soundInstance, QuickTimeModern::kSoundClockReset), 1);
		TS_ASSERT_EQUALS(manager.canDo(microClock, QuickTimeModern::kSoundClockRecordOutputProgress), 0);

		// Reports through the selector give the same clock as the calls: the first anchors the
		// clock, the fast output makes it gain the 19 microseconds of report 22
		QuickTimeModern::SoundClockProgress progress;
		progress.frames = 4410;
		progress.rate = k44100Hz;
		for (int report = 1; report <= 22; report++) {
			TS_ASSERT_EQUALS(manager.call(soundInstance, QuickTimeModern::kSoundClockRecordOutputProgress, &progress), QuickTime::kNoErr);
			host.advance(99000);
		}

		host.advance(-99000);
		TS_ASSERT_EQUALS(manager.call(soundInstance, QuickTime::kClockGetTime, &time), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(time.value, (int64)40000 + 21 * 99000 + 19);
		TS_ASSERT_EQUALS(manager.call(soundInstance, QuickTimeModern::kSoundClockReset, nullptr), QuickTime::kNoErr);

		manager.close(microClock);
		manager.close(soundInstance);
	}

	void test_the_clock_components_are_registered_with_the_flags_of_the_original() {
		using namespace QuickTimeModernClockTest;
		HostClock host;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		QuickTimeModern::registerClocks(manager, host);

		// A rate linear clock is what a time base asks for first
		QuickTime::ComponentDescription linear(QuickTime::kClockComponentType, 0, 0, QuickTime::kClockRateIsLinear, QuickTime::kClockRateIsLinear);
		TS_ASSERT_EQUALS(manager.count(linear), 2u);
		QuickTime::ComponentDescription intermittent(QuickTime::kClockComponentType, 0, 0, QuickTime::kClockCanHandleIntermittentSound,
			QuickTime::kClockCanHandleIntermittentSound);
		TS_ASSERT_EQUALS(manager.count(intermittent), 1u);
		TS_ASSERT_EQUALS(manager.count(QuickTime::ComponentDescription(QuickTime::kClockComponentType, QuickTimeModern::kClockSound, 0)), 1u);
		TS_ASSERT_EQUALS(manager.count(QuickTime::ComponentDescription(QuickTime::kClockComponentType, QuickTimeModern::kClockMicroseconds, 0)), 1u);
	}

	void test_a_clock_source_reads_the_clock_of_its_instance() {
		using namespace QuickTimeModernClockTest;
		HostClock host;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		QuickTimeModern::registerClocks(manager, host);

		Common::ScopedPtr<QuickTimeModern::ClockSource> source(QuickTimeModern::ClockSource::openDefault(manager));
		TS_ASSERT(source.get() != nullptr);
		if (!source)
			return;

		QuickTime::ClockTime time;
		TS_ASSERT(source->read(time));
		TS_ASSERT_EQUALS(time.value, 0);
		host.advance(12000);
		TS_ASSERT(source->read(time));
		TS_ASSERT_EQUALS(time.value, 12000);
		TS_ASSERT_EQUALS(source->rate(), 0x10000);
		source->attach(nullptr);
	}

	void test_a_time_base_that_follows_the_sound_clock_keeps_its_time_and_moves_with_the_sound() {
		using namespace QuickTimeModernClockTest;
		HostClock host;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		QuickTimeModern::RuntimeClocks registered = QuickTimeModern::registerClocks(manager, host);
		QuickTimeModern::TimeBaseSet set(manager, version);
		QuickTimeModern::TimeBase *base = set.create();
		TS_ASSERT(base != nullptr);
		if (!base)
			return;

		base->setRate(0x10000);
		host.advance(100000);
		TS_ASSERT_EQUALS(base->getTime64(0), 100000);

		// The sound clock takes over: the time does not jump, and goes on with it. The sound clock
		// answers one more than the last time when it is read twice at the same moment, which a
		// time base does a few times when it changes its clock, so the numbers are right to a few
		// microseconds
		QuickTime::ComponentInstance *instance = manager.openDefault(QuickTime::kClockComponentType, QuickTimeModern::kClockSound);
		TS_ASSERT(instance != nullptr);
		base->setMasterClock(new QuickTimeModern::ClockSource(manager, instance), nullptr);
		TS_ASSERT(near(base->getTime64(0), 100000));
		host.advance(40000);
		TS_ASSERT(near(base->getTime64(0), 140000));

		// A sound that runs ahead of the host moves it too: 99 ms of host time for 100 ms of sound,
		// which the time base follows from the first correction on (19 microseconds at the 22nd
		// report, 39 at the 23rd, as in the tests above)
		for (int report = 1; report <= 23; report++) {
			registered.soundClock->recordOutputProgress(4410, k44100Hz);
			if (report == 22) {
				TS_ASSERT(near(base->getTime64(0), (int64)140000 + 21 * 99000 + 19));
			} else if (report == 23) {
				TS_ASSERT(near(base->getTime64(0), (int64)140000 + 22 * 99000 + 39));
			}

			host.advance(99000);
		}
	}

	void test_a_time_base_that_is_given_no_clock_goes_back_to_the_system_clock() {
		using namespace QuickTimeModernClockTest;
		HostClock host;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		QuickTimeModern::registerClocks(manager, host);
		QuickTimeModern::TimeBaseSet set(manager, version);
		QuickTimeModern::TimeBase *base = set.create();
		TS_ASSERT(base != nullptr);
		if (!base)
			return;

		base->setRate(0x10000);
		QuickTime::ComponentInstance *instance = manager.openDefault(QuickTime::kClockComponentType, QuickTimeModern::kClockSound);
		base->setMasterClock(new QuickTimeModern::ClockSource(manager, instance), nullptr);
		host.advance(30000);
		TS_ASSERT(near(base->getTime64(0), 30000));

		base->setMasterClock(nullptr, nullptr);
		TS_ASSERT(near(base->getTime64(0), 30000));
		host.advance(20000);
		TS_ASSERT(near(base->getTime64(0), 50000));
		TS_ASSERT(base->clockSource() != nullptr);
	}

	void test_there_is_no_clock_source_without_a_clock() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::ComponentManager manager(version);
		TS_ASSERT(QuickTimeModern::ClockSource::openDefault(manager) == nullptr);
	}

private:
	static bool near(int64 a, int64 b) { return a - b >= -5 && a - b <= 5; }
};
