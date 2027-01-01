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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/resources.h"

// The standard movie controller of the modern engine: the answers of its actions, the keys, the
// mouse and the idle behaviour. The expected values are the answers that the original QuickTime
// engine gave when the same actions and events were sent to its standard controller for a movie of
// 160 by 120 pixels that lasts 1200 units at 600 a second and has a picture every 40 units (the
// numbers of the scrubbing are the ones of its movie of that size).

namespace QuickTimeModernControllerTest {

typedef QuickTimeModernMovieTest::Tracks Tracks;
typedef QuickTimeModern::ModernMovie ModernMovie;
typedef QuickTimeModern::StandardController StandardController;

class AudioHandler : public QuickTimeModernMovieTest::FakeHandler {
public:
	explicit AudioHandler(QuickTimeModernMovieTest::Environment &env) : FakeHandler(env) {}
	QuickTime::OSType mediaType() const override { return MKTAG('f', 'a', 'k', 'a'); }
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == QuickTimeModern::kAudioCharacteristic; }
};

// A track with wired actions: the handler says that it has them and shows nothing
class ActionsHandler : public QuickTimeModernMovieTest::FakeHandler {
public:
	explicit ActionsHandler(QuickTimeModernMovieTest::Environment &env) : FakeHandler(env) {}
	QuickTime::OSType mediaType() const override { return MKTAG('f', 'a', 'k', 'n'); }
	bool hasCharacteristic(QuickTime::OSType characteristic) const override { return characteristic == MKTAG('a', 'c', 't', 'n'); }
};

class ActionsComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	explicit ActionsComponent(QuickTimeModernMovieTest::Environment &env) : _env(env) {}
	QuickTimeModern::MediaHandler *createHandler() override { return new ActionsHandler(_env); }

private:
	QuickTimeModernMovieTest::Environment &_env;
};

class AudioComponent : public QuickTimeModern::MediaHandlerComponent {
public:
	explicit AudioComponent(QuickTimeModernMovieTest::Environment &env) : _env(env) {}
	QuickTimeModern::MediaHandler *createHandler() override { return new AudioHandler(_env); }

private:
	QuickTimeModernMovieTest::Environment &_env;
};

// A movie of one track that shows a picture every 40 units, with a controller that is shown. The
// movie may have a sound track too, and the runtime may have the pictures of the controller (a
// resource pack).
class ControllerWorld {
public:
	explicit ControllerWorld(QuickTime::Version version = QuickTime::kVersion3_0, uint32 width = 160, uint32 height = 120, uint32 duration = 1200,
			bool sound = false, uint depth = 32, QuickTime::ResourcePack *pack = nullptr, uint32 volume = 0x100, bool actions = false)
			: _runtime(nullptr), _movie(nullptr) {
		_options.timeSource = &_clock;
		_options.dropLateFrames = false;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_options.resources = pack;
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));

		QuickTime::ComponentInfo info;
		info.name = "Fake media handler";
		_runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info,
			new QuickTimeModernMovieTest::FakeComponent(_env), QuickTime::kRegisterOwned);
		_runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'a')), info, new AudioComponent(_env),
			QuickTime::kRegisterOwned);

		_runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'n')), info, new ActionsComponent(_env),
			QuickTime::kRegisterOwned);

		_env.knobs[1].frameStep = 40;

		Tracks tracks;
		if (width > 0 && height > 0)
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, duration, 0, width, height));

		if (sound)
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(2, duration, 0, 0, 0, "faka"));

		if (actions)
			tracks.push_back(QuickTimeModernMovieTest::fakeTrack(3, duration, 0, 0, 0, "fakn"));

		_file = QuickTimeModernMovieTest::Rig::file(tracks, duration, 0x10000, volume);
		Common::SeekableReadStream *stream = new Common::MemoryReadStream(_file.data(), _file.size());
		_movie = static_cast<ModernMovie *>(_runtime->openMovie(stream, DisposeAfterUse::YES));
		if (_movie)
			_movie->setControllerVisible(true);
	}

	~ControllerWorld() { delete _runtime; }

	bool opened() const { return _movie != nullptr; }
	QuickTimeModern::ModernRuntime &runtime() { return *_runtime; }
	ModernMovie &movie() { return *_movie; }
	StandardController &controller() { return *_movie->controller(); }
	QuickTimeModernMovieTest::ManualClock &manualClock() { return _clock; }
	QuickTimeModernMovieTest::CallLog &log() { return _env.log; }
	QuickTimeModernMovieTest::Environment &environment() { return _env; }

	template<class T>
	T get(int16 action) {
		T value = T();
		controller().doAction(action, &value);
		return value;
	}

	QuickTime::ComponentResult act(int16 action, intptr value = 0) { return controller().doAction(action, value); }

	QuickTime::ComponentResult goTo(int32 value) {
		QuickTimeModern::ControllerTime target(value, _movie->timeScale());
		return controller().doAction(QuickTimeModern::kActionGoToTime, &target);
	}

	void mouse(Common::EventType type, int x, int y, uint32 flags = 0) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		event.kbd.flags = (byte)flags;
		_movie->handleEvent(event);
	}

	bool key(Common::KeyCode code, int ascii = 0, uint32 flags = 0) {
		Common::Event event;
		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.ascii = (uint16)ascii;
		event.kbd.flags = (byte)flags;
		return _movie->handleEvent(event);
	}

	// A tick is a sixtieth of a second
	void ticks(uint n) { _clock.advance(n * 1000 / 60 + 1); }

private:
	QuickTimeModernMovieTest::ManualClock _clock;
	QuickTimeModernMovieTest::Environment _env;
	QuickTime::Options _options;
	QuickTimeModern::ModernRuntime *_runtime;
	QuickTimeModernMovieTest::Bytes _file;
	ModernMovie *_movie;
};

} // End of namespace QuickTimeModernControllerTest

// A hook that steps the movie the first time a track is tasked
class StepInTask : public QuickTimeModernMovieTest::TaskHook {
public:
	StepInTask(QuickTimeModernControllerTest::ControllerWorld &world) : _world(world), _done(false) {}

	void onTask(uint32 trackId, uint32 flags) override {
		if (_done)
			return;

		_done = true;
		_world.act(QuickTimeModern::kActionStep, 1);
	}

private:
	QuickTimeModernControllerTest::ControllerWorld &_world;
	bool _done;
};

class QuickTimeModernControllerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerTest::ControllerWorld World;
	typedef QuickTimeModern::ControllerTime ControllerTime;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The geometry of the bar: the buttons are 16 pixels wide and overlap by one pixel

	void test_the_bar_of_a_movie_of_160_pixels_has_a_play_button_a_track_and_two_step_buttons() {
		QuickTimeModern::ControllerLayout layout;
		layout.place(Common::Rect(0, 120, 160, 136), 1, false, false);

		TS_ASSERT(layout.element(QuickTimeModern::kElementSpeaker).isEmpty());
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementPlay), Common::Rect(0, 120, 16, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack), Common::Rect(15, 120, 130, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementStepBack), Common::Rect(129, 120, 145, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementStepForward), Common::Rect(144, 120, 160, 136));
		TS_ASSERT(layout.element(QuickTimeModern::kElementSizeBox).isEmpty());
	}

	void test_the_speaker_takes_the_first_place_when_the_movie_has_sound() {
		QuickTimeModern::ControllerLayout layout;
		layout.place(Common::Rect(0, 120, 160, 136), 1, true, false);

		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementSpeaker), Common::Rect(0, 120, 16, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementPlay), Common::Rect(15, 120, 31, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack), Common::Rect(30, 120, 130, 136));
	}

	void test_the_flags_take_buttons_away_and_a_size_box_makes_room_for_itself() {
		QuickTimeModern::ControllerLayout layout;
		layout.place(Common::Rect(0, 0, 160, 16), QuickTimeModern::kFlagSuppressStepButtons | QuickTimeModern::kFlagSuppressSpeakerButton | 1, true, false);
		TS_ASSERT(layout.element(QuickTimeModern::kElementSpeaker).isEmpty());
		TS_ASSERT(layout.element(QuickTimeModern::kElementStepBack).isEmpty());
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack), Common::Rect(15, 0, 160, 16));

		layout.place(Common::Rect(0, 0, 160, 16), 1, false, true);
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementSizeBox), Common::Rect(144, 0, 160, 16));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementStepForward), Common::Rect(129, 0, 145, 16));
	}

	void test_a_narrow_bar_is_all_buttons() {
		QuickTimeModern::ControllerLayout layout;
		layout.place(Common::Rect(0, 17, 33, 33), 1, false, false);

		TS_ASSERT(!layout.hasTrack());
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementPlay), Common::Rect(0, 17, 34, 33));
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(10, 20)), (int)QuickTimeModern::kElementPlay);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(10, 5)), (int)QuickTimeModern::kElementNone);
	}

	// The thumb and the scrubbing: the positions are those of the original controller for the same
	// movie

	void test_the_thumb_stands_where_the_original_puts_it() {
		World world;
		const QuickTimeModern::ControllerBar &bar = world.controller().bar();
		const QuickTimeModern::ControllerLayout &layout = world.controller().layout();

		TS_ASSERT_EQUALS(bar.thumbPosition(layout, 0, 1200), 16);
		TS_ASSERT_EQUALS(bar.thumbPosition(layout, 80, 1200), 23);
		TS_ASSERT_EQUALS(bar.thumbPosition(layout, 480, 1200), 57);
		TS_ASSERT_EQUALS(bar.thumbPosition(layout, 937, 1200), 96);
		TS_ASSERT_EQUALS(bar.thumbPosition(layout, 1200, 1200), 119);
	}

	void test_a_position_on_the_track_is_a_time_as_the_original_maps_it() {
		World world;
		const QuickTimeModern::ControllerBar &bar = world.controller().bar();
		const QuickTimeModern::ControllerLayout &layout = world.controller().layout();

		TS_ASSERT_EQUALS(bar.positionToTime(layout, 15, 1200), 0);
		TS_ASSERT_EQUALS(bar.positionToTime(layout, 22, 1200), 80);
		TS_ASSERT_EQUALS(bar.positionToTime(layout, 57, 1200), 480);
		TS_ASSERT_EQUALS(bar.positionToTime(layout, 97, 1200), 937);
		TS_ASSERT_EQUALS(bar.positionToTime(layout, 126, 1200), 1200);
		TS_ASSERT_EQUALS(bar.positionToTime(layout, 53, 1200), 434);
	}

	// The actions

	void test_a_new_controller_answers_like_the_original_one() {
		World world;

		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeModern::kActionGetVolume), 256);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLooping), 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLoopIsPalindrome), 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetPlaySelection), 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetUseBadge), 0);
		TS_ASSERT_EQUALS(world.get<uint32>(QuickTimeModern::kActionGetFlags), 1u);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetPlayEveryFrame), 0);
		TS_ASSERT_EQUALS(world.get<QuickTime::Fixed>(QuickTimeModern::kActionGetPlayRate), 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetDragEnabled), 0);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);
	}

	void test_the_actions_that_answer_with_a_rectangle_or_a_time_say_that_they_did() {
		World world;

		Common::Rect slider;
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeModern::kActionGetTimeSliderRect, &slider), 1);
		TS_ASSERT_EQUALS(slider, Common::Rect(20, 120, 125, 136));

		ControllerTime begin(7, 7), length(7, 7);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeModern::kActionGetSelectionBegin, &begin), 1);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeModern::kActionGetSelectionDuration, &length), 1);
		TS_ASSERT_EQUALS(begin.value, 0);
		TS_ASSERT_EQUALS(begin.scale, 600);
		TS_ASSERT_EQUALS(length.value, 0);

		byte flag = 9;
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeModern::kActionGetDragEnabled, &flag), 1);

		QuickTimeModern::ControllerTrackUse use;
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeModern::kActionUseTrackForTimeTable, &use), 1);
		TS_ASSERT_EQUALS(use.useIt, 0);
	}

	void test_the_other_actions_answer_false() {
		World world;
		static const int16 actions[] = {1, 2, 3, 4, 9, 10, 65, 100, 0};

		for (uint i = 0; i < ARRAYSIZE(actions); i++) {
			TS_ASSERT_EQUALS(world.act(actions[i], 0), 0);
		}

		TS_ASSERT_EQUALS(world.act(QuickTimeModern::kActionSetVolume, 100), 0);
		TS_ASSERT_EQUALS(world.act(QuickTimeModern::kActionSetLooping, 1), 0);
		TS_ASSERT_EQUALS(world.act(QuickTimeModern::kActionSetKeysEnabled, 1), 0);
		TS_ASSERT_EQUALS(world.act(QuickTimeModern::kActionSetFlags, 0x21), 0);
	}

	void test_the_volume_is_the_volume_of_the_movie_and_may_be_negative() {
		World world;

		world.act(QuickTimeModern::kActionSetVolume, 100);
		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeModern::kActionGetVolume), 100);
		TS_ASSERT_EQUALS(world.movie().volume(), 100);

		world.act(QuickTimeModern::kActionSetVolume, -50);
		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeModern::kActionGetVolume), -50);
	}

	void test_looping_and_palindrome_are_kept_apart() {
		World world;

		world.act(QuickTimeModern::kActionSetLooping, 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLooping), 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLoopIsPalindrome), 0);
		TS_ASSERT_EQUALS(world.movie().loopPolicy().mode(), QuickTime::kLoopNormal);

		world.act(QuickTimeModern::kActionSetLoopIsPalindrome, 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLoopIsPalindrome), 1);
		TS_ASSERT_EQUALS(world.movie().loopPolicy().mode(), QuickTime::kLoopPalindrome);

		// Looping off leaves the palindrome flag where it is, as the original does
		world.act(QuickTimeModern::kActionSetLooping, 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLooping), 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLoopIsPalindrome), 1);
		TS_ASSERT_EQUALS(world.movie().loopPolicy().mode(), QuickTime::kLoopNone);
	}

	// The milliseconds from the first step of a movie that plays every frame to the second one, at
	// a rate (its pictures last 40 units of 600 a second)
	static uint32 stepWait(QuickTime::Version version, int rate) {
		World world(version);
		world.act(QuickTimeModern::kActionSetPlayEveryFrame, 1);
		world.act(QuickTimeModern::kActionPlay, (intptr)(rate << 16));
		world.controller().idle();

		const QuickTime::TimeValue first = world.movie().getCurrentTime();
		uint32 waited = 0;
		while (world.movie().getCurrentTime() == first && waited < 500) {
			world.manualClock().advance(1);
			waited++;
			world.controller().idle();
		}

		return waited;
	}

	void test_a_movie_that_plays_every_frame_shows_a_picture_for_its_duration_over_the_rate() {
		// 4 sixtieths of a second at the normal rate, 2 at twice the rate
		const uint32 normal = stepWait(QuickTime::kVersion4_12, 1);
		const uint32 twice = stepWait(QuickTime::kVersion4_12, 2);

		TS_ASSERT(normal >= 50 && normal <= 67);
		TS_ASSERT(twice >= 16 && twice <= 34);
	}

	void test_the_wait_of_a_very_fast_movie_is_a_sixtieth_of_a_second_from_4_1_2_and_none_at_3_0() {
		// a picture that lasts less than a sixtieth of a second: the next one is due at the next
		// idle at 3.0
		TS_ASSERT_EQUALS(stepWait(QuickTime::kVersion3_0, 8), 1u);
		TS_ASSERT(stepWait(QuickTime::kVersion4_12, 8) >= 10);
	}

	void test_the_switches_and_the_flags_are_kept() {
		World world;

		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetKeysEnabled), 1);
		world.act(QuickTimeModern::kActionSetKeysEnabled, 0);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetKeysEnabled), 0);

		world.act(QuickTimeModern::kActionSetPlaySelection, 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetPlaySelection), 1);
		world.act(QuickTimeModern::kActionSetUseBadge, 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetUseBadge), 1);
		world.act(QuickTimeModern::kActionSetFlags, 0x21);
		TS_ASSERT_EQUALS(world.get<uint32>(QuickTimeModern::kActionGetFlags), 0x21u);
		TS_ASSERT(!world.controller().layout().element(QuickTimeModern::kElementCustom).isEmpty());
	}

	void test_go_to_time_moves_the_movie_and_the_end_of_the_movie_is_the_limit() {
		World world;

		world.goTo(300);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);
		world.goTo(1200);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		world.goTo(99999);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);

		// A time in another time scale is converted
		QuickTimeModern::ControllerTime other(30, 60);
		world.controller().doAction(QuickTimeModern::kActionGoToTime, &other);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);
	}

	void test_steps_follow_the_pictures_and_a_step_of_nothing_is_a_step_forward() {
		World world;

		world.act(QuickTimeModern::kActionStep, 1);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 40);
		world.act(QuickTimeModern::kActionStep, 1);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 80);
		world.act(QuickTimeModern::kActionStep, -1);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 40);
		world.act(QuickTimeModern::kActionStep, 0);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 80);
		world.act(QuickTimeModern::kActionStep, -3);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);
	}

	void test_a_step_that_a_task_asked_for_brings_the_movie_up_to_date_at_once_in_the_first_release() {
		const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int r = 0; r < 3; r++) {
			World world(releases[r]);
			world.movie().setActive(true);
			world.movie().preroll(0, 0x10000);
			StepInTask hook(world);
			world.environment().hook = &hook;
			world.log().clear();

			world.movie().taskMovie(0);
			TS_ASSERT_EQUALS(world.log().countPrefix("t1.task("), r == 0 ? 2u : 1u);
		}
	}

	void test_play_sets_the_rate_and_one_stands_for_the_preferred_rate() {
		World world;

		world.act(QuickTimeModern::kActionPlay, 0x10000);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		TS_ASSERT_EQUALS(world.get<QuickTime::Fixed>(QuickTimeModern::kActionGetPlayRate), 0x10000);

		world.act(QuickTimeModern::kActionPlay, 0);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT_EQUALS(world.get<QuickTime::Fixed>(QuickTimeModern::kActionGetPlayRate), 0);

		world.act(QuickTimeModern::kActionPlay, 1);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		world.act(QuickTimeModern::kActionPlay, 0);

		world.log().clear();
		world.act(QuickTimeModern::kActionPrerollAndPlay, 0x10000);
		TS_ASSERT(world.log().countPrefix("t1.preroll(") > 0);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
	}

	void test_play_at_the_end_of_the_movie_starts_again_from_the_beginning() {
		World world;

		world.goTo(1200);
		world.act(QuickTimeModern::kActionPlay, 0x10000);
		TS_ASSERT(world.movie().getCurrentTime() < 100);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

		// Backwards from the beginning it goes to the end
		world.act(QuickTimeModern::kActionPlay, 0);
		world.goTo(0);
		world.act(QuickTimeModern::kActionPlay, -0x10000);
		TS_ASSERT(world.movie().getCurrentTime() > 1100);
	}

	void test_the_filter_sees_the_actions_first_and_can_take_them() {
		World world;
		struct Filter {
			static bool take(QuickTimeModern::StandardController &, int16 &action, void *, void *refCon) {
				int *count = static_cast<int *>(refCon);
				(*count)++;
				return action == QuickTimeModern::kActionSetVolume;
			}
		};

		int count = 0;
		world.controller().setActionFilter(&Filter::take, &count);
		world.act(QuickTimeModern::kActionSetVolume, 7);
		TS_ASSERT_EQUALS(world.movie().volume(), 256);
		world.act(QuickTimeModern::kActionSetLooping, 1);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetLooping), 1);
		TS_ASSERT(count >= 3);
	}

	// The keys

	void test_the_keys_are_the_ones_of_the_original_controller() {
		World world;

		world.act(QuickTimeModern::kActionSetVolume, 255);
		TS_ASSERT(world.key(Common::KEYCODE_UP));
		TS_ASSERT_EQUALS(world.movie().volume(), 256);
		TS_ASSERT(world.key(Common::KEYCODE_DOWN));
		TS_ASSERT_EQUALS(world.movie().volume(), 192);
		TS_ASSERT(world.key(Common::KEYCODE_DOWN, 0, Common::KBD_SHIFT));
		TS_ASSERT_EQUALS(world.movie().volume(), 128);

		world.goTo(549);
		TS_ASSERT(world.key(Common::KEYCODE_RIGHT));
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 560);
		TS_ASSERT(world.key(Common::KEYCODE_RIGHT, 0, Common::KBD_ALT));
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		TS_ASSERT(world.key(Common::KEYCODE_LEFT, 0, Common::KBD_ALT));
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);

		TS_ASSERT(world.key(Common::KEYCODE_SPACE, ' '));
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		TS_ASSERT(world.key(Common::KEYCODE_SPACE, ' '));
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT(world.key(Common::KEYCODE_RETURN, '\r'));
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		TS_ASSERT(world.key(Common::KEYCODE_RIGHT, 0, Common::KBD_CTRL));
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		TS_ASSERT(world.key(Common::KEYCODE_PERIOD, '.'));
		TS_ASSERT_EQUALS(world.movie().rate(), 0);

		TS_ASSERT(world.key(Common::KEYCODE_ESCAPE));
		TS_ASSERT(!world.key(Common::KEYCODE_a, 'A'));
	}

	void test_the_controller_that_has_its_keys_disabled_leaves_them_to_the_host() {
		World world;

		world.act(QuickTimeModern::kActionSetKeysEnabled, 0);
		TS_ASSERT(!world.key(Common::KEYCODE_SPACE, ' '));
		world.act(QuickTimeModern::kActionSetKeysEnabled, 1);
		world.act(QuickTimeModern::kActionSetControllerKeysEnabled, 0);
		TS_ASSERT(!world.key(Common::KEYCODE_SPACE, ' '));
		world.act(QuickTimeModern::kActionSetControllerKeysEnabled, 1);
		world.act(QuickTimeModern::kActionDeactivate, 0);
		TS_ASSERT(!world.key(Common::KEYCODE_SPACE, ' '));
	}

	// The mouse

	void test_a_press_on_a_step_button_steps_and_a_held_button_repeats_faster_and_faster() {
		World world;

		world.mouse(Common::EVENT_LBUTTONDOWN, 150, 128);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 40);
		TS_ASSERT_EQUALS(world.controller().pressedElement(), (int)QuickTimeModern::kElementStepForward);

		// Nothing happens until the wait of a double click, less one step of 7, has passed: 25
		// ticks
		world.ticks(10);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 40);
		world.ticks(16);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 80);

		// Then after 18, 11, 4 and 2 ticks
		world.ticks(19);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 120);
		world.ticks(12);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 160);

		world.mouse(Common::EVENT_LBUTTONUP, 150, 128);
		TS_ASSERT_EQUALS(world.controller().pressedElement(), (int)QuickTimeModern::kElementNone);
		world.ticks(30);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 160);
	}

	void test_the_play_button_starts_the_movie_and_stops_one_that_plays() {
		World world;

		world.mouse(Common::EVENT_LBUTTONDOWN, 8, 128);
		world.mouse(Common::EVENT_LBUTTONUP, 8, 128);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

		world.mouse(Common::EVENT_LBUTTONDOWN, 8, 128);
		world.mouse(Common::EVENT_LBUTTONUP, 8, 128);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
	}

	void test_a_press_beyond_the_picture_is_not_for_the_controller() {
		World world;
		Common::Event event;
		event.type = Common::EVENT_LBUTTONDOWN;
		event.mouse = Common::Point(250, 60);

		TS_ASSERT(!world.movie().handleEvent(event));
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		event.mouse = Common::Point(50, 128);
		TS_ASSERT(world.movie().handleEvent(event));
		event.type = Common::EVENT_LBUTTONUP;
		TS_ASSERT(world.movie().handleEvent(event));

		// A press on the picture is a press on the movie, which the controller takes
		event.type = Common::EVENT_LBUTTONDOWN;
		event.mouse = Common::Point(50, 60);
		TS_ASSERT(world.movie().handleEvent(event));
	}

	void test_dragging_the_thumb_moves_the_movie_the_way_the_original_does() {
		World world;

		// A press on the thumb does not move it; a move of 10 pixels to the right is a move of the
		// thumb by 6 (the part of the pointer beyond the thumb and half of the dead zone), the
		// later moves are counted from where the thumb stands then
		world.mouse(Common::EVENT_LBUTTONDOWN, 20, 128);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);
		world.mouse(Common::EVENT_MOUSEMOVE, 30, 128);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 80);
		world.controller().idle();
		world.mouse(Common::EVENT_MOUSEMOVE, 60, 128);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 480);
		world.controller().idle();
		world.mouse(Common::EVENT_MOUSEMOVE, 129, 128);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		world.mouse(Common::EVENT_MOUSEMOVE, 60, 128);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 434);
		world.mouse(Common::EVENT_LBUTTONUP, 60, 128);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
	}

	void test_a_press_on_the_track_goes_to_that_time_and_a_pointer_far_from_the_bar_takes_it_back() {
		World world;

		world.mouse(Common::EVENT_LBUTTONDOWN, 100, 128);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 937);
		world.controller().idle();
		world.mouse(Common::EVENT_MOUSEMOVE, 100, 60);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);
		world.mouse(Common::EVENT_LBUTTONUP, 100, 60);
	}

	void test_a_movie_that_plays_plays_on_after_the_thumb_is_let_go() {
		World world;

		world.act(QuickTimeModern::kActionPlay, 0x10000);
		world.mouse(Common::EVENT_LBUTTONDOWN, 100, 128);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		world.mouse(Common::EVENT_LBUTTONUP, 100, 128);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
	}

	// The idle behaviour

	void test_the_thumb_of_a_movie_that_plays_moves_every_thirty_ticks_and_not_sooner() {
		World world;

		world.controller().idle();
		TS_ASSERT_EQUALS(world.controller().thumbTime(), 0);

		// A play takes the time of its start for the half second that follows
		world.act(QuickTimeModern::kActionPlay, 0x10000);
		world.ticks(10);
		world.controller().idle();
		TS_ASSERT(world.movie().getCurrentTime() > 90);
		TS_ASSERT_EQUALS(world.controller().thumbTime(), 0);

		world.ticks(25);
		world.controller().idle();
		TS_ASSERT(world.controller().thumbTime() > 300);
		const QuickTime::TimeValue seen = world.controller().thumbTime();

		world.ticks(10);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.controller().thumbTime(), seen);
	}

	void test_a_go_to_time_of_the_controller_moves_the_thumb_at_the_next_idle() {
		World world;

		world.controller().idle();
		world.goTo(300);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.controller().thumbTime(), 300);
	}

	void test_a_controller_stops_a_movie_that_played_to_its_end() {
		World world;

		world.act(QuickTimeModern::kActionPlay, 0x10000);
		world.goTo(1200);
		world.controller().idle();
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
	}

	// The newest release places its parts in slots of 16 pixels, each 17 pixels wide

	void test_the_502_release_places_its_buttons_in_slots_of_17_pixels() {
		QuickTimeModern::ControllerLayout layout;
		layout.placeSlots(Common::Rect(0, 120, 160, 136), 1, false, false);

		TS_ASSERT(layout.element(QuickTimeModern::kElementSpeaker).isEmpty());
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementPlay), Common::Rect(0, 120, 17, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack), Common::Rect(16, 120, 128, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementStepBack), Common::Rect(127, 120, 144, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementStepForward), Common::Rect(143, 120, 160, 136));
		TS_ASSERT(layout.hasThumb());

		layout.placeSlots(Common::Rect(0, 120, 160, 136), 1, true, false);
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementSpeaker), Common::Rect(0, 120, 17, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementPlay), Common::Rect(16, 120, 33, 136));
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack), Common::Rect(32, 120, 128, 136));
	}

	void test_a_track_of_32_pixels_or_less_has_no_thumb_in_the_502_release() {
		QuickTimeModern::ControllerLayout layout;
		layout.placeSlots(Common::Rect(0, 0, 80, 16), 1, false, false);
		TS_ASSERT(layout.hasTrack());
		TS_ASSERT(layout.element(QuickTimeModern::kElementTrack).width() <= 32);
		TS_ASSERT(!layout.hasThumb());

		layout.placeSlots(Common::Rect(0, 0, 97, 16), 1, false, false);
		TS_ASSERT_EQUALS(layout.element(QuickTimeModern::kElementTrack).width(), 49);
		TS_ASSERT(layout.hasThumb());
	}

	// The answers that differ between the releases

	void test_the_time_slider_is_the_track_less_half_a_thumb_at_each_end() {
		World w3(QuickTime::kVersion3_0);
		World w4(QuickTime::kVersion4_12);
		World w5(QuickTime::kVersion5_02);
		Common::Rect slider;

		w3.controller().doAction(QuickTimeModern::kActionGetTimeSliderRect, &slider);
		TS_ASSERT_EQUALS(slider, Common::Rect(20, 120, 125, 136));
		w4.controller().doAction(QuickTimeModern::kActionGetTimeSliderRect, &slider);
		TS_ASSERT_EQUALS(slider, Common::Rect(21, 120, 124, 136));
		w5.controller().doAction(QuickTimeModern::kActionGetTimeSliderRect, &slider);
		TS_ASSERT_EQUALS(slider, Common::Rect(22, 120, 122, 136));
	}

	void test_the_actions_for_chapters_and_the_restart_exist_from_the_412_release() {
		World w3(QuickTime::kVersion3_0);
		World w4(QuickTime::kVersion4_12);

		QuickTimeModern::ControllerChapterTime chapter;
		TS_ASSERT_EQUALS(w3.controller().doAction(QuickTimeModern::kActionGetChapterTime, &chapter), 0);
		TS_ASSERT_EQUALS(w4.controller().doAction(QuickTimeModern::kActionGetChapterTime, &chapter), 1);
		TS_ASSERT_EQUALS(chapter.start.value, -1);

		QuickTimeModern::ControllerChapter indexed;
		indexed.number = 1;
		w4.controller().doAction(QuickTimeModern::kActionGetIndChapter, &indexed);
		TS_ASSERT_EQUALS(indexed.start, -1);
		TS_ASSERT_EQUALS(indexed.name[0], 0);

		// A restart goes to the time and plays at the rate that the movie had, which is none: it
		// stands there
		w4.goTo(100);
		QuickTimeModern::ControllerRestart restart;
		w4.controller().doAction(QuickTimeModern::kActionRestartAtTime, &restart);
		TS_ASSERT_EQUALS(w4.movie().getCurrentTime(), 0);
		TS_ASSERT_EQUALS(w4.movie().rate(), 0);
		restart.startTime = 200;
		restart.rate = 0x10000;
		w4.controller().doAction(QuickTimeModern::kActionRestartAtTime, &restart);
		TS_ASSERT_EQUALS(w4.movie().rate(), 0x10000);
	}

	void test_only_the_502_release_tells_whether_the_movie_is_active() {
		World w4(QuickTime::kVersion4_12);
		World w5(QuickTime::kVersion5_02);

		TS_ASSERT_EQUALS(w4.get<byte>(QuickTimeModern::kActionGetMovieActive), 0);
		TS_ASSERT_EQUALS(w5.get<byte>(QuickTimeModern::kActionGetMovieActive), 1);
		w5.act(QuickTimeModern::kActionDeactivate);
		TS_ASSERT_EQUALS(w5.get<byte>(QuickTimeModern::kActionGetMovieActive), 0);
	}

	// The volume slider that the speaker pops up

	void test_the_volume_slider_keeps_the_volume_until_the_pointer_moves_and_gives_it_back_outside() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		world.movie().setPopupInSurface(false);

		// A press on the speaker leaves the volume alone
		world.mouse(Common::EVENT_LBUTTONDOWN, 8, 128);
		TS_ASSERT_EQUALS(world.movie().volume(), 128);
		world.mouse(Common::EVENT_MOUSEMOVE, 8, 118);
		TS_ASSERT_EQUALS(world.movie().volume(), 171);

		// Far to the right of the slider, the volume is the one that it was
		world.mouse(Common::EVENT_MOUSEMOVE, 100, 118);
		TS_ASSERT_EQUALS(world.movie().volume(), 128);
		world.mouse(Common::EVENT_MOUSEMOVE, 20, 118);
		TS_ASSERT_EQUALS(world.movie().volume(), 171);
		world.mouse(Common::EVENT_LBUTTONUP, 20, 118);
		TS_ASSERT_EQUALS(world.movie().volume(), 171);
	}

	void test_the_speaker_mutes_the_movie_while_the_option_key_holds_it() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 200);

		world.mouse(Common::EVENT_LBUTTONDOWN, 8, 128, Common::KBD_ALT);
		TS_ASSERT_EQUALS(world.movie().volume(), -200);
		world.mouse(Common::EVENT_MOUSEMOVE, 60, 128, Common::KBD_ALT);
		TS_ASSERT_EQUALS(world.movie().volume(), 200);
		world.mouse(Common::EVENT_MOUSEMOVE, 8, 128, Common::KBD_ALT);
		TS_ASSERT_EQUALS(world.movie().volume(), -200);
		world.mouse(Common::EVENT_LBUTTONUP, 8, 128, Common::KBD_ALT);
		TS_ASSERT_EQUALS(world.movie().volume(), -200);
	}

	// What the bar draws again

	void test_a_part_that_is_drawn_again_goes_to_the_end_of_the_list_and_looks_count() {
		QuickTimeModern::ControllerRedrawList list;
		list.add(QuickTimeModern::kElementTrack);
		list.add(QuickTimeModern::kElementPlay, QuickTimeModern::ControllerRedrawList::kLookHeld);
		list.add(QuickTimeModern::kElementTrack);
		TS_ASSERT_EQUALS(list.count, 2);
		TS_ASSERT_EQUALS(list.parts[0], (int)QuickTimeModern::kElementPlay);
		TS_ASSERT_EQUALS(list.parts[1], (int)QuickTimeModern::kElementTrack);

		// The same part drawn at rest is another entry than the part held down
		list.add(QuickTimeModern::kElementPlay);
		TS_ASSERT_EQUALS(list.count, 3);
		TS_ASSERT_EQUALS(list.looks[0], (uint8)QuickTimeModern::ControllerRedrawList::kLookHeld);
		TS_ASSERT_EQUALS(list.looks[2], (uint8)QuickTimeModern::ControllerRedrawList::kLookNormal);
	}

	void test_the_thumb_moves_redraw_the_track_only_from_the_412_release() {
		World w3(QuickTime::kVersion3_0);
		World w4(QuickTime::kVersion4_12);

		w3.goTo(600);
		w3.controller().idle();
		w4.goTo(600);
		w4.controller().idle();
		TS_ASSERT_EQUALS(w3.controller().redrawn().count, 0);
		TS_ASSERT_EQUALS(w4.controller().redrawn().count, 1);
		TS_ASSERT_EQUALS(w4.controller().redrawn().parts[0], (int)QuickTimeModern::kElementTrack);
	}

	void test_without_the_pictures_of_the_pack_the_bar_is_plain_and_still_has_its_parts() {
		World world;

		TS_ASSERT(!world.controller().bar().hasPictures());
		const Graphics::Surface *surface = world.movie().render();
		TS_ASSERT(surface != nullptr);
		TS_ASSERT_EQUALS(surface->h, 136);
		TS_ASSERT(!world.controller().layout().element(QuickTimeModern::kElementPlay).isEmpty());
	}

	// The calls that the component manager forwards

	void test_the_calls_by_selector_do_the_actions_and_answer_what_the_host_asks() {
		World world;
		QuickTimeModern::StandardController &controller = world.controller();

		int16 volume = 0;
		QuickTimeModern::ControllerCallAction call(QuickTimeModern::kActionGetVolume, &volume);
		TS_ASSERT_EQUALS(controller.dispatch(nullptr, 9, &call), 0);
		TS_ASSERT_EQUALS(volume, 256);

		Common::Rect bounds;
		TS_ASSERT_EQUALS(controller.dispatch(nullptr, 16, &bounds), 0);
		TS_ASSERT_EQUALS(bounds, Common::Rect(0, 120, 160, 136));
		TS_ASSERT_EQUALS(controller.dispatch(nullptr, 15, nullptr), 1);

		const bool hide = false;
		controller.dispatch(nullptr, 14, const_cast<bool *>(&hide));
		TS_ASSERT_EQUALS(controller.dispatch(nullptr, 15, nullptr), 0);
		TS_ASSERT(world.movie().controllerRect().isEmpty());

		uint32 info = 0xFFFFFFFF;
		controller.dispatch(nullptr, 37, &info);
		TS_ASSERT_EQUALS(info, 0u);

		// A selector that the controller does not have is refused
		TS_ASSERT(controller.dispatch(nullptr, 38, nullptr) != 0);
		TS_ASSERT(controller.dispatch(nullptr, 60, nullptr) != 0);
	}

	// The bar in the picture of the movie

	void test_the_picture_of_a_movie_with_a_controller_is_taller_by_the_bar() {
		World world;
		const Graphics::Surface *surface = world.movie().render();

		TS_ASSERT(surface != nullptr);
		TS_ASSERT_EQUALS(surface->w, 160);
		TS_ASSERT_EQUALS(surface->h, 136);
		TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 120, 160, 136));
		TS_ASSERT(world.movie().controllerVisible());

		world.movie().setControllerVisible(false);
		surface = world.movie().render();
		TS_ASSERT_EQUALS(surface->h, 120);
		TS_ASSERT(world.movie().controllerRect().isEmpty());
	}

	void test_a_movie_without_a_picture_is_the_bar_alone_with_a_speaker() {
		World world(QuickTime::kVersion3_0, 0, 0, 1200, true);
		const Graphics::Surface *surface = world.movie().render();

		TS_ASSERT(surface != nullptr);
		TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 0, 160, 16));
		TS_ASSERT_EQUALS(surface->w, 160);
		TS_ASSERT_EQUALS(surface->h, 16);
		TS_ASSERT(!world.controller().layout().element(QuickTimeModern::kElementSpeaker).isEmpty());
		TS_ASSERT_EQUALS(world.get<uint32>(QuickTimeModern::kActionGetFlags), 1u);
	}

	void test_the_controller_of_a_movie_says_it_can_do_the_selectors_that_it_answers_and_no_other() {
		World world;
		const StandardControllerRef &controller = world.controller();

		static const int16 answered[] = {4, 7, 8, 9, 14, 15, 16, 20, 22, 25, 26, 27, 28, 37, 45, 46};
		for (uint i = 0; i < ARRAYSIZE(answered); i++)
			TS_ASSERT(controller.canDo(answered[i]));

		// What the component that opens the controller answers, the setting of the movie, is not the controller's
		TS_ASSERT(!controller.canDo(2));
		TS_ASSERT(!controller.canDo(3));
		TS_ASSERT(!controller.canDo(6));
		TS_ASSERT(!controller.canDo(0));
		TS_ASSERT(!controller.canDo(1));
		TS_ASSERT(!controller.canDo(5));
		TS_ASSERT(!controller.canDo(38));
		TS_ASSERT(!controller.canDo(39));
		TS_ASSERT(!controller.canDo(49));
		TS_ASSERT(!controller.canDo(50));
		TS_ASSERT(!controller.canDo(51));
		TS_ASSERT(controller.canDo(-1));
		TS_ASSERT(!controller.canDo(-5));
	}

private:
	typedef QuickTimeModern::StandardController StandardControllerRef;
};

#endif
