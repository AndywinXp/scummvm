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

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The runtime of the modern engine: the movies that it opens, closes and tasks, and the errors that
// it keeps.

class QuickTimeModernRuntimeTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModern::ModernRuntime ModernRuntime;
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Tracks Tracks;
	typedef QuickTimeModernMovieTest::TaskHook TaskHook;
	typedef QuickTimeModernMovieTest::ManualClock ManualClock;
	typedef QuickTimeTestAtoms::Bytes Bytes;

	static QuickTimeTestAtoms::TrackSpec fakeTrack(uint32 id, uint32 duration) {
		return QuickTimeModernMovieTest::fakeTrack(id, duration);
	}


	class CountedStream : public Common::MemoryReadStream {
	public:
		CountedStream(const Bytes &bytes, int *deleted) : Common::MemoryReadStream(bytes.data(), bytes.size()), _deleted(deleted) {}
		~CountedStream() override { ++*_deleted; }

	private:
		int *_deleted;
	};

	class ClockHook : public TaskHook {
	public:
		ClockHook(Rig &rig, uint32 advance) : _rig(rig), _advance(advance) {}

		void onTask(uint32 trackId, uint32 flags) override {
			_readings.push_back(_rig.runtime().systemClock().microseconds());
			_order.push_back(trackId);
			_rig.clock.advance(_advance);
		}

		const Common::Array<int64> &readings() const { return _readings; }
		const Common::Array<uint32> &order() const { return _order; }
		void clear() {
			_readings.clear();
			_order.clear();
		}

	private:
		Rig &_rig;
		uint32 _advance;
		Common::Array<int64> _readings;
		Common::Array<uint32> _order;
	};

	struct ErrorLog {
		static void record(int32 error, void *refCon) { static_cast<Common::Array<int32> *>(refCon)->push_back(error); }
	};

	// Three movies of one track each, tracks 1, 2 and 3, active and prepared
	static void openThree(Rig &rig, ModernMovie *movies[3]) {
		for (uint32 i = 0; i < 3; i++) {
			Tracks tracks;
			tracks.push_back(fakeTrack(i + 1, 1200));
			movies[i] = rig.open(tracks, 1200);
			movies[i]->setActive(true);
			movies[i]->preroll(0, 0x10000);
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The creation

	void test_runtime_create_answers_a_modern_runtime_for_the_three_modern_releases() {
		const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int r = 0; r < 3; r++) {
			QuickTime::Options options;
			ManualClock clock;
			options.timeSource = &clock;
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(releases[r], options);

			TS_ASSERT(runtime != nullptr);
			TS_ASSERT_EQUALS(runtime->version(), releases[r]);

			// the media handlers of the modern engine are in its manager, and the manager is the
			// modern one
			TS_ASSERT(runtime->components().count(QuickTime::ComponentDescription(QuickTimeModern::kMediaHandlerComponentType, 0, 0)) > 0);
			delete runtime;
		}
	}

	void test_the_capabilities_of_the_runtime_are_those_of_the_release() {
		{
			Rig rig(QuickTime::kVersion3_0);
			TS_ASSERT_EQUALS(rig.runtime().capabilities().bits(), 0u);
		}
		{
			Rig rig(QuickTime::kVersion4_12);
			TS_ASSERT(rig.runtime().capabilities().has(QuickTimeModern::kCapAsyncVideoQueue));
			TS_ASSERT(rig.runtime().capabilities().has(QuickTimeModern::kCapSoundQueueV4));
			TS_ASSERT(!rig.runtime().capabilities().has(QuickTimeModern::kCapCubicVr));
		}
		{
			Rig rig(QuickTime::kVersion5_02);
			TS_ASSERT(rig.runtime().capabilities().has(QuickTimeModern::kCapAsyncVideoQueue));
			TS_ASSERT(rig.runtime().capabilities().has(QuickTimeModern::kCapCubicVr));
			TS_ASSERT(rig.runtime().capabilities().has(QuickTimeModern::kCapMpegMedia));
		}
	}

	void test_the_budget_of_a_task_is_the_option_or_else_the_one_of_the_release() {
		Rig plain;
		TS_ASSERT_EQUALS(plain.runtime().budgetMs(), 0u);

		Rig limited(QuickTime::kVersion3_0, false, 32, 25);
		TS_ASSERT_EQUALS(limited.runtime().budgetMs(), 25u);
	}

	// Opening and closing

	void test_a_null_stream_and_a_stream_that_is_no_movie_are_refused_with_the_error_of_the_toolbox() {
		Rig rig;
		TS_ASSERT(rig.runtime().openMovie(nullptr, DisposeAfterUse::NO) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidMovie);

		const Bytes small(4);
		int deleted = 0;
		TS_ASSERT(rig.runtime().openMovie(new CountedStream(small, &deleted), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidMovie);
		TS_ASSERT_EQUALS(deleted, 1);

		Bytes garbage;
		for (uint i = 0; i < 100; i++)
			garbage.push_back((byte)(i * 7));

		TS_ASSERT(rig.runtime().openMovie(new CountedStream(garbage, &deleted), DisposeAfterUse::YES) == nullptr);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kNoMovieFound);
		TS_ASSERT_EQUALS(deleted, 2);

		// a stream that the caller keeps is not deleted
		CountedStream kept(garbage, &deleted);
		TS_ASSERT(rig.runtime().openMovie(&kept, DisposeAfterUse::NO) == nullptr);
		TS_ASSERT_EQUALS(deleted, 2);
		kept.seek(0);
	}

	void test_the_stream_of_a_movie_goes_with_the_movie_when_it_was_given_for_disposal() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		const Bytes file = Rig::file(tracks, 1200);
		int deleted = 0;

		ModernMovie *movie = static_cast<ModernMovie *>(rig.runtime().openMovie(new CountedStream(file, &deleted), DisposeAfterUse::YES));
		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(rig.runtime().movieCount(), 1u);
		TS_ASSERT_EQUALS(deleted, 0);

		rig.runtime().closeMovie(movie);
		TS_ASSERT_EQUALS(deleted, 1);
		TS_ASSERT_EQUALS(rig.runtime().movieCount(), 0u);
	}

	void test_a_stream_that_the_caller_keeps_survives_the_movie() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		const Bytes file = Rig::file(tracks, 1200);
		int deleted = 0;
		CountedStream *stream = new CountedStream(file, &deleted);

		QuickTime::Movie *movie = rig.runtime().openMovie(stream, DisposeAfterUse::NO);
		TS_ASSERT(movie != nullptr);
		rig.runtime().closeMovie(movie);
		TS_ASSERT_EQUALS(deleted, 0);
		delete stream;
	}

	void test_closing_a_movie_closes_its_handlers_and_the_runtime_closes_what_is_left() {
		Rig rig;
		ModernMovie *first = rig.openOne();
		rig.openOne();
		TS_ASSERT_EQUALS(rig.env.created, 2u);
		TS_ASSERT_EQUALS(rig.env.destroyed, 0u);

		rig.runtime().closeMovie(first);
		TS_ASSERT_EQUALS(rig.env.destroyed, 1u);
		TS_ASSERT_EQUALS(rig.runtime().movieCount(), 1u);

		// a movie that this runtime does not hold is left alone
		rig.runtime().closeMovie(first);
		TS_ASSERT_EQUALS(rig.runtime().movieCount(), 1u);
	}

	void test_the_runtime_deletes_the_movies_that_are_open_when_it_goes() {
		const uint before = QuickTimeModernMovieTest::destroyedHandlers();
		{
			Rig rig;
			rig.openOne();
			rig.openOne();
			rig.openOne();
			TS_ASSERT_EQUALS(rig.env.created, 3u);
		}

		TS_ASSERT_EQUALS(QuickTimeModernMovieTest::destroyedHandlers() - before, 3u);
	}

	// The errors

	void test_the_first_error_is_kept_until_it_is_read_and_the_sticky_one_until_it_is_cleared() {
		Rig rig;
		rig.runtime().setError(QuickTimeModern::kInvalidTime);
		rig.runtime().setError(QuickTimeModern::kInvalidDuration);

		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidTime);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), 0);

		// the sticky error is the first one since the last clear, whatever was read
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), QuickTimeModern::kInvalidTime);
		rig.runtime().clearMoviesStickyError();
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), 0);

		rig.runtime().setError(QuickTimeModern::kInvalidRect);
		rig.runtime().setError(0);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), QuickTimeModern::kInvalidRect);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidRect);
	}

	void test_the_error_procedure_hears_of_every_error() {
		Rig rig;
		Common::Array<int32> heard;
		rig.runtime().setErrorProc(ErrorLog::record, &heard);

		rig.runtime().setError(QuickTimeModern::kInvalidTime);
		rig.runtime().setError(0);
		rig.runtime().setError(QuickTimeModern::kInvalidDuration);

		TS_ASSERT_EQUALS(heard.size(), 2u);
		TS_ASSERT_EQUALS(heard[0], QuickTimeModern::kInvalidTime);
		TS_ASSERT_EQUALS(heard[1], QuickTimeModern::kInvalidDuration);

		rig.runtime().setErrorProc(nullptr, nullptr);
		rig.runtime().setError(QuickTimeModern::kInvalidRect);
		TS_ASSERT_EQUALS(heard.size(), 2u);
	}

	// MoviesTask

	void test_a_task_visits_the_movies_that_are_active_in_the_order_in_which_they_were_opened() {
		Rig rig;
		ModernMovie *movies[3];
		openThree(rig, movies);
		movies[1]->setActive(false);
		ClockHook hook(rig, 0);
		rig.env.hook = &hook;

		// the first call starts at the second movie, which is not active
		rig.runtime().task();
		TS_ASSERT_EQUALS(hook.order().size(), 1u);
		TS_ASSERT_EQUALS(hook.order()[0], 3u);

		hook.clear();
		rig.runtime().task();

		TS_ASSERT_EQUALS(hook.order().size(), 2u);
		TS_ASSERT_EQUALS(hook.order()[0], 1u);
		TS_ASSERT_EQUALS(hook.order()[1], 3u);
	}

	void test_a_task_runs_every_movie_of_a_pass_at_the_one_instant_of_the_clock() {
		Rig rig;
		ModernMovie *movies[3];
		openThree(rig, movies);
		ClockHook hook(rig, 10);
		rig.env.hook = &hook;

		// the first call starts at the second movie
		rig.runtime().task();
		TS_ASSERT_EQUALS(hook.order().size(), 2u);
		hook.clear();

		// the clock of the host moves by 10 ms in every task: the system clock of the movies does
		// not
		rig.runtime().task();
		TS_ASSERT_EQUALS(hook.readings().size(), 3u);
		TS_ASSERT_EQUALS(hook.readings()[0], hook.readings()[1]);
		TS_ASSERT_EQUALS(hook.readings()[1], hook.readings()[2]);

		// and the next pass sees the new instant
		hook.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(hook.readings()[0], hook.readings()[2]);
	}

	void test_with_late_frames_allowed_every_reading_is_live() {
		Rig rig(QuickTime::kVersion3_0, true);
		ModernMovie *movies[3];
		openThree(rig, movies);
		ClockHook hook(rig, 10);
		rig.env.hook = &hook;

		rig.runtime().task();
		hook.clear();
		rig.runtime().task();

		TS_ASSERT_EQUALS(hook.readings().size(), 3u);
		TS_ASSERT_EQUALS(hook.readings()[1] - hook.readings()[0], 10000);
		TS_ASSERT_EQUALS(hook.readings()[2] - hook.readings()[1], 10000);
	}

	void test_a_task_with_a_budget_stops_after_the_movie_that_passed_the_deadline_and_goes_on_with_the_next_one() {
		Rig rig(QuickTime::kVersion3_0, false, 32, 15);
		ModernMovie *movies[3];
		openThree(rig, movies);
		ClockHook hook(rig, 20);
		rig.env.hook = &hook;

		// each movie takes 20 ms and the budget is 15: a call stops after one movie, and the next
		// one starts one past it, so that the movie that follows the one that passed the deadline
		// is left out; the first call starts at the second movie
		const uint32 expected[] = {2, 0, 1, 3, 1};
		for (int pass = 0; pass < 5; pass++) {
			hook.clear();
			rig.runtime().task();
			TS_ASSERT_EQUALS(hook.order().size(), expected[pass] ? 1u : 0u);
			if (expected[pass] && !hook.order().empty())
				TS_ASSERT_EQUALS(hook.order()[0], expected[pass]);
		}
	}

	void test_a_budget_that_is_never_passed_runs_every_movie_in_every_call() {
		Rig rig(QuickTime::kVersion3_0, false, 32, 1000);
		ModernMovie *movies[3];
		openThree(rig, movies);
		ClockHook hook(rig, 1);
		rig.env.hook = &hook;

		rig.runtime().task();
		hook.clear();
		rig.runtime().task();
		rig.runtime().task();
		TS_ASSERT_EQUALS(hook.order().size(), 6u);
	}

	void test_a_movie_that_is_closed_while_the_cursor_waits_for_it_does_not_break_the_next_task() {
		Rig rig(QuickTime::kVersion3_0, false, 32, 15);
		ModernMovie *movies[3];
		openThree(rig, movies);
		ClockHook hook(rig, 20);
		rig.env.hook = &hook;

		rig.runtime().task();   // movie 2: the first call starts there
		rig.runtime().closeMovie(movies[0]);
		hook.clear();
		rig.runtime().task();

		TS_ASSERT_EQUALS(hook.order().size(), 1u);
		TS_ASSERT_EQUALS(hook.order()[0], 2u);
	}

	void test_the_task_of_one_movie_tasks_only_that_movie_and_only_when_it_is_active() {
		Rig rig;
		ModernMovie *movies[3];
		openThree(rig, movies);
		movies[2]->setActive(false);
		ClockHook hook(rig, 0);
		rig.env.hook = &hook;

		rig.runtime().taskMovie(movies[1]);
		rig.runtime().taskMovie(movies[2]);

		TS_ASSERT_EQUALS(hook.order().size(), 1u);
		TS_ASSERT_EQUALS(hook.order()[0], 2u);
	}
};
