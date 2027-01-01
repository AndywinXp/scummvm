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

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/timebase.h"

#include "test/video/quicktime/modern_timebase_support.h"

// The callbacks of the time bases of the modern engine, one fact at a time. The numbers are worked
// out by hand; the answers of the original QuickTime engine to the same calls are checked in
// modern_timebase_reference.h. Every time here is in microseconds, the scale of the manual clock.
class QuickTimeModernTimeBaseCallBackTestSuite : public CxxTest::TestSuite {
public:
	void test_the_types_of_callback_that_a_time_base_makes() {
		using namespace QuickTimeModernTimeBaseTest;
		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			Fixture fixture(versions[v]);
			QuickTimeModern::TimeBase *base = fixture.make();
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtTime) != nullptr);
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtRate) != nullptr);
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtTimeJump) != nullptr);
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtExtremes) != nullptr);
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt) != nullptr);
			TS_ASSERT(base->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt | QuickTimeModern::kCallBackAtDeferredTask)
				!= nullptr);
			TS_ASSERT(base->newCallBack(0) == nullptr);
			TS_ASSERT(base->newCallBack(6) == nullptr);
			TS_ASSERT_EQUALS(base->callBackCount(), 6u);

			// The kind that waits for the disposal of its time base is not known before 4.1.2
			QuickTimeModern::CallBack *atDispose = base->newCallBack(QuickTimeModern::kCallBackAtDispose);
			TS_ASSERT_EQUALS(atDispose != nullptr, versions[v] >= QuickTime::kVersion4_12);
		}
	}

	void test_a_callback_belongs_to_its_time_base_and_keeps_its_type() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt);
		TS_ASSERT(&callback->timeBase() == base);
		TS_ASSERT_EQUALS(callback->type(), 0x8002);
		TS_ASSERT(!callback->isArmed());
		base->disposeCallBack(callback);
		TS_ASSERT_EQUALS(base->callBackCount(), 0u);
	}

	void test_a_time_callback_fires_when_the_time_reaches_the_value_going_forward() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 1, base);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		TS_ASSERT_EQUALS(callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeFwd, 100, 1000), QuickTime::kNoErr);
		TS_ASSERT(callback->isArmed());

		fixture.step(99000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		TS_ASSERT(callback->isArmed());

		// It fires once, and a callback that is not of the interrupt type runs at the dispatch: the
		// time is the one then
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 1);
		TS_ASSERT_EQUALS(log.times[0], 100000);
		TS_ASSERT(!callback->isArmed());
		fixture.step(500000);
		TS_ASSERT_EQUALS(log.count(), 1u);
	}

	void test_a_callback_of_the_interrupt_type_sees_the_time_it_fired_at_not_the_time_of_the_poll() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping plain(&log, 1, base);
		Ping interrupt(&log, 2, base);
		QuickTimeModern::CallBack *first = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		QuickTimeModern::CallBack *second = base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		first->callMeWhen(logProc, &plain, QuickTimeModern::kTriggerTimeFwd, 100000, 1000000);
		second->callMeWhen(logProc, &interrupt, QuickTimeModern::kTriggerTimeFwd, 100000, 1000000);

		// The clock goes 250 ms on before anything polls: the interrupt callback ran when its time
		// came, the other one runs at the dispatch that follows the poll
		fixture.step(250000);
		TS_ASSERT_EQUALS(log.count(), 2u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(log.times[0], 100000);
		TS_ASSERT_EQUALS(log.events[1], 1);
		TS_ASSERT_EQUALS(log.times[1], 250000);
	}

	void test_a_time_callback_fires_going_backward_when_the_trigger_says_so() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(500, 1000);
		base->setRate(-0x10000);
		Log log;
		Ping ping(&log, 1, base);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeBwd, 400, 1000);
		fixture.step(99000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.times[0], 400000);
	}

	void test_a_callback_for_the_wrong_direction_never_fires() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(500, 1000);
		base->setRate(-0x10000);
		Log log;
		Ping forwardPing(&log, 1, base);
		Ping backwardPing(&log, 2, base);

		// A forward callback with the time running backward: nothing is set for it
		QuickTimeModern::CallBack *forward = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		forward->callMeWhen(logProc, &forwardPing, QuickTimeModern::kTriggerTimeFwd, 600, 1000);
		fixture.step(300000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		TS_ASSERT(forward->isArmed());

		// The time turns round at 200 ms: now the forward callback has its 600 ms to wait for, and
		// a backward one never fires
		base->setRate(0x10000);
		QuickTimeModern::CallBack *backward = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		backward->callMeWhen(logProc, &backwardPing, QuickTimeModern::kTriggerTimeBwd, 100, 1000);
		fixture.step(300000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		fixture.step(100000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 1);
		TS_ASSERT_EQUALS(log.times[0], 600000);
		fixture.step(1000000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT(backward->isArmed());
	}

	void test_a_callback_for_either_direction_fires_in_the_direction_of_the_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *up = fixture.make();
		QuickTimeModern::TimeBase *down = fixture.make();
		up->setRate(0x10000);
		down->setValue(100, 1000);
		down->setRate(-0x10000);
		Log log;
		Ping upPing(&log, 1, up);
		Ping downPing(&log, 2, down);
		QuickTimeModern::CallBack *upCallback = up->newCallBack(QuickTimeModern::kCallBackAtTime);
		QuickTimeModern::CallBack *downCallback = down->newCallBack(QuickTimeModern::kCallBackAtTime);
		TS_ASSERT_EQUALS(upCallback->callMeWhen(logProc, &upPing, QuickTimeModern::kTriggerTimeEither, 50, 1000), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(downCallback->callMeWhen(logProc, &downPing, QuickTimeModern::kTriggerTimeEither, 50, 1000), QuickTime::kNoErr);
		fixture.step(49000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 2u);
		TS_ASSERT_EQUALS(log.times[0], 50000);
		TS_ASSERT_EQUALS(log.times[1], 50000);
	}

	void test_a_time_callback_whose_value_has_passed_fires_at_the_next_poll() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(100, 1000);
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 1, base);
		Ping interrupt(&log, 2, base);
		QuickTimeModern::CallBack *first = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		QuickTimeModern::CallBack *second = base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		first->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeFwd, 50, 1000);
		second->callMeWhen(logProc, &interrupt, QuickTimeModern::kTriggerTimeFwd, 50, 1000);
		TS_ASSERT_EQUALS(log.count(), 0u);

		// Both were due when they were armed. The interrupt one runs as of then (the time was 100
		// ms), the other one at the dispatch (30 ms later)
		fixture.step(30000);
		TS_ASSERT_EQUALS(log.count(), 2u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(log.times[0], 100000);
		TS_ASSERT_EQUALS(log.events[1], 1);
		TS_ASSERT_EQUALS(log.times[1], 130000);
	}

	void test_callbacks_fire_in_the_order_of_their_times_not_of_their_arming() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping later(&log, 1, base);
		Ping sooner(&log, 2, base);
		QuickTimeModern::CallBack *first = base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		QuickTimeModern::CallBack *second = base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		first->callMeWhen(logProc, &later, QuickTimeModern::kTriggerTimeFwd, 100, 1000);
		second->callMeWhen(logProc, &sooner, QuickTimeModern::kTriggerTimeFwd, 50, 1000);
		fixture.step(200000);
		TS_ASSERT_EQUALS(log.count(), 2u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(log.times[0], 50000);
		TS_ASSERT_EQUALS(log.events[1], 1);
		TS_ASSERT_EQUALS(log.times[1], 100000);
	}

	void test_a_callback_that_arms_itself_again_fires_again_in_the_same_poll() {
		using namespace QuickTimeModernTimeBaseTest;
		struct Periodic {
			static void proc(QuickTimeModern::CallBack *callback, void *refCon) {
				Periodic *self = static_cast<Periodic *>(refCon);
				self->log.add(1, self->base->getTime64(0));
				self->next += 20000;
				if (self->next <= 100000)
					callback->callMeWhen(proc, self, QuickTimeModern::kTriggerTimeFwd, self->next, 1000000);
			}

			Log log;
			QuickTimeModern::TimeBase *base;
			int64 next;
		};

		Fixture fixture(QuickTime::kVersion4_12);
		Periodic periodic;
		periodic.base = fixture.make();
		periodic.next = 20000;
		periodic.base->setRate(0x10000);
		QuickTimeModern::CallBack *callback = periodic.base->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		callback->callMeWhen(Periodic::proc, &periodic, QuickTimeModern::kTriggerTimeFwd, 20000, 1000000);

		// The clock is 100 ms on at the poll: the callback fired at 20, 40, 60, 80 and 100 ms, each
		// time as of then
		fixture.step(100000);
		TS_ASSERT_EQUALS(periodic.log.count(), 5u);
		for (uint i = 0; i < 5; i++)
			TS_ASSERT_EQUALS(periodic.log.times[i], (int64)(i + 1) * 20000);
	}

	void test_a_callback_that_is_cancelled_does_not_fire_and_one_that_is_armed_can_not_be_armed_again() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 1, base);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtTime);
		TS_ASSERT_EQUALS(callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeFwd, 100, 1000), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeFwd, 200, 1000), QuickTimeModern::kParamErr);
		callback->cancel();
		TS_ASSERT(!callback->isArmed());
		fixture.step(500000);
		TS_ASSERT_EQUALS(log.count(), 0u);

		// armed again, it fires: the time is past its value, so at the next poll
		TS_ASSERT_EQUALS(callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerTimeFwd, 100, 1000), QuickTime::kNoErr);
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(callback->callMeWhen(nullptr, &ping, QuickTimeModern::kTriggerTimeFwd, 100, 1000), QuickTimeModern::kParamErr);
	}

	void test_a_callback_that_fired_waits_in_the_queue_of_the_set_until_the_dispatch() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		Log log;
		Ping plain(&log, 1, base);
		Ping interrupt(&log, 2, base);
		QuickTimeModern::CallBack *first = base->newCallBack(QuickTimeModern::kCallBackAtRate);
		QuickTimeModern::CallBack *second = base->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt);
		first->callMeWhen(logProc, &plain, QuickTimeModern::kTriggerRateChange, 0, 0);
		second->callMeWhen(logProc, &interrupt, QuickTimeModern::kTriggerRateChange, 0, 0);

		// Both fire while the time base is being updated, so both are queued; the update ends with
		// the dispatch of the callbacks of the interrupt type, which runs the second one inside the
		// call that changes the rate
		base->setRate(0x10000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(fixture.set().pendingCount(), 1u);
		TS_ASSERT(first->isArmed());
		TS_ASSERT(!second->isArmed());

		// The other one waits for the dispatch of the callbacks that have no class
		fixture.set().dispatchPending(1);
		TS_ASSERT_EQUALS(log.count(), 1u);
		fixture.set().dispatchPending(0);
		TS_ASSERT_EQUALS(log.count(), 2u);
		TS_ASSERT_EQUALS(log.events[1], 1);
		TS_ASSERT_EQUALS(fixture.set().pendingCount(), 0u);
		TS_ASSERT(!first->isArmed());
	}

	void test_the_three_classes_of_dispatch_run_the_callbacks_of_their_kind() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		Log log;
		Ping plain(&log, 1);
		Ping interrupt(&log, 2);
		Ping deferred(&log, 3);
		QuickTimeModern::CallBack *a = slave->newCallBack(QuickTimeModern::kCallBackAtRate);
		QuickTimeModern::CallBack *b = slave->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt);
		QuickTimeModern::CallBack *c = slave->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt
			| QuickTimeModern::kCallBackAtDeferredTask);
		a->callMeWhen(logProc, &plain, QuickTimeModern::kTriggerRateChange, 0, 0);
		b->callMeWhen(logProc, &interrupt, QuickTimeModern::kTriggerRateChange, 0, 0);
		c->callMeWhen(logProc, &deferred, QuickTimeModern::kTriggerRateChange, 0, 0);

		// The rate of the master changes: the callbacks of the slave fire while it is being
		// updated, so all three wait. The update ends with the dispatch of class 1, which runs the
		// interrupt one and notes that a deferred one waits
		master->setRate(0x20000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(fixture.set().pendingCount(), 2u);

		// The next poll: class 2 (the deferred one) goes first, then class 0
		fixture.set().poll();
		TS_ASSERT_EQUALS(log.count(), 3u);
		TS_ASSERT_EQUALS(log.events[1], 3);
		TS_ASSERT_EQUALS(log.events[2], 1);
		TS_ASSERT_EQUALS(fixture.set().pendingCount(), 0u);
	}

	void test_a_rate_callback_fires_for_the_rates_that_its_trigger_compares_true() {
		using namespace QuickTimeModernTimeBaseTest;
		using namespace QuickTimeModern;
		// The trigger compares the new rate with the value, 0.5 here; the columns are the rates
		// 0.25, 0.5 and 1.0
		static const struct {
			int32 trigger;
			bool fires[3];
		} table[] = {
			{kTriggerRateLT, {true, false, false}},
			{kTriggerRateGT, {false, false, true}},
			{kTriggerRateEqual, {false, true, false}},
			{kTriggerRateLTE, {true, true, false}},
			{kTriggerRateGTE, {false, true, true}},
			{kTriggerRateNotEqual, {true, false, true}},
			{kTriggerRateChange, {true, true, true}}
		};
		static const QuickTime::Fixed rates[3] = {0x4000, 0x8000, 0x10000};

		Fixture fixture(QuickTime::kVersion4_12);
		for (uint t = 0; t < ARRAYSIZE(table); t++) {
			for (uint r = 0; r < 3; r++) {
				TimeBase *base = fixture.make();
				Log log;
				Ping ping(&log, 1);
				CallBack *callback = base->newCallBack(kCallBackAtRate);
				callback->callMeWhen(logProc, &ping, table[t].trigger, 0x8000, 0);
				base->setRate(rates[r]);
				fixture.set().poll();
				const Common::String message = Common::String::format("trigger 0x%02x, rate %d", table[t].trigger, (int)rates[r]);
				TSM_ASSERT_EQUALS(message.c_str(), log.count(), table[t].fires[r] ? 1u : 0u);
			}
		}
	}

	void test_a_rate_callback_also_hears_of_the_rate_of_its_master() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		Log log;
		Ping ping(&log, 1);
		QuickTimeModern::CallBack *callback = slave->newCallBack(QuickTimeModern::kCallBackAtRate);
		callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerRateChange, 0, 0);
		master->setRate(0x20000);
		fixture.set().poll();
		TS_ASSERT_EQUALS(log.count(), 1u);
	}

	void test_a_time_jump_callback_fires_when_the_time_is_set_and_not_when_it_goes_by() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		Log log;
		Ping ping(&log, 1);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtTimeJump);
		callback->callMeWhen(logProc, &ping, 0, 0, 0);
		base->setRate(0x10000);
		fixture.step(40000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		base->setValue(100, 1000);
		fixture.set().poll();
		TS_ASSERT_EQUALS(log.count(), 1u);

		// it fires once for each arming
		base->setValue(200, 1000);
		fixture.set().poll();
		TS_ASSERT_EQUALS(log.count(), 1u);
		callback->callMeWhen(logProc, &ping, 0, 0, 0);
		base->setTime(QuickTimeModern::TimeRecord(300, 1000));
		fixture.set().poll();
		TS_ASSERT_EQUALS(log.count(), 2u);
	}

	void test_a_callback_at_the_extremes_fires_when_the_time_reaches_the_stop_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStopTime(QuickTimeModern::TimeRecord(200, 1000));
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 1, base);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtExtremes);
		callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerAtStop, 0, 0);
		fixture.step(199000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.times[0], 200000);
	}

	void test_a_callback_at_the_extremes_fires_at_the_start_time_when_the_time_runs_backward() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setValue(300, 1000);
		base->setRate(-0x10000);
		Log log;
		Ping stopPing(&log, 1, base);
		Ping startPing(&log, 2, base);
		QuickTimeModern::CallBack *atStop = base->newCallBack(QuickTimeModern::kCallBackAtExtremes);
		QuickTimeModern::CallBack *atStart = base->newCallBack(QuickTimeModern::kCallBackAtExtremes);
		atStop->callMeWhen(logProc, &stopPing, QuickTimeModern::kTriggerAtStop, 0, 0);
		atStart->callMeWhen(logProc, &startPing, QuickTimeModern::kTriggerAtStart, 0, 0);
		fixture.step(300000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 2);
		TS_ASSERT_EQUALS(log.times[0], 100000);
		TS_ASSERT(atStop->isArmed());
	}

	void test_a_callback_at_the_extremes_hears_of_a_new_stop_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 1, base);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtExtremes);
		callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerAtStop, 0, 0);
		fixture.step(500000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		base->setStopTime(QuickTimeModern::TimeRecord(800, 1000));
		fixture.step(299000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		fixture.step(1000);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.times[0], 800000);
	}

	void test_a_callback_can_dispose_itself_and_its_time_base_from_its_procedure() {
		using namespace QuickTimeModernTimeBaseTest;
		struct Suicide {
			static void disposeCallBack(QuickTimeModern::CallBack *callback, void *refCon) {
				static_cast<Suicide *>(refCon)->ran++;
				callback->timeBase().disposeCallBack(callback);
			}

			static void disposeTimeBase(QuickTimeModern::CallBack *callback, void *refCon) {
				Suicide *self = static_cast<Suicide *>(refCon);
				self->ran++;
				self->fixture->set().dispose(&callback->timeBase());
			}

			int ran;
			Fixture *fixture;
		};

		Fixture fixture(QuickTime::kVersion4_12);
		Suicide suicide;
		suicide.ran = 0;
		suicide.fixture = &fixture;
		QuickTimeModern::TimeBase *first = fixture.make();
		first->setRate(0x10000);
		QuickTimeModern::CallBack *callback = first->newCallBack(QuickTimeModern::kCallBackAtTime);
		callback->callMeWhen(Suicide::disposeCallBack, &suicide, QuickTimeModern::kTriggerTimeFwd, 10, 1000);
		fixture.step(20000);
		TS_ASSERT_EQUALS(suicide.ran, 1);
		TS_ASSERT_EQUALS(first->callBackCount(), 0u);

		QuickTimeModern::TimeBase *second = fixture.make();
		second->setRate(0x10000);
		QuickTimeModern::CallBack *other = second->newCallBack(QuickTimeModern::kCallBackAtTime | QuickTimeModern::kCallBackAtInterrupt);
		other->callMeWhen(Suicide::disposeTimeBase, &suicide, QuickTimeModern::kTriggerTimeFwd, 10, 1000);
		TS_ASSERT_EQUALS(fixture.set().count(), 2u);
		fixture.step(20000);
		TS_ASSERT_EQUALS(suicide.ran, 2);
		TS_ASSERT_EQUALS(fixture.set().count(), 1u);
	}

	// What changed between the releases

	void test_the_callback_that_waits_for_the_disposal_of_its_time_base_runs_when_it_goes() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		Log log;
		Ping ping(&log, 7);
		QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtDispose | QuickTimeModern::kCallBackAtInterrupt);
		TS_ASSERT_EQUALS(callback->callMeWhen(logProc, &ping, 0, 0, 0), QuickTime::kNoErr);

		// it has no part of the clock: nothing makes it fire while the time base lives
		fixture.step(1000000);
		TS_ASSERT_EQUALS(log.count(), 0u);
		TS_ASSERT(callback->isArmed());

		fixture.set().dispose(base);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 7);
	}

	void test_at_the_disposal_a_cancelled_callback_stays_quiet_and_one_that_is_not_of_the_interrupt_type_runs() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		Log log;
		Ping first(&log, 1);
		Ping second(&log, 2);
		QuickTimeModern::CallBack *cancelled = base->newCallBack(QuickTimeModern::kCallBackAtDispose | QuickTimeModern::kCallBackAtInterrupt);
		QuickTimeModern::CallBack *plain = base->newCallBack(QuickTimeModern::kCallBackAtDispose);
		cancelled->callMeWhen(logProc, &first, 0, 0, 0);
		cancelled->cancel();
		plain->callMeWhen(logProc, &second, 0, 0, 0);

		// The one that was cancelled stays quiet; the other one runs, though it is not of the
		// interrupt type
		fixture.set().dispose(base);
		TS_ASSERT_EQUALS(log.count(), 1u);
		TS_ASSERT_EQUALS(log.events[0], 2);
	}

	void test_the_callbacks_of_the_other_kinds_do_not_run_when_their_time_base_goes() {
		using namespace QuickTimeModernTimeBaseTest;
		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			Fixture fixture(versions[v]);
			QuickTimeModern::TimeBase *base = fixture.make();
			Log log;
			Ping ping(&log, 1);
			QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtRate | QuickTimeModern::kCallBackAtInterrupt);
			callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerRateChange, 0, 0);
			fixture.set().dispose(base);
			TS_ASSERT_EQUALS(log.count(), 0u);
		}
	}

	void test_the_status_of_a_slave_uses_the_unpinned_time_of_its_master_from_4_1_2_on() {
		using namespace QuickTimeModernTimeBaseTest;
		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		// The master stops at 100 ms and the clock goes on to 300 ms. The slave has no range of its
		// own: 3.0 adds up from the 100 ms where the master is held, the later releases from the
		// 300 ms that the master would be at
		static const int64 expected[3] = {100000, 300000, 300000};
		for (uint v = 0; v < 3; v++) {
			Fixture fixture(versions[v]);
			QuickTimeModern::TimeBase *master = fixture.make();
			QuickTimeModern::TimeBase *slave = fixture.make();
			master->setStopTime(QuickTimeModern::TimeRecord(100, 1000));
			master->setRate(0x10000);
			slave->setMasterTimeBase(master, nullptr);
			slave->setRate(0x10000);
			fixture.advance(300000);
			QuickTimeModern::TimeRecord unpinned;
			TS_ASSERT_EQUALS(slave->status(&unpinned), 0);
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[v]).c_str(), unpinned.value, expected[v]);
		}
	}

	void test_a_new_clock_for_a_time_base_tells_the_callbacks_in_3_0_and_the_observer_later() {
		using namespace QuickTimeModernTimeBaseTest;
		struct Observer : public QuickTimeModern::TimeBaseObserver {
			Observer() : count(0), last(nullptr) {}
			void masterChanged(QuickTimeModern::TimeBase &timeBase) override {
				count++;
				last = &timeBase;
			}

			int count;
			QuickTimeModern::TimeBase *last;
		};

		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			Fixture fixture(versions[v]);
			Observer observer;
			fixture.set().setObserver(&observer);
			QuickTimeModern::TimeBase *base = fixture.make();
			base->setRate(0x10000);
			Log log;
			Ping ping(&log, 1);
			QuickTimeModern::CallBack *callback = base->newCallBack(QuickTimeModern::kCallBackAtRate);
			callback->callMeWhen(logProc, &ping, QuickTimeModern::kTriggerRateChange, 0, 0);

			base->setMasterClock(fixture.newClock(), nullptr);
			fixture.set().poll();
			const bool is30 = versions[v] == QuickTime::kVersion3_0;
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[v]).c_str(), log.count(), is30 ? 1u : 0u);
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[v]).c_str(), observer.count, is30 ? 0 : 1);
			if (!is30)
				TS_ASSERT(observer.last == base);
		}
	}

	void test_the_observer_hears_of_a_new_master_time_base_in_4_1_2() {
		using namespace QuickTimeModernTimeBaseTest;
		struct Observer : public QuickTimeModern::TimeBaseObserver {
			Observer() : count(0) {}
			void masterChanged(QuickTimeModern::TimeBase &timeBase) override { count++; }

			int count;
		};

		Fixture fixture(QuickTime::kVersion4_12);
		Observer observer;
		fixture.set().setObserver(&observer);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		TS_ASSERT_EQUALS(observer.count, 1);

		// a master that is refused changes nothing
		slave->setMasterTimeBase(slave, nullptr);
		TS_ASSERT_EQUALS(observer.count, 1);
	}

	void test_the_shared_time_base_and_the_offset_time_bases_exist_from_5_0_2_on() {
		using namespace QuickTimeModernTimeBaseTest;
		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			Fixture fixture(versions[v]);
			QuickTimeModern::TimeBase *master = fixture.make();
			QuickTimeModern::TimeBase *offset = fixture.make();
			QuickTimeModern::TimeBase *shared = fixture.set().sharedTimeBase();
			const bool exists = versions[v] >= QuickTime::kVersion5_02;
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[v]).c_str(), shared != nullptr, exists);
			if (exists) {
				TS_ASSERT(fixture.set().sharedTimeBase() == shared);
				TS_ASSERT_EQUALS(shared->rate(), 0x10000);
			}

			const QuickTime::ComponentResult error = offset->setOffsetTimeBase(master, QuickTimeModern::TimeRecord(-64, 1000));
			TS_ASSERT_EQUALS(error, exists ? QuickTime::kNoErr : QuickTimeModern::kParamErr);
			TS_ASSERT(offset->offsetMaster() == (exists ? master : nullptr));
		}
	}

	void test_offset_time_bases_start_one_after_the_other_from_the_one_that_runs_furthest_ahead() {
		using namespace QuickTimeModernTimeBaseTest;
		// The offsets are -64 ms (that time base runs 64 ms ahead of its master) and +96 ms (96 ms
		// behind it). Starting the master at rate 1 starts the first one at once, the master 64 ms
		// later (the time that the first one is ahead) and the other one 96 ms after the master.
		// They are the numbers that the original QuickTime gives for these calls.
		Fixture fixture(QuickTime::kVersion5_02);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *ahead = fixture.make();
		QuickTimeModern::TimeBase *behind = fixture.make();
		TS_ASSERT_EQUALS(ahead->setOffsetTimeBase(master, QuickTimeModern::TimeRecord(-64, 1000)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(behind->setOffsetTimeBase(master, QuickTimeModern::TimeRecord(96, 1000)), QuickTime::kNoErr);

		master->setRate(0x10000);
		fixture.step(8000);
		TS_ASSERT_EQUALS(master->getTime64(0), 0);
		TS_ASSERT_EQUALS(ahead->getTime64(0), 8000);
		TS_ASSERT_EQUALS(behind->getTime64(0), 0);
		TS_ASSERT_EQUALS(ahead->rate(), 0x10000);
		TS_ASSERT_EQUALS(ahead->effectiveRate(), 0x10000);

		// The rate of the one that waits is the rate that it will have, but it does not run yet
		TS_ASSERT_EQUALS(behind->rate(), 0x10000);
		TS_ASSERT_EQUALS(behind->effectiveRate(), 0);
		TS_ASSERT(behind->hasDeferredRate());

		fixture.step(24000);
		TS_ASSERT_EQUALS(master->getTime64(0), 0);
		TS_ASSERT_EQUALS(ahead->getTime64(0), 32000);

		// 112 ms in, the master has run for 48 and the last one is still to start, 48 ms later
		fixture.step(80000);
		TS_ASSERT_EQUALS(master->getTime64(0), 48000);
		TS_ASSERT_EQUALS(ahead->getTime64(0), 112000);
		TS_ASSERT_EQUALS(behind->getTime64(0), 0);

		// Stopping the master stops them all at its time
		master->setRate(0);
		fixture.step(16000);
		TS_ASSERT_EQUALS(master->getTime64(0), 48000);
		TS_ASSERT_EQUALS(ahead->getTime64(0), 48000);
		TS_ASSERT_EQUALS(behind->getTime64(0), 48000);
		TS_ASSERT_EQUALS(ahead->rate(), 0);

		// Running backward the first one goes first again
		master->setRate(-0x10000);
		fixture.step(120000);
		TS_ASSERT_EQUALS(master->getTime64(0), -8000);
		TS_ASSERT_EQUALS(ahead->getTime64(0), -72000);
		TS_ASSERT_EQUALS(behind->getTime64(0), 48000);
		TS_ASSERT_EQUALS(behind->rate(), -0x10000);
		TS_ASSERT_EQUALS(behind->effectiveRate(), 0);
	}
};
