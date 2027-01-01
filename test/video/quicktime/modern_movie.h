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
#include "video/quicktime/common/matrix.h"

// The movie of the modern engine against handlers that write down the calls they get. The expected
// sequences are the ones in which the original QuickTime engine calls the handlers when a movie is
// loaded, started, stopped, prepared, set to a new time or rate, tasked, or has its alternates
// chosen. They were worked out by hand from what the original does, not read off the code under
// test.

class QuickTimeModernMovieTestSuite : public CxxTest::TestSuite {
	typedef QuickTime::Fixed Fixed;
	typedef QuickTime::TimeValue TimeValue;
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModern::ModernTrack ModernTrack;
	typedef QuickTimeModern::TrackEvaluation TrackEvaluation;
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Tracks Tracks;
	typedef QuickTimeModernMovieTest::CallLog CallLog;
	typedef QuickTimeModernMovieTest::TaskHook TaskHook;
	typedef QuickTimeTestAtoms::TrackSpec TrackSpec;
	typedef QuickTimeTestAtoms::EditSpec EditSpec;
	typedef QuickTimeTestAtoms::RunSpec RunSpec;

	static TrackSpec fakeTrack(uint32 id, uint32 duration, int layer = 0, uint32 width = 64, uint32 height = 48) {
		return QuickTimeModernMovieTest::fakeTrack(id, duration, layer, width, height);
	}


	// What a handler of the track says when its movie starts: the scales, the durations, the
	// effective rate, the volume, the size and where the display matrix puts the origin
	static Common::String initLine(uint32 id, const char *rest) {
		return Common::String::format("t%u.init(%s)", id, rest);
	}

	// A hook that lets a handler start a task of the movie that it is in
	class NestedTask : public TaskHook {
	public:
		NestedTask(ModernMovie &movie, uint depth) : _movie(movie), _depth(depth), _calls(0) {}

		void onTask(uint32 trackId, uint32 flags) override {
			_calls++;
			if (_depth > 0) {
				_depth--;
				_movie.taskMovie(0);
			}
		}

		uint calls() const { return _calls; }

	private:
		ModernMovie &_movie;
		uint _depth;
		uint _calls;
	};

	// A hook that puts the tracks in another order while the first track is tasked
	class ReorderTracks : public TaskHook {
	public:
		ReorderTracks(ModernMovie &movie) : _movie(movie), _done(false) {}

		void onTask(uint32 trackId, uint32 flags) override {
			if (_done)
				return;

			_done = true;
			_movie.trackAt(2)->setMatrixDirty(false);
			_movie.trackAt(0)->setLayer(10);
		}

	private:
		ModernMovie &_movie;
		bool _done;
	};

	// The names of the tasks, in the order in which the movie called them
	static Common::String taskOrder(const CallLog &log) {
		Common::String order;
		for (uint i = 0; i < log.size(); i++) {
			if (log.line(i).contains(".task(")) {
				const Common::String name(log.line(i).c_str(), log.line(i).find('.'));
				order += (order.empty() ? "" : " ") + name;
			}
		}

		return order;
	}

	static Tracks layers(const int *layerOfTrack, uint count, uint32 duration = 1200) {
		Tracks tracks;
		for (uint i = 0; i < count; i++)
			tracks.push_back(fakeTrack(i + 1, duration, layerOfTrack[i]));

		return tracks;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The loader

	void test_a_movie_starts_inactive_at_rate_0_and_time_0_and_its_handlers_are_told_what_it_is_like() {
		Rig rig;
		ModernMovie *movie = rig.openOne();

		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(movie->trackCount(), 1u);
		TS_ASSERT_EQUALS(movie->timeScale(), 600);
		TS_ASSERT_EQUALS(movie->duration(), 1200);
		TS_ASSERT(!movie->isActive());
		TS_ASSERT_EQUALS(movie->rate(), 0);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 64, 48));

		// the sound volume of the movie (full in QuickTime 3.0, whatever the header says) times the
		// one of the track over 255, the size as a fixed number, the segment of the whole movie
		TS_ASSERT_EQUALS(rig.env.log.text(), initLine(1, "600/600 1200/1200/1200 rate=0 volume=256 64x48 at 0,0") + ", t1.setActiveSegment(0, 1200)");
	}

	void test_a_movie_starts_at_the_current_time_of_its_header() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));

		// the header of the builder has 66 as its current time
		ModernMovie *movie = rig.openFile(QuickTimeTestAtoms::join(QuickTimeTestAtoms::atom("mdat", QuickTimeTestAtoms::Writer().zeros(64).data()),
			QuickTimeTestAtoms::moov(600, 1200, tracks)));
		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 66);
		TS_ASSERT_EQUALS(movie->posterTime(), 33);
	}

	void test_the_duration_of_a_movie_is_the_longest_of_its_tracks() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 900));
		tracks.push_back(fakeTrack(2, 1500));

		// the header says 1000: the tracks decide
		ModernMovie *movie = rig.open(tracks, 1000);
		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(movie->duration(), 1500);
		TS_ASSERT_EQUALS(movie->trackById(2)->duration(), 1500);
	}

	void test_a_track_whose_handler_cannot_start_stays_disabled_and_is_never_called_again() {
		Rig rig;
		rig.env.knobs[2].initResult = QuickTimeModern::kInvalidSampleDescription;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		tracks.push_back(fakeTrack(2, 1200));
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(movie->trackCount(), 2u);
		TS_ASSERT(movie->trackAt(0)->enabled());
		TS_ASSERT(!movie->trackAt(1)->enabled());
		TS_ASSERT(!movie->trackAt(1)->usable());
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kInvalidSampleDescription);

		rig.env.log.clear();
		movie->start();
		movie->setCurrentTime(100);
		movie->stop();
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2."), 0u);

		movie->trackAt(1)->setEnabled(true);
		TS_ASSERT(!movie->trackAt(1)->enabled());
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kCantEnableTrack);
	}

	// SetMovieRate, StartMovie, StopMovie, PrerollMovie, SetMovieTime

	void test_start_activates_prepares_at_the_preferred_rate_and_then_sets_the_rate() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		movie->start();

		// the preroll is the one of StartMovie: the rate is not prepared a second time
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActive(1), t1.display(1, 0), t1.preroll(0, 65536), t1.setRate(65536)");
		TS_ASSERT(movie->isActive());
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
	}

	void test_start_of_an_inactive_movie_stops_after_the_activation_at_an_error_that_nobody_read() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.runtime().setError(QuickTimeModern::kCantEnableTrack);
		rig.env.log.clear();

		movie->start();

		// the movie is active, but it was not prepared and the rate was not set
		TS_ASSERT(movie->isActive());
		TS_ASSERT_EQUALS(movie->rate(), 0);
		TS_ASSERT_EQUALS(rig.env.log.text().find("preroll"), Common::String::npos);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kCantEnableTrack);

		// an active movie starts whatever was left unread
		rig.runtime().setError(QuickTimeModern::kCantEnableTrack);
		movie->start();
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
	}

	void test_start_uses_the_preferred_rate_of_the_header() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		ModernMovie *movie = rig.open(tracks, 1200, 0x20000);
		rig.env.log.clear();

		movie->start();

		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActive(1), t1.display(1, 0), t1.preroll(0, 131072), t1.setRate(131072)");
		TS_ASSERT_EQUALS(movie->rate(), 0x20000);
	}

	void test_a_rate_that_was_not_prepared_prepares_the_handlers_first() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		rig.env.log.clear();

		movie->setRate(0x20000);

		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.display(1, 0), t1.preroll(0, 131072), t1.setRate(131072)");
	}

	void test_a_rate_that_was_prepared_is_not_prepared_again_and_the_preparation_is_used_once() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		rig.env.log.clear();

		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(65536)");

		// stopped and started again: what was prepared is gone
		rig.env.log.clear();
		movie->setRate(0);
		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(0), t1.preroll(0, 65536), t1.setRate(65536)");
	}

	void test_the_integer_1_as_the_rate_of_a_preroll_prepares_the_preferred_rate() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		rig.env.log.clear();

		movie->preroll(0, 1);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.display(1, 0), t1.preroll(0, 65536)");

		rig.env.log.clear();
		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(65536)");
	}

	void test_a_rate_that_the_movie_has_already_changes_nothing() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->start();
		rig.env.log.clear();

		movie->setRate(0x10000);
		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);

		movie->setRate(0);
		movie->setRate(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(0)");
	}

	void test_stop_only_sets_the_rate_and_the_movie_stays_active() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->start();
		rig.env.log.clear();

		movie->stop();

		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(0)");
		TS_ASSERT(movie->isActive());
		TS_ASSERT_EQUALS(movie->rate(), 0);
	}

	void test_the_handlers_hear_of_the_new_time_and_a_preparation_goes_stale_when_the_movie_moved_since() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		rig.env.log.clear();

		movie->setCurrentTime(300);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.timeJumped()");
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);

		// SetMovieTime compares the time before the call with the prepared one: the first move
		// keeps the preparation, the second one finds the movie away from where it was prepared
		rig.env.log.clear();
		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(65536)");

		movie->setRate(0);
		movie->preroll(300, 0x10000);
		movie->setCurrentTime(100);
		movie->setCurrentTime(200);
		rig.env.log.clear();
		movie->setRate(0x10000);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.preroll(200, 65536), t1.setRate(65536)");
	}

	void test_only_the_enabled_tracks_hear_of_the_rate_and_the_time() {
		Rig rig;
		const int layerOf[] = {0, 0};
		ModernMovie *movie = rig.open(layers(layerOf, 2), 1200);
		movie->setActive(true);
		movie->trackAt(1)->setEnabled(false);
		rig.env.log.clear();

		movie->setCurrentTime(50);
		movie->setRate(0x10000);

		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.setRate"), 0u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.preroll"), 0u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.timeJumped"), 0u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.setRate"), 1u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.timeJumped"), 1u);
	}

	void test_switching_a_track_off_tells_every_handler_that_the_references_changed_at_the_next_task() {
		Rig rig;
		const int layerOf[] = {0, 0};
		ModernMovie *movie = rig.open(layers(layerOf, 2), 1200);
		movie->setActive(true);
		movie->taskMovie(0);
		rig.env.log.clear();

		movie->trackAt(1)->setEnabled(false);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.references"), 0u);

		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.references"), 1u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.references"), 1u);

		// no edit list changed, and the handlers are told once
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.edited"), 0u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.edited"), 0u);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.references"), 1u);
	}

	// The tasks

	void test_the_tracks_are_tasked_from_the_highest_layer_to_the_lowest_and_in_file_order_inside_a_layer() {
		Rig rig;
		const int layerOf[] = {0, 5, 3, 5};
		ModernMovie *movie = rig.open(layers(layerOf, 4), 1200);
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		rig.env.log.clear();

		movie->taskMovie(0);
		TS_ASSERT_EQUALS(taskOrder(rig.env.log), "t2 t4 t3 t1");

		// a layer that changes puts the track in another place
		movie->trackAt(0)->setLayer(10);
		rig.env.log.clear();
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(taskOrder(rig.env.log), "t1 t2 t4 t3");
	}

	void test_the_tracks_that_an_action_put_before_the_head_of_the_chain_are_not_tasked_in_the_same_pass() {
		const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int r = 0; r < 3; r++) {
			Rig rig(releases[r]);
			const int layerOf[] = {0, 5, 3};
			ModernMovie *movie = rig.open(layers(layerOf, 3), 1200);
			movie->setActive(true);
			movie->preroll(0, 0x10000);
			movie->trackAt(2)->setMatrixDirty(true);
			ReorderTracks hook(*movie);
			rig.env.hook = &hook;
			rig.env.log.clear();

			// The track of the third layer is the head of the chain and moves by itself. While it is tasked the first track goes
			// to the front, and the pass goes on from the head that it started with: to the end of the chain
			movie->taskMovie(0);
			TS_ASSERT_EQUALS(taskOrder(rig.env.log), "t3 t3");

			// The next pass starts from the new head
			rig.env.log.clear();
			movie->taskMovie(0);
			TS_ASSERT_EQUALS(taskOrder(rig.env.log), "t1 t2 t3");
		}
	}

	void test_a_track_that_moves_by_itself_is_tasked_before_the_others() {
		Rig rig;
		const int layerOf[] = {0, 5, 3};
		ModernMovie *movie = rig.open(layers(layerOf, 3), 1200);
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->trackAt(2)->setMatrixDirty(true);
		rig.env.log.clear();

		movie->taskMovie(0);

		// it is first in the list, so the task of the early pass and the one of the pass of the
		// list are its
		const Common::String order = taskOrder(rig.env.log);
		TS_ASSERT(order.hasPrefix("t3 "));
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t3.task("), 2u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t2.task("), 1u);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.task("), 1u);
	}

	void test_an_inactive_movie_is_not_tasked() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		TS_ASSERT(!movie->taskMovie(0));
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);
	}

	void test_a_task_tells_the_handlers_the_time_of_the_movie_and_when_it_is_at_the_end_of_its_segment() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		rig.env.log.clear();

		movie->setCurrentTime(600);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(8, 600)");

		// the end of the movie sets the flag 0x10
		rig.env.log.clear();
		movie->setCurrentTime(1200);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(16, 1200)");

		// the end of the active segment too
		movie->setActiveSegment(0, 600);
		movie->setCurrentTime(600);
		rig.env.log.clear();
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(16, 600)");
		movie->setCurrentTime(300);
		rig.env.log.clear();
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(0, 300)");
	}

	void test_the_flags_of_the_caller_reach_the_handlers_and_a_drawing_complete_proc_adds_a_flag() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->setCurrentTime(100);
		movie->taskMovie(0);
		rig.env.log.clear();

		movie->taskMovie(QuickTimeModern::kMovieTaskSkipActions);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(512, 100)");

		struct Counter {
			static void done(ModernMovie &, void *refCon) { ++*static_cast<uint *>(refCon); }
		};

		uint called = 0;
		movie->setDrawingCompleteProc(Counter::done, &called, 0);
		rig.env.log.clear();
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(64, 100)");

		// nothing was drawn and nobody asked for the call
		TS_ASSERT_EQUALS(called, 0u);

		rig.env.knobs[1].taskResult = QuickTimeModern::kResultDrew;
		TS_ASSERT(movie->taskMovie(0));
		TS_ASSERT_EQUALS(called, 1u);
	}

	void test_the_task_answers_what_the_handlers_answered() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);

		rig.env.knobs[1].taskResult = QuickTimeModern::kResultDrew;
		TS_ASSERT_EQUALS(movie->runTask(0), (uint32)QuickTimeModern::kResultDrew);
		TS_ASSERT(movie->taskMovie(0));

		rig.env.knobs[1].taskResult = QuickTimeModern::kResultDue;
		TS_ASSERT_EQUALS(movie->runTask(0), (uint32)QuickTimeModern::kResultDue);
		TS_ASSERT(!movie->taskMovie(0));
	}

	void test_a_task_that_is_asked_for_in_a_task_does_nothing_from_4_1_2_and_runs_in_3_0() {
		const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int r = 0; r < 3; r++) {
			Rig rig(releases[r]);
			ModernMovie *movie = rig.openOne();
			movie->setActive(true);
			movie->preroll(0, 0x10000);
			NestedTask hook(*movie, 1);
			rig.env.hook = &hook;
			rig.env.log.clear();

			movie->taskMovie(0);

			TS_ASSERT_EQUALS(hook.calls(), releases[r] == QuickTime::kVersion3_0 ? 2u : 1u);
		}
	}

	// UpdateMovie and the picture of a movie that stands

	void test_the_picture_of_a_movie_that_stands_is_settled_with_a_preroll_the_tasks_that_are_due_and_an_update() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		const Graphics::Surface *surface = movie->render();

		TS_ASSERT(surface != nullptr);
		// the first task after an evaluation hands every handler its clip
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActive(1), t1.display(1, 0), t1.preroll(0, 65536), t1.display(0, 1), t1.task(8, 0)");

		// nothing changed since: nothing is done
		rig.env.log.clear();
		movie->render();
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);

		// a new time is settled again; the update that ended the last settling asks the tracks to
		// draw once more
		movie->setCurrentTime(100);
		rig.env.log.clear();
		movie->render();
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.preroll(100, 65536), t1.task(8, 100)");
	}

	void test_a_frame_that_is_due_is_asked_for_until_nothing_is_due_and_never_more_than_256_times() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.knobs[1].duePasses = 3;
		rig.env.log.clear();

		movie->render();
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.task("), 4u);

		rig.env.knobs[1].duePasses = 100000;
		movie->setCurrentTime(100);
		rig.env.log.clear();
		movie->render();
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.task("), (uint)ModernMovie::settleLimit());
		TS_ASSERT_EQUALS(ModernMovie::settleLimit(), 256u);
	}

	void test_a_movie_that_plays_is_not_settled_by_render() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->start();
		rig.env.log.clear();

		movie->render();
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);
	}

	// The box

	void test_the_box_is_the_union_of_the_tracks_through_the_matrix_and_set_box_rewrites_the_matrix() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		ModernMovie *movie = rig.open(tracks, 1200);

		movie->setBox(Common::Rect(10, 20, 138, 116));

		TS_ASSERT_EQUALS(movie->box(), Common::Rect(10, 20, 138, 116));
		TS_ASSERT_EQUALS(movie->matrix().m[0][0], 0x20000);
		TS_ASSERT_EQUALS(movie->matrix().m[1][1], 0x20000);
		TS_ASSERT_EQUALS(movie->matrix().m[2][0], 10 << 16);
		TS_ASSERT_EQUALS(movie->matrix().m[2][1], 20 << 16);
		TS_ASSERT_EQUALS(movie->naturalBounds(), Common::Rect(0, 0, 64, 48));

		// a second box is made from the natural size, not from the matrix of the first
		movie->setBox(Common::Rect(0, 0, 32, 24));
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 32, 24));
		TS_ASSERT_EQUALS(movie->matrix().m[0][0], 0x8000);
		TS_ASSERT_EQUALS(movie->matrix().m[2][0], 0);
	}

	void test_the_box_is_not_scaled_while_an_error_that_nobody_read_is_waiting() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		ModernMovie *movie = rig.open(tracks, 1200);

		rig.runtime().setError(QuickTimeModern::kCantEnableTrack);
		movie->setBox(Common::Rect(10, 20, 138, 116));
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 64, 48));
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kCantEnableTrack);

		movie->setBox(Common::Rect(10, 20, 138, 116));
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(10, 20, 138, 116));
	}

	void test_the_handler_is_told_when_the_matrix_of_its_track_changed() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->taskMovie(0);
		rig.env.log.clear();

		movie->setBox(Common::Rect(0, 0, 128, 96));
		movie->taskMovie(0);

		TS_ASSERT(rig.env.log.countPrefix("t1.display(1, 1)") == 1u);
		TS_ASSERT_EQUALS(taskOrder(rig.env.log), "t1");
	}

	void test_the_box_of_a_movie_without_pictures_is_the_point_where_its_matrix_puts_the_origin() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 0, 0));
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT(movie->box().isEmpty());
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 0, 0));
	}

	// Volume

	void test_the_effective_volume_of_a_track_is_the_movie_volume_times_the_track_volume_over_255() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		ModernTrack *track = movie->trackAt(0);
		rig.env.log.clear();

		movie->setVolume(128);
		TS_ASSERT_EQUALS(track->effectiveVolume(), 128 * 256 / 255);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setVolume(128)");

		// nothing at all when one of them is not above 0
		rig.env.log.clear();
		movie->setVolume(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setVolume(0)");
		movie->setVolume(-5);
		TS_ASSERT_EQUALS(track->effectiveVolume(), 0);
		movie->setVolume(256);
		TS_ASSERT_EQUALS(track->effectiveVolume(), 257);

		rig.env.log.clear();
		track->setVolume(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setVolume(0)");
		TS_ASSERT_EQUALS(track->effectiveVolume(), 0);

		// a track that has the volume it had says nothing
		rig.env.log.clear();
		track->setVolume(0);
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);
	}

	// Active segment and hints

	void test_the_active_segment_is_the_range_of_the_time_base_and_the_handlers_are_told() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		movie->setActiveSegment(200, 400);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActiveSegment(200, 600)");

		QuickTime::TimeValue start, end;
		movie->activeSegment(start, end);
		TS_ASSERT_EQUALS(start, 200);
		TS_ASSERT_EQUALS(end, 600);
		TS_ASSERT_EQUALS(movie->timeBase().getStartTime(600), 200);
		TS_ASSERT_EQUALS(movie->timeBase().getStopTime(600), 600);

		// a start of -1 is the whole movie
		rig.env.log.clear();
		movie->setActiveSegment(-1, 0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActiveSegment(0, 1200)");
		movie->activeSegment(start, end);
		TS_ASSERT_EQUALS(start, -1);
		TS_ASSERT_EQUALS(end, 1200);
	}

	void test_the_play_hints_are_kept_and_handed_to_every_handler() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		movie->setPlayHints(0x82, 0xFF);
		movie->setPlayHints(0, 0x80);

		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setPlayHints(130, 255), t1.setPlayHints(0, 128)");
		TS_ASSERT_EQUALS(movie->playHints(), 0x02u);
	}

	void test_looping_sets_the_loop_hints_of_the_standard_controller() {
		Rig rig;
		ModernMovie *movie = rig.openOne();
		rig.env.log.clear();

		movie->setLoop(QuickTime::kLoopNormal);
		movie->setLoop(QuickTime::kLoopPalindrome);
		movie->setLoop(QuickTime::kLoopNone);

		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setPlayHints(2, 514), t1.setPlayHints(514, 514), t1.setPlayHints(0, 514)");
		TS_ASSERT_EQUALS(movie->playHints(), 0u);
	}
	// The evaluation of a track against its edits: the first track has an empty edit of 100, media
	// for 200, an empty edit of 50 and media for 100 more (the movie lasts 450). The expected
	// boundaries were walked by hand through the edits in the direction of play.

	static Tracks editedTrack() {
		TrackSpec t = fakeTrack(1, 450);
		t.mediaDuration = 300;
		t.times.clear();
		t.times.push_back(RunSpec(1, 300));
		t.hasEdits = true;
		t.edits.push_back(EditSpec(100, -1));
		t.edits.push_back(EditSpec(200, 0));
		t.edits.push_back(EditSpec(50, -1));
		t.edits.push_back(EditSpec(100, 200));

		Tracks tracks;
		tracks.push_back(t);
		return tracks;
	}

	struct Probe {
		TimeValue next;       // what the evaluation leaves in the movie
		TimeValue ownNext;    // the time at which the track wants to be looked at
		bool active;
		bool opaque;
		bool nonOpaqueSeen;
	};

	static Probe probe(ModernTrack *track, TimeValue time, Fixed rate) {
		TrackEvaluation ev;
		ev.rate = rate;
		ev.movieTime = time;
		ev.activeEnd = 450;
		track->evaluate(ev);

		Probe result;
		result.next = ev.nextTaskTime;
		result.ownNext = track->nextTaskTime();
		result.active = track->isActive();
		result.opaque = track->isOpaque();
		result.nonOpaqueSeen = ev.hasNonOpaqueTrack;
		return result;
	}

	void test_a_track_looks_again_where_an_edit_of_the_other_kind_starts_in_the_direction_of_play() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);
		ModernTrack *track = movie->trackAt(0);
		TS_ASSERT_EQUALS(track->duration(), 450);

		// forward: in the first empty edit, in the first media edit, in the second empty edit
		Probe p = probe(track, 0, 0x10000);
		TS_ASSERT_EQUALS(p.next, 100);
		TS_ASSERT_EQUALS(p.ownNext, 100);
		TS_ASSERT(!p.active);

		p = probe(track, 150, 0x10000);
		TS_ASSERT_EQUALS(p.next, 300);
		TS_ASSERT_EQUALS(p.ownNext, 300);
		TS_ASSERT(p.active);

		p = probe(track, 320, 0x10000);
		TS_ASSERT_EQUALS(p.next, 350);
		TS_ASSERT(!p.active);

		// in the last edit nothing changes before the end of the movie: the track looks again at
		// the end
		p = probe(track, 400, 0x10000);
		TS_ASSERT_EQUALS(p.next, -1);
		TS_ASSERT_EQUALS(p.ownNext, 450);
		TS_ASSERT(p.active);

		// backwards the boundary is the start of the run of edits of the same kind
		p = probe(track, 400, -0x10000);
		TS_ASSERT_EQUALS(p.next, 350);
		p = probe(track, 150, -0x10000);
		TS_ASSERT_EQUALS(p.next, 100);
		p = probe(track, 50, -0x10000);
		TS_ASSERT_EQUALS(p.next, -1);
		TS_ASSERT_EQUALS(p.ownNext, -1);
	}

	void test_the_time_that_the_handler_asks_for_and_the_edit_boundary_give_the_earlier_one() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);
		ModernTrack *track = movie->trackAt(0);

		rig.env.knobs[1].nextTask = 220;
		Probe p = probe(track, 150, 0x10000);
		TS_ASSERT_EQUALS(p.next, 220);
		TS_ASSERT_EQUALS(p.ownNext, 220);

		// a time after the boundary is not taken
		rig.env.knobs[1].nextTask = 330;
		p = probe(track, 150, 0x10000);
		TS_ASSERT_EQUALS(p.next, 300);

		// backwards the later one is the nearer
		rig.env.knobs[1].nextTask = 120;
		p = probe(track, 150, -0x10000);
		TS_ASSERT_EQUALS(p.next, 120);
	}

	void test_a_track_whose_pictures_hide_nothing_is_seen_only_where_it_shows_media() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);
		ModernTrack *track = movie->trackAt(0);
		rig.env.knobs[1].opaque = false;

		Probe p = probe(track, 150, 0x10000);
		TS_ASSERT(!p.opaque);
		TS_ASSERT(p.nonOpaqueSeen);

		// in an empty edit the handler is not asked: the track hides nothing and shows nothing
		p = probe(track, 20, 0x10000);
		TS_ASSERT(p.opaque);
		TS_ASSERT(!p.nonOpaqueSeen);
	}

	void test_a_track_that_is_off_or_without_size_or_without_the_usage_is_left_alone() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);
		ModernTrack *track = movie->trackAt(0);

		track->setEnabled(false);
		Probe p = probe(track, 150, 0x10000);
		TS_ASSERT_EQUALS(p.next, -1);
		TS_ASSERT(p.opaque);
		TS_ASSERT(!p.active);

		track->setEnabled(true);
		TrackEvaluation preview;
		preview.movieTime = 150;
		preview.activeEnd = 450;
		preview.usageMask = QuickTimeModern::kUsageInPreview;
		track->evaluate(preview);
		TS_ASSERT_EQUALS(preview.nextTaskTime, -1);
		TS_ASSERT(!track->isActive());
	}

	// The picture: what each track shows, the area that hide-nothing tracks make and what is
	// uncovered

	void test_a_track_in_front_hides_what_is_behind_it_and_the_box_is_the_union_of_the_tracks() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		tracks.push_back(fakeTrack(2, 1200, 5, 128, 96));
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 128, 96));
		TS_ASSERT_EQUALS(movie->trackById(1)->visibleRegion().bounds(), Common::Rect(0, 0, 64, 48));

		// the one behind is seen where the one in front is not
		const QuickTime::Region &behind = movie->trackById(2)->visibleRegion();
		TS_ASSERT_EQUALS(behind.bounds(), Common::Rect(0, 0, 128, 96));
		TS_ASSERT(!behind.contains(10, 10));
		TS_ASSERT(behind.contains(100, 10));
		TS_ASSERT(behind.contains(10, 60));
		TS_ASSERT_EQUALS(movie->visibleRegion().bounds(), Common::Rect(0, 0, 128, 96));
		TS_ASSERT(!movie->hasCompositeArea());
		TS_ASSERT(!movie->trackById(1)->needsComposite());
		TS_ASSERT(!movie->trackById(2)->needsComposite());
	}

	void test_a_track_that_has_ended_is_not_seen_any_more_but_the_box_stays() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		tracks.push_back(fakeTrack(2, 600, 5, 128, 96));
		ModernMovie *movie = rig.open(tracks, 1200);
		movie->setActive(true);
		TS_ASSERT_EQUALS(movie->trackById(2)->visibleRegion().bounds(), Common::Rect(0, 0, 128, 96));

		// its time to be looked at again is its end, and the evaluation at that time shows nothing
		// of it
		movie->preroll(0, 0x10000);
		movie->setCurrentTime(700);
		movie->taskMovie(0);

		TS_ASSERT(movie->trackById(2)->visibleRegion().isEmpty());
		TS_ASSERT_EQUALS(movie->visibleRegion().bounds(), Common::Rect(0, 0, 64, 48));
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 128, 96));
	}

	void test_what_a_track_that_ended_showed_and_no_other_track_shows_is_uncovered() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		tracks.push_back(fakeTrack(2, 600, 5, 128, 96));
		ModernMovie *movie = rig.open(tracks, 1200);
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->taskMovie(0);
		TS_ASSERT(movie->uncoveredRegion().isEmpty());

		movie->setCurrentTime(700);
		movie->taskMovie(0);

		// the L that the track behind showed around the one in front
		const QuickTime::Region &uncovered = movie->uncoveredRegion();
		TS_ASSERT_EQUALS(uncovered.bounds(), Common::Rect(0, 0, 128, 96));
		TS_ASSERT(!uncovered.contains(10, 10));
		TS_ASSERT(uncovered.contains(100, 10));
		TS_ASSERT(uncovered.contains(10, 60));

		movie->taskMovie(0);
		TS_ASSERT(movie->uncoveredRegion().isEmpty());
	}

	void test_a_track_that_hides_nothing_puts_the_tracks_that_it_covers_in_the_composite() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200, 0, 64, 48));
		tracks.push_back(fakeTrack(2, 1200, 5, 64, 48));
		rig.env.knobs[1].opaque = false;
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT(movie->hasCompositeArea());
		TS_ASSERT_EQUALS(movie->compositeRegion().bounds(), Common::Rect(0, 0, 64, 48));
		TS_ASSERT(movie->trackById(1)->needsComposite());
		TS_ASSERT(movie->trackById(2)->needsComposite());

		// all of them are drawn again when the area is: the flags are the one of the composite and
		// the one that forces
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		rig.env.log.clear();
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.only("t2.task"), "t2.task(72, 0)");
		TS_ASSERT_EQUALS(rig.env.log.only("t1.task"), "t1.task(72, 0)");

		// a track that hides nothing and meets none of the others leaves them out of the composite
		QuickTime::Matrix apart = movie->trackById(1)->matrix();
		QuickTime::matrixTranslate(apart, 200 << 16, 0);
		movie->trackById(1)->setMatrix(apart);

		TS_ASSERT_EQUALS(movie->box(), Common::Rect(0, 0, 264, 48));
		TS_ASSERT(movie->trackById(1)->needsComposite());
		TS_ASSERT(!movie->trackById(2)->needsComposite());
		TS_ASSERT_EQUALS(movie->compositeRegion().bounds(), Common::Rect(200, 0, 264, 48));
	}

	// The alternates of a group: language, then depth, one plays

	static Tracks alternates(uint32 languageA, uint32 qualityA, uint32 languageB, uint32 qualityB) {
		Tracks tracks;
		TrackSpec a = fakeTrack(1, 1200);
		a.alternateGroup = 1;
		a.language = languageA;
		a.quality = qualityA;
		TrackSpec b = fakeTrack(2, 1200);
		b.alternateGroup = 1;
		b.language = languageB;
		b.quality = qualityB;
		TrackSpec c = fakeTrack(3, 1200);
		tracks.push_back(a);
		tracks.push_back(b);
		tracks.push_back(c);
		return tracks;
	}

	void test_of_a_group_the_track_in_the_language_of_the_movie_plays_and_the_others_do_not() {
		Rig rig;
		ModernMovie *movie = rig.open(alternates(0, 0, 1, 0), 1200);

		TS_ASSERT(movie->trackById(1)->enabled());
		TS_ASSERT(!movie->trackById(2)->enabled());
		TS_ASSERT(movie->trackById(3)->enabled());

		movie->setLanguage(1);
		TS_ASSERT(!movie->trackById(1)->enabled());
		TS_ASSERT(movie->trackById(2)->enabled());
		TS_ASSERT(movie->trackById(3)->enabled());
		TS_ASSERT_EQUALS(movie->language(), 1);

		// a language that no track has leaves the group as it was
		movie->setLanguage(7);
		TS_ASSERT(movie->trackById(2)->enabled());
	}

	void test_of_two_tracks_in_one_language_the_deepest_depth_that_the_display_has_wins() {
		{
			Rig rig(QuickTime::kVersion3_0, false, 32);
			ModernMovie *movie = rig.open(alternates(0, 0x08, 0, 0x20), 1200);
			TS_ASSERT(!movie->trackById(1)->enabled());
			TS_ASSERT(movie->trackById(2)->enabled());
		}
		{
			Rig rig(QuickTime::kVersion3_0, false, 8);
			ModernMovie *movie = rig.open(alternates(0, 0x08, 0, 0x20), 1200);
			TS_ASSERT(movie->trackById(1)->enabled());
			TS_ASSERT(!movie->trackById(2)->enabled());
		}
		{
			// none fits: the last one that names a depth
			Rig rig(QuickTime::kVersion3_0, false, 4);
			ModernMovie *movie = rig.open(alternates(0, 0x08, 0, 0x20), 1200);
			TS_ASSERT(!movie->trackById(1)->enabled());
			TS_ASSERT(movie->trackById(2)->enabled());
		}
		{
			// no depths named: the original selects nothing and the group stays as the headers made
			// it
			Rig rig;
			ModernMovie *movie = rig.open(alternates(0, 0, 0, 0), 1200);
			TS_ASSERT(movie->trackById(1)->enabled());
			TS_ASSERT(movie->trackById(2)->enabled());
		}
	}

	// The clock of the movie

	void test_a_handler_that_offers_the_sound_clock_gives_it_to_the_time_base() {
		Rig rig;
		const QuickTime::OSType clockType = MKTAG('c', 'l', 'o', 'k');
		const QuickTime::ComponentID sound = rig.runtime().components().findNext(0, QuickTime::ComponentDescription(clockType, MKTAG('s', 'o', 'u', 'n'), 0));
		const QuickTime::ComponentID system = rig.runtime().components().findNext(0, QuickTime::ComponentDescription(clockType, MKTAG('m', 'i', 'c', 'r'), 0));
		TS_ASSERT(sound != 0);
		TS_ASSERT(system != 0);

		ModernMovie *plain = rig.openOne();
		TS_ASSERT(plain->timeBase().clockSource() != nullptr);
		TS_ASSERT_EQUALS(QuickTime::Component::componentOf(plain->timeBase().clockSource()->instance()), system);

		rig.env.clockOffer = sound;
		ModernMovie *withSound = rig.openOne();
		TS_ASSERT_EQUALS(QuickTime::Component::componentOf(withSound->timeBase().clockSource()->instance()), sound);
	}

	// The end of the movie: the time base is past its stop time, and the loop of the controller
	// acts when it is

	void test_a_movie_is_done_when_the_time_base_is_past_its_end_in_the_direction_of_play() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->start();
		TS_ASSERT(!movie->isDone());

		rig.clock.advance(1500);
		rig.runtime().task();
		TS_ASSERT(!movie->isDone());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 900);

		rig.clock.advance(1500);
		rig.runtime().task();
		TS_ASSERT(movie->isDone());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);

		// backwards it is done before the start
		movie->setRate(-0x10000);
		TS_ASSERT(!movie->isDone());
		rig.clock.advance(3000);
		rig.runtime().task();
		TS_ASSERT(movie->isDone());
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
	}

	void test_a_loop_goes_back_to_the_start_at_the_end_and_keeps_its_rate() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->setLoop(QuickTime::kLoopNormal);
		movie->start();

		rig.clock.advance(1500);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 900);

		rig.clock.advance(1000);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT(!movie->isDone());

		// and again, many times
		rig.clock.advance(2500);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
	}

	void test_a_loop_that_plays_backwards_starts_again_at_the_end() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->setCurrentTime(600);
		movie->setLoop(QuickTime::kLoopNormal);
		movie->setRate(-0x10000);

		rig.clock.advance(1500);
		rig.runtime().task();

		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);
		TS_ASSERT_EQUALS(movie->rate(), -0x10000);
	}

	void test_a_palindrome_turns_around_at_both_ends() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->setLoop(QuickTime::kLoopPalindrome);
		movie->start();

		rig.clock.advance(2500);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->rate(), -0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);

		// half a second is 300 units back from the end
		rig.clock.advance(500);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->rate(), -0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 900);

		rig.clock.advance(1600);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->rate(), 0x10000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
	}

	void test_a_movie_without_a_loop_stays_at_its_end_and_a_stopped_movie_is_not_wrapped() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->setLoop(QuickTime::kLoopNormal);
		movie->setCurrentTime(1200);
		rig.clock.advance(1000);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);

		// the loop is taken away: the movie that plays stays where it ran out
		movie->setLoop(QuickTime::kLoopNone);
		movie->setCurrentTime(0);
		movie->start();
		rig.clock.advance(3000);
		rig.runtime().task();
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1200);
		TS_ASSERT(movie->isDone());
	}

	// What the rate callback of the movie does when the rate changes by itself

	void test_the_direction_turning_makes_the_tracks_look_at_their_edits_again() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->setCurrentTime(150);
		movie->taskMovie(0);

		rig.env.nextTaskCalls = 0;
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.nextTaskCalls, 0u);

		// the tracks are evaluated again only when something says that they have to be
		movie->setRate(-0x10000);
		movie->taskMovie(0);
		TS_ASSERT(rig.env.nextTaskCalls > 0u);
	}
	// The interesting times: where the frames of a track start, in the movie, through its edits

	void test_the_next_interesting_time_is_the_nearest_frame_in_the_direction_of_the_rate() {
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		ModernMovie *movie = rig.openOne(1200);
		TimeValue length = 0;

		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, 0x10000, &length), 100);
		TS_ASSERT_EQUALS(length, 100);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 150, 0x10000, nullptr), 200);

		// going backward, the frame that is on show is not an answer: the one before it is
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 150, -0x10000, nullptr), 0);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 350, -0x10000, nullptr), 200);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeEdgeOK, 150, -0x10000, nullptr), 100);

		// a frame that starts at the time counts only when the edge is allowed
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 100, 0x10000, nullptr), 200);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeEdgeOK, 100, 0x10000, nullptr), 100);

		// nothing after the last frame
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 1150, 0x10000, nullptr), -1);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, -0x10000, nullptr), -1);
	}

	void test_the_interesting_times_follow_the_edits_of_the_track() {
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		ModernMovie *movie = rig.open(editedTrack(), 450);

		// the media is shown from 100 to 300 (frames at 100 and 200) and again from 350 (the frame
		// at media 200)
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, 0x10000, nullptr), 100);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 100, 0x10000, nullptr), 200);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 200, 0x10000, nullptr), 350);
	}

	void test_the_edges_of_the_edits_are_interesting_times_too() {
		Rig rig;
		ModernMovie *movie = rig.open(editedTrack(), 450);

		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeTrackEdit, 0, 0x10000, nullptr), 100);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeTrackEdit, 120, 0x10000, nullptr), 300);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeTrackEdit, 400, -0x10000, nullptr), 350);
	}

	void test_a_step_goes_from_frame_to_frame_and_stops_at_the_last_one() {
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		ModernMovie *movie = rig.openOne(1200);

		movie->step(1);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 100);
		movie->step(3);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 400);
		movie->step(-1);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		movie->step(1000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 1100);
		movie->step(-1000);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 0);
	}
	// The data of a media

	class FileResolver : public QuickTime::DataRefResolver {
	public:
		FileResolver() : answers(true), asked(0) {}

		Common::SeekableReadStream *open(const QuickTime::DataRef &ref) override {
			asked++;
			lastPath = ref.path;
			if (!answers)
				return nullptr;

			static const byte bytes[16] = {0};
			return new Common::MemoryReadStream(bytes, sizeof(bytes));
		}

		bool answers;
		uint asked;
		Common::String lastPath;
	};

	static QuickTime::DataRefEntry urlEntry(const char *address, uint32 flags = 0) {
		QuickTime::DataRefEntry entry;
		entry.type = MKTAG('u', 'r', 'l', ' ');
		entry.flags = flags;
		for (const char *p = address; *p; p++)
			entry.data.push_back((byte)*p);

		entry.data.push_back(0);
		return entry;
	}

	void test_the_data_of_a_media_is_the_stream_of_the_movie_unless_its_reference_names_another_file() {
		FileResolver resolver;
		Rig rig(QuickTime::kVersion3_0, false, 32, 0, &resolver);
		QuickTime::ComponentManager &manager = rig.runtime().components();
		const byte own[32] = {0};
		const uint32 id = rig.runtime().streams().add(new Common::MemoryReadStream(own, sizeof(own)), DisposeAfterUse::NO);
		const QuickTime::DataRef movieRef = QuickTimeModern::StreamTable::referenceTo(id);

		// no table of references, and a reference that says the data is in the file
		QuickTime::MediaInfo plain;
		QuickTimeModern::ModernMedia first(plain);
		TS_ASSERT_EQUALS(first.openData(manager, movieRef, &resolver), QuickTime::kNoErr);
		TS_ASSERT(first.samples() != nullptr);

		QuickTime::MediaInfo inside;
		inside.dataRefs.push_back(urlEntry("ignored", 1));
		QuickTimeModern::ModernMedia second(inside);
		TS_ASSERT_EQUALS(second.openData(manager, movieRef, &resolver), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(resolver.asked, 0u);

		// another file is asked of the resolver, by the address of the reference
		QuickTime::MediaInfo outside;
		outside.dataRefs.push_back(urlEntry("clip.bin"));
		QuickTimeModern::ModernMedia third(outside);
		TS_ASSERT_EQUALS(third.openData(manager, movieRef, &resolver), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(resolver.asked, 1u);
		TS_ASSERT_EQUALS(resolver.lastPath, "clip.bin");

		// a file that cannot be found, and a host that has no resolver
		resolver.answers = false;
		QuickTimeModern::ModernMedia fourth(outside);
		TS_ASSERT_EQUALS(fourth.openData(manager, movieRef, &resolver), QuickTimeModern::kCouldNotResolveDataRef);
		TS_ASSERT(fourth.samples() == nullptr);

		QuickTimeModern::ModernMedia fifth(outside);
		TS_ASSERT_EQUALS(fifth.openData(manager, movieRef, nullptr), QuickTimeModern::kCouldNotResolveDataRef);

		// the entry of the first sample description is the one that counts: an index that the table
		// does not have is the first entry
		QuickTime::MediaInfo indexed;
		indexed.dataRefs.push_back(urlEntry("zero.bin", 1));
		indexed.dataRefs.push_back(urlEntry("one.bin"));
		QuickTime::SampleDescription description;
		description.dataRefIndex = 2;
		indexed.samples.descriptions.push_back(description);
		resolver.answers = true;
		resolver.asked = 0;
		QuickTimeModern::ModernMedia sixth(indexed);
		TS_ASSERT_EQUALS(sixth.openData(manager, movieRef, &resolver), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(resolver.lastPath, "one.bin");

		indexed.samples.descriptions[0].dataRefIndex = 7;
		QuickTimeModern::ModernMedia seventh(indexed);
		TS_ASSERT_EQUALS(seventh.openData(manager, movieRef, &resolver), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(resolver.asked, 1u);
		rig.runtime().streams().remove(id);
	}

	void test_a_media_type_that_no_component_plays_cannot_be_opened() {
		Rig rig;
		QuickTime::MediaInfo info;
		info.type = MKTAG('n', 'o', 'n', 'e');
		QuickTimeModern::ModernMedia media(info);
		QuickTimeModern::MediaInit init;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT_EQUALS(media.openHandler(rig.runtime().components(), *movie->trackAt(0), init), QuickTimeModern::kCantFindHandler);
		TS_ASSERT(media.handler() == nullptr);
	}

	// The sound of the movie: the streams of the tracks that play are its mix

	void test_the_sound_of_the_enabled_tracks_is_the_stream_of_the_movie() {
		Rig rig;
		Tracks tracks;
		TrackSpec sound = QuickTimeTestAtoms::soundTrack(22050, 2205, 22050);
		sound.duration = 600;
		sound.volume = 0x100;
		tracks.push_back(sound);
		ModernMovie *movie = rig.open(tracks, 600);

		TS_ASSERT(movie != nullptr);
		TS_ASSERT_EQUALS(movie->trackCount(), 1u);
		if (!movie->trackAt(0)->usable())
			return;

		TS_ASSERT(movie->audioStream() != nullptr);

		movie->trackAt(0)->setEnabled(false);
		TS_ASSERT(movie->audioStream() == nullptr);
		movie->trackAt(0)->setEnabled(true);
		TS_ASSERT(movie->audioStream() != nullptr);
	}
	// What the host can ask of a movie and its tracks

	void test_the_status_of_a_movie_is_the_first_one_that_a_handler_reports() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		tracks.push_back(fakeTrack(2, 1200));
		tracks.push_back(fakeTrack(3, 1200));
		ModernMovie *movie = rig.open(tracks, 1200);
		TS_ASSERT_EQUALS(movie->status(), 0);

		rig.env.knobs[3].statusResult = -2033;
		TS_ASSERT_EQUALS(movie->status(), -2033);

		rig.env.knobs[2].statusResult = -2036;
		TS_ASSERT_EQUALS(movie->status(), -2036);
	}

	void test_the_status_of_a_movie_does_not_ask_the_tracks_that_are_turned_off() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		tracks.push_back(fakeTrack(2, 1200));
		ModernMovie *movie = rig.open(tracks, 1200);

		rig.env.knobs[1].statusResult = -2033;
		rig.env.knobs[2].statusResult = -2036;
		TS_ASSERT_EQUALS(movie->status(), -2033);

		movie->trackAt(0)->setEnabled(false);
		TS_ASSERT_EQUALS(movie->status(), -2036);

		movie->trackAt(1)->setEnabled(false);
		TS_ASSERT_EQUALS(movie->status(), 0);
	}

	void test_the_tracks_of_a_movie_are_reached_by_position_and_by_id() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(7, 1200));
		tracks.push_back(fakeTrack(9, 600));
		ModernMovie *movie = rig.open(tracks, 1200);

		TS_ASSERT_EQUALS(movie->trackCount(), 2u);
		TS_ASSERT(movie->track(0) != nullptr);
		TS_ASSERT(movie->track(2) == nullptr);
		TS_ASSERT_EQUALS(movie->trackById(9), static_cast<ModernTrack *>(movie->track(1)));
		TS_ASSERT(movie->trackById(8) == nullptr);
		TS_ASSERT_EQUALS(movie->trackById(7)->id(), 7u);
		TS_ASSERT_EQUALS(movie->trackById(7)->index(), 0u);
		TS_ASSERT_EQUALS(movie->trackById(9)->duration(), 600);
	}

	void test_the_settings_of_a_track_reach_its_handler() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		ModernTrack *track = movie->trackById(1);
		rig.env.log.clear();

		track->setBalance(-50);
		TS_ASSERT_EQUALS(track->balance(), -50);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setBalance(-50)");

		rig.env.log.clear();
		QuickTimeModern::GraphicsMode mode;
		mode.mode = 0x40;
		track->setGraphicsMode(mode);
		TS_ASSERT_EQUALS(track->graphicsMode().mode, 0x40);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.graphicsMode()");

		rig.env.log.clear();
		track->setMatte(new QuickTimeModern::Matte());
		TS_ASSERT(track->matte() != nullptr);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.graphicsMode()");

		rig.env.log.clear();
		track->setMatte(nullptr);
		TS_ASSERT(track->matte() == nullptr);
	}

	void test_a_new_clip_reaches_the_handler_at_the_next_task() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		movie->setActive(true);
		movie->preroll(0, 0x10000);
		movie->taskMovie(0);
		rig.env.log.clear();

		QuickTime::Region clip(Common::Rect(0, 0, 32, 24));
		movie->trackById(1)->setClip(&clip);
		TS_ASSERT(movie->trackById(1)->clip() != nullptr);
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);

		// the handler is told that the state of the display changed (the matrix because the track
		// marks it dirty, the clip because the movie evaluated its tracks again), and the track
		// that stands draws again
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.display(1, 1), t1.task(8, 0)");

		// the same clip again changes nothing
		rig.env.log.clear();
		movie->trackById(1)->setClip(&clip);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.countPrefix("t1.display("), 0u);

		movie->trackById(1)->setClip(nullptr);
		TS_ASSERT(movie->trackById(1)->clip() == nullptr);
	}

	void test_the_usage_of_a_track_is_changed_under_a_mask_and_only_the_enabled_bit_reaches_the_handler() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		ModernMovie *movie = rig.open(tracks, 1200);
		ModernTrack *track = movie->trackById(1);
		movie->setActive(true);
		rig.env.log.clear();
		const uint32 usage = track->usage();
		TS_ASSERT(track->enabled());

		// another bit than the enabled one: the handler hears nothing
		track->setUsage(0, QuickTimeModern::kUsageInPoster);
		TS_ASSERT_EQUALS(track->usage(), usage & ~(uint32)QuickTimeModern::kUsageInPoster);
		TS_ASSERT(track->enabled());
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);

		// the enabled bit off, and on again: the handler is told it is not active, and then its
		// rate and that it is
		track->setUsage(0, QuickTimeModern::kUsageEnabled);
		TS_ASSERT(!track->enabled());
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setActive(0)");

		rig.env.log.clear();
		track->setUsage(QuickTimeModern::kUsageEnabled, QuickTimeModern::kUsageEnabled);
		TS_ASSERT(track->enabled());
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.setRate(0), t1.setActive(1)");

		// a mask that leaves the bits as they are changes nothing
		rig.env.log.clear();
		track->setUsage(0, 0);
		TS_ASSERT_EQUALS(rig.env.log.size(), 0u);
	}

	void test_a_track_that_cannot_be_used_refuses_to_be_enabled() {
		Rig rig;
		Tracks tracks;
		tracks.push_back(fakeTrack(1, 1200));
		rig.env.knobs[1].initResult = QuickTimeModern::kInvalidSampleDescription;
		ModernMovie *movie = rig.open(tracks, 1200);
		ModernTrack *track = movie->trackById(1);
		rig.runtime().getMoviesError();

		TS_ASSERT(!track->usable());
		track->setEnabled(false);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), 0);

		track->setEnabled(true);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeModern::kCantEnableTrack);
		TS_ASSERT(track->handler() == nullptr);
	}

	// The picture of a movie that stands: what makes it stale, and what makes its tracks draw again

	void test_a_movie_that_was_rendered_is_stale_again_after_an_update() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);
		TS_ASSERT(movie->needsRender());

		movie->render();
		TS_ASSERT(!movie->needsRender());

		movie->updateMovie();
		TS_ASSERT(movie->needsRender());
		movie->render();
		TS_ASSERT(!movie->needsRender());
	}

	void test_a_part_of_the_picture_that_no_track_shows_does_not_make_the_tracks_draw_again() {
		Rig rig;
		ModernMovie *movie = rig.openOne(1200);

		// the update that ends a render makes the track draw again at the next task
		movie->render();
		TS_ASSERT(movie->trackById(1)->boundsDirty());
		movie->taskMovie(0);
		TS_ASSERT(!movie->trackById(1)->boundsDirty());
		rig.env.log.clear();

		QuickTime::Region outside(Common::Rect(200, 200, 220, 220));
		movie->invalidateRegion(&outside);
		TS_ASSERT(movie->needsRender());
		TS_ASSERT(!movie->trackById(1)->boundsDirty());
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.task(0, 0)");

		rig.env.log.clear();
		QuickTime::Region inside(Common::Rect(10, 10, 20, 20));
		movie->invalidateRegion(&inside);
		TS_ASSERT(movie->trackById(1)->boundsDirty());
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.env.log.text(), "t1.task(8, 0)");
		TS_ASSERT(!movie->trackById(1)->boundsDirty());
	}
};
