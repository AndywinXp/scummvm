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


#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/legacy_timemath_reference.h"
#include "video/quicktime/legacy/timebase.h"

// The time base of a movie: movie time, clock of the host, rate, active segment. The expected
// numbers are the answers of the functions of the original engines for the same state (run by a
// separate tool), or derived by hand where a comment says so; the reference file timemath_time.tsv
// in QUICKTIME_REFERENCE_DIR holds 489 more states, and the test that reads it passes at once
// without it.
class QuickTimeLegacyTimeBaseTestSuite : public CxxTest::TestSuite {
	// The state of the original that no sequence of calls leaves out of reach: a base time that the
	// active segment does not hold
	class TestBase : public QuickTimeLegacy::MovieTimeBase {
	public:
		explicit TestBase(const QuickTimeLegacy::FixMath &math) : MovieTimeBase(math) {}
		void setBaseTime(QuickTime::TimeValue time) { _baseTime = time; }
		void clearUnitsPerMillisecond() { _unitsPerMs = 0; }
	};

	struct State {
		int32 timeScale;
		int32 duration;
		int32 start;
		int32 end;
		int32 rate;
		int32 baseTime;
		uint32 baseClock;
	};

	enum Kind {
		kClip,
		kTimeAt,
		kClockOf,
		kClockDelta,
		kMovieDelta,
		kOutside
	};

	struct Query {
		uint state;
		int kind;
		int64 input;
		int64 expected;
	};

	QuickTime::Version _version;

	static void configure(TestBase &base, const State &state) {
		base.init(state.timeScale, state.duration, 0x10000);
		base.setActiveSegment(state.start, state.end, state.start == 0 && state.end == state.duration);
		base.setRate(state.rate);
		base.setBaseTime(state.baseTime);
		base.setBaseClock(state.baseClock);
	}

	void check(TestBase &base, const State &state, const Query &query) {
		switch (query.kind) {
		case kClip:
			TS_ASSERT_EQUALS(base.clip((int32)query.input), (int32)query.expected);
			break;
		case kTimeAt:
			TS_ASSERT_EQUALS(base.timeAt((uint32)query.input), (int32)query.expected);
			break;
		case kClockOf:
			TS_ASSERT_EQUALS(base.clockOf((int32)query.input), (uint32)query.expected);
			break;
		case kClockDelta:
			TS_ASSERT_EQUALS(base.clockDelta((int32)query.input), (int32)query.expected);
			break;
		case kMovieDelta:
			TS_ASSERT_EQUALS(base.movieDelta((int32)query.input), (int32)query.expected);
			break;
		default:
			// The original reads the clock for this one; with the factor 0 the time is the base
			// time whatever the clock is
			base.clearUnitsPerMillisecond();
			base.setBaseTime((int32)query.input);
			TS_ASSERT_EQUALS(base.isOutsideActiveSegment(state.baseClock), query.expected != 0);
			break;
		}
	}

public:
	QuickTimeLegacyTimeBaseTestSuite() : _version(QuickTime::kVersion2_12) {}

	void test_a_new_time_base_plays_the_whole_movie_at_rate_zero() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1800, 0x10000);

		TS_ASSERT_EQUALS(base.timeScale(), 600);
		TS_ASSERT_EQUALS(base.duration(), 1800);
		TS_ASSERT_EQUALS(base.preferredRate(), 0x10000);
		TS_ASSERT_EQUALS(base.rate(), 0);
		TS_ASSERT_EQUALS(base.activeStart(), 0);
		TS_ASSERT_EQUALS(base.activeEnd(), 1800);
		TS_ASSERT(base.entireMovieActive());
		TS_ASSERT_EQUALS(base.baseTime(), 0);
		TS_ASSERT_EQUALS(base.timeAt(123456), 0);
		TS_ASSERT_EQUALS(base.clockOf(900), 0u);
	}

	void test_the_factors_of_the_rates_of_a_movie_of_600_units() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);

		// timeScale * rate / 1000, rounded up, and 1000 * 2^32 / (timeScale * rate), the same: 600
		// units are 1000 ms at rate 1
		base.setRate(0x10000);
		TS_ASSERT_EQUALS(base.unitsPerMillisecond(), 39322);
		TS_ASSERT_EQUALS(base.millisecondsPerUnit(), 109227);
		base.setRate(0x20000);
		TS_ASSERT_EQUALS(base.unitsPerMillisecond(), 78644);
		TS_ASSERT_EQUALS(base.millisecondsPerUnit(), 54614);
		base.setRate(0x8000);
		TS_ASSERT_EQUALS(base.unitsPerMillisecond(), 19661);
		TS_ASSERT_EQUALS(base.millisecondsPerUnit(), 218454);
		base.setRate(-0x10000);
		TS_ASSERT_EQUALS(base.unitsPerMillisecond(), -39321);
		TS_ASSERT_EQUALS(base.millisecondsPerUnit(), -109226);
		base.setRate(0);
		TS_ASSERT_EQUALS(base.unitsPerMillisecond(), 0);
		TS_ASSERT_EQUALS(base.millisecondsPerUnit(), 0);
		TS_ASSERT_EQUALS(base.rate(), 0);
	}

	void test_the_movie_time_follows_the_clock_at_the_rate() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);

		base.setRate(0x10000);
		base.restart(0, 5000);
		TS_ASSERT_EQUALS(base.timeAt(5000), 0);
		TS_ASSERT_EQUALS(base.timeAt(5100), 60);
		TS_ASSERT_EQUALS(base.timeAt(6000), 600);
		TS_ASSERT_EQUALS(base.timeAt(7000), 1200);
		TS_ASSERT_EQUALS(base.timeAt(9000), 1200); // clipped to the end of the movie
		TS_ASSERT_EQUALS(base.timeAt(4000), 0);    // and to its start

		base.setRate(0x20000);
		base.restart(0, 5000);
		TS_ASSERT_EQUALS(base.timeAt(5500), 600);

		base.setRate(0x8000);
		base.restart(0, 5000);
		TS_ASSERT_EQUALS(base.timeAt(6000), 300);

		// a negative rate runs the time down from the base time; the movie units of a clock step
		// are cut toward zero
		base.setRate(-0x10000);
		base.restart(600, 5000);
		TS_ASSERT_EQUALS(base.timeAt(5000), 600);
		TS_ASSERT_EQUALS(base.timeAt(5500), 301);
		TS_ASSERT_EQUALS(base.timeAt(6000), 1);
		TS_ASSERT_EQUALS(base.timeAt(7000), 0);

		// at rate 0 the clock does not matter
		base.setRate(0);
		base.restart(450, 5000);
		TS_ASSERT_EQUALS(base.timeAt(9999999), 450);
	}

	void test_the_clock_of_a_movie_time_is_the_scheduling_time() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);

		base.setRate(0x10000);
		base.restart(0, 5000);
		TS_ASSERT_EQUALS(base.clockOf(0), 5000u);
		TS_ASSERT_EQUALS(base.clockOf(600), 6000u);
		TS_ASSERT_EQUALS(base.clockOf(1200), 7000u);
		TS_ASSERT_EQUALS(base.clockOf(-600), 4000u);  // not clipped
		TS_ASSERT_EQUALS(base.clockDelta(60), 100);
		TS_ASSERT_EQUALS(base.movieDelta(100), 60);

		base.setRate(0);
		TS_ASSERT_EQUALS(base.clockOf(600), 5000u);   // nothing moves
		TS_ASSERT_EQUALS(base.clockDelta(600), 0);
		TS_ASSERT_EQUALS(base.movieDelta(1000), 0);
	}

	void test_clip_follows_the_active_segment() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);

		// the whole movie: the end of the movie is its duration
		TS_ASSERT_EQUALS(base.clip(-5), 0);
		TS_ASSERT_EQUALS(base.clip(1199), 1199);
		TS_ASSERT_EQUALS(base.clip(1200), 1200);
		TS_ASSERT_EQUALS(base.clip(5000), 1200);

		// a segment inside the movie: its end is exclusive
		base.setActiveSegment(300, 600, false);
		TS_ASSERT(!base.entireMovieActive());
		TS_ASSERT_EQUALS(base.activeStart(), 300);
		TS_ASSERT_EQUALS(base.activeEnd(), 600);
		TS_ASSERT_EQUALS(base.clip(0), 300);
		TS_ASSERT_EQUALS(base.clip(300), 300);
		TS_ASSERT_EQUALS(base.clip(599), 599);
		TS_ASSERT_EQUALS(base.clip(600), 599);
		TS_ASSERT_EQUALS(base.clip(5000), 599);

		// an empty segment holds its start
		base.setActiveSegment(400, 400, false);
		TS_ASSERT_EQUALS(base.clip(0), 400);
		TS_ASSERT_EQUALS(base.clip(400), 400);
		TS_ASSERT_EQUALS(base.clip(900), 400);

		// a segment that reaches the end of the movie
		base.setActiveSegment(600, 1200, false);
		TS_ASSERT_EQUALS(base.clip(1199), 1199);
		TS_ASSERT_EQUALS(base.clip(1200), 1200);
		TS_ASSERT_EQUALS(base.clip(5000), 1200);
	}

	void test_done_is_the_end_of_the_segment_in_the_direction_of_the_rate() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);
		base.setRate(0x10000);

		// forwards in the whole movie: done at the duration, 2 seconds on
		base.restart(0, 1000);
		TS_ASSERT(!base.isOutsideActiveSegment(1000));
		TS_ASSERT(!base.isOutsideActiveSegment(2999));
		TS_ASSERT(base.isOutsideActiveSegment(3000));
		TS_ASSERT(base.isOutsideActiveSegment(9000));

		// forwards in a segment inside the movie: done at its last time
		base.setActiveSegment(300, 600, false);
		base.restart(300, 1000);
		TS_ASSERT(!base.isOutsideActiveSegment(1000));
		TS_ASSERT(!base.isOutsideActiveSegment(1498));
		TS_ASSERT(base.isOutsideActiveSegment(1499));

		// backwards: done at the start
		base.setRate(-0x10000);
		base.restart(599, 1000);
		TS_ASSERT(!base.isOutsideActiveSegment(1000));
		TS_ASSERT(!base.isOutsideActiveSegment(1498));
		TS_ASSERT(base.isOutsideActiveSegment(1499));
	}

	void test_restart_clips_and_freezing_keeps_the_clock() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);
		base.setActiveSegment(300, 600, false);

		base.restart(5000, 777);
		TS_ASSERT_EQUALS(base.baseTime(), 599);
		TS_ASSERT_EQUALS(base.baseClock(), 777u);
		base.restart(-5, 800);
		TS_ASSERT_EQUALS(base.baseTime(), 300);
		TS_ASSERT_EQUALS(base.baseClock(), 800u);

		base.freezeAt(450);
		TS_ASSERT_EQUALS(base.baseTime(), 450);
		TS_ASSERT_EQUALS(base.baseClock(), 800u);
		base.freezeAt(9000);
		TS_ASSERT_EQUALS(base.baseTime(), 599);
		base.setBaseClock(900);
		TS_ASSERT_EQUALS(base.baseClock(), 900u);
	}

	void test_the_correction_after_a_restart_gives_back_an_eighth_of_the_time_it_took() {
		// base + (now - base) / 8 would be wrong: the original keeps the clock behind `now` by an
		// eighth of the time the restarts took
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(1000, 1080), 1070u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(1000, 1000), 1000u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(1000, 1007), 1007u); // -7 / 8 cuts toward zero
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(1000, 1008), 1007u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::correctedBaseClock(0xFFFFFFF0u, 0x10u), 0xCu); // across the wrap of the clock
	}

	void test_the_next_update_is_wanted_within_half_a_second() {
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(0, 1000), 1000u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(1200, 1000), 1200u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(1500, 1000), 1500u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(1501, 1000), 1500u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(0xFFFFFFFFu, 1000), 1500u);
		// unsigned arithmetic, as in the original: near the wrap of the clock the limit wraps too
		TS_ASSERT_EQUALS(QuickTimeLegacy::MovieTimeBase::wantedClock(0x10, 0xFFFFFF00u), 0xF4u);
	}

	void test_the_alarm_of_a_boundary_is_one_millisecond_after_it() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);
		base.setRate(0x10000);
		base.restart(0, 1000);

		// 40 units are 66.67 ms: the clock of the boundary is cut to 1066
		TS_ASSERT_EQUALS(base.alarmAt(40, 1500), 1067u);
		TS_ASSERT_EQUALS(base.alarmAt(40, 1050), 1050u);
		TS_ASSERT_EQUALS(base.alarmAt(5000, 9999), 3001u); // the boundary is clipped to the movie first: 2 seconds on

		base.setActiveSegment(300, 600, false);
		TS_ASSERT_EQUALS(base.alarmAt(9, 9999), 1501u); // 300 units from the start of the movie, clipped to the segment
	}

	void test_the_segment_has_time_ahead_in_the_direction_of_the_rate() {
		QuickTimeLegacy::FixMath math(_version);
		QuickTimeLegacy::MovieTimeBase base(math);
		base.init(600, 1200, 0x10000);
		base.setActiveSegment(300, 600, false);

		base.setRate(0x10000);
		TS_ASSERT(base.hasSegmentAhead(599));
		TS_ASSERT(!base.hasSegmentAhead(600));
		base.setRate(-0x10000);
		TS_ASSERT(base.hasSegmentAhead(301));
		TS_ASSERT(!base.hasSegmentAhead(300));
	}

	void test_the_three_releases_share_the_time_arithmetic() {
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		QuickTimeLegacy::FixMath reference(QuickTime::kVersion2_12);
		QuickTimeLegacy::MovieTimeBase expected(reference);
		expected.init(30, 3000, 0x10000);
		expected.setRate(0x18000);
		expected.restart(100, 4000);

		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			QuickTimeLegacy::FixMath math(versions[v]);
			QuickTimeLegacy::MovieTimeBase base(math);
			base.init(30, 3000, 0x10000);
			base.setRate(0x18000);
			base.restart(100, 4000);
			TS_ASSERT_EQUALS(base.unitsPerMillisecond(), expected.unitsPerMillisecond());
			TS_ASSERT_EQUALS(base.millisecondsPerUnit(), expected.millisecondsPerUnit());

			for (uint32 clock = 3000; clock < 90000; clock += 997) {
				TS_ASSERT_EQUALS(base.timeAt(clock), expected.timeAt(clock));
				TS_ASSERT_EQUALS(base.isOutsideActiveSegment(clock), expected.isOutsideActiveSegment(clock));
			}
		}
	}

	void test_answers_of_the_original_for_states_of_a_movie() {
		static const State kStates[] = {
		{600, 1200, 0, 1200, 65536, 0, 1000u},
		{600, 1200, 0, 1200, 131072, 0, 123456789u},
		{600, 1200, 0, 1200, 32768, 0, 0u},
		{600, 1200, 0, 1200, 98304, 0, 4294967040u},
		{600, 1200, 0, 1200, 0, 0, 1000u},
		{600, 1200, 300, 600, 65536, 450, 123456789u},
		{600, 1200, 300, 600, -65536, 450, 123456789u},
		{600, 1200, 600, 1200, -65536, 900, 4294967040u},
		{600, 1200, 0, 600, 65536, 0, 1000u},
		{600, 1200, 0, 1200, 1, 0, 0u},
		{600, 1200, 0, 1200, 2147418112, 0, 123456789u},
		};

		static const Query kQueries[] = {
		{0, 0, -2147483648LL, 0},
		{0, 2, -2147483648LL, 715817960},
		{0, 0, 0, 0},
		{0, 2, 0, 1000},
		{0, 0, 1199, 1199},
		{0, 2, 1199, 2998},
		{0, 0, 2200, 1200},
		{0, 2, 2200, 4666},
		{0, 3, 0, 0},
		{0, 4, 0, 0},
		{0, 3, 17, 28},
		{0, 4, 17, 10},
		{0, 3, 123456, 205760},
		{0, 4, 123456, 74074},
		{0, 3, -2147483648LL, 715816960},
		{0, 4, -2147483648LL, -1288503296},
		{0, 3, 3600000, 6000018},
		{0, 4, 3600000, 2160021},
		{0, 1, 1000, 0},
		{0, 1, 1017, 10},
		{0, 1, 2001, 600},
		{0, 1, 999, 0},
		{0, 1, 2147484647LL, 1200},
		{0, 5, -2147483648LL, 0},
		{0, 5, 1, 0},
		{0, 5, 1201, 1},
		{1, 0, -2147483648LL, 0},
		{1, 2, -2147483648LL, 2628832533LL},
		{1, 0, 0, 0},
		{1, 2, 0, 123456789},
		{1, 0, 1199, 1199},
		{1, 2, 1199, 123457788},
		{1, 0, 2200, 1200},
		{1, 2, 2200, 123458622},
		{1, 3, 0, 0},
		{1, 4, 0, 0},
		{1, 3, 17, 14},
		{1, 4, 17, 20},
		{1, 3, 123456, 102881},
		{1, 4, 123456, 148148},
		{1, 3, -2147483648LL, -1789591552},
		{1, 4, -2147483648LL, 1717960704},
		{1, 3, 3600000, 3000036},
		{1, 4, 3600000, 4320043},
		{1, 1, 123456789, 0},
		{1, 1, 123456806, 20},
		{1, 1, 123457790, 1200},
		{1, 1, 123456788, 0},
		{1, 1, 2270940436LL, 0},
		{1, 5, -2147483648LL, 0},
		{1, 5, 1, 0},
		{1, 5, 1201, 1},
		{2, 0, -2147483648LL, 0},
		{2, 2, -2147483648LL, 1431633920},
		{2, 0, 0, 0},
		{2, 2, 0, 0},
		{2, 0, 1199, 1199},
		{2, 2, 1199, 3996},
		{2, 0, 2200, 1200},
		{2, 2, 2200, 7333},
		{2, 3, 0, 0},
		{2, 4, 0, 0},
		{2, 3, 17, 56},
		{2, 4, 17, 5},
		{2, 3, 123456, 411521},
		{2, 4, 123456, 37037},
		{2, 3, -2147483648LL, 1431633920},
		{2, 4, -2147483648LL, -644251648},
		{2, 3, 3600000, 12000036},
		{2, 4, 3600000, 1080010},
		{2, 1, 0, 0},
		{2, 1, 17, 5},
		{2, 1, 1001, 300},
		{2, 1, 4294967295LL, 0},
		{2, 1, 2147483647, 1200},
		{2, 5, -2147483648LL, 0},
		{2, 5, 1, 0},
		{2, 5, 1201, 1},
		{3, 0, -2147483648LL, 0},
		{3, 2, -2147483648LL, 1908866816},
		{3, 0, 0, 0},
		{3, 2, 0, 4294967040LL},
		{3, 0, 1199, 1199},
		{3, 2, 1199, 1076},
		{3, 0, 2200, 1200},
		{3, 2, 2200, 2188},
		{3, 3, 0, 0},
		{3, 4, 0, 0},
		{3, 3, 17, 18},
		{3, 4, 17, 15},
		{3, 3, 123456, 137173},
		{3, 4, 123456, 111111},
		{3, 3, -2147483648LL, 1908867072},
		{3, 4, -2147483648LL, -1932754944},
		{3, 3, 3600000, 4000012},
		{3, 4, 3600000, 3240032},
		{3, 1, 4294967040LL, 0},
		{3, 1, 4294967057LL, 15},
		{3, 1, 745, 900},
		{3, 1, 4294967039LL, 0},
		{3, 1, 2147483391, 1200},
		{3, 5, -2147483648LL, 0},
		{3, 5, 1, 0},
		{3, 5, 1201, 1},
		{4, 0, -2147483648LL, 0},
		{4, 2, -2147483648LL, 1000},
		{4, 0, 0, 0},
		{4, 2, 0, 1000},
		{4, 0, 1199, 1199},
		{4, 2, 1199, 1000},
		{4, 0, 2200, 1200},
		{4, 2, 2200, 1000},
		{4, 3, 0, 0},
		{4, 4, 0, 0},
		{4, 3, 17, 0},
		{4, 4, 17, 0},
		{4, 3, 123456, 0},
		{4, 4, 123456, 0},
		{4, 3, -2147483648LL, 0},
		{4, 4, -2147483648LL, 0},
		{4, 3, 3600000, 0},
		{4, 4, 3600000, 0},
		{4, 1, 1000, 0},
		{4, 1, 1017, 0},
		{4, 1, 2001, 0},
		{4, 1, 999, 0},
		{4, 1, 2147484647LL, 0},
		{4, 5, -2147483648LL, 0},
		{4, 5, 1, 0},
		{4, 5, 1201, 1},
		{5, 0, -2147483648LL, 300},
		{5, 2, -2147483648LL, 3702606374LL},
		{5, 0, 0, 300},
		{5, 2, 0, 123456039},
		{5, 0, 300, 300},
		{5, 2, 300, 123456539},
		{5, 0, 599, 599},
		{5, 2, 599, 123457037},
		{5, 0, 1199, 599},
		{5, 2, 1199, 123458037},
		{5, 0, 2200, 599},
		{5, 2, 2200, 123459705},
		{5, 0, 451, 451},
		{5, 2, 451, 123456790},
		{5, 3, 0, 0},
		{5, 4, 0, 0},
		{5, 3, 17, 28},
		{5, 4, 17, 10},
		{5, 3, 123456, 205760},
		{5, 4, 123456, 74074},
		{5, 3, -2147483648LL, 715816960},
		{5, 4, -2147483648LL, -1288503296},
		{5, 3, 3600000, 6000018},
		{5, 4, 3600000, 2160021},
		{5, 1, 123456789, 450},
		{5, 1, 123456806, 460},
		{5, 1, 123457790, 599},
		{5, 1, 123456788, 450},
		{5, 1, 2270940436LL, 599},
		{5, 5, -2147483648LL, 0},
		{5, 5, 1, 0},
		{5, 5, 450, 0},
		{5, 5, 1199, 1},
		{5, 5, 2147483647, 1},
		{6, 0, -2147483648LL, 300},
		{6, 2, -2147483648LL, 839307267},
		{6, 0, 0, 300},
		{6, 2, 0, 123457538},
		{6, 0, 300, 300},
		{6, 2, 300, 123457038},
		{6, 0, 599, 599},
		{6, 2, 599, 123456541},
		{6, 0, 1199, 599},
		{6, 2, 1199, 123455541},
		{6, 0, 2200, 599},
		{6, 2, 2200, 123453873},
		{6, 0, 451, 451},
		{6, 2, 451, 123456788},
		{6, 3, 0, 0},
		{6, 4, 0, 0},
		{6, 3, 17, -28},
		{6, 4, 17, -10},
		{6, 3, 123456, -205758},
		{6, 4, 123456, -74072},
		{6, 3, -2147483648LL, -715849728},
		{6, 4, -2147483648LL, 1288470528},
		{6, 3, 3600000, -5999963},
		{6, 4, 3600000, -2159967},
		{6, 1, 123456789, 450},
		{6, 1, 123456806, 440},
		{6, 1, 123457790, 300},
		{6, 1, 123456788, 450},
		{6, 1, 2270940436LL, 300},
		{6, 5, -2147483648LL, 1},
		{6, 5, 1, 1},
		{6, 5, 450, 0},
		{6, 5, 1199, 0},
		{6, 5, 2147483647, 0},
		{7, 0, -2147483648LL, 600},
		{7, 2, -2147483648LL, 715850972},
		{7, 0, 0, 600},
		{7, 2, 0, 1243},
		{7, 0, 600, 600},
		{7, 2, 600, 243},
		{7, 0, 1199, 1199},
		{7, 2, 1199, 4294966542LL},
		{7, 0, 2200, 1200},
		{7, 2, 2200, 4294964874LL},
		{7, 0, 901, 901},
		{7, 2, 901, 4294967039LL},
		{7, 3, 0, 0},
		{7, 4, 0, 0},
		{7, 3, 17, -28},
		{7, 4, 17, -10},
		{7, 3, 123456, -205758},
		{7, 4, 123456, -74072},
		{7, 3, -2147483648LL, -715849728},
		{7, 4, -2147483648LL, 1288470528},
		{7, 3, 3600000, -5999963},
		{7, 4, 3600000, -2159967},
		{7, 1, 4294967040LL, 900},
		{7, 1, 4294967057LL, 890},
		{7, 1, 745, 600},
		{7, 1, 4294967039LL, 900},
		{7, 1, 2147483391, 600},
		{7, 5, -2147483648LL, 1},
		{7, 5, 1, 1},
		{7, 5, 900, 0},
		{7, 5, 2200, 0},
		{8, 0, -2147483648LL, 0},
		{8, 2, -2147483648LL, 715817960},
		{8, 0, 0, 0},
		{8, 2, 0, 1000},
		{8, 0, 599, 599},
		{8, 2, 599, 1998},
		{8, 0, 1199, 599},
		{8, 2, 1199, 2998},
		{8, 0, 2200, 599},
		{8, 2, 2200, 4666},
		{8, 3, 0, 0},
		{8, 4, 0, 0},
		{8, 3, 17, 28},
		{8, 4, 17, 10},
		{8, 3, 123456, 205760},
		{8, 4, 123456, 74074},
		{8, 3, -2147483648LL, 715816960},
		{8, 4, -2147483648LL, -1288503296},
		{8, 3, 3600000, 6000018},
		{8, 4, 3600000, 2160021},
		{8, 1, 1000, 0},
		{8, 1, 1017, 10},
		{8, 1, 2001, 599},
		{8, 1, 999, 0},
		{8, 1, 2147484647LL, 599},
		{8, 5, -2147483648LL, 0},
		{8, 5, 1, 0},
		{8, 5, 601, 1},
		{8, 5, 2200, 1},
		{9, 0, -2147483648LL, 0},
		{9, 2, -2147483648LL, 4294934528LL},
		{9, 0, 0, 0},
		{9, 2, 0, 0},
		{9, 0, 1199, 1199},
		{9, 2, 1199, 0},
		{9, 0, 2200, 1200},
		{9, 2, 2200, 0},
		{9, 3, 0, 0},
		{9, 4, 0, 0},
		{9, 3, 17, 0},
		{9, 4, 17, 0},
		{9, 3, 123456, 1},
		{9, 4, 123456, 1},
		{9, 3, -2147483648LL, -32768},
		{9, 4, -2147483648LL, -32768},
		{9, 3, 3600000, 54},
		{9, 4, 3600000, 54},
		{9, 1, 0, 0},
		{9, 1, 17, 0},
		{9, 1, 1001, 0},
		{9, 1, 4294967295LL, 0},
		{9, 1, 2147483647, 1200},
		{9, 5, -2147483648LL, 0},
		{9, 5, 1, 0},
		{9, 5, 1201, 1},
		{10, 0, -2147483648LL, 0},
		{10, 2, -2147483648LL, 123424021},
		{10, 0, 0, 0},
		{10, 2, 0, 123456789},
		{10, 0, 1199, 1199},
		{10, 2, 1199, 123456789},
		{10, 0, 2200, 1200},
		{10, 2, 2200, 123456789},
		{10, 3, 0, 0},
		{10, 4, 0, 0},
		{10, 3, 17, 0},
		{10, 4, 17, 334223},
		{10, 3, 123456, 1},
		{10, 4, 123456, -1867797644},
		{10, 3, -2147483648LL, -32768},
		{10, 4, -2147483648LL, -429522944},
		{10, 3, 3600000, 54},
		{10, 4, 3600000, 2057243307},
		{10, 1, 123456789, 0},
		{10, 1, 123456806, 1200},
		{10, 1, 123457790, 1200},
		{10, 1, 123456788, 0},
		{10, 1, 2270940436LL, 1200},
		{10, 5, -2147483648LL, 0},
		{10, 5, 1, 0},
		{10, 5, 1201, 1},
		};

		QuickTimeLegacy::FixMath math(_version);
		for (uint i = 0; i < ARRAYSIZE(kQueries); i++) {
			TestBase base(math);
			configure(base, kStates[kQueries[i].state]);
			check(base, kStates[kQueries[i].state], kQueries[i]);
		}
	}

	void test_the_reference_file_of_the_time_base() {
		QuickTimeLegacyReference::System system;
		QuickTimeLegacyReference::Table table;
		if (!table.open("timemath_time.tsv"))
			return;

		QuickTimeLegacy::FixMath math(_version);
		TestBase base(math);
		State state;
		memset(&state, 0, sizeof(state));
		uint rows = 0;
		while (table.next()) {
			if (table.is(0, "cfg")) {
				state.timeScale = table.number32(1);
				state.duration = table.number32(2);
				state.start = table.number32(3);
				state.end = table.number32(4);
				state.rate = table.number32(5);
				state.baseTime = table.number32(6);
				state.baseClock = (uint32)table.number(7);
				configure(base, state);
				TS_ASSERT_EQUALS(base.unitsPerMillisecond(), table.number32(8));
				TS_ASSERT_EQUALS(base.millisecondsPerUnit(), table.number32(9));
				continue;
			}

			Query query;
			query.state = 0;
			query.kind = table.is(0, "clip") ? kClip : table.is(0, "rel") ? kTimeAt : table.is(0, "sched") ? kClockOf : table.is(0, "conv") ? kClockDelta
					: table.is(0, "scaled") ? kMovieDelta : kOutside;
			query.input = table.number(1);
			query.expected = table.number(2);
			TestBase scratch(math);
			configure(scratch, state);
			check(scratch, state, query);
			rows++;
		}

		TS_ASSERT(rows > 0);
	}
};
