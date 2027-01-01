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

// Runtime::task() against a manual clock: which movies are updated, in which order the tracks are,
// when a movie asks to be updated again, and what the controller of each release does when a movie
// runs past its active segment. The expectations come from the toolbox and the controllers of the
// original.

using namespace QuickTimeLegacyTest;
using QuickTimeLegacy::kPlayerMusic;
using QuickTimeLegacy::kPlayerSound;
using QuickTimeLegacy::kPlayerText;
using QuickTimeLegacy::kPlayerVideo;

class QuickTimeLegacySchedulerTestSuite : public CxxTest::TestSuite {
	static const QuickTime::Version *releases() {
		static const QuickTime::Version all[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		return all;
	}

	static FakePlayer *videoAndSound(Rig &rig) {
		FakePlayer *video = rig.add(kPlayerVideo, "video", true, 128, 96);
		rig.add(kPlayerSound, "sound");
		rig.assemble();
		rig.log.clear();
		return video;
	}

	// A second movie in the runtime of a rig, with a video and a sound track named after it
	class Second {
	public:
		Second(Rig &rig, const char *videoName, const char *soundName) {
			_info.reset(new QuickTime::MovieInfo());
			_info->timeScale = 600;
			_info->duration = 2400;
			_info->preferredRate = 0x10000;
			_info->preferredVolume = 0x100;
			memset(&_info->matrix, 0, sizeof(_info->matrix));
			_info->matrix.m[0][0] = 0x10000;
			_info->matrix.m[1][1] = 0x10000;
			_info->matrix.m[2][2] = 0x40000000;

			_movie = new QuickTimeLegacy::LegacyMovie(rig.runtime(), nullptr, DisposeAfterUse::NO, _info);
			QuickTime::Matrix matrix = _info->matrix;
			QuickTimeLegacy::LegacyTrack *video =
				new QuickTimeLegacy::LegacyTrack(*_movie, new FakePlayer(rig.log, kPlayerVideo, videoName), 1, true, 0, matrix);
			video->setSize(64 << 16, 48 << 16);
			static_cast<FakePlayer *>(video->player())->visual = true;
			_movie->addTrack(video);
			_movie->addTrack(new QuickTimeLegacy::LegacyTrack(*_movie, new FakePlayer(rig.log, kPlayerSound, soundName), 2, true, 0, matrix));
			_movie->finishAssembly(0);
		}

		~Second() { delete _movie; }

		QuickTimeLegacy::LegacyMovie &movie() { return *_movie; }

	private:
		Common::SharedPtr<QuickTime::MovieInfo> _info;
		QuickTimeLegacy::LegacyMovie *_movie;
	};

public:
	void test_a_task_updates_only_the_movies_that_are_active() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.size(), 0u);

		rig.movie().setActive(true);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");

		rig.movie().setActive(false);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.size(), 0u);
	}

	void test_the_tracks_are_updated_in_the_order_of_the_toolbox_and_the_first_enabled_sound_track_owns_the_sound() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerSound, "silent", false);
		rig.add(kPlayerSound, "owner");
		rig.add(kPlayerSound, "second");
		rig.add(kPlayerMusic, "music");
		rig.add(kPlayerText, "text", true, 64, 16, 0, 96);
		rig.add(kPlayerVideo, "video", true, 64, 96);
		rig.assemble();
		rig.movie().setActive(true);
		rig.log.clear();

		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), text.update(), music.update(), owner.update()");
	}

	void test_every_scheduled_movie_is_updated_in_slot_order_and_a_freed_slot_is_taken_again() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		Second second(rig, "video2", "sound2");
		rig.log.clear();

		rig.movie().setActive(true);
		second.movie().setActive(true);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update(), video2.update(), sound2.update()");

		// the first movie leaves and comes back: it has the first free slot again
		rig.movie().setActive(false);
		rig.movie().setActive(true);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update(), video2.update(), sound2.update()");

		// the second leaves: the first one stays in its slot, and a third would take the freed slot
		second.movie().setActive(false);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
	}

	void test_1_1_updates_the_video_and_then_the_sound() {
		Rig rig(QuickTime::kVersion1_1);
		videoAndSound(rig);
		rig.movie().setActive(true);
		rig.log.clear();

		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
	}

	void test_the_next_update_of_an_active_movie_is_the_deadline_of_the_release() {
		const uint32 deadlines[] = {50, 35, 35};
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().setActive(true);
			TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1000u);

			rig.runtime().task();

			// the alarm that had run out was consumed, and the task asked for the next one
			TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1000u + deadlines[r]);
			TS_ASSERT_EQUALS(rig.runtime().scheduler().nextAlarm(), 1000u + deadlines[r]);
		}
	}

	void test_the_host_can_change_the_deadline() {
		QuickTime::Options options;
		ManualClock clock;
		options.timeSource = &clock;
		options.taskBudgetMs = 20;
		QuickTimeLegacy::LegacyRuntime *runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
		info->timeScale = 600;
		info->duration = 2400;
		QuickTimeLegacy::LegacyMovie *movie = new QuickTimeLegacy::LegacyMovie(*runtime, nullptr, DisposeAfterUse::NO, info);
		movie->setActive(true);

		runtime->task();

		TS_ASSERT_EQUALS(runtime->scheduler().alarm(movie), 1020u);
		delete movie;
		delete runtime;
	}

	void test_the_alarm_is_the_start_of_the_next_sample_when_that_comes_before_the_deadline() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			FakePlayer *video = videoAndSound(rig);
			video->hasBoundary = true;
			video->boundary = 20; // 33 ms after the start at 600 units a second
			rig.movie().start();

			rig.runtime().task();

			// min(boundary + 1 ms, now + deadline, now + 500)
			TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1034u);

			// a boundary that is farther than the deadline does not move the alarm past it
			rig.clock.set(2000);
			video->boundary = 900;
			rig.runtime().task();
			const uint32 deadline = releases()[r] == QuickTime::kVersion1_1 ? 50 : 35;
			TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 2000u + deadline);
		}
	}

	void test_the_alarm_reads_the_time_only_when_the_video_track_has_a_sample_in_progress() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			FakePlayer *video = videoAndSound(rig);
			rig.movie().start();
			video->atStartCalls = 0;

			// no sample in progress: the time is not read, which would tell the video track that
			// the movie is at its start
			rig.movie().scheduleUpdate(0);
			TS_ASSERT_EQUALS(video->atStartCalls, 0);

			video->hasBoundary = true;
			video->boundary = 20;
			rig.movie().scheduleUpdate(0);
			TS_ASSERT_EQUALS(video->atStartCalls, 1);
		}
	}

	void test_the_alarm_never_asks_for_more_than_500_ms_and_an_earlier_alarm_stays() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setActive(true);
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1035u);

		rig.movie().scheduleUpdate(0xFFFFFFFFu);
		TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1035u);

		rig.runtime().scheduler().remove(&rig.movie());
		rig.runtime().scheduler().add(&rig.movie());
		rig.movie().scheduleUpdate(0xFFFFFFFFu);
		TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1500u);
	}

	void test_a_movie_that_has_run_out_of_its_segment_asks_for_the_deadline() {
		Rig rig(QuickTime::kVersion2_12);
		FakePlayer *video = videoAndSound(rig);
		video->hasBoundary = true;
		video->boundary = 20;
		rig.movie().start();
		rig.clock.set(6000);

		rig.runtime().task();

		TS_ASSERT(rig.movie().isDone());
		TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 6035u);
	}

	void test_a_task_does_not_wait_for_the_alarm() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setActive(true);
		rig.runtime().task();
		rig.log.clear();

		// the alarm is at 1035 and the clock is at 1000: the task runs anyway, and the alarm that
		// was not due stays
		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
		TS_ASSERT_EQUALS(rig.runtime().scheduler().alarm(&rig.movie()), 1035u);
	}

	void test_an_update_of_the_movie_fills_what_the_tracks_leave_uncovered_with_the_background() {
		Rig rig(QuickTime::kVersion2_12);
		rig.add(kPlayerVideo, "video", true, 64, 48);
		rig.add(kPlayerText, "text", true, 32, 48, 96, 0);
		rig.assemble();
		rig.movie().setActive(true);
		TS_ASSERT_EQUALS(rig.movie().box(), Common::Rect(0, 0, 128, 48));

		// something drew in the gap between the two tracks; the update of the movie clears it, and
		// only it
		QuickTimeLegacy::MovieOutput &output = rig.movie().output();
		const uint32 background = output.background();
		output.fill(Common::Rect(60, 0, 100, 48), 0);
		rig.runtime().task();
		TS_ASSERT_EQUALS(*(const uint32 *)output.surface().getBasePtr(80, 10), 0u);

		rig.movie().invalidate();
		rig.runtime().task();
		TS_ASSERT_EQUALS(*(const uint32 *)output.surface().getBasePtr(80, 10), background);
		TS_ASSERT_EQUALS(*(const uint32 *)output.surface().getBasePtr(62, 10), 0u); // the video covers it
		TS_ASSERT(!rig.movie().updatePending());
	}

	void test_rendering_a_stopped_movie_runs_one_forced_task_that_does_not_activate_it() {
		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().setCurrentTime(300);
			TS_ASSERT(rig.movie().needsRender());
			rig.log.clear();

			rig.movie().render();

			TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
			TS_ASSERT(!rig.movie().isActive());
			TS_ASSERT(!rig.runtime().scheduler().isScheduled(&rig.movie()));
			TS_ASSERT_EQUALS(rig.runtime().scheduler().nextAlarm(), 0u);

			rig.log.clear();
			rig.movie().render();
			TS_ASSERT_EQUALS(rig.log.size(), 0u);
		}
	}

	void test_rendering_an_active_movie_leaves_the_update_to_the_task() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setActive(true);
		rig.movie().setCurrentTime(300);
		rig.log.clear();

		rig.movie().render();

		TS_ASSERT_EQUALS(rig.log.size(), 0u);
	}

	void test_a_movie_that_is_not_done_is_not_looped() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().start();
		rig.movie().setLoop(QuickTime::kLoopNormal);
		rig.clock.advance(1000);
		rig.log.clear();

		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
	}

	void test_the_loop_goes_back_to_the_beginning_with_the_calls_of_the_controller_of_the_release() {
		const char *expected[] = {
			"video.update(), sound.update(), video.restart(0), sound.restart(0), video.update(), sound.update(), sound.preroll(0, 65536)",
			("video.update(), sound.update(), video.restart(0), sound.restart(0), sound.preroll(0, 65536), video.update(), sound.update(), "
			"sound.preroll(0, 65536)"),
			"video.update(), sound.update(), video.restart(0), sound.restart(0), video.update(), sound.update()"
		};

		for (int r = 0; r < 3; r++) {
			Rig rig(releases()[r]);
			videoAndSound(rig);
			rig.movie().start();
			rig.movie().setLoop(QuickTime::kLoopNormal);
			rig.clock.set(5100);
			rig.log.clear();

			rig.runtime().task();

			TS_ASSERT_EQUALS(rig.log.text(), expected[r]);
			TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 0);
			TS_ASSERT_EQUALS(rig.movie().rate(), 0x10000);
		}
	}

	void test_a_looped_movie_that_plays_backwards_goes_to_its_end() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setCurrentTime(100);
		rig.movie().setRate(-0x10000);
		rig.movie().setActive(true);
		rig.movie().setLoop(QuickTime::kLoopNormal);
		rig.clock.advance(500);

		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 2400);
		TS_ASSERT_EQUALS(rig.movie().rate(), -0x10000);
	}

	void test_a_palindrome_turns_around_at_both_ends_and_prepares_the_sound_before_playing_forward_again() {
		const QuickTime::Version versions[] = {QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (int r = 0; r < 2; r++) {
			Rig rig(versions[r]);
			videoAndSound(rig);
			rig.movie().start();
			rig.movie().setLoop(QuickTime::kLoopPalindrome);

			rig.clock.set(5100);
			rig.runtime().task();
			TS_ASSERT_EQUALS(rig.movie().rate(), -0x10000);
			TS_ASSERT(!rig.movie().isDone());

			// the movie plays back to its start and turns again; with the loop hint of 2.12 the
			// preroll is only a mark
			rig.clock.advance(4100);
			rig.log.clear();
			rig.runtime().task();
			TS_ASSERT_EQUALS(rig.movie().rate(), 0x10000);
			TS_ASSERT_EQUALS(rig.log.count("sound.preroll(0, 65536)"), versions[r] == QuickTime::kVersion2_01 ? 1u : 0u);
		}
	}

	void test_without_a_loop_the_movie_stays_at_its_end_and_a_stopped_one_is_left_alone() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().start();
		rig.clock.set(5100);
		rig.runtime().task();

		TS_ASSERT(rig.movie().isDone());
		TS_ASSERT_EQUALS(rig.movie().rate(), 0x10000);

		rig.movie().stop();
		rig.movie().setLoop(QuickTime::kLoopNormal);
		rig.movie().setCurrentTime(2400);
		rig.movie().setActive(true);
		rig.log.clear();
		rig.runtime().task();
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 2400);
		TS_ASSERT_EQUALS(rig.log.count("video.restart(0)"), 0u);
	}

	void test_the_loop_follows_the_active_segment() {
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);
		rig.movie().setActiveSegment(600, 600);
		rig.movie().setCurrentTime(600);
		rig.movie().start();
		rig.movie().setLoop(QuickTime::kLoopNormal);
		rig.clock.advance(3000);

		rig.runtime().task();

		// 600 + 1.8 s of movie time is past the segment end of 1200: the loop goes back to the
		// start of the segment
		TS_ASSERT_EQUALS(rig.movie().getCurrentTime(), 600);
	}

	void test_the_first_task_after_start_matches_the_events_of_the_host_entry() {
		// start = the preferred rate, then active; the first task finds the tracks as they were
		// left by the restart
		Rig rig(QuickTime::kVersion2_12);
		videoAndSound(rig);

		rig.movie().start();
		rig.clock.advance(100);
		rig.log.clear();
		rig.runtime().task();

		TS_ASSERT_EQUALS(rig.log.text(), "video.update(), sound.update()");
		TS_ASSERT(rig.movie().getCurrentTime() > 55 && rig.movie().getCurrentTime() < 65);
	}

	void test_the_time_a_task_sees_is_one_reading_for_every_track() {
		// A live clock that moves each time it is read: a task has to hand its tracks the same
		// reading
		class CountingClock : public QuickTime::Clock {
		public:
			CountingClock() : _now(1000) {}
			uint32 millis() override { return _now++; }
			uint32 _now;
		};

		class WatchingPlayer : public FakePlayer {
		public:
			WatchingPlayer(CallLog &log, PlayerKind kind, const char *name, QuickTimeLegacy::MediaHost &host, uint32 *seen)
					: FakePlayer(log, kind, name), _host(host), _seen(seen) {}
			void update() override {
				*_seen = _host.playState().now;
				FakePlayer::update();
			}
			QuickTimeLegacy::MediaHost &_host;
			uint32 *_seen;
		};

		CountingClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		QuickTimeLegacy::LegacyRuntime *runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
		info->timeScale = 600;
		info->duration = 2400;
		QuickTimeLegacy::LegacyMovie *movie = new QuickTimeLegacy::LegacyMovie(*runtime, nullptr, DisposeAfterUse::NO, info);
		CallLog log;
		QuickTime::Matrix identity;
		memset(&identity, 0, sizeof(identity));
		uint32 videoSeen = 0;
		uint32 soundSeen = 0;
		movie->addTrack(new QuickTimeLegacy::LegacyTrack(*movie, new WatchingPlayer(log, kPlayerVideo, "video", *movie, &videoSeen), 1, true, 0, identity));
		movie->addTrack(new QuickTimeLegacy::LegacyTrack(*movie, new WatchingPlayer(log, kPlayerSound, "sound", *movie, &soundSeen), 2, true, 0, identity));
		movie->setActive(true);

		runtime->task();

		TS_ASSERT_EQUALS(videoSeen, soundSeen);
		TS_ASSERT(videoSeen >= 1000);
		delete movie;
		delete runtime;
	}

	void test_with_late_frames_dropped_the_tracks_read_the_live_clock() {
		class CountingClock : public QuickTime::Clock {
		public:
			CountingClock() : _now(1000) {}
			uint32 millis() override { return _now++; }
			uint32 _now;
		};

		for (int drop = 0; drop < 2; drop++) {
			CountingClock clock;
			QuickTime::Options options;
			options.timeSource = &clock;
			options.dropLateFrames = drop != 0;
			QuickTimeLegacy::LegacyRuntime *runtime =
				static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
			Common::SharedPtr<QuickTime::MovieInfo> info(new QuickTime::MovieInfo());
			info->timeScale = 600;
			info->duration = 2400;
			QuickTimeLegacy::LegacyMovie *movie = new QuickTimeLegacy::LegacyMovie(*runtime, nullptr, DisposeAfterUse::NO, info);

			movie->beginTask(5);
			TS_ASSERT_EQUALS(movie->playState().now == 5u, drop == 0);
			movie->endTask();

			delete movie;
			delete runtime;
		}
	}
};
