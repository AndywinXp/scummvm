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

#ifndef TEST_VIDEO_QUICKTIME_API_TIMEBASE_H
#define TEST_VIDEO_QUICKTIME_API_TIMEBASE_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller.h"
#include "test/video/quicktime/modern_toolbox_api.h"
#include "video/quicktime/api.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/timebase.h"

// The time base of a movie and the calls that a game uses to play and loop it, the matrix and the natural box, the update, the
// status with its track, and the search for interesting times with a list of media types. The movies are the ones of the
// toolbox tests: 1200 units at 600 a second, and a track of the fake handler that has pictures.

class QuickTimeApiTimeBaseTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;

	static const QuickTime::Version *modernReleases() { return QuickTimeModernToolboxApiTest::kReleases; }

	static QuickTime::TimeRecord at(int64 value, QuickTime::TimeScale scale) {
		QuickTime::TimeRecord record;
		record.value = value;
		record.scale = scale;
		return record;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_time_base_of_a_movie_is_the_one_that_the_movie_plays_with() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeBase *tb = api.getMovieTimeBase(movie);
			TS_ASSERT_EQUALS(tb, &movie->timeBase());
			TS_ASSERT(api.getTimeBaseMasterTimeBase(tb) == nullptr);

			api.setTimeBaseRate(tb, 0x20000);
			TS_ASSERT_EQUALS(api.getTimeBaseRate(tb), 0x20000);
			TS_ASSERT_EQUALS(api.getTimeBaseEffectiveRate(tb), 0x20000);
			api.setTimeBaseRate(tb, 0);

			api.setTimeBaseValue(tb, 300, 600);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
			QuickTime::TimeRecord record;
			TS_ASSERT_EQUALS(api.getTimeBaseTime(tb, 1200, &record), 600);
			TS_ASSERT_EQUALS(record.value, (int64)600);
			TS_ASSERT_EQUALS(record.scale, 1200);
			TS_ASSERT_EQUALS(record.base, tb);

			api.setTimeBaseTime(tb, &(record = at(1800, 1200)));
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 900);
			TS_ASSERT_EQUALS(api.getTimeBaseTime(nullptr, 0, nullptr), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			// The time of the movie names the time base, and a time that names it is set as it is
			TS_ASSERT_EQUALS(api.getMovieTime(movie, &record), 900);
			TS_ASSERT_EQUALS(record.base, tb);
			api.setMovieTime(movie, &(record = at(300, 600)));
			TS_ASSERT_EQUALS(movie->getCurrentTime(), 300);
		}
	}

	void test_a_movie_of_the_earlier_releases_has_no_time_base() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			TS_ASSERT(api.getMovieTimeBase(&world.movie()) == nullptr);

			QuickTime::TimeRecord record;
			record.base = reinterpret_cast<const QuickTime::TimeBase *>(&record);
			api.getMovieTime(&world.movie(), &record);
			TS_ASSERT(record.base == nullptr);
			TS_ASSERT_EQUALS(record.scale, 600);
		}
	}

	void test_the_range_and_the_loop_flags_make_the_movie_wrap_and_tell_its_status() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeBase *tb = api.getMovieTimeBase(movie);
			movie->setActive(true);
			QuickTime::TimeRecord range = at(600, 600);
			api.setTimeBaseStopTime(tb, &range);
			QuickTime::TimeRecord got;
			TS_ASSERT_EQUALS(api.getTimeBaseStopTime(tb, 600, &got), 600);
			TS_ASSERT_EQUALS(got.value, (int64)600);
			TS_ASSERT_EQUALS(api.getTimeBaseStopTime(tb, 0, nullptr), tb->timeScale());
			range = at(60, 600);
			api.setTimeBaseStartTime(tb, &range);
			TS_ASSERT_EQUALS(api.getTimeBaseStartTime(tb, 1200, nullptr), 120);

			TS_ASSERT_EQUALS(api.getTimeBaseFlags(tb), 0);
			api.setTimeBaseFlags(tb, QuickTimeModern::kLoopTimeBase);
			TS_ASSERT_EQUALS(api.getTimeBaseFlags(tb), 1);

			// A second and a half at the normal rate from the start goes once round the range
			api.setTimeBaseValue(tb, 60, 600);
			api.setTimeBaseRate(tb, 0x10000);
			rig.clock.advance(1500);
			TS_ASSERT_EQUALS(api.getTimeBaseTime(tb, 600, nullptr), 60 + (900 - 540));
			TS_ASSERT_EQUALS(api.getTimeBaseStatus(tb, nullptr), 0);

			// Without the loop the time stops at the end and the status says so
			api.setTimeBaseFlags(tb, 0);
			api.setTimeBaseValue(tb, 60, 600);
			rig.clock.advance(1500);
			QuickTime::TimeRecord unpinned;
			TS_ASSERT_EQUALS(api.getTimeBaseStatus(tb, &unpinned), QuickTimeModern::kTimeBaseAfterStopTime);
			TS_ASSERT_EQUALS(api.getTimeBaseTime(tb, 600, nullptr), 600);
			TS_ASSERT(api.isMovieDone(movie));
			api.setTimeBaseRate(tb, 0);
		}
	}

	void test_the_flags_of_a_time_base_are_signed_from_the_release_4_1_2() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeBase *tb = api.getMovieTimeBase(movie);
			api.setTimeBaseFlags(tb, 0x8002);
			TS_ASSERT_EQUALS(api.getTimeBaseFlags(tb), modernReleases()[r] >= QuickTime::kVersion4_12 ? (int32)(int16)0x8002 : 0x8002);
			api.setTimeBaseFlags(tb, 0);
		}
	}

	void test_the_time_is_converted_added_and_subtracted_in_the_scale_of_the_target() {
		using namespace QuickTimeModernToolboxApiTest;
		Rig rig;
		QuickTime::Api &api = rig.runtime().api();

		// A scale that grows adds one to a division that left a rest
		QuickTime::TimeRecord time = at(1, 3);
		api.convertTimeScale(&time, 7);
		TS_ASSERT_EQUALS(time.value, (int64)3);
		TS_ASSERT_EQUALS(time.scale, 7);

		time = at(600, 600);
		api.convertTimeScale(&time, 1200);
		TS_ASSERT_EQUALS(time.value, (int64)1200);

		// No scale is the one of the time base, or 1 for none
		QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		time = at(5, 600);
		time.base = &movie->timeBase();
		api.convertTimeScale(&time, 0);
		TS_ASSERT_EQUALS(time.scale, movie->timeBase().timeScale());
		time = at(5, 600);
		api.convertTimeScale(&time, 0);
		TS_ASSERT_EQUALS(time.scale, 1);

		QuickTime::TimeRecord target = at(100, 600);
		api.addTime(&target, &(time = at(1, 1)));
		TS_ASSERT_EQUALS(target.value, (int64)700);
		TS_ASSERT_EQUALS(target.scale, 600);
		api.subtractTime(&target, &(time = at(1200, 2400)));
		TS_ASSERT_EQUALS(target.value, (int64)400);

		// A time with no base is the time of the time base that it is converted to
		time = at(0, 0);
		api.convertTime(&time, &movie->timeBase());
		TS_ASSERT_EQUALS(time.scale, movie->timeBase().timeScale());
		TS_ASSERT_EQUALS(time.base, &movie->timeBase());
	}

	void test_the_matrix_and_the_natural_box_of_a_movie_are_read() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Matrix matrix;
			api.getMovieMatrix(movie, &matrix);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x10000);
			TS_ASSERT_EQUALS(matrix.m[1][1], 0x10000);

			QuickTime::Matrix twice = matrix;
			twice.m[0][0] = 0x20000;
			twice.m[1][1] = 0x20000;
			api.setMovieMatrix(movie, &twice);
			api.getMovieMatrix(movie, &matrix);
			TS_ASSERT_EQUALS(matrix.m[0][0], 0x20000);

			Common::Rect natural;
			api.getMovieNaturalBoundsRect(movie, &natural);
			TS_ASSERT(natural == Common::Rect(0, 0, 64, 48));
			Common::Rect box;
			api.getMovieBox(movie, &box);
			TS_ASSERT(box == Common::Rect(0, 0, 128, 96));

			api.getMovieMatrix(nullptr, &matrix);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
		}
	}

	void test_the_update_draws_the_movie_again_and_a_missing_movie_is_an_error() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieActive(movie, true);
			movie->render();
			TS_ASSERT(!movie->needsRender());
			TS_ASSERT_EQUALS(api.updateMovie(movie), QuickTime::kNoErr);
			TS_ASSERT(movie->needsRender());
			TS_ASSERT_EQUALS(api.updateMovie(nullptr), QuickTimeModern::kInvalidMovie);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
		}
	}

	void test_the_update_of_a_movie_of_the_earlier_releases_answers_no_error() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			TS_ASSERT_EQUALS(api.updateMovie(&world.movie()), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.updateMovie(nullptr), QuickTimeModern::kInvalidMovie);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getMovieStatus(&world.movie(), nullptr), world.movie().status());
		}
	}

	void test_the_status_of_a_movie_names_the_track_that_has_the_problem() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModernMovieTest::Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200));
			rig.env.knobs[2].statusResult = -2045;
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::Track *problem = nullptr;
			TS_ASSERT_EQUALS(api.getMovieStatus(movie, &problem), -2045);
			TS_ASSERT_EQUALS(problem, movie->track(1));
			TS_ASSERT_EQUALS(api.getMovieStatus(movie, nullptr), -2045);

			movie->track(1)->setEnabled(false);
			TS_ASSERT_EQUALS(api.getMovieStatus(movie, &problem), 0);
			TS_ASSERT(problem == nullptr);
			TS_ASSERT_EQUALS(api.getMovieStatus(nullptr, &problem), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
		}
	}

	void test_the_next_interesting_time_looks_at_the_tracks_of_the_media_types_asked_for() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			rig.env.knobs[1].frameStep = 100;
			QuickTimeModernMovieTest::Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, 1200));
			rig.env.knobs[2].frameStep = 250;
			rig.env.knobs[2].hasVisual = false;
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const QuickTime::OSType eyes = MKTAG('e', 'y', 'e', 's');
			const QuickTime::OSType fake = MKTAG('f', 'a', 'k', 'e');
			const QuickTime::OSType sound = MKTAG('s', 'o', 'u', 'n');
			QuickTime::TimeValue found = 0, length = 0;

			// The characteristic of pictures leaves the second track out, and so does the media type
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &eyes, 0, 0x10000, &found, &length);
			TS_ASSERT_EQUALS(found, 100);
			TS_ASSERT_EQUALS(length, 100);

			// Both tracks are of the fake type: the nearest is still the first, and the second is the one that answers alone
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &fake, 0, 0x10000, &found, nullptr);
			TS_ASSERT_EQUALS(found, 100);
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 0, nullptr, 0, 0x10000, &found, nullptr);
			TS_ASSERT_EQUALS(found, 100);
			rig.env.knobs[1].frameStep = 0;
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &fake, 0, 0x10000, &found, nullptr);
			TS_ASSERT_EQUALS(found, 250);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			rig.env.knobs[1].frameStep = 100;

			// No track of the type is an error, and so is a time that is not in the movie
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &sound, 0, 0x10000, &found, &length);
			TS_ASSERT_EQUALS(found, -1);
			TS_ASSERT_EQUALS(length, 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kTrackNotInMovie);
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &eyes, 1201, 0x10000, &found, &length);
			TS_ASSERT_EQUALS(found, -1);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidTime);

			// The end of the tracks is not an error: nothing comes after the last frame
			api.getMovieNextInterestingTime(movie, QuickTime::kNextTimeMediaSample, 1, &eyes, 1150, 0x10000, &found, nullptr);
			TS_ASSERT_EQUALS(found, -1);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_the_frames_are_stepped_through_the_next_interesting_time() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			rig.env.knobs[1].frameStep = 100;
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const QuickTime::OSType eyes = MKTAG('e', 'y', 'e', 's');
			const int16 step = (int16)(uint16)(QuickTime::kNextTimeStep | QuickTime::kNextTimeIgnoreActiveSegment);
			QuickTime::TimeValue found = -1;

			api.setMovieTimeValue(movie, 0);
			for (uint i = 0; i < 3; i++) {
				api.getMovieNextInterestingTime(movie, step, 1, &eyes, api.getMovieTime(movie, nullptr), 0x10000, &found, nullptr);
				api.setMovieTimeValue(movie, found);
			}

			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 300);
			api.getMovieNextInterestingTime(movie, step, 1, &eyes, 300, -0x10000, &found, nullptr);
			TS_ASSERT_EQUALS(found, 200);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_the_search_of_a_movie_of_the_earlier_releases_answers_nothing() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(kReleases[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::TimeValue found = 5, length = 5;
			api.getMovieNextInterestingTime(&world.movie(), QuickTime::kNextTimeMediaSample, 0, nullptr, 0, 0x10000, &found, &length);
			TS_ASSERT_EQUALS(found, -1);
			TS_ASSERT_EQUALS(length, 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}
};

#endif
