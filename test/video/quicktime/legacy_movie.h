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

#include "test/video/quicktime/legacy_movie_fakes.h"

#include "video/quicktime/legacy/errors.h"

// The movie model against players that write down the calls they get. Every expected sequence is
// the one that the toolbox of the original makes (the order in which SetMovieRate, SetMovieActive,
// PrerollMovie, SetMovieTime and the loader call the tracks), not what the code under test does.

using namespace QuickTimeLegacyTest;
using QuickTimeLegacy::kPlayerMpeg;
using QuickTimeLegacy::kPlayerSound;
using QuickTimeLegacy::kPlayerText;
using QuickTimeLegacy::kPlayerVideo;

class QuickTimeLegacyMovieTestSuite : public CxxTest::TestSuite {
	struct PerRelease {
		const char *oldest;  // 1.1
		const char *middle;  // 2.01
		const char *newest;  // 2.12
	};

	static const char *expectedFor(const PerRelease &expected, QuickTime::Version version) {
		return version == QuickTime::kVersion1_1 ? expected.oldest : (version == QuickTime::kVersion2_01 ? expected.middle : expected.newest);
	}

	static const QuickTime::Version *releases() {
		static const QuickTime::Version all[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return all;
	}

	// The movie of most tests: a 128x96 video track and a sound track
	static void videoAndSound(Rig &rig) {
		rig.add(kPlayerVideo, "video", true, 128, 96);
		rig.add(kPlayerSound, "sound");
		rig.assemble();
		rig.log.clear();
	}

public:
	void test_the_loader_tells_the_tracks_what_the_movie_looks_like_in_its_order() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			rig.add(kPlayerVideo, "video", true, 128, 96);
			rig.add(kPlayerSound, "sound");
			rig.assemble();

			TS_ASSERT_EQUALS(rig.log.text(),
				"video.setBox(0, 0, 128, 96), sound.setActiveSegment(0, 2400), video.restart(0), sound.restart(0), sound.setVolume(256)");
			TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 128, 96));
			TS_ASSERT_EQUALS(rig.movie().volume(), 256);
			TS_ASSERT(!rig.movie().isActive());
			TS_ASSERT(!rig.runtime().scheduler().isScheduled(&rig.movie()));
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeStart(), 0);
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeEnd(), 2400);

			// only the releases with the preroll flag have it, and they leave a loaded movie
			// prerolled
			TS_ASSERT_EQUALS(rig.movie().prerollDone(), releases()[r] != QuickTime::kVersion1_1);
		}
	}

	void test_the_loader_starts_the_clock_at_the_time_of_the_header() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 128, 96);
		rig.assemble(900);
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 900);
		TS_ASSERT(rig.log.text().contains("video.restart(900)"));
	}

	void test_start_sets_the_rate_and_then_the_movie_active() {
		const PerRelease expected = {
			"sound.setRate(65536), video.restart(0), sound.restart(0), video.setRate(65536), sound.setActive(1)",
			"sound.setRate(65536), video.restart(0), sound.restart(0), sound.update(), video.setRate(65536), sound.setActive(1)",
			"sound.setRate(65536), video.restart(0), sound.restart(0), sound.update(), video.setRate(65536), sound.setActive(1)"
		};

		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);

			rig.movie().start();

			TS_ASSERT_EQUALS(rig.log.text(), expectedFor(expected, releases()[r]));
			TS_ASSERT_EQUALS(rig.movie().rate(), 0x10000);
			TS_ASSERT(rig.movie().isActive());
			TS_ASSERT(rig.runtime().scheduler().isScheduled(&rig.movie()));
			TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1000u);
		}
	}

	void test_stop_makes_the_movie_inactive_and_then_sets_rate_0() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().start();
			rig.clock.advance(500);
			const QuickTime::TimeValue now = rig.movie().getCurrentTime();
			TS_ASSERT(now > 0);
			rig.log.clear();

			rig.movie().stop();

			// 1.1 restarts the clocks for rate 0 too; the later releases only freeze the movie time
			Common::String expected = "sound.setActive(0), sound.setRate(0)";
			if (releases()[r] == QuickTime::kVersion1_1)
				expected += Common::String::format(", video.restart(%d), sound.restart(%d)", now, now);
			else
				expected += ", sound.update()";
			expected += ", video.setRate(0)";
			TS_ASSERT_EQUALS(rig.log.text(), expected);
			TS_ASSERT_EQUALS(rig.movie().rate(), 0);
			TS_ASSERT(!rig.movie().isActive());
			TS_ASSERT(!rig.runtime().scheduler().isScheduled(&rig.movie()));

			rig.clock.advance(5000);
			TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), now);
		}
	}

	void test_a_rate_that_is_already_set_changes_nothing() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().setRate(0);
		TS_ASSERT_EQUALS(rig.log.size(), 0u);

		rig.movie().setRate(0x20000);
		rig.log.clear();
		rig.movie().setRate(0x20000);
		TS_ASSERT_EQUALS(rig.log.size(), 0u);
	}

	void test_a_rate_change_after_a_seek_prerolls_the_sound_first_in_the_2_releases() {
		const PerRelease expected = {
			"sound.setRate(131072), video.restart(100), sound.restart(100), video.setRate(131072)",
			"sound.preroll(100, 131072), sound.setRate(131072), video.restart(100), sound.restart(100), sound.update(), video.setRate(131072)",
			"sound.preroll(100, 131072), sound.setRate(131072), video.restart(100), sound.restart(100), sound.update(), video.setRate(131072)"
		};

		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().setCurrentTime(100);
			rig.log.clear();

			rig.movie().setRate(0x20000);

			TS_ASSERT_EQUALS(rig.log.text(), expectedFor(expected, releases()[r]));
			TS_ASSERT_EQUALS(rig.movie().prerollDone(), releases()[r] != QuickTime::kVersion1_1);
		}
	}

	void test_a_prerolled_movie_changes_its_rate_without_a_new_preroll() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().setRate(0x10000);
		rig.log.clear();
		rig.movie().setRate(0x20000);

		TS_ASSERT_EQUALS(rig.log.count("sound.preroll(0, 131072)"), 0u);
		TS_ASSERT_EQUALS(rig.log.count("sound.setRate(131072)"), 1u);
	}

	void test_setting_the_time_restarts_the_players_and_the_2_releases_forget_the_preroll() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);

			rig.movie().setCurrentTime(300);

			TS_ASSERT_EQUALS(rig.log.text(), "video.restart(300), sound.restart(300)");
			TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 300);
			TS_ASSERT(!rig.movie().prerollDone());
		}
	}

	void test_a_playing_movie_that_is_moved_prerolls_after_the_restart_in_the_2_releases() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().start();
			rig.log.clear();

			rig.movie().setCurrentTime(200);

			const bool prerolls = releases()[r] != QuickTime::kVersion1_1;
			TS_ASSERT_EQUALS(rig.log.text(),
				prerolls ? "video.restart(200), sound.restart(200), sound.preroll(200, 65536)" : "video.restart(200), sound.restart(200)");
		}
	}

	void test_the_time_is_clipped_where_the_movie_is_restarted() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().setCurrentTime(99999);
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 2400);
		TS_ASSERT_EQUALS(rig.log.text(), "video.restart(2400), sound.restart(2400)");

		rig.movie().setCurrentTime(-5);
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 0);
	}

	void test_the_clock_base_goes_back_by_an_eighth_of_the_time_the_restarts_took() {
		// A live clock, read again after the restarts: the time one reading later is what the
		// correction works from
		class SlowClock : public QuickTime::Clock {
		public:
			SlowClock() : _now(1000) {}
			uint32 millis() override { return _now; }
			uint32 _now;
		};

		class SlowPlayer : public FakePlayer {
		public:
			SlowPlayer(CallLog &log, SlowClock &clock) : FakePlayer(log, kPlayerVideo, "video"), _clock(clock) {}
			void restart(QuickTime::TimeValue time) override {
				_clock._now += 80;
				FakePlayer::restart(time);
			}
			SlowClock &_clock;
		};

		SlowClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		QuickTimeLegacy::LegacyRuntime *runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
		info->timeScale = 600;
		info->duration = 2400;
		info->preferredRate = 0x10000;
		QuickTimeLegacy::LegacyMovie *movie = new QuickTimeLegacy::LegacyMovie(*runtime, nullptr, DisposeAfterUse::NO, info);
		CallLog log;
		QuickTime::Matrix identity;
		memset(&identity, 0, sizeof(identity));
		movie->addTrack(new QuickTimeLegacy::LegacyTrack(*movie, new SlowPlayer(log, clock), 1, true, 0, identity));

		movie->restartSystem(0);

		// the base clock was 1000 when the restarts began and 1080 after them: it moves to 1080 +
		// (1000 - 1080) / 8
		TS_ASSERT_EQUALS(movie->timeBase().baseClock(), 1070u);
		delete movie;
		delete runtime;
	}

	void test_preroll_asks_the_sound_and_marks_the_movie_prerolled() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);

			rig.movie().preroll(500, 0x10000);

			TS_ASSERT_EQUALS(rig.log.text(), "sound.preroll(500, 65536)");
			TS_ASSERT_EQUALS(rig.movie().prerollDone(), releases()[r] != QuickTime::kVersion1_1);
		}
	}

	void test_preroll_stops_at_the_first_track_that_fails() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 64, 48);
		FakePlayer *first = rig.add(kPlayerSound, "sound1");
		rig.add(kPlayerSound, "sound2");
		rig.assemble();
		rig.movie().setCurrentTime(0);
		rig.log.clear();
		first->prerollResult = -2051;

		rig.movie().preroll(0, 0x10000);

		TS_ASSERT_EQUALS(rig.log.text(), "sound1.preroll(0, 65536)");
		TS_ASSERT(!rig.movie().prerollDone());
	}

	void test_the_loop_hint_makes_preroll_only_a_mark_in_2_12() {
		const QuickTime::Version versions[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (int r = 0; r < 2; r++) {
			Rig rig(versions[r]);
			videoAndSound(rig);
			rig.movie().setCurrentTime(0);
			rig.movie().setPlayHints(2, 2);
			rig.log.clear();

			rig.movie().preroll(0, 0x10000);

			if (versions[r] == QuickTime::kVersion2_12) {
				TS_ASSERT_EQUALS(rig.log.size(), 0u);
				TS_ASSERT(rig.movie().prerollDone());
			} else {
				TS_ASSERT_EQUALS(rig.log.text(), "sound.preroll(0, 65536)");
			}
		}
	}

	void test_activating_a_movie_that_is_not_prerolled_and_moving_prerolls_it() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().setRate(0x10000);
			rig.movie().setCurrentTime(100);
			rig.log.clear();

			rig.movie().setActive(true);

			const bool prerolls = releases()[r] != QuickTime::kVersion1_1;
			TS_ASSERT_EQUALS(rig.log.text(), prerolls ? "sound.setActive(1), sound.preroll(100, 65536)" : "sound.setActive(1)");

			rig.log.clear();
			rig.movie().setActive(false);
			TS_ASSERT_EQUALS(rig.log.text(), "sound.setActive(0)");
			TS_ASSERT(!rig.movie().prerollDone());

			rig.log.clear();
			rig.movie().setActive(false);
			TS_ASSERT_EQUALS(rig.log.size(), 0u);
		}
	}

	void test_the_calls_for_the_kinds_of_the_2_releases_come_in_the_order_of_the_original() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.add(kPlayerText, "text", true, 64, 16, 0, 48);
		rig.add(kPlayerMpeg, "mpeg", true, 32, 32);
		rig.add(kPlayerSound, "sound1");
		rig.add(kPlayerSound, "sound2");
		rig.assemble();
		rig.log.clear();

		rig.movie().setActive(true);
		TS_ASSERT_EQUALS(rig.log.text(), "mpeg.setActive(1), sound1.setActive(1), sound2.setActive(1)");

		rig.log.clear();
		rig.movie().setCurrentTime(0);
		TS_ASSERT_EQUALS(rig.log.text(), "video.restart(0), mpeg.restart(0), sound1.restart(0), sound2.restart(0)");

		rig.log.clear();
		rig.movie().setVolume(128);
		TS_ASSERT_EQUALS(rig.log.text(), "sound1.setVolume(128), sound2.setVolume(128), mpeg.setVolume(128)");

		rig.log.clear();
		rig.movie().invalidate();
		TS_ASSERT_EQUALS(rig.log.text(), "video.invalidate(), text.invalidate(), mpeg.invalidate()");

		rig.log.clear();
		rig.movie().setActiveSegment(300, 600);
		TS_ASSERT_EQUALS(rig.log.text(), "sound1.setActiveSegment(300, 900), sound2.setActiveSegment(300, 900)");
	}

	void test_play_hints_go_to_the_first_sound_track_only() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.add(kPlayerMpeg, "mpeg", true, 32, 32);
		rig.add(kPlayerSound, "sound1");
		rig.add(kPlayerSound, "sound2");
		rig.assemble();
		rig.log.clear();

		rig.movie().setPlayHints(1, 3);

		TS_ASSERT_EQUALS(rig.log.text(), "mpeg.setPlayHints(1, 3), sound1.setPlayHints(1, 3), video.setPlayHints(1, 3)");
		TS_ASSERT_EQUALS(rig.movie().playHints(), 1u);

		rig.movie().setPlayHints(2, 2);
		TS_ASSERT_EQUALS(rig.movie().playHints(), 3u);
		rig.movie().setPlayHints(0, 1);
		TS_ASSERT_EQUALS(rig.movie().playHints(), 2u);
	}

	void test_only_2_12_keeps_the_hints_of_the_movie() {
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01};
		for (int r = 0; r < 2; r++) {
			Rig rig(versions[r]);
			videoAndSound(rig);

			rig.movie().setPlayHints(2, 2);

			TS_ASSERT_EQUALS(rig.movie().playHints(), 0u);
			TS_ASSERT_EQUALS(rig.log.text(), "sound.setPlayHints(2, 2), video.setPlayHints(2, 2)");
		}
	}

	void test_the_loop_hint_is_given_by_the_controller_of_2_12_only() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);

			rig.movie().setLoop(QuickTime::kLoopNormal);
			if (releases()[r] == QuickTime::kVersion2_12) {
				TS_ASSERT_EQUALS(rig.log.text(), "sound.setPlayHints(2, 2), video.setPlayHints(2, 2)");
				TS_ASSERT_EQUALS(rig.movie().playHints(), 2u);
			} else {
				TS_ASSERT_EQUALS(rig.log.size(), 0u);
			}

			rig.log.clear();
			rig.movie().setLoop(QuickTime::kLoopNone);
			if (releases()[r] == QuickTime::kVersion2_12) {
				TS_ASSERT_EQUALS(rig.log.text(), "sound.setPlayHints(0, 2), video.setPlayHints(0, 2)");
				TS_ASSERT_EQUALS(rig.movie().playHints(), 0u);
			}
		}
	}

	void test_the_volume_is_clamped_and_reaches_sound_music_and_mpeg() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().setVolume(1000);
		TS_ASSERT_EQUALS(rig.movie().volume(), 256);
		TS_ASSERT_EQUALS(rig.log.text(), "sound.setVolume(256)");

		rig.movie().setVolume(-1000);
		TS_ASSERT_EQUALS(rig.movie().volume(), -256);
		TS_ASSERT_EQUALS(rig.movie().track(1)->volume(), -256);
		TS_ASSERT_EQUALS(rig.movie().track(0)->volume(), 0);
	}

	void test_the_status_is_the_first_answer_that_is_not_zero_in_the_order_of_the_toolbox() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			FakePlayer *video = rig.add(kPlayerVideo, "video", true, 64, 48);
			FakePlayer *sound = rig.add(kPlayerSound, "sound");
			rig.assemble();
			TS_ASSERT_EQUALS(rig.movie().status(), 0);

			video->statusValue = -2008;
			TS_ASSERT_EQUALS(rig.movie().status(), -2008);

			sound->statusValue = -2150;
			TS_ASSERT_EQUALS(rig.movie().status(), -2150);
		}
	}

	void test_data_size_adds_the_players_and_ends_the_range_one_before_the_end() {
		Rig rig(QuickTime::kVersion2_12);
		FakePlayer *video = rig.add(kPlayerVideo, "video", true, 64, 48);
		FakePlayer *sound = rig.add(kPlayerSound, "sound");
		rig.assemble();
		video->dataSizeValue = 1000;
		sound->dataSizeValue = 24;

		TS_ASSERT_EQUALS(rig.movie().dataSize(0, 600), 1024);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), 0);

		TS_ASSERT_EQUALS(rig.movie().dataSize(3000, 600), 0);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidTime);

		TS_ASSERT_EQUALS(rig.movie().dataSize(0, 0), 0);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidDuration);

		TS_ASSERT_EQUALS(rig.movie().dataSize(2000, 500), 0);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidDuration);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), QuickTimeLegacy::kInvalidTime);
	}

	void test_the_active_segment_is_checked_and_handed_to_music_and_sound() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);

			rig.movie().setActiveSegment(300, 600);
			TS_ASSERT_EQUALS(rig.log.text(), "sound.setActiveSegment(300, 900)");
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeStart(), 300);
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeEnd(), 900);
			TS_ASSERT(!rig.movie().timeBase().entireMovieActive());

			rig.log.clear();
			rig.movie().setActiveSegment(-1, -1);
			TS_ASSERT_EQUALS(rig.log.text(), "sound.setActiveSegment(0, 2400)");
			TS_ASSERT(rig.movie().timeBase().entireMovieActive());
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeEnd(), 2400);

			rig.log.clear();
			rig.movie().setActiveSegment(2500, 10);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidTime);
			rig.movie().setActiveSegment(2000, 500);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidDuration);
			rig.movie().setActiveSegment(10, -5);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidDuration);
			TS_ASSERT_EQUALS(rig.log.size(), 0u);
			TS_ASSERT_EQUALS(rig.movie().timeBase().activeStart(), 0);
		}
	}

	void test_a_new_segment_clips_the_time_without_restarting_the_clock() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setCurrentTime(50);
		rig.log.clear();

		rig.movie().setActiveSegment(300, 600);

		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 300);
		TS_ASSERT_EQUALS(rig.log.count("video.restart(300)"), 0u);
		TS_ASSERT_EQUALS(rig.movie().timeBase().baseTime(), 50);
	}

	void test_the_selection_of_the_header_is_checked_by_the_2_releases() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			QuickTime::TimeValue start = -7;
			QuickTime::TimeValue duration = -7;

			TS_ASSERT_EQUALS(rig.movie().getSelection(start, duration), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(start, 0);
			TS_ASSERT_EQUALS(duration, 0);

			if (releases()[r] == QuickTime::kVersion1_1) {
				TS_ASSERT_EQUALS(rig.movie().setSelection(100, 100), QuickTime::kBadComponentSelector);
				continue;
			}

			TS_ASSERT_EQUALS(rig.movie().setSelection(2300, 500), QuickTime::kNoErr);
			rig.movie().getSelection(start, duration);
			TS_ASSERT_EQUALS(start, 2300);
			TS_ASSERT_EQUALS(duration, 100); // cut to the end of the movie

			TS_ASSERT_EQUALS(rig.movie().setSelection(-1, 500), QuickTime::kNoErr);
			rig.movie().getSelection(start, duration);
			TS_ASSERT_EQUALS(start, -1);
			TS_ASSERT_EQUALS(duration, 0);

			TS_ASSERT_EQUALS(rig.movie().setSelection(3000, 1), QuickTimeLegacy::kInvalidTime);
			TS_ASSERT_EQUALS(rig.movie().setSelection(-2, 1), QuickTimeLegacy::kInvalidTime);
			TS_ASSERT_EQUALS(rig.movie().setSelection(10, -1), QuickTimeLegacy::kInvalidDuration);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), QuickTimeLegacy::kInvalidTime);
		}
	}

	void test_tracks_are_listed_in_the_order_of_the_toolbox_and_the_setters_are_refused() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerSound, "sound1");
		rig.add(kPlayerText, "text", true, 32, 16);
		rig.add(kPlayerSound, "sound2");
		rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.assemble();

		TS_ASSERT_EQUALS(rig.movie().trackCount(), 4u);
		TS_ASSERT_EQUALS(rig.movie().track(0)->mediaType(), MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT_EQUALS(rig.movie().track(1)->mediaType(), MKTAG('t', 'e', 'x', 't'));
		TS_ASSERT_EQUALS(rig.movie().track(2)->mediaType(), MKTAG('s', 'o', 'u', 'n'));
		TS_ASSERT(rig.movie().track(4) == nullptr);

		rig.movie().track(0)->setLayer(3);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kFeatureUnsupported);
		rig.movie().track(0)->setVolume(3);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kFeatureUnsupported);
		rig.movie().setMatrix(rig.movie().track(0)->matrix());
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kFeatureUnsupported);
		TS_ASSERT(rig.movie().audioStream() == nullptr); // these players make no stream
	}

	void test_a_track_that_the_header_disables_is_not_drawn_but_a_sound_track_is_never_disabled() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 128, 96);
		rig.add(kPlayerText, "text", false, 64, 32, 200, 10);
		rig.add(kPlayerSound, "sound");
		rig.assemble();
		rig.movie().setActive(true);
		rig.log.clear();

		TS_ASSERT_EQUALS(rig.movie().enabledMask(), 1u);
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");

		// the movie box follows the tracks that are enabled
		TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 128, 96));

		rig.movie().track(1)->setEnabled(true);
		TS_ASSERT_EQUALS(rig.movie().enabledMask(), 3u);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), text.update(), sound.update()");
	}

	void test_enabling_the_tracks_tells_sound_and_mpeg_and_the_others_only_change_the_mask() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.add(kPlayerMpeg, "mpeg", true, 32, 32);
		rig.add(kPlayerSound, "sound");
		rig.assemble();
		rig.log.clear();

		rig.movie().track(0)->setEnabled(false);
		TS_ASSERT_EQUALS(rig.log.size(), 0u);
		TS_ASSERT_EQUALS(rig.movie().enabledMask(), 4u);

		rig.movie().track(1)->setEnabled(false);
		rig.movie().track(2)->setEnabled(false);
		TS_ASSERT_EQUALS(rig.log.text(), "mpeg.setEnabled(0), sound.setEnabled(0)");
		TS_ASSERT_EQUALS(rig.movie().enabledMask(), 0u);
		TS_ASSERT(!rig.movie().track(2)->enabled());
	}

	void test_the_box_of_the_movie_places_every_visual_track_in_proportion() {
		for (int r = 1; r < 3; r++) {
			Rig rig(releases()[r]);
			rig.add(kPlayerVideo, "video", true, 128, 96);
			FakePlayer *text = rig.add(kPlayerText, "text", true, 64, 32, 32, 64);
			rig.assemble();
			TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 128, 96));
			TS_ASSERT_EQUALS(text->box(), Common::Rect(32, 64, 96, 96));
			rig.log.clear();

			rig.movie().setBox(Common::Rect(0, 0, 256, 192));

			TS_ASSERT_EQUALS(rig.log.text(), "video.setBox(0, 0, 256, 192), text.setBox(64, 128, 192, 192)");
			TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 256, 192));

			// a box away from the origin moves the tracks with it
			rig.log.clear();
			rig.movie().setBox(Common::Rect(10, 20, 74, 68));
			TS_ASSERT_EQUALS(rig.log.text(), "video.setBox(10, 20, 74, 68), text.setBox(26, 52, 58, 68)");
		}
	}

	void test_a_movie_whose_tracks_do_not_start_at_the_origin_keeps_that_corner() {
		Rig rig(QuickTime::kVersion2_12);
		FakePlayer *video = rig.add(kPlayerVideo, "video", true, 128, 96, 87, 30);
		rig.assemble();

		TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(87, 30, 215, 126));
		TS_ASSERT_EQUALS(video->box(), Common::Rect(87, 30, 215, 126));

		rig.movie().setBox(Common::Rect(0, 0, 128, 96));
		TS_ASSERT_EQUALS(video->box(), Common::Rect(0, 0, 128, 96));
	}

	void test_the_movie_box_of_1_1_is_the_box_of_its_video_track() {
		Rig rig(QuickTime::kVersion1_1);
		FakePlayer *video = rig.add(kPlayerVideo, "video", true, 128, 96, 87, 30);
		rig.assemble();
		TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(87, 30, 215, 126));
		TS_ASSERT_EQUALS(video->box(), Common::Rect(87, 30, 215, 126));

		rig.log.clear();
		rig.movie().setBox(Common::Rect(0, 0, 320, 240));

		TS_ASSERT_EQUALS(rig.log.text(), "video.setBox(0, 0, 320, 240)");
		TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 320, 240));
	}

	void test_the_box_needs_a_visual_track_and_a_box_that_the_release_accepts() {
		Rig sound(QuickTime::kVersion2_12);
		sound.add(kPlayerSound, "sound");
		sound.assemble();
		sound.movie().setBox(Common::Rect(0, 0, 10, 10));
		TS_ASSERT_EQUALS(sound.runtime().getMoviesError(), QuickTimeLegacy::kNoVideoTrackInMovie);
		TS_ASSERT(sound.movie().box().isEmpty());

		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			rig.add(kPlayerVideo, "video", true, 64, 48);
			rig.assemble();

			Common::Rect inverted;
			inverted.left = 10;
			inverted.top = 10;
			inverted.right = 5;
			inverted.bottom = 5;
			rig.movie().setBox(inverted);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidRect);
			TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 64, 48));

			// a box without area is refused by 1.1 only
			Common::Rect empty;
			empty.left = empty.right = 10;
			empty.top = empty.bottom = 10;
			rig.movie().setBox(empty);
			TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), releases()[r] == QuickTime::kVersion1_1 ? QuickTimeLegacy::kInvalidRect : 0);
		}
	}

	void test_the_update_flag_of_the_movie_follows_invalidate() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		TS_ASSERT(!rig.movie().updatePending());

		rig.movie().invalidate();

		TS_ASSERT_EQUALS(rig.log.text(), "video.invalidate()");
		TS_ASSERT(rig.movie().updatePending());
	}

	void test_1_1_updates_nothing_for_a_movie_without_a_video_track() {
		Rig old(QuickTime::kVersion1_1);
		old.add(kPlayerSound, "sound");
		old.assemble();
		old.log.clear();
		old.movie().setActive(true);
		old.log.clear();

		old.movie().invalidate();
		TS_ASSERT_EQUALS(old.runtime().scheduler().alarm(&old.movie()), 1000u);

		Rig current(QuickTime::kVersion2_12);
		current.add(kPlayerSound, "sound");
		current.assemble();
		current.movie().setActive(true);
		current.movie().invalidate();
		TS_ASSERT(current.movie().updatePending());
	}

	void test_the_sticky_error_keeps_the_first_error_the_last_is_cleared_by_reading() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().setActiveSegment(5000, 1);
		rig.movie().setActiveSegment(0, 5000);

		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), QuickTimeLegacy::kInvalidDuration);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesError(), 0);
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), QuickTimeLegacy::kInvalidTime);
		rig.runtime().clearMoviesStickyError();
		TS_ASSERT_EQUALS(rig.runtime().getMoviesStickyError(), 0);
	}

	void test_the_whole_movie_is_marked_as_the_active_segment_by_the_2_releases_that_have_a_video_track() {
		for (int r = 0; r < 3; r++) {
			Rig video(releases()[r]);
			videoAndSound(video);
			TS_ASSERT_EQUALS(video.movie().timeBase().entireMovieActive(), releases()[r] != QuickTime::kVersion1_1);

			Rig sound(releases()[r]);
			sound.add(kPlayerSound, "sound");
			sound.assemble();
			TS_ASSERT(!sound.movie().timeBase().entireMovieActive());
		}
	}

	void test_reading_the_time_at_the_start_of_the_segment_tells_the_video_track() {
		Rig rig(QuickTime::kVersion2_12);
		FakePlayer *video = rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.assemble();
		rig.movie().setActiveSegment(300, 600);
		video->atStartCalls = 0;

		// at the start (the time is clipped to it), or before it: every reader of the time does it
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 300);
		TS_ASSERT_EQUALS(video->atStartCalls, 1);
		rig.movie().isDone();
		TS_ASSERT_EQUALS(video->atStartCalls, 2);

		rig.movie().setCurrentTime(500);
		video->atStartCalls = 0;
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 500);
		TS_ASSERT_EQUALS(video->atStartCalls, 0);
	}

	void test_the_palette_is_reported_once_after_the_picture_that_changed_it() {
		class PaintingPlayer : public FakePlayer {
		public:
			PaintingPlayer(CallLog &log, QuickTimeLegacy::MediaHost &host) : FakePlayer(log, kPlayerVideo, "video"), _host(host), paint(false) {}
			void update() override {
				if (paint) {
					const byte red[3] = {255, 0, 0};
					_host.output().setPalette(red, 1, 1);
					paint = false;
				}
				FakePlayer::update();
			}
			QuickTimeLegacy::MediaHost &_host;
			bool paint;
		};

		Rig rig(QuickTime::kVersion2_12, false, 8);
		PaintingPlayer *player = new PaintingPlayer(rig.log, rig.movie());
		QuickTime::Matrix matrix;
		memset(&matrix, 0, sizeof(matrix));
		QuickTimeLegacy::LegacyTrack *track = new QuickTimeLegacy::LegacyTrack(rig.movie(), player, 1, true, 0, matrix);
		track->setSize(64 << 16, 48 << 16);
		player->visual = true;
		rig.movie().addTrack(track);
		rig.assemble();
		rig.movie().render();
		TS_ASSERT(!rig.movie().paletteChanged());

		rig.movie().setCurrentTime(100);
		player->paint = true;
		rig.movie().render();
		TS_ASSERT(rig.movie().paletteChanged());
		TS_ASSERT_EQUALS(rig.movie().palette()[3], 255);

		rig.movie().setCurrentTime(200);
		rig.movie().render();
		TS_ASSERT(!rig.movie().paletteChanged());
	}

	void test_closing_the_movie_flushes_every_player() {
		CallLog log;
		{
			ManualClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			QuickTimeLegacy::LegacyRuntime *runtime =
				static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
			Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
			QuickTimeLegacy::LegacyMovie *movie = new QuickTimeLegacy::LegacyMovie(*runtime, nullptr, DisposeAfterUse::NO, info);
			QuickTime::Matrix identity;
			memset(&identity, 0, sizeof(identity));
			movie->addTrack(new QuickTimeLegacy::LegacyTrack(*movie, new FakePlayer(log, kPlayerSound, "sound"), 1, true, 0, identity));
			movie->addTrack(new QuickTimeLegacy::LegacyTrack(*movie, new FakePlayer(log, kPlayerVideo, "video"), 2, true, 0, identity));

			delete movie;
			delete runtime;
		}

		TS_ASSERT_EQUALS(log.text(), "video.flush(), sound.flush()");
	}
};
