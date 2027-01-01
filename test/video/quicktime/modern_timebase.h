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

#include "common/ptr.h"

#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/modern/timebase.h"

#include "test/video/quicktime/modern_timebase_support.h"

// The time bases of the modern engine, one fact at a time. The numbers are worked out by hand; the
// answers of the original QuickTime engine to the same calls are checked in
// modern_timebase_reference.h.
class QuickTimeModernTimeBaseTestSuite : public CxxTest::TestSuite {
public:
	// The time scales

	void test_a_time_converts_to_a_larger_scale_and_one_more_is_added_when_the_division_is_not_exact() {
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(1, 600, 1000), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(3, 600, 1000), 5);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(0, 600, 1000), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(100, 1, 1000000), 100000000);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(1000000000000LL, 1000000, 90000), 90000000000LL);
	}

	void test_a_time_converts_to_a_smaller_scale_cut_toward_zero() {
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(1, 1000, 600), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(5, 1000, 600), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(1666, 1000, 600), 999);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-5, 1000, 600), -3);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-1666, 1000, 600), -999);
	}

	void test_a_negative_time_gets_the_one_more_that_a_positive_one_gets() {
		// The remainder of the division decides whether the one is added, not the sign of the time:
		// -1 at 600 is -1.67 at 1000, cut to -1 and then one more
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-1, 600, 1000), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-2, 600, 1000), -2);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-3, 600, 1000), -5);
	}

	void test_the_same_scale_leaves_the_time_alone_and_a_scale_of_zero_gives_zero() {
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(123456789012LL, 600, 600), 123456789012LL);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(-123456789012LL, 44100, 44100), -123456789012LL);
		TS_ASSERT_EQUALS(QuickTimeModern::convertTimeScale(1000, 0, 600), 0);
	}

	void test_the_32_bit_answer_keeps_the_low_word_between_minus_and_plus_two_to_the_32_and_saturates_beyond() {
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0x7FFFFFFFLL), 0x7FFFFFFF);
		// 2^31 to 2^32 - 1 is taken as the 32 bit number with the same bits, which is negative
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0x80000000LL), (QuickTime::TimeValue)0x80000000u);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0xFFFFFFFFLL), -1);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(-1), -1);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(-0x80000000LL), (QuickTime::TimeValue)0x80000000u);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0x100000000LL), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(-0x100000000LL), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(-0x100000001LL), (QuickTime::TimeValue)0x80000000u);
		TS_ASSERT_EQUALS(QuickTimeModern::clampTime(0x7FFFFFFFFFFFFFFFLL), 0x7FFFFFFF);
	}

	void test_a_time_multiplied_by_a_rate_is_cut_toward_zero() {
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(1000, 0x18000), 1500);
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(1001, 0x8000), 500);
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(-1001, 0x8000), -500);
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(7, 0), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(100, 0x10000), 100);
		TS_ASSERT_EQUALS(QuickTimeModern::scaleByRate(100, -0x20000), -200);
	}

	void test_the_time_of_a_time_base_is_multiplied_by_a_rate_and_rounded_half_up() {
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(3, 0x8000), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(5, 0x8000), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(-3, 0x8000), -1);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(-5, 0x8000), -2);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(7, 0x10000), 7);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(7, 0), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(1000000, 0x18000), 1500000);
		TS_ASSERT_EQUALS(QuickTimeModern::mulDivTimeValue(1000000, -0x20000), -2000000);
	}

	void test_a_scaled_time_rounds_to_the_nearest_unless_both_operands_are_small() {
		// Small operands (a time below 0x8000 and a scale below 0x10000) are cut, the others
		// rounded, halves away from zero
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(100, 3, 2), 150);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(7, 1, 2), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(-7, 1, 2), -3);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(0x10001, 1, 2), 0x8001);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(-0x10001, 1, 2), -0x8001);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(0x10000, 3, 2), 0x18000);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(5, -1, 2), -2);
	}

	void test_a_scale_that_equals_the_divisor_leaves_the_time_alone_and_one_that_is_its_opposite_negates_it() {
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(123456, 5, 5), 123456);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(123456, 5, -5), -123456);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(123456, -5, 5), -123456);
		TS_ASSERT_EQUALS(QuickTimeModern::wideScale(7, 3, 0), (int64)0x7FFFFFFFFFFFFFFFLL);
	}

	// A time base and its clock

	void test_a_time_base_follows_its_clock_at_its_rate() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		TS_ASSERT_EQUALS(base->timeScale(), 1000000);
		TS_ASSERT_EQUALS(base->getTime64(0), 0);
		fixture.advance(500000);
		TS_ASSERT_EQUALS(base->getTime64(0), 0);
		base->setRate(0x10000);
		fixture.advance(250000);
		TS_ASSERT_EQUALS(base->getTime64(0), 250000);
		TS_ASSERT_EQUALS(base->getTime(600), 150);
	}

	void test_a_new_time_base_stands_still_at_zero_and_has_no_bounds() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		fixture.advance(1000000);
		TS_ASSERT_EQUALS(base->rate(), 0);
		TS_ASSERT_EQUALS(base->effectiveRate(), 0);
		TS_ASSERT_EQUALS(base->getTime64(0), 0);
		TS_ASSERT_EQUALS(base->flags(), 0);
		TS_ASSERT_EQUALS(base->status(), 0);
		TS_ASSERT(base->masterTimeBase() == nullptr);
		TS_ASSERT(base->clockSource() != nullptr);
		TS_ASSERT_EQUALS(base->callBackCount(), 0u);
		TS_ASSERT_EQUALS(base->getStartTime(0), (QuickTime::TimeValue)0x80000000u);
		TS_ASSERT_EQUALS(base->getStopTime(0), 0x7FFFFFFF);
	}

	void test_a_negative_rate_runs_the_time_backward() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(10, 1);
		base->setRate(-0x20000);
		fixture.advance(1500000);
		// 10 s minus twice the 1.5 s that passed
		TS_ASSERT_EQUALS(base->getTime64(0), 7000000);
		TS_ASSERT_EQUALS(base->getTime(1), 7);
	}

	void test_setting_the_time_moves_the_anchor_and_keeps_the_rate() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setRate(0x10000);
		fixture.advance(300000);
		base->setValue(500, 1000);
		TS_ASSERT_EQUALS(base->getTime64(0), 500000);
		fixture.advance(100000);
		TS_ASSERT_EQUALS(base->getTime64(0), 600000);
		base->setTime(QuickTimeModern::TimeRecord(3, 600));
		TS_ASSERT_EQUALS(base->getTime64(0), 5000);
		TS_ASSERT_EQUALS(base->rate(), 0x10000);
	}

	void test_the_time_comes_in_the_scale_that_is_asked_for_with_the_record_that_goes_with_it() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(1500, 1000);
		QuickTimeModern::TimeRecord record;
		TS_ASSERT_EQUALS(base->getTime(600, &record), 900);
		TS_ASSERT_EQUALS(record.value, 900);
		TS_ASSERT_EQUALS(record.scale, 600);
		TS_ASSERT(record.base == base);
		TS_ASSERT_EQUALS(base->getTime(0, &record), 1500000);
		TS_ASSERT_EQUALS(record.scale, 1000000);
		TS_ASSERT_EQUALS(base->getTime(1000), 1500);
	}

	void test_a_time_that_does_not_fit_in_32_bits_is_clamped_in_the_short_answer_only() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setTime(QuickTimeModern::TimeRecord(3000000000000LL, 1000000));
		TS_ASSERT_EQUALS(base->getTime64(0), 3000000000000LL);
		TS_ASSERT_EQUALS(base->getTime(0), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(base->getTime(1000000), 0x7FFFFFFF);
		TS_ASSERT_EQUALS(base->getTime(1), 3000000);
	}

	void test_a_time_that_is_set_in_another_scale_is_rounded_up_when_the_scale_grows() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		// 3 ticks of 600 a second are 5000 microseconds
		base->setValue(3, 600);
		TS_ASSERT_EQUALS(base->getTime64(0), 5000);
		// 1 tick is 1666.67: the scale grows, so the answer is rounded up
		base->setValue(1, 600);
		TS_ASSERT_EQUALS(base->getTime64(0), 1667);
	}

	// The bounds

	void test_the_time_is_held_at_the_start_and_the_stop_time_and_the_status_says_which() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setStopTime(QuickTimeModern::TimeRecord(500, 1000));
		base->setRate(0x10000);
		QuickTimeModern::TimeRecord unpinned;

		// The time was 0, before the start time: it was moved to it
		TS_ASSERT_EQUALS(base->getTime64(0), 100000);
		TS_ASSERT_EQUALS(base->status(), 0);

		// Set before the start time, it is held there while the time that the clock gives goes on
		// from where it was set
		base->setValue(50, 1000);
		fixture.advance(30000);
		TS_ASSERT_EQUALS(base->getTime64(0), 100000);
		TS_ASSERT_EQUALS(base->status(&unpinned), QuickTimeModern::kTimeBaseBeforeStartTime);
		TS_ASSERT_EQUALS(unpinned.value, 80000);
		TS_ASSERT_EQUALS(unpinned.scale, 1000000);

		fixture.advance(40000);
		TS_ASSERT_EQUALS(base->getTime64(0), 120000);
		TS_ASSERT_EQUALS(base->status(&unpinned), 0);
		TS_ASSERT_EQUALS(unpinned.value, 120000);

		fixture.advance(480000);
		TS_ASSERT_EQUALS(base->getTime64(0), 500000);
		TS_ASSERT_EQUALS(base->status(&unpinned), QuickTimeModern::kTimeBaseAfterStopTime);
		TS_ASSERT_EQUALS(unpinned.value, 600000);
	}

	void test_the_bounds_are_given_back_in_the_scale_that_is_asked_for() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setStopTime(QuickTimeModern::TimeRecord(2, 1));
		QuickTimeModern::TimeRecord record;
		TS_ASSERT_EQUALS(base->getStartTime(600, &record), 60);
		TS_ASSERT_EQUALS(record.value, 60);
		TS_ASSERT_EQUALS(record.scale, 600);
		TS_ASSERT_EQUALS(base->getStopTime(0, &record), 2000000);
		TS_ASSERT_EQUALS(base->getStopTime(1000), 2000);
	}

	void test_a_start_time_after_the_time_and_a_stop_time_before_it_move_the_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(250, 1000);
		base->setStartTime(QuickTimeModern::TimeRecord(300, 1000));
		TS_ASSERT_EQUALS(base->getTime64(0), 300000);
		base->setStartTime(QuickTimeModern::TimeRecord(0, 1000));
		base->setValue(250, 1000);
		base->setStopTime(QuickTimeModern::TimeRecord(200, 1000));
		TS_ASSERT_EQUALS(base->getTime64(0), 200000);
	}

	// Loops

	void test_a_looping_time_base_goes_from_the_stop_time_back_to_the_start_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setStopTime(QuickTimeModern::TimeRecord(400, 1000));
		base->setValue(100, 1000);
		base->setFlags(QuickTimeModern::kLoopTimeBase);
		base->setRate(0x10000);
		TS_ASSERT_EQUALS(base->flags(), QuickTimeModern::kLoopTimeBase);

		// The range lasts 300 ms: 450 ms after the start the time is 150 ms into the second round
		fixture.advance(450000);
		TS_ASSERT_EQUALS(base->getTime64(0), 250000);
		fixture.advance(200000);
		TS_ASSERT_EQUALS(base->getTime64(0), 150000);
		TS_ASSERT_EQUALS(base->rate(), 0x10000);
		TS_ASSERT_EQUALS(base->status(), 0);
	}

	void test_a_looping_time_base_that_runs_backward_goes_from_the_start_time_to_the_stop_time() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setStopTime(QuickTimeModern::TimeRecord(400, 1000));
		base->setValue(150, 1000);
		base->setFlags(QuickTimeModern::kLoopTimeBase);
		base->setRate(-0x10000);

		// 120 ms back from 150 ms is 30 ms, 70 ms below the start time, which is 70 ms below the
		// stop time of the round before
		fixture.advance(120000);
		TS_ASSERT_EQUALS(base->getTime64(0), 330000);
	}

	void test_a_palindrome_turns_around_at_the_ends_and_the_rate_changes_sign() {
		using namespace QuickTimeModern;
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		TimeBase *base = fixture.make();
		base->setStartTime(TimeRecord(100, 1000));
		base->setStopTime(TimeRecord(400, 1000));
		base->setValue(100, 1000);
		base->setFlags(kPalindromeLoopTimeBase);
		base->setRate(0x10000);

		// 450 ms up from 100 ms: 300 up to the stop time and 150 back
		fixture.advance(450000);
		TS_ASSERT_EQUALS(base->getTime64(0), 250000);
		TS_ASSERT_EQUALS(base->rate(), -0x10000);

		// 100 ms further back
		fixture.advance(100000);
		TS_ASSERT_EQUALS(base->getTime64(0), 150000);
		TS_ASSERT_EQUALS(base->rate(), -0x10000);

		// 100 ms more: 50 ms past the start time, which is 50 ms into the way up
		fixture.advance(100000);
		TS_ASSERT_EQUALS(base->getTime64(0), 150000);
		TS_ASSERT_EQUALS(base->rate(), 0x10000);
	}

	void test_a_loop_with_nothing_between_its_ends_stays_at_the_start() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setStartTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setStopTime(QuickTimeModern::TimeRecord(100, 1000));
		base->setFlags(QuickTimeModern::kLoopTimeBase);
		base->setRate(0x10000);
		fixture.advance(700000);
		TS_ASSERT_EQUALS(base->getTime64(0), 100000);
	}

	void test_a_palindrome_whose_time_is_at_its_stop_time_turns_without_running_away() {
		using namespace QuickTimeModern;
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		TimeBase *base = fixture.make();
		base->setStartTime(TimeRecord(100, 1000));
		base->setStopTime(TimeRecord(400, 1000));
		base->setFlags(kPalindromeLoopTimeBase);
		base->setRate(0x10000);

		// A time exactly at the stop time is turned back to the stop time, so every reading turns
		// it again, and a callback that looks at the time while the time base turns makes the turns
		// go inside one another. They end at a depth
		Log log;
		Ping ping(&log, 1, base);
		CallBack *callback = base->newCallBack(kCallBackAtExtremes);
		callback->callMeWhen(logProc, &ping, kTriggerAtStop, 0, 0);
		base->setValue(400, 1000);
		TS_ASSERT_EQUALS(base->getTime64(0), 400000);

		// 1 ms later the time base has turned and is on its way back, or is still at the stop time
		fixture.step(1000);
		const int64 later = base->getTime64(0);
		TS_ASSERT(later == 399000 || later == 400000);
	}

	void test_a_time_base_that_stands_still_answers_from_what_it_found_without_reading_its_master_again() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		master->setRate(0x10000);
		slave->setMasterTimeBase(master, nullptr);
		slave->setValue(500, 1000);

		// The first reading goes down to the clock, the later ones do not
		const uint before = fixture.manual()._reads;
		TS_ASSERT_EQUALS(slave->getTime64(0), 500000);
		const uint first = fixture.manual()._reads;
		TS_ASSERT(first > before);
		fixture.advance(100000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 500000);
		TS_ASSERT_EQUALS(slave->getTime(1000), 500);
		TS_ASSERT_EQUALS(fixture.manual()._reads, first);

		// A new rate clears the answer: the slave follows its master from the time it was at
		slave->setRate(0x10000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 500000);
		fixture.advance(50000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 550000);
	}

	void test_the_zero_of_a_time_base_that_keeps_it_does_not_move() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *base = fixture.make();
		base->setValue(50, 1000);
		base->setFlags(QuickTimeModern::kMaintainTimeBaseZero);
		base->setValue(900, 1000);
		TS_ASSERT_EQUALS(base->getTime64(0), 50000);
		base->setTime(QuickTimeModern::TimeRecord(900, 1000));
		TS_ASSERT_EQUALS(base->getTime64(0), 50000);
		base->setRate(0x10000);
		fixture.advance(8000);
		TS_ASSERT_EQUALS(base->getTime64(0), 58000);
		base->setFlags(0);
		base->setValue(900, 1000);
		TS_ASSERT_EQUALS(base->getTime64(0), 900000);
	}

	// Masters

	void test_a_time_base_follows_the_time_and_the_rate_of_its_master() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		TS_ASSERT(slave->masterTimeBase() == master);
		TS_ASSERT(slave->clockSource() == nullptr);
		master->setRate(0x20000);
		slave->setRate(0x8000);

		// 100 ms of the clock are 200 ms of the master and 100 ms of the slave
		fixture.advance(100000);
		TS_ASSERT_EQUALS(master->getTime64(0), 200000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 100000);
		TS_ASSERT_EQUALS(slave->rate(), 0x8000);
		TS_ASSERT_EQUALS(slave->effectiveRate(), 0x10000);
		TS_ASSERT_EQUALS(master->effectiveRate(), 0x20000);
	}

	void test_the_effective_rate_is_the_product_of_the_chain_and_the_rate_of_the_clock() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *a = fixture.make();
		QuickTimeModern::TimeBase *b = fixture.make();
		QuickTimeModern::TimeBase *c = fixture.make();
		b->setMasterTimeBase(a, nullptr);
		c->setMasterTimeBase(b, nullptr);
		a->setRate(0x20000);
		b->setRate(0x8000);
		c->setRate(0x30000);
		TS_ASSERT_EQUALS(c->effectiveRate(), 0x30000);
		TS_ASSERT_EQUALS(b->effectiveRate(), 0x10000);
		fixture.manual()._rate = 0x8000;
		TS_ASSERT_EQUALS(c->effectiveRate(), 0x18000);
		TS_ASSERT_EQUALS(a->effectiveRate(), 0x10000);
		c->setRate(-0x30000);
		TS_ASSERT_EQUALS(c->effectiveRate(), -0x18000);
	}

	void test_a_slave_keeps_its_time_when_it_gets_a_master() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		master->setRate(0x10000);
		slave->setRate(0x10000);
		fixture.advance(40000);
		master->setValue(900, 1000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 40000);
		slave->setMasterTimeBase(master, nullptr);
		TS_ASSERT_EQUALS(slave->getTime64(0), 40000);
		fixture.advance(10000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 50000);
		TS_ASSERT_EQUALS(master->getTime64(0), 910000);
	}

	void test_the_chain_of_masters_is_ten_time_bases_deep_and_a_deeper_one_is_refused() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *chain[12];
		for (int i = 0; i < 12; i++)
			chain[i] = fixture.make();

		for (int i = 1; i < 10; i++) {
			chain[i]->setMasterTimeBase(chain[i - 1], nullptr);
			TS_ASSERT(chain[i]->masterTimeBase() == chain[i - 1]);
		}

		// The tenth time base of the chain has nine masters; an eleventh would have ten
		chain[10]->setMasterTimeBase(chain[9], nullptr);
		TS_ASSERT(chain[10]->masterTimeBase() == nullptr);

		// A time base that follows the first one is only two deep
		chain[11]->setMasterTimeBase(chain[0], nullptr);
		TS_ASSERT(chain[11]->masterTimeBase() == chain[0]);
	}

	void test_a_time_base_can_not_follow_one_that_follows_it() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *a = fixture.make();
		QuickTimeModern::TimeBase *b = fixture.make();
		QuickTimeModern::TimeBase *c = fixture.make();
		b->setMasterTimeBase(a, nullptr);
		c->setMasterTimeBase(b, nullptr);
		a->setMasterTimeBase(c, nullptr);
		TS_ASSERT(a->masterTimeBase() == nullptr);
		a->setMasterTimeBase(a, nullptr);
		TS_ASSERT(a->masterTimeBase() == nullptr);
		TS_ASSERT(c->masterTimeBase() == b);
	}

	void test_a_time_base_that_loses_its_master_is_left_without_one() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		TS_ASSERT_EQUALS(fixture.set().count(), 2u);
		fixture.set().dispose(master);
		TS_ASSERT_EQUALS(fixture.set().count(), 1u);
		TS_ASSERT(slave->masterTimeBase() == nullptr);
	}

	void test_a_time_converts_from_the_time_base_it_is_relative_to() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		slave->setRate(0x10000);
		slave->setValue(500, 1000);

		// The slave is 500 ms ahead of its master: a time of the master is that much later for the
		// slave
		QuickTimeModern::TimeRecord moved(1000, 1000, master);
		slave->convertTime(moved);
		TS_ASSERT_EQUALS(moved.value, 1500000);
		TS_ASSERT_EQUALS(moved.scale, 1000000);

		// and the other way round
		QuickTimeModern::TimeRecord back(1500, 1000, slave);
		master->convertTime(back);
		TS_ASSERT_EQUALS(back.value, 1000000);

		// a time with no time base is relative to the one that converts it, and stays as it is
		QuickTimeModern::TimeRecord plain(250, 1000);
		slave->convertTime(plain);
		TS_ASSERT_EQUALS(plain.value, 250);
		TS_ASSERT_EQUALS(plain.scale, 1000);
		TS_ASSERT(plain.base == slave);
	}

	void test_the_time_set_in_terms_of_another_time_base_is_converted_first() {
		using namespace QuickTimeModernTimeBaseTest;
		Fixture fixture(QuickTime::kVersion4_12);
		QuickTimeModern::TimeBase *master = fixture.make();
		QuickTimeModern::TimeBase *slave = fixture.make();
		slave->setMasterTimeBase(master, nullptr);
		slave->setRate(0x10000);
		slave->setValue(500, 1000);
		master->setTime(QuickTimeModern::TimeRecord(2000, 1000, slave));
		TS_ASSERT_EQUALS(master->getTime64(0), 1500000);
		TS_ASSERT_EQUALS(slave->getTime64(0), 2000000);
	}
};
