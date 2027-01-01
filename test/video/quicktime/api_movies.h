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

#ifndef TEST_VIDEO_QUICKTIME_API_MOVIES_H
#define TEST_VIDEO_QUICKTIME_API_MOVIES_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_controller.h"
#include "test/video/quicktime/legacy_toolbox_api.h"
#include "test/video/quicktime/modern_toolbox_api.h"
#include "video/quicktime/api.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/errors.h"

// The calls of Movies.h on a movie: the header, the time and the rate, the active segment, the preview and the poster, the box,
// the tracks and the points. A movie of the modern releases is the one of the toolbox tests (64 by 48 pixels, 1200 units at 600 a
// second, one track of id 1); a movie of the earlier releases is the 160 by 120 pixel one of the controller tests.

class QuickTimeApiMoviesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Tracks Tracks;

	static const QuickTime::Version *modernReleases() { return QuickTimeModernToolboxApiTest::kReleases; }
	static const QuickTime::Version *legacyReleases() { return QuickTimeLegacyControllerTest::kReleases; }

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_header_of_a_movie_is_read_and_changed_through_the_calls() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(api.getMovieCreationTime(movie), 0xD0000000u);
			TS_ASSERT_EQUALS(api.getMovieModificationTime(movie), 0xD0000001u);
			TS_ASSERT_EQUALS(api.getMovieTimeScale(movie), 600);
			TS_ASSERT_EQUALS(api.getMovieDuration(movie), 1200);
			TS_ASSERT_EQUALS(api.getMoviePreferredRate(movie), 0x20000);
			TS_ASSERT_EQUALS(api.getMoviePreferredVolume(movie), 0x180);
			TS_ASSERT_EQUALS(api.getMoviePosterTime(movie), 450);

			QuickTime::TimeValue start = -1, duration = -1;
			api.getMoviePreviewTime(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);

			api.setMoviePreferredRate(movie, 0x8000);
			api.setMoviePreferredVolume(movie, 0x40);
			api.setMoviePosterTime(movie, 90);
			api.setMoviePreviewTime(movie, 10, 20);
			TS_ASSERT_EQUALS(api.getMoviePreferredRate(movie), 0x8000);
			TS_ASSERT_EQUALS(api.getMoviePreferredVolume(movie), 0x40);
			TS_ASSERT_EQUALS(api.getMoviePosterTime(movie), 90);
			api.getMoviePreviewTime(movie, &start, nullptr);
			TS_ASSERT_EQUALS(start, 10);
			api.getMoviePreviewTime(movie, nullptr, &duration);
			TS_ASSERT_EQUALS(duration, 20);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_the_header_of_a_movie_of_the_earlier_releases_is_read_through_the_calls() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::Movie *movie = &world.movie();
			TS_ASSERT_EQUALS(api.getMovieCreationTime(movie), (uint32)(0xD0000000u - 3600u + 126230400u));
			TS_ASSERT_EQUALS(api.getMovieModificationTime(movie), (uint32)(0xD0000001u - 3600u + 126230400u));
			TS_ASSERT_EQUALS(api.getMovieTimeScale(movie), 600);
			TS_ASSERT_EQUALS(api.getMovieDuration(movie), 1200);
			TS_ASSERT_EQUALS(api.getMoviePreferredRate(movie), 0x10000);
			TS_ASSERT_EQUALS(api.getMoviePreferredVolume(movie), 0x100);
			TS_ASSERT_EQUALS(api.getMoviePosterTime(movie), 33);
			TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), legacyReleases()[r] < QuickTime::kVersion2_01 ? 0 : 2);
		}
	}

	void test_a_movie_that_is_not_there_answers_nothing_and_the_modern_releases_record_it() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();

			TS_ASSERT_EQUALS(api.getMovieDuration(nullptr), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getMoviesStickyError(), QuickTimeModern::kInvalidMovie);
			api.clearMoviesStickyError();
			TS_ASSERT_EQUALS(api.getMoviesStickyError(), QuickTime::kNoErr);

			TS_ASSERT(!api.getMovieActive(nullptr));
			TS_ASSERT(api.getMovieTrack(nullptr, 1) == nullptr);
			TS_ASSERT_EQUALS(api.prerollMovie(nullptr, 0, 0), QuickTimeModern::kInvalidMovie);
			api.startMovie(nullptr);
			api.setMovieTimeValue(nullptr, 5);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
			TS_ASSERT_EQUALS(api.getMovieCreationTime(nullptr), 0u);
		}
	}

	void test_a_movie_that_is_not_there_records_nothing_in_the_earlier_releases() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			TS_ASSERT_EQUALS(api.getMovieDuration(nullptr), 0);
			TS_ASSERT_EQUALS(api.getMovieCreationTime(nullptr), 0xFFFFFFFFu);
			TS_ASSERT_EQUALS(api.getMovieModificationTime(nullptr), 0xFFFFFFFFu);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.getMoviesStickyError(), QuickTime::kNoErr);
		}
	}

	void test_the_movie_is_started_at_its_preferred_rate_and_stopped_and_moved_in_time() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(!api.getMovieActive(movie));
			TS_ASSERT_EQUALS(api.getMovieRate(movie), 0);

			api.startMovie(movie);
			TS_ASSERT(api.getMovieActive(movie));
			TS_ASSERT_EQUALS(api.getMovieRate(movie), 0x20000);
			api.stopMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieRate(movie), 0);
			TS_ASSERT(api.getMovieActive(movie));

			api.setMovieRate(movie, -0x10000);
			TS_ASSERT_EQUALS(api.getMovieRate(movie), -0x10000);
			api.setMovieRate(movie, 0);

			api.setMovieActive(movie, false);
			TS_ASSERT(!api.getMovieActive(movie));
			api.setMovieActive(movie, true);

			api.setMovieTimeValue(movie, 300);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 300);
			QuickTime::TimeRecord time;
			TS_ASSERT_EQUALS(api.getMovieTime(movie, &time), 300);
			TS_ASSERT_EQUALS(time.value, (int64)300);
			TS_ASSERT_EQUALS(time.scale, 600);

			// A time in another time scale is converted to the one of the movie
			QuickTime::TimeRecord other;
			other.value = 2400;
			other.scale = 2400;
			api.setMovieTime(movie, &other);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 600);

			api.goToEndOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 1200);
			api.goToBeginningOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_the_movie_is_done_at_the_end_of_its_segment_in_the_direction_of_its_rate() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieActive(movie, true);
			TS_ASSERT(!api.isMovieDone(movie));
			api.goToEndOfMovie(movie);
			TS_ASSERT(api.isMovieDone(movie));
			api.goToBeginningOfMovie(movie);
			TS_ASSERT(!api.isMovieDone(movie));

			api.setMovieTimeValue(movie, 300);
			api.setMovieRate(movie, -0x10000);
			TS_ASSERT(!api.isMovieDone(movie));
			api.setMovieRate(movie, 0);
		}
	}

	void test_the_active_segment_bounds_the_beginning_and_the_end_of_the_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeValue start = 0, duration = 0;
			api.getMovieActiveSegment(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, -1);
			TS_ASSERT_EQUALS(duration, -1);

			api.setMovieActiveSegment(movie, 100, 200);
			api.getMovieActiveSegment(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 100);
			TS_ASSERT_EQUALS(duration, 200);
			api.goToBeginningOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 100);
			api.goToEndOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 300);

			api.setMovieActiveSegment(movie, -1, -1);
			api.getMovieActiveSegment(movie, &start, nullptr);
			TS_ASSERT_EQUALS(start, -1);
			api.goToEndOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 1200);
		}
	}

	void test_the_segment_of_a_movie_of_the_earlier_releases_is_the_whole_movie_until_it_is_set() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::Movie *movie = &world.movie();
			QuickTime::TimeValue start = -5, duration = -5, expectedStart = -5, expectedDuration = -5;
			api.getMovieActiveSegment(movie, &start, &duration);
			movie->getActiveSegment(expectedStart, expectedDuration);
			TS_ASSERT_EQUALS(start, expectedStart);
			TS_ASSERT_EQUALS(duration, expectedDuration);

			api.setMovieActiveSegment(movie, 120, 240);
			api.getMovieActiveSegment(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 120);
			TS_ASSERT_EQUALS(duration, 240);

			// The end is where the movie is put by setting its time there
			movie->setCurrentTime(360);
			const QuickTime::TimeValue end = movie->getCurrentTime();
			movie->setCurrentTime(0);
			api.goToEndOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), end);
			api.goToBeginningOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 120);
		}
	}

	void test_the_selection_is_read_and_set_and_a_bad_one_is_recorded() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTime::TimeValue start = -1, duration = -1;
			api.getMovieSelection(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 100);
			TS_ASSERT_EQUALS(duration, 200);

			api.setMovieSelection(movie, 1100, 500);
			api.getMovieSelection(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 1100);
			TS_ASSERT_EQUALS(duration, 100);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			api.setMovieSelection(movie, 1201, 5);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidTime);
			api.getMovieSelection(movie, &start, nullptr);
			TS_ASSERT_EQUALS(start, 1100);
		}
	}

	void test_the_selection_of_a_movie_of_the_earlier_releases_can_be_read() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::TimeValue start = -1, duration = -1, expectedStart = -2, expectedDuration = -2;
			api.getMovieSelection(&world.movie(), &start, &duration);
			TS_ASSERT_EQUALS(world.movie().getSelection(expectedStart, expectedDuration), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(start, expectedStart);
			TS_ASSERT_EQUALS(duration, expectedDuration);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_the_box_the_matrix_and_the_points_of_a_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieActive(movie, true);
			movie->render();

			Common::Rect box;
			api.getMovieBox(movie, &box);
			TS_ASSERT(box == Common::Rect(0, 0, 64, 48));
			TS_ASSERT(api.ptInMovie(movie, Common::Point(5, 5)));
			TS_ASSERT(!api.ptInMovie(movie, Common::Point(64, 5)));

			// A box of twice the size scales the movie
			const Common::Rect bigger(0, 0, 128, 96);
			api.setMovieBox(movie, &bigger);
			api.getMovieBox(movie, &box);
			TS_ASSERT(box == bigger);
			TS_ASSERT(api.ptInMovie(movie, Common::Point(100, 90)));

			// No matrix is the identity
			api.setMovieMatrix(movie, nullptr);
			api.getMovieBox(movie, &box);
			TS_ASSERT(box == Common::Rect(0, 0, 64, 48));
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			api.setMovieBox(movie, nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidRect);
		}
	}

	void test_the_points_and_the_box_of_a_movie_of_the_earlier_releases() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::Movie *movie = &world.movie();
			Common::Rect box;
			api.getMovieBox(movie, &box);
			TS_ASSERT(box == Common::Rect(0, 0, 160, 120));
			TS_ASSERT(api.ptInMovie(movie, Common::Point(159, 119)));
			TS_ASSERT(!api.ptInMovie(movie, Common::Point(160, 10)));
		}
	}

	void test_the_tracks_are_found_by_id_by_index_and_by_type_and_the_errors_are_recorded() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			Tracks tracks;
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200));
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(7, 1200));
			QuickTime::Movie *movie = rig.openFile(file(tracks, Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 2);
			TS_ASSERT_EQUALS(api.getMovieTrack(movie, 7), movie->track(1));
			TS_ASSERT(api.getMovieTrack(movie, 5) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kTrackIDNotFound);

			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 1), movie->track(0));
			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 2), movie->track(1));
			TS_ASSERT(api.getMovieIndTrack(movie, 0) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kBadTrackIndex);
			TS_ASSERT(api.getMovieIndTrack(movie, 3) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kBadTrackIndex);

			const int32 byType = 1;
			const QuickTime::OSType fake = MKTAG('f', 'a', 'k', 'e');
			TS_ASSERT_EQUALS(api.getMovieIndTrackType(movie, 2, fake, byType), movie->track(1));
			TS_ASSERT(api.getMovieIndTrackType(movie, 3, fake, byType) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			// One way of choosing at a time, and an index
			TS_ASSERT(api.getMovieIndTrackType(movie, 1, fake, byType | 2) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);
			TS_ASSERT(api.getMovieIndTrackType(movie, 0, fake, byType) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kParamErr);
		}
	}

	void test_the_tracks_of_a_movie_of_the_earlier_releases_are_found_by_index_and_by_type() {
		using namespace QuickTimeLegacyControllerTest;
		for (uint r = 0; r < 3; r++) {
			World world(legacyReleases()[r], true, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			if (!world.opened())
				return;

			QuickTime::Api &api = world.runtime().api();
			QuickTime::Movie *movie = &world.movie();
			const int32 byType = 1;
			if (legacyReleases()[r] < QuickTime::kVersion2_01) {
				// QuickTime 1.1 has no track calls
				TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 0);
				TS_ASSERT(api.getMovieIndTrack(movie, 1) == nullptr);
				TS_ASSERT(api.getMovieIndTrackType(movie, 1, MKTAG('v', 'i', 'd', 'e'), byType) == nullptr);
				continue;
			}

			TS_ASSERT_EQUALS(api.getMovieTrackCount(movie), 2);
			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 1), movie->track(0));
			TS_ASSERT_EQUALS(api.getMovieIndTrack(movie, 2), movie->track(1));
			TS_ASSERT(api.getMovieIndTrack(movie, 3) == nullptr);

			QuickTime::Track *video = api.getMovieIndTrackType(movie, 1, MKTAG('v', 'i', 'd', 'e'), byType);

			TS_ASSERT(video != nullptr);
			if (video)
				TS_ASSERT_EQUALS(video->mediaType(), MKTAG('v', 'i', 'd', 'e'));
		}
	}

	void test_the_user_data_of_the_movie_is_the_one_of_its_file() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header(), atom("@ALB", Writer().zeros(4).data())));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(api.getMovieUserData(movie).countType(MKTAG('@', 'A', 'L', 'B')), 1);
			TS_ASSERT_EQUALS(api.getMovieUserData(movie).countType(MKTAG('@', 'A', 'R', 'T')), 0);
		}
	}

	void test_the_preview_is_played_and_the_movie_put_back_through_the_calls() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTimeModern::ModernMovie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieActive(movie, true);
			api.setMovieTimeValue(movie, 700);
			TS_ASSERT(!api.getMoviePreviewMode(movie));

			api.setMoviePreviewMode(movie, true);
			TS_ASSERT(api.getMoviePreviewMode(movie));
			QuickTime::TimeValue start = 0, duration = 0;
			api.getMovieActiveSegment(movie, &start, &duration);
			TS_ASSERT_EQUALS(start, 300);
			TS_ASSERT_EQUALS(duration, 600);
			api.goToEndOfMovie(movie);
			TS_ASSERT_EQUALS(api.getMovieTime(movie, nullptr), 900);
			api.setMoviePreviewMode(movie, false);
			TS_ASSERT(!api.getMoviePreviewMode(movie));

			Preview stopped;
			stopped.ticker = &rig.clock;
			stopped.movie = movie;
			stopped.stopAfter = 2;
			api.playMoviePreview(movie, Preview::callOut, &stopped);
			TS_ASSERT_EQUALS(stopped.calls, 2u);
			TS_ASSERT(stopped.previewing);
			TS_ASSERT_EQUALS(api.getMovieRate(movie), 0);
			TS_ASSERT(!api.getMoviePreviewMode(movie));
		}
	}

	void test_the_pictures_of_the_movie_and_of_its_poster_have_the_size_of_the_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieActive(movie, true);
			Graphics::Surface *picture = api.getMoviePict(movie, 200);
			TS_ASSERT(picture != nullptr);
			if (picture) {
				TS_ASSERT_EQUALS(picture->w, 64);
				TS_ASSERT_EQUALS(picture->h, 48);
				picture->free();
				delete picture;
			}

			Graphics::Surface *poster = api.getMoviePosterPict(movie);
			TS_ASSERT(poster != nullptr);
			if (poster) {
				TS_ASSERT_EQUALS(poster->w, 64);
				TS_ASSERT_EQUALS(poster->h, 48);
				poster->free();
				delete poster;
			}

			TS_ASSERT(api.getMoviePict(nullptr, 0) == nullptr);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
		}
	}

	void test_the_clip_of_the_movie_and_the_clip_of_its_display_are_kept() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(api.getMovieClipRgn(movie) == nullptr);
			TS_ASSERT(api.getMovieDisplayClipRgn(movie) == nullptr);

			const QuickTime::Region clip = rect(0, 0, 32, 48);
			api.setMovieClipRgn(movie, &clip);
			TS_ASSERT(api.getMovieClipRgn(movie) != nullptr);
			if (api.getMovieClipRgn(movie))
				TS_ASSERT(*api.getMovieClipRgn(movie) == clip);

			const QuickTime::Region display = rect(0, 0, 10, 10);
			api.setMovieDisplayClipRgn(movie, &display);
			TS_ASSERT(api.getMovieDisplayClipRgn(movie) != nullptr);
			api.setMovieClipRgn(movie, nullptr);
			api.setMovieDisplayClipRgn(movie, nullptr);
			TS_ASSERT(api.getMovieClipRgn(movie) == nullptr);
			TS_ASSERT(api.getMovieDisplayClipRgn(movie) == nullptr);
		}
	}

	void test_the_volume_the_preroll_and_the_hints_reach_the_movie() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			api.setMovieVolume(movie, 0x80);
			TS_ASSERT_EQUALS(api.getMovieVolume(movie), 0x80);
			TS_ASSERT_EQUALS(movie->volume(), 0x80);

			TS_ASSERT_EQUALS(api.prerollMovie(movie, 0, 0x10000), QuickTime::kNoErr);
			api.setMoviePlayHints(movie, 0, 0);
			api.setMovieLanguage(movie, 0);
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
		}
	}

	void test_a_movie_is_tasked_by_the_call_and_disposed_by_the_call() {
		using namespace QuickTimeModernToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			Rig rig(modernReleases()[r]);
			QuickTime::Api &api = rig.runtime().api();
			QuickTime::Movie *movie = rig.openFile(file(oneTrack(), Header()));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(rig.runtime().movieCount(), 1u);
			api.startMovie(movie);
			rig.clock.advance(100);
			api.moviesTask(movie, 0);
			TS_ASSERT(movie->getCurrentTime() > 0);

			api.disposeMovie(movie);
			TS_ASSERT_EQUALS(rig.runtime().movieCount(), 0u);
		}
	}

	void test_a_movie_of_the_earlier_releases_is_disposed_by_the_call() {
		using namespace QuickTimeLegacyToolboxApiTest;
		for (uint r = 0; r < 3; r++) {
			QuickTime::Options options;
			options.display = QuickTime::DisplayModel::forDepth(32);
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(kReleases[r], options);
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;

			const Bytes bytes = fileWithUserData(Bytes());
			QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(bytes.data(), bytes.size()), DisposeAfterUse::NO);
			TS_ASSERT(movie != nullptr);
			if (movie) {
				TS_ASSERT_EQUALS(static_cast<QuickTimeLegacy::LegacyRuntime *>(runtime)->movieCount(), 1u);
				runtime->api().disposeMovie(movie);
				TS_ASSERT_EQUALS(static_cast<QuickTimeLegacy::LegacyRuntime *>(runtime)->movieCount(), 0u);
			}

			delete runtime;
		}
	}
};

#endif
