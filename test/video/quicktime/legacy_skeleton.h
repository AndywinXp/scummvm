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

#include "common/endian.h"
#include "common/memstream.h"

#include "video/quicktime/legacy/media.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/runtime.h"

class QuickTimeLegacySkeletonTestSuite : public CxxTest::TestSuite {
	class ManualClock : public QuickTime::Clock {
	public:
		ManualClock() : _now(0) {}
		uint32 millis() override { return _now; }
		void advance(uint32 ms) { _now += ms; }
		uint32 _now;
	};

	/**
	 * A player that does nothing: only the kind and the enabled flag matter to
	 * the movie.
	 */
	class FakePlayer : public QuickTimeLegacy::MediaPlayer {
	public:
		FakePlayer(QuickTimeLegacy::PlayerKind kind, bool enabled) : _kind(kind), _enabled(enabled) {}
		QuickTimeLegacy::PlayerKind kind() const override { return _kind; }
		QuickTime::OSType mediaType() const override {
			switch (_kind) {
			case QuickTimeLegacy::kPlayerVideo:
				return MKTAG('v', 'i', 'd', 'e');
			case QuickTimeLegacy::kPlayerText:
				return MKTAG('t', 'e', 'x', 't');
			default:
				return MKTAG('s', 'o', 'u', 'n');
			}
		}
		bool enabled() const override { return _enabled; }
		void setActive(bool active) override {}
		void restart(QuickTime::TimeValue time) override {}
		void setRate(QuickTime::Fixed rate) override {}
		QuickTime::ComponentResult preroll(QuickTime::TimeValue time, QuickTime::Fixed rate) override { return QuickTime::kNoErr; }
		void update() override {}

	private:
		QuickTimeLegacy::PlayerKind _kind;
		bool _enabled;
	};

	static QuickTimeLegacy::LegacyRuntime *createLegacy(QuickTime::Version version, const QuickTime::Options &options) {
		return static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, options));
	}

	static void addTrack(QuickTimeLegacy::LegacyMovie &movie, QuickTimeLegacy::PlayerKind kind, bool enabled, uint32 id) {
		QuickTime::Matrix matrix;
		memset(&matrix, 0, sizeof(matrix));
		movie.addTrack(new QuickTimeLegacy::LegacyTrack(movie, new FakePlayer(kind, enabled), id, enabled, 0, matrix));
	}

public:
	void test_the_three_legacy_releases_create_a_runtime() {
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(versions[i], QuickTime::Options());
			TS_ASSERT(runtime != nullptr);
			if (!runtime)
				continue;
			TS_ASSERT_EQUALS(runtime->version(), versions[i]);
			delete runtime;
		}
	}

	void test_the_runtime_carries_the_release_it_was_made_for() {
		QuickTime::Runtime *old = QuickTime::Runtime::create(QuickTime::kVersion1_1, QuickTime::Options());
		QuickTime::Runtime *current = QuickTime::Runtime::create(QuickTime::kVersion2_12, QuickTime::Options());
		TS_ASSERT_EQUALS(old->version(), QuickTime::kVersion1_1);
		TS_ASSERT_EQUALS(current->version(), QuickTime::kVersion2_12);
		delete old;
		delete current;
	}

	void test_open_movie_does_not_crash_without_a_movie() {
		const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTime::Runtime *runtime = QuickTime::Runtime::create(versions[i], options);
			TS_ASSERT(runtime->openMovie(nullptr, DisposeAfterUse::NO) == nullptr);
			Common::MemoryReadStream *stream = new Common::MemoryReadStream((const byte *)"not a movie", 11);
			TS_ASSERT(runtime->openMovie(stream, DisposeAfterUse::YES) == nullptr);
			runtime->task();
			delete runtime;
		}
	}

	void test_the_time_source_of_the_options_is_used() {
		ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion2_12, options);
		clock.advance(1234);
		TS_ASSERT_EQUALS(runtime->timeSource().millis(), 1234u);
		delete runtime;
	}

	void test_the_budget_is_the_release_value_unless_the_host_overrides_it() {
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion1_1, QuickTime::Options());
		TS_ASSERT_EQUALS(runtime->scheduler().budgetMs(), 50u);
		delete runtime;
		QuickTime::Options options;
		options.taskBudgetMs = 20;
		runtime = createLegacy(QuickTime::kVersion1_1, options);
		TS_ASSERT_EQUALS(runtime->scheduler().budgetMs(), 20u);
		delete runtime;
	}

	void test_the_update_order_of_a_task() {
		uint count = 0;
		const QuickTimeLegacy::PlayerStep *steps = QuickTimeLegacy::playerSteps(QuickTimeLegacy::kOpTask, count);
		TS_ASSERT_EQUALS(count, 6u);
		const QuickTimeLegacy::PlayerKind expected[] = {QuickTimeLegacy::kPlayerVideo, QuickTimeLegacy::kPlayerText, QuickTimeLegacy::kPlayerMpeg,
			QuickTimeLegacy::kPlayerSprite, QuickTimeLegacy::kPlayerMusic, QuickTimeLegacy::kPlayerSound};
		for (uint i = 0; i < count && i < ARRAYSIZE(expected); i++)
			TS_ASSERT_EQUALS(steps[i].kind, expected[i]);
		TS_ASSERT(steps[5].firstEnabledOnly);
	}

	void test_every_operation_has_an_order() {
		for (int op = 0; op < QuickTimeLegacy::kOpCount; op++) {
			uint count = 0;
			const QuickTimeLegacy::PlayerStep *steps = QuickTimeLegacy::playerSteps((QuickTimeLegacy::MovieOperation)op, count);
			TS_ASSERT(steps != nullptr);
			TS_ASSERT(count > 0);
		}
	}

	void test_a_movie_keeps_its_tracks_in_the_toolbox_order_and_updates_in_the_task_order() {
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion2_12, QuickTime::Options());
		{
			QuickTimeLegacy::LegacyMovie movie(*runtime, nullptr, DisposeAfterUse::NO, Common::SharedPtr<QuickTime::MovieInfo>());
			addTrack(movie, QuickTimeLegacy::kPlayerSound, false, 1);
			addTrack(movie, QuickTimeLegacy::kPlayerSound, true, 2);
			addTrack(movie, QuickTimeLegacy::kPlayerVideo, true, 3);
			addTrack(movie, QuickTimeLegacy::kPlayerText, true, 4);

			TS_ASSERT_EQUALS(movie.trackCount(), 4u);
			TS_ASSERT_EQUALS(movie.track(0)->mediaType(), MKTAG('v', 'i', 'd', 'e'));
			TS_ASSERT_EQUALS(movie.track(1)->mediaType(), MKTAG('t', 'e', 'x', 't'));
			TS_ASSERT_EQUALS(movie.track(2)->mediaType(), MKTAG('s', 'o', 'u', 'n'));
			TS_ASSERT_EQUALS(movie.track(3)->mediaType(), MKTAG('s', 'o', 'u', 'n'));
			Common::Array<QuickTimeLegacy::MediaPlayer *> task = movie.players(QuickTimeLegacy::kOpTask);
			TS_ASSERT_EQUALS(task.size(), 3u);
			if (task.size() == 3) {
				TS_ASSERT_EQUALS(task[0]->kind(), QuickTimeLegacy::kPlayerVideo);
				TS_ASSERT_EQUALS(task[1]->kind(), QuickTimeLegacy::kPlayerText);
				TS_ASSERT_EQUALS(task[2]->kind(), QuickTimeLegacy::kPlayerSound);
				TS_ASSERT(task[2]->enabled());
			}
			TS_ASSERT_EQUALS(movie.players(QuickTimeLegacy::kOpSetActive).size(), 2u);
			TS_ASSERT_EQUALS(movie.players(QuickTimeLegacy::kOpDataSize).size(), 4u);
		}
		delete runtime;
	}

	void test_the_scheduler_keeps_the_earlier_alarm_and_reuses_the_first_free_slot() {
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion2_12, QuickTime::Options());
		QuickTimeLegacy::LegacyScheduler &scheduler = runtime->scheduler();
		{
			QuickTimeLegacy::LegacyMovie first(*runtime, nullptr, DisposeAfterUse::NO, Common::SharedPtr<QuickTime::MovieInfo>());
			QuickTimeLegacy::LegacyMovie second(*runtime, nullptr, DisposeAfterUse::NO, Common::SharedPtr<QuickTime::MovieInfo>());

			TS_ASSERT(!scheduler.isScheduled(&first));
			TS_ASSERT(scheduler.add(&first));
			TS_ASSERT(scheduler.add(&second));
			TS_ASSERT(scheduler.isScheduled(&second));
			TS_ASSERT_EQUALS(scheduler.nextAlarm(), 0u);

			TS_ASSERT(scheduler.setAlarm(&second, 500));
			TS_ASSERT(scheduler.setAlarm(&first, 700));
			TS_ASSERT(scheduler.setAlarm(&first, 900)); // a later request does not move the alarm
			TS_ASSERT_EQUALS(scheduler.alarm(&first), 700u);
			TS_ASSERT_EQUALS(scheduler.nextAlarm(), 500u);

			scheduler.remove(&second);
			TS_ASSERT(!scheduler.setAlarm(&second, 100));
			TS_ASSERT_EQUALS(scheduler.nextAlarm(), 700u);

			// the freed slot is the first one taken again, and it starts without an alarm
			scheduler.remove(&first);
			TS_ASSERT(scheduler.add(&second));
			TS_ASSERT(scheduler.add(&first));
			TS_ASSERT_EQUALS(scheduler.alarm(&first), 0u);
		}
		delete runtime;
	}

	void test_the_sticky_error_keeps_the_first_error() {
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion2_12, QuickTime::Options());
		runtime->setError(-2010);
		runtime->setError(-2015);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), -2015);
		TS_ASSERT_EQUALS(runtime->getMoviesError(), 0);
		TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), -2010);
		runtime->clearMoviesStickyError();
		TS_ASSERT_EQUALS(runtime->getMoviesStickyError(), 0);
		delete runtime;
	}

	void test_the_legacy_toolbox_has_no_track_setters() {
		QuickTimeLegacy::LegacyRuntime *runtime = createLegacy(QuickTime::kVersion2_12, QuickTime::Options());
		{
			QuickTimeLegacy::LegacyMovie movie(*runtime, nullptr, DisposeAfterUse::NO, Common::SharedPtr<QuickTime::MovieInfo>());
			addTrack(movie, QuickTimeLegacy::kPlayerVideo, true, 1);
			movie.track(0)->setLayer(3);
			TS_ASSERT_EQUALS(runtime->getMoviesError(), -2053);
			TS_ASSERT_EQUALS(movie.track(0)->layer(), 0);
		}
		delete runtime;
	}
};
