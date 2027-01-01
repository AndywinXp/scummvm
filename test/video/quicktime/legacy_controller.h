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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/legacy_movie_fakes.h"

#include "video/quicktime/legacy/controller.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

// The standard movie controller of QuickTime 1.1, 2.01 and 2.12: where the parts of the bar are,
// what the actions answer, what the mouse and the keys do and how the three releases differ. The
// numbers are the ones that the original QuickTime engine gave for a movie of 160 by 120 pixels
// that lasts 1200 units at 600 a second and has a picture every 40 units.

namespace QuickTimeLegacyControllerTest {

using namespace QuickTimeLegacyTest;
using namespace QuickTimeTestAtoms;

typedef QuickTimeLegacy::StandardController StandardController;
typedef QuickTimeLegacy::LegacyMovie LegacyMovie;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};

// A movie of 160 by 120 pixels with its controller shown (the grow box on, as the original gives it
// unless the host takes it away)
class World {
public:
	explicit World(QuickTime::Version version, bool sound = false, bool picture = true, uint32 duration = 1200, uint depth = 32,
			QuickTime::ResourcePack *pack = nullptr, bool showController = true) : _runtime(nullptr), _movie(nullptr) {
		_options.timeSource = &_clock;
		_options.resources = pack;
		_options.dropLateFrames = false;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, _options));

		Common::Array<TrackSpec> tracks;
		if (picture) {
			TrackSpec video = videoTrack(duration / 40, 40);
			video.width = 160;
			video.height = 120;
			video.duration = duration;
			video.descriptions[0] = videoDescription("rle ", 160, 120, 24);
			tracks.push_back(video);
		}

		if (sound) {
			TrackSpec audio = soundTrack(22050 * duration / 600, 2205, 22050);
			audio.id = 2;
			audio.duration = duration;
			tracks.push_back(audio);
		}

		_file = movieFile(600, duration, tracks, 20000);
		_movie = static_cast<LegacyMovie *>(_runtime->openMovie(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::NO));
		if (_movie) {
			// The header of the file has a current time and a selection; the tests start from the
			// beginning
			_movie->setCurrentTime(0);
			_movie->setSelection(0, 0);
			if (showController) {
				_movie->setControllerVisible(true);
				Common::Rect growBox(0, 0, 1024, 768);
				controller().doAction(QuickTimeLegacy::kActionSetGrowBoxBounds, &growBox);
				controller().doAction(QuickTimeLegacy::kActionPlay, (intptr)0);
				controller().activate(true);
			}
		}
	}

	~World() {
		if (_movie)
			_runtime->closeMovie(_movie);

		delete _runtime;
	}

	bool opened() const { return _movie != nullptr; }
	QuickTimeLegacy::LegacyRuntime &runtime() { return *_runtime; }
	LegacyMovie &movie() { return *_movie; }
	StandardController &controller() { return *_movie->controller(); }
	ManualClock &manualClock() { return _clock; }

	QuickTime::ComponentResult act(int16 action, intptr value = 0) { return controller().doAction(action, value); }

	QuickTime::ComponentResult goTo(uint32 time) {
		QuickTimeLegacy::ControllerTime target(time, 600);
		return controller().doAction(QuickTimeLegacy::kActionGoToTime, &target);
	}

	template<class T>
	T get(int16 action) {
		T value = T();
		controller().doAction(action, &value);
		return value;
	}

	// The bar starts at the bottom of the picture of the movie, 120 rows down
	void mouse(Common::EventType type, int x, int y, uint32 flags = 0) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		event.kbd.flags = (byte)flags;
		_movie->handleEvent(event);
	}

	void press(int x, int y, uint32 flags = 0) { mouse(Common::EVENT_LBUTTONDOWN, x, y, flags); }
	void move(int x, int y, uint32 flags = 0) { mouse(Common::EVENT_MOUSEMOVE, x, y, flags); }
	void release(int x, int y, uint32 flags = 0) { mouse(Common::EVENT_LBUTTONUP, x, y, flags); }

	bool key(Common::KeyCode code, uint32 flags = 0, bool up = false) {
		Common::Event event;
		event.type = up ? Common::EVENT_KEYUP : Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.flags = (byte)flags;
		return _movie->handleEvent(event);
	}

private:
	ManualClock _clock;
	QuickTime::Options _options;
	QuickTimeLegacy::LegacyRuntime *_runtime;
	Bytes _file;
	LegacyMovie *_movie;
};

} // End of namespace QuickTimeLegacyControllerTest

class QuickTimeLegacyControllerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacyControllerTest::World World;
	typedef QuickTimeLegacy::ControllerTime ControllerTime;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// Where the parts of the bar are: they are 18 pixels wide and overlap by one

	void test_the_bar_of_a_movie_of_160_pixels_has_six_parts_when_it_has_a_grow_box() {
		QuickTimeLegacy::ControllerLayout layout;
		TS_ASSERT_EQUALS(layout.place(160, 18, 18, 0, true), 0);

		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartVolume), Common::Rect(1, 1, 17, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartPlay), Common::Rect(18, 1, 34, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartSlider), Common::Rect(35, 1, 108, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartStepBack), Common::Rect(109, 1, 125, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartStepForward), Common::Rect(126, 1, 142, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartGrowBox), Common::Rect(143, 1, 159, 17));
		for (int part = 0; part < QuickTimeLegacy::kPartCount; part++)
			TS_ASSERT(layout.shown(part));
	}

	void test_without_a_grow_box_the_slider_takes_its_place_and_the_steps_move_right() {
		QuickTimeLegacy::ControllerLayout layout;
		TS_ASSERT_EQUALS(layout.place(160, 18, 18, 0, false), 0);

		TS_ASSERT(!layout.shown(QuickTimeLegacy::kPartGrowBox));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartSlider), Common::Rect(35, 1, 125, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartStepBack), Common::Rect(126, 1, 142, 17));
		TS_ASSERT_EQUALS(layout.client(QuickTimeLegacy::kPartStepForward), Common::Rect(143, 1, 159, 17));
	}

	void test_a_narrower_bar_leaves_parts_out_in_the_order_of_the_layouts() {
		QuickTimeLegacy::ControllerLayout layout;
		static const struct {
			int width;
			int number;
			bool steps;
		} widths[] = {{121, 0, true}, {120, 1, false}, {87, 1, false}, {86, 2, false}, {70, 2, false}, {69, 3, false}};

		for (uint i = 0; i < ARRAYSIZE(widths); i++) {
			TS_ASSERT_EQUALS(layout.place(widths[i].width, 18, 18, 0, true), widths[i].number);
			TS_ASSERT_EQUALS(layout.shown(QuickTimeLegacy::kPartStepBack), widths[i].steps);
		}
	}

	void test_a_bar_that_is_too_narrow_for_any_layout_keeps_the_last_one() {
		QuickTimeLegacy::ControllerLayout layout;
		TS_ASSERT_EQUALS(layout.place(100, 18, 18, 0, true), 1);

		const Common::Rect play = layout.rect(QuickTimeLegacy::kPartPlay);
		TS_ASSERT_EQUALS(layout.place(17, 18, 18, 0, true), -1);
		TS_ASSERT_EQUALS(layout.number(), 1);
		TS_ASSERT_EQUALS(layout.rect(QuickTimeLegacy::kPartPlay), play);
	}

	void test_the_flags_take_the_steps_and_the_speaker_away() {
		QuickTimeLegacy::ControllerLayout layout;
		layout.place(160, 18, 18, QuickTimeLegacy::kFlagNoStepButtons, true);
		TS_ASSERT(!layout.shown(QuickTimeLegacy::kPartStepBack));
		TS_ASSERT(!layout.shown(QuickTimeLegacy::kPartStepForward));
		TS_ASSERT(layout.shown(QuickTimeLegacy::kPartVolume));

		layout.place(160, 18, 18, QuickTimeLegacy::kFlagNoVolume, true);
		TS_ASSERT(!layout.shown(QuickTimeLegacy::kPartVolume));
		TS_ASSERT(layout.shown(QuickTimeLegacy::kPartStepBack));
	}

	void test_a_press_finds_the_part_whose_inside_holds_it_and_nothing_on_a_frame() {
		QuickTimeLegacy::ControllerLayout layout;
		layout.place(160, 18, 18, 0, true);

		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(9, 9)), (int)QuickTimeLegacy::kPartVolume);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(26, 9)), (int)QuickTimeLegacy::kPartPlay);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(60, 9)), (int)QuickTimeLegacy::kPartSlider);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(117, 9)), (int)QuickTimeLegacy::kPartStepBack);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(134, 9)), (int)QuickTimeLegacy::kPartStepForward);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(151, 9)), (int)QuickTimeLegacy::kPartGrowBox);

		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(0, 9)), (int)QuickTimeLegacy::kPartNone);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(34, 9)), (int)QuickTimeLegacy::kPartNone);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(60, 0)), (int)QuickTimeLegacy::kPartNone);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(60, 17)), (int)QuickTimeLegacy::kPartNone);
		TS_ASSERT_EQUALS(layout.hitTest(Common::Point(160, 9)), (int)QuickTimeLegacy::kPartNone);
	}

	void test_the_track_of_the_slider_is_narrower_than_the_slider_by_the_margins() {
		QuickTimeLegacy::ControllerBar bar(QuickTime::kVersion2_12, 18, nullptr);

		TS_ASSERT_EQUALS(bar.metrics().thumbWidth, 10);
		TS_ASSERT_EQUALS(bar.trackWidth(75), 64);
		TS_ASSERT_EQUALS(bar.thumbPosition(64, 0, 1200), 0);
		TS_ASSERT_EQUALS(bar.thumbPosition(64, 600, 1200), 32);
		TS_ASSERT_EQUALS(bar.thumbPosition(64, 1200, 1200), 64);
		TS_ASSERT_EQUALS(bar.positionToTime(64, 32, 1200), 600u);
		TS_ASSERT_EQUALS(bar.positionToTime(64, 64, 1200), 1200u);
		TS_ASSERT_EQUALS(bar.positionToTime(64, 1, 1200), 18u);
	}

	void test_the_volume_slider_has_its_knob_higher_the_louder_the_movie() {
		QuickTimeLegacy::ControllerBar bar(QuickTime::kVersion2_12, 18, nullptr);

		TS_ASSERT(bar.knobPosition(255) < bar.knobPosition(0));
		TS_ASSERT_EQUALS(bar.knobPosition(-255), bar.knobPosition(255));
		TS_ASSERT_EQUALS(bar.metrics().panelWidth, 20);
		TS_ASSERT_EQUALS(bar.metrics().panelHeight, 90);
	}

	// The bar in the picture of the movie

	void test_a_shown_controller_puts_its_bar_under_the_picture_and_a_hidden_one_does_not() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			TS_ASSERT(world.movie().controllerVisible());
			TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 120, 160, 138));
			const Graphics::Surface *shown = world.movie().render();
			TS_ASSERT_EQUALS(shown->w, 160);
			TS_ASSERT_EQUALS(shown->h, 138);

			world.movie().setControllerVisible(false);
			TS_ASSERT(!world.movie().controllerVisible());
			TS_ASSERT(world.movie().controllerRect().isEmpty());
			const Graphics::Surface *hidden = world.movie().render();
			TS_ASSERT_EQUALS(hidden->h, 120);

			world.movie().setControllerVisible(true);
			TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 120, 160, 138));
		}
	}

	void test_a_movie_without_a_picture_is_the_bar_alone_ten_buttons_wide() {
		World world(QuickTime::kVersion2_12, true, false);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 0, 180, 18));
		const Graphics::Surface *picture = world.movie().render();
		TS_ASSERT_EQUALS(picture->w, 180);
		TS_ASSERT_EQUALS(picture->h, 18);
	}

	void test_the_bar_is_drawn_again_only_when_it_would_look_different() {
		World world(QuickTime::kVersion2_12, true);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		TS_ASSERT(world.movie().needsRender());
		world.movie().render();
		TS_ASSERT(!world.controller().needsDraw());

		world.goTo(600);
		TS_ASSERT(world.controller().needsDraw());
		world.movie().render();
		TS_ASSERT(!world.controller().needsDraw());

		world.act(QuickTimeLegacy::kActionSetVolume, 100);
		TS_ASSERT(world.controller().needsDraw());
	}

	// The colours of the bar do not depend on the display: it is drawn as a picture that is
	// converted to the format of the display

	static void bar(World &world, Common::Array<byte> &rgb) {
		const Graphics::Surface *picture = world.movie().render();
		const Common::Rect area = world.movie().controllerRect();
		rgb.clear();
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++) {
				uint32 pixel = 0;
				if (picture->format.bytesPerPixel == 4)
					pixel = *(const uint32 *)picture->getBasePtr(x, y);
				else if (picture->format.bytesPerPixel == 3)
					pixel = READ_LE_UINT24(picture->getBasePtr(x, y));
				else
					pixel = *(const uint16 *)picture->getBasePtr(x, y);

				byte red, green, blue;
				picture->format.colorToRGB(pixel, red, green, blue);
				rgb.push_back(red);
				rgb.push_back(green);
				rgb.push_back(blue);
			}
		}
	}

	void test_the_bar_has_the_same_colours_on_displays_of_24_and_32_bits_and_rounds_them_to_5_bits_on_15() {
		World full(QuickTime::kVersion2_12, true, true, 1200, 32);
		World packed(QuickTime::kVersion2_12, true, true, 1200, 24);
		World small(QuickTime::kVersion2_12, true, true, 1200, 15);
		TS_ASSERT(full.opened() && packed.opened() && small.opened());
		if (!full.opened() || !packed.opened() || !small.opened())
			return;

		Common::Array<byte> rgb32, rgb24, rgb15;
		full.goTo(600);
		packed.goTo(600);
		small.goTo(600);
		bar(full, rgb32);
		bar(packed, rgb24);
		bar(small, rgb15);

		TS_ASSERT_EQUALS(rgb32.size(), 160u * 18u * 3u);
		TS_ASSERT(rgb32 == rgb24);
		TS_ASSERT_EQUALS(rgb15.size(), rgb32.size());
		for (uint i = 0; i < rgb32.size() && i < rgb15.size(); i++) {
			const byte high = rgb32[i] >> 3;
			if (rgb15[i] != (byte)((high << 3) | (high >> 2))) {
				TSM_ASSERT_EQUALS("the byte of the bar", (int)rgb15[i], (int)((high << 3) | (high >> 2)));
				break;
			}
		}
	}

	void test_a_bar_without_the_pictures_of_the_original_is_plain_and_the_look_of_the_state_is_kept() {
		World world(QuickTime::kVersion2_12, true);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		// without the pictures the thumb and the symbols are missing, but the selection is still a
		// black bar on the track
		Common::Array<byte> before, selected;
		bar(world, before);
		ControllerTime begin(100, 600), length(200, 600);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &begin);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &length);
		bar(world, selected);

		TS_ASSERT_EQUALS(before.size(), selected.size());
		TS_ASSERT(before.size() == 160u * 18u * 3u);
		TS_ASSERT(before != selected);

		// the frame of a part is black and the face is the grey of the system
		const Graphics::Surface *picture = world.movie().render();
		byte red, green, blue;
		picture->format.colorToRGB(*(const uint32 *)picture->getBasePtr(60, 120), red, green, blue);
		TS_ASSERT_EQUALS((int)red, 0);
		picture->format.colorToRGB(*(const uint32 *)picture->getBasePtr(60, 124), red, green, blue);
		TS_ASSERT_EQUALS((int)red, 192);
	}

	// The actions

	void test_play_and_stop_set_the_rate_and_the_info_bit_of_the_controller() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			TS_ASSERT_EQUALS(world.controller().info() & QuickTimeLegacy::kInfoIsPlaying, 0u);
			world.act(QuickTimeLegacy::kActionPlay, 0x10000);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			TS_ASSERT_EQUALS(world.controller().info() & QuickTimeLegacy::kInfoIsPlaying, (uint32)QuickTimeLegacy::kInfoIsPlaying);

			world.act(QuickTimeLegacy::kActionPlay, 0);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			TS_ASSERT_EQUALS(world.controller().info() & QuickTimeLegacy::kInfoIsPlaying, 0u);
		}
	}

	void test_playing_backwards_from_the_start_begins_at_the_end() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionPlay, -0x10000);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		TS_ASSERT_EQUALS(world.movie().rate(), -0x10000);
	}

	void test_going_to_a_time_after_the_end_is_refused_and_leaves_the_movie_alone() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			TS_ASSERT_EQUALS(world.goTo(300), 0);
			TS_ASSERT_EQUALS(world.goTo(5000), (QuickTime::ComponentResult)0x8002);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);
			TS_ASSERT_EQUALS(world.goTo(1200), 0);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		}
	}

	void test_the_volume_is_clamped_to_plus_or_minus_256_and_read_back() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionSetVolume, 100);
		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeLegacy::kActionGetVolume), 100);
		world.act(QuickTimeLegacy::kActionSetVolume, 999);
		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeLegacy::kActionGetVolume), 256);
		world.act(QuickTimeLegacy::kActionSetVolume, -999);
		TS_ASSERT_EQUALS(world.get<int16>(QuickTimeLegacy::kActionGetVolume), -256);
	}

	void test_the_first_release_has_no_volume_for_a_movie_without_a_sound_track() {
		World old(QuickTime::kVersion1_1);
		World newer(QuickTime::kVersion2_01);
		TS_ASSERT(old.opened() && newer.opened());
		if (!old.opened() || !newer.opened())
			return;

		TS_ASSERT_EQUALS(old.get<int16>(QuickTimeLegacy::kActionGetVolume), 0);
		TS_ASSERT_EQUALS(newer.get<int16>(QuickTimeLegacy::kActionGetVolume), 256);
	}

	void test_a_flag_is_answered_in_two_bytes_by_the_old_releases_and_four_by_the_last() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.act(QuickTimeLegacy::kActionSetLooping, 1);
			byte answer[8];
			memset(answer, 0xAA, sizeof(answer));
			world.controller().doAction(QuickTimeLegacy::kActionGetLooping, answer);
			TS_ASSERT_EQUALS(answer[0], 1);
			TS_ASSERT_EQUALS(answer[1], 0);
			TS_ASSERT_EQUALS(answer[2], r == 2 ? 0 : 0xAA);
			TS_ASSERT_EQUALS(answer[3], r == 2 ? 0 : 0xAA);
			TS_ASSERT_EQUALS(answer[4], 0xAA);
			TS_ASSERT_EQUALS((int)(world.controller().info() & QuickTimeLegacy::kInfoIsLooping), (int)QuickTimeLegacy::kInfoIsLooping);
		}
	}

	void test_the_flags_of_the_controller_are_kept_as_given() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionSetFlags, QuickTimeLegacy::kFlagNoStepButtons | QuickTimeLegacy::kFlagNoVolume);
		TS_ASSERT_EQUALS(world.get<uint32>(QuickTimeLegacy::kActionGetFlags), 6u);
		TS_ASSERT(!world.controller().layout().shown(QuickTimeLegacy::kPartStepBack));
		TS_ASSERT(!world.controller().layout().shown(QuickTimeLegacy::kPartVolume));
	}

	void test_a_step_goes_to_the_next_picture_and_a_step_back_to_the_one_before() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.goTo(300);
			world.act(QuickTimeLegacy::kActionStep, 1);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320);
			world.act(QuickTimeLegacy::kActionStep, 3);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 440);
			world.act(QuickTimeLegacy::kActionStep, -2);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 360);
		}
	}

	void test_a_step_stops_a_movie_that_plays() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionPlay, 0x10000);
		world.act(QuickTimeLegacy::kActionStep, 1);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT_EQUALS(world.controller().info() & QuickTimeLegacy::kInfoIsPlaying, 0u);
	}

	void test_the_selection_is_a_begin_and_a_duration_inside_the_movie() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		ControllerTime begin(100, 600), length(200, 600), outside(5000, 600);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &begin), 0);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &length), 0);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &outside), (QuickTime::ComponentResult)0x8002);
		TS_ASSERT_EQUALS(world.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &outside), (QuickTime::ComponentResult)0x8002);

		QuickTime::TimeValue start = 0, duration = 0;
		world.movie().getSelection(start, duration);
		TS_ASSERT_EQUALS(start, 100);
		TS_ASSERT_EQUALS(duration, 200);
	}

	void test_a_selection_is_not_set_in_the_movie_by_the_first_release() {
		World world(QuickTime::kVersion1_1);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		QuickTime::TimeValue start = 7, duration = 7;
		world.movie().getSelection(start, duration);
		const QuickTime::TimeValue startBefore = start, durationBefore = duration;

		ControllerTime begin(100, 600), length(200, 600);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &begin);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &length);

		world.movie().getSelection(start, duration);
		TS_ASSERT_EQUALS(start, startBefore);
		TS_ASSERT_EQUALS(duration, durationBefore);

		World later(QuickTime::kVersion2_01);
		TS_ASSERT(later.opened());
		if (!later.opened())
			return;

		later.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &begin);
		later.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &length);
		later.movie().getSelection(start, duration);
		TS_ASSERT_EQUALS(start, 100);
		TS_ASSERT_EQUALS(duration, 200);
	}

	void test_the_rectangle_of_the_thumb_is_answered_from_the_second_release_on() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.goTo(600);
			Common::Rect thumb(7, 7, 7, 7);
			world.controller().doAction(QuickTimeLegacy::kActionGetTimeSliderRect, &thumb);
			if (r == 0) {
				TS_ASSERT_EQUALS(thumb, Common::Rect(7, 7, 7, 7));
			} else {
				TS_ASSERT_EQUALS(thumb, Common::Rect(35 + 32 - 1, 120 + 1, 35 + 32 - 1 + 10, 120 + 1 + 18));
			}
		}
	}

	// The component protocol: no selector can be asked for, and a number that is too high is a bad
	// selector

	void test_a_selector_is_never_said_to_be_implemented_and_a_high_one_is_refused() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			for (int selector = 0; selector < 30; selector++)
				TS_ASSERT(!world.controller().canDo((int16)selector));

			const uint count = r == 0 ? 22 : 24;
			TS_ASSERT_EQUALS(world.controller().selectorCount(), count);
			TS_ASSERT_EQUALS(world.controller().dispatch(nullptr, (int16)count, nullptr), QuickTime::kBadComponentSelector);
			TS_ASSERT_EQUALS(world.controller().dispatch(nullptr, 99, nullptr), QuickTime::kBadComponentSelector);
			TS_ASSERT_EQUALS(world.controller().dispatch(nullptr, -1, nullptr), QuickTime::kBadComponentSelector);
		}
	}

	// The mouse

	void test_a_press_on_the_play_button_starts_the_movie_and_a_second_one_stops_it() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.press(26, 129);
			TS_ASSERT_EQUALS(world.controller().capturedPart(), (int)QuickTimeLegacy::kPartPlay);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			world.release(26, 129);
			TS_ASSERT_EQUALS(world.controller().capturedPart(), (int)QuickTimeLegacy::kPartNone);

			world.press(26, 129);
			world.release(26, 129);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
		}
	}

	void test_the_step_buttons_step_once_and_repeat_after_half_a_second_while_they_are_held() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.goTo(300);
			world.press(134, 129);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320);

			// 400 ms: not yet
			for (int i = 0; i < 4; i++) {
				world.manualClock().advance(100);
				world.controller().idle();
			}
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320);

			// the fifth turn is at 500 ms; from then on one step for each turn of the loop
			for (int i = 0; i < 3; i++) {
				world.manualClock().advance(100);
				world.controller().idle();
			}
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320 + 3 * 40);

			world.release(134, 129);
			world.manualClock().advance(100);
			world.controller().idle();
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320 + 3 * 40);
		}
	}

	void test_the_thumb_follows_the_pointer_over_the_slider_and_the_movie_goes_where_it_goes() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			// the slider is 73 pixels wide inside its frame, its track 64: a pixel is 18.75 units
			world.press(35 + 5 + 32, 129);
			TS_ASSERT_EQUALS(world.controller().capturedPart(), (int)QuickTimeLegacy::kPartSlider);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 600);

			world.move(35 + 5 + 64, 129);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);

			// far above the slider: the movie goes back to where it was when the thumb was taken
			world.move(35 + 5 + 10, 100);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);

			world.move(35 + 5 + 16, 129);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);

			world.release(35 + 5 + 16, 129);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);
		}
	}

	void test_a_press_on_the_slider_with_shift_makes_a_selection_up_to_the_pointer() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.goTo(0);
		world.controller().setModifiers(Common::KBD_SHIFT);
		world.press(35 + 5 + 32, 129, Common::KBD_SHIFT);
		world.release(35 + 5 + 32, 129, Common::KBD_SHIFT);

		QuickTime::TimeValue start = 0, duration = 0;
		world.movie().getSelection(start, duration);
		TS_ASSERT_EQUALS(start, 0);
		TS_ASSERT_EQUALS(duration, 600);
	}

	void test_a_press_on_the_speaker_pops_up_the_volume_slider_and_the_pointer_sets_the_volume() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r], true);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.act(QuickTimeLegacy::kActionSetVolume, 255);
			world.press(9, 129);
			TS_ASSERT(world.controller().faderShown());

			// 2.12 gives the slider the mouse at once, the older releases when the pointer is over
			// it
			TS_ASSERT_EQUALS(world.controller().capturedPart(), r == 2 ? (int)QuickTimeLegacy::kPartNone : (int)QuickTimeLegacy::kPartVolume);

			// the slider pops up with its knob under the pointer; moving the pointer to the top of
			// its track is the loudest
			const Common::Rect fader = world.controller().faderRect();
			TS_ASSERT_EQUALS(fader.width(), 20);
			TS_ASSERT_EQUALS(fader.height(), 90);
			world.move(fader.left + 10, fader.top);
			world.move(fader.left + 10, fader.top);
			TS_ASSERT_EQUALS(world.movie().volume(), 256);
			world.move(fader.left + 10, fader.top + 80);
			TS_ASSERT(world.movie().volume() < 20);

			// far away: back to what the movie had
			world.move(fader.left + 10 - 400, fader.top);
			TS_ASSERT_EQUALS(world.movie().volume(), 255);

			world.release(fader.left, fader.top);
			TS_ASSERT(!world.controller().faderShown());
		}
	}

	void test_a_press_on_a_dead_zone_does_nothing_and_a_deactivated_controller_does_nothing() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.press(0, 129);
		TS_ASSERT_EQUALS(world.controller().capturedPart(), (int)QuickTimeLegacy::kPartNone);
		world.press(60, 120);
		TS_ASSERT_EQUALS(world.controller().capturedPart(), (int)QuickTimeLegacy::kPartNone);
		world.release(60, 120);

		world.controller().activate(false);
		world.press(26, 129);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		world.release(26, 129);
	}

	void test_a_hidden_controller_has_no_bar_to_press_but_the_keys_still_go_to_it() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.movie().setControllerVisible(false);
		world.press(26, 129);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		world.release(26, 129);

		TS_ASSERT(world.key(Common::KEYCODE_SPACE));
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

		world.act(QuickTimeLegacy::kActionSetKeysEnabled, 0);
		TS_ASSERT(!world.key(Common::KEYCODE_SPACE));
	}

	void test_a_press_on_the_movie_toggles_it_in_the_later_releases_and_only_stops_it_in_the_first() {
		World old(QuickTime::kVersion1_1);
		World newer(QuickTime::kVersion2_12);
		TS_ASSERT(old.opened() && newer.opened());
		if (!old.opened() || !newer.opened())
			return;

		// a plain press on a movie that stands does nothing in 1.1, and the press of a double click
		// plays it
		old.manualClock().advance(2000);
		old.press(40, 30);
		old.release(40, 30);
		TS_ASSERT_EQUALS(old.movie().rate(), 0);
		old.manualClock().advance(100);
		old.press(41, 30);
		old.release(41, 30);
		TS_ASSERT_EQUALS(old.movie().rate(), 0x10000);

		newer.manualClock().advance(2000);
		newer.press(40, 30);
		newer.release(40, 30);
		TS_ASSERT_EQUALS(newer.movie().rate(), 0);
		newer.manualClock().advance(100);
		newer.press(41, 30);
		newer.release(41, 30);
		TS_ASSERT_EQUALS(newer.movie().rate(), 0x10000);
	}

	// The keys

	void test_the_keys_are_taken_only_when_they_are_enabled() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionSetKeysEnabled, 0);
		world.goTo(300);
		TS_ASSERT(!world.key(Common::KEYCODE_RIGHT));
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 300);

		world.act(QuickTimeLegacy::kActionSetKeysEnabled, 1);
		TS_ASSERT(world.key(Common::KEYCODE_RIGHT));
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 320);
		world.key(Common::KEYCODE_LEFT);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 280);
	}

	void test_space_plays_and_stops_and_the_arrows_with_control_play_the_two_ways() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionSetKeysEnabled, 1);
		world.goTo(300);
		world.key(Common::KEYCODE_SPACE);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		world.key(Common::KEYCODE_SPACE);
		TS_ASSERT_EQUALS(world.movie().rate(), 0);

		world.controller().setModifiers(Common::KBD_CTRL);
		world.key(Common::KEYCODE_LEFT, Common::KBD_CTRL);
		TS_ASSERT_EQUALS(world.movie().rate(), -0x10000);
		world.key(Common::KEYCODE_RIGHT, Common::KBD_CTRL);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
	}

	void test_home_and_end_go_to_the_ends_and_up_and_down_change_the_volume_by_64() {
		World world(QuickTime::kVersion2_12, true);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		world.act(QuickTimeLegacy::kActionSetKeysEnabled, 1);
		world.goTo(300);
		world.key(Common::KEYCODE_END);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
		world.key(Common::KEYCODE_HOME);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);

		world.act(QuickTimeLegacy::kActionSetVolume, 100);
		world.key(Common::KEYCODE_UP);
		TS_ASSERT_EQUALS(world.movie().volume(), 164);
		world.key(Common::KEYCODE_UP);
		world.key(Common::KEYCODE_UP);
		world.key(Common::KEYCODE_UP);
		TS_ASSERT_EQUALS(world.movie().volume(), 256);
		world.key(Common::KEYCODE_DOWN);
		TS_ASSERT_EQUALS(world.movie().volume(), 192);
	}

	void test_the_first_release_wants_the_controller_active_for_the_keys_of_the_player() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.act(QuickTimeLegacy::kActionSetKeysEnabled, 1);
			world.controller().activate(false);
			world.goTo(300);
			world.controller().isPlayerMessage(0x100, 0x27, 0);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), r == 0 ? 300 : 320);
		}
	}

	// The idle behaviour: the end of the movie

	void test_a_movie_that_plays_to_its_end_stops_there() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(world.opened());
			if (!world.opened())
				continue;

			world.goTo(900);
			world.act(QuickTimeLegacy::kActionPlay, 0x10000);
			world.manualClock().advance(1000);
			world.controller().idle();
			world.controller().idle();

			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 1200);
			TS_ASSERT_EQUALS(world.controller().info() & QuickTimeLegacy::kInfoIsPlaying, 0u);
		}
	}

	void test_a_looping_movie_starts_again_and_a_palindrome_turns_round() {
		for (int r = 0; r < 3; r++) {
			World loop(QuickTimeLegacyControllerTest::kReleases[r]);
			TS_ASSERT(loop.opened());
			if (!loop.opened())
				continue;

			loop.act(QuickTimeLegacy::kActionSetLooping, 1);
			loop.goTo(900);
			loop.act(QuickTimeLegacy::kActionPlay, 0x10000);
			loop.manualClock().advance(1000);
			loop.controller().idle();
			TS_ASSERT_EQUALS(loop.movie().rate(), 0x10000);
			TS_ASSERT(loop.movie().getCurrentTime() < 900);

			World palindrome(QuickTimeLegacyControllerTest::kReleases[r]);
			palindrome.act(QuickTimeLegacy::kActionSetLooping, 1);
			palindrome.act(QuickTimeLegacy::kActionSetLoopIsPalindrome, 1);
			palindrome.goTo(900);
			palindrome.act(QuickTimeLegacy::kActionPlay, 0x10000);
			palindrome.manualClock().advance(500);
			palindrome.controller().idle();
			palindrome.controller().idle();
			TS_ASSERT_EQUALS(palindrome.movie().rate(), -0x10000);
		}
	}

	void test_a_selection_that_is_played_ends_the_movie_at_the_end_of_the_selection() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		ControllerTime begin(200, 600), length(400, 600);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionBegin, &begin);
		world.controller().doAction(QuickTimeLegacy::kActionSetSelectionDuration, &length);
		world.act(QuickTimeLegacy::kActionSetPlaySelection, 1);
		world.goTo(300);
		world.act(QuickTimeLegacy::kActionPlay, 0x10000);
		world.manualClock().advance(1000);
		world.controller().idle();
		world.controller().idle();

		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 599);
	}

	static bool takeSetVolume(QuickTimeLegacy::StandardController &controller, int16 action, void *parameter, void *refCon) {
		++*static_cast<int *>(refCon);
		return action == QuickTimeLegacy::kActionSetVolume;
	}

	void test_the_filter_sees_every_action_and_can_take_one_over() {
		World world(QuickTime::kVersion2_12);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		int calls = 0;
		world.controller().setActionFilter(takeSetVolume, &calls);
		world.act(QuickTimeLegacy::kActionSetVolume, 100);
		TS_ASSERT_EQUALS(world.movie().volume(), 256);
		TS_ASSERT_EQUALS(calls, 1);

		world.act(QuickTimeLegacy::kActionPlay, 0x10000);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		TS_ASSERT(calls > 1);
	}
};

#endif
