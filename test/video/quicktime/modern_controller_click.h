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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_CLICK_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_CLICK_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_controller.h"
#include "test/video/quicktime/modern_controller_events.h"
#include "video/quicktime/modern/runtime.h"

// A press on the picture of the movie, the controller of a movie whose bar is hidden or was never
// shown, the badge, and the small answers of the controller.

namespace QuickTimeModernControllerClickTest {

typedef QuickTimeModernControllerTest::ControllerWorld World;
typedef QuickTimeModern::StandardController StandardController;

static const QuickTime::Version kReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

struct Seen {
	int movieClicks;
	int badgeClicks;
	Common::Point where;
	uint16 modifiers;
	bool takeMovieClick;
	bool refuseBadge;

	Seen() : movieClicks(0), badgeClicks(0), modifiers(0), takeMovieClick(false), refuseBadge(false) {}
};

static bool watch(StandardController &controller, int16 &action, void *parameter, void *refCon) {
	Seen *seen = static_cast<Seen *>(refCon);
	if (action == QuickTimeModern::kActionMovieClick) {
		const QuickTimeModern::ControllerEvent *event = static_cast<const QuickTimeModern::ControllerEvent *>(parameter);
		seen->movieClicks++;
		seen->where = event->where;
		seen->modifiers = event->modifiers;
		return seen->takeMovieClick;
	}

	if (action == QuickTimeModern::kActionBadgeClick) {
		seen->badgeClicks++;
		if (seen->refuseBadge)
			*static_cast<byte *>(parameter) = 0;
	}

	return false;
}

// A point of the badge that the mask of the icon holds, in the picture of a movie of 160 by 120
static bool pointOfBadge(QuickTime::ResourcePack *pack, QuickTime::Version version, Common::Point &point, Common::Point &outside) {
	byte palette[256 * 3];
	Graphics::Surface *icon = pack->loadSurface(version, "cicn", QuickTime::ResourcePack::kIcon, 46353, palette);
	if (!icon)
		return false;

	bool found = false;
	bool foundOutside = false;
	for (int y = 0; y < icon->h; y++) {
		for (int x = 0; x < icon->w; x++) {
			byte alpha = 255, red, green, blue;
			if (icon->format.bytesPerPixel == 4)
				icon->format.colorToARGB(*(const uint32 *)icon->getBasePtr(x, y), alpha, red, green, blue);

			if (alpha != 0 && !found) {
				point = Common::Point(6 + x, 120 - 6 - icon->h + y);
				found = true;
			}

			if (alpha == 0 && !foundOutside) {
				outside = Common::Point(6 + x, 120 - 6 - icon->h + y);
				foundOutside = true;
			}
		}
	}

	icon->free();
	delete icon;
	return found;
}

// A runtime with a movie that was never given a controller
struct RawWorld {
	QuickTimeModernMovieTest::ManualClock clock;
	QuickTimeModernMovieTest::Environment env;
	QuickTime::Options options;
	QuickTime::Runtime *runtime;
	QuickTimeModernMovieTest::Bytes file;
	QuickTime::Movie *movie;

	explicit RawWorld(QuickTime::Version version) : runtime(nullptr), movie(nullptr) {
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(32);
		runtime = QuickTime::Runtime::create(version, options);
		QuickTime::ComponentInfo info;
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(MKTAG('f', 'a', 'k', 'e')), info,
			new QuickTimeModernMovieTest::FakeComponent(env), QuickTime::kRegisterOwned);

		QuickTimeModernMovieTest::Tracks tracks;
		tracks.push_back(QuickTimeModernMovieTest::fakeTrack(1, 1200, 0, 160, 120));
		file = QuickTimeModernMovieTest::Rig::file(tracks, 1200, 0x10000, 0x100);
		movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
	}

	~RawWorld() {
		if (movie)
			runtime->closeMovie(movie);

		delete runtime;
	}

	bool space() {
		Common::Event event;
		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = Common::KEYCODE_SPACE;
		event.kbd.ascii = ' ';
		return movie->handleEvent(event);
	}
};

} // End of namespace QuickTimeModernControllerClickTest

class QuickTimeModernControllerClickTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerClickTest::World World;
	typedef QuickTimeModernControllerClickTest::Seen Seen;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// A press on the picture

	void test_a_press_on_the_picture_stops_a_movie_that_plays() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			TS_ASSERT(world.opened());
			world.ticks(60);
			world.act(QuickTimeModern::kActionPlay, 0x10000);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

			world.mouse(Common::EVENT_LBUTTONDOWN, 50, 50);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.mouse(Common::EVENT_LBUTTONUP, 50, 50);
		}
	}

	void test_a_second_press_near_the_first_soon_after_starts_the_movie_and_shift_starts_it_backwards() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			world.ticks(60);

			// The first press leaves the standing movie as it is
			world.mouse(Common::EVENT_LBUTTONDOWN, 50, 50);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.mouse(Common::EVENT_LBUTTONUP, 50, 50);

			// A press far away does not start it, one within five pixels does
			world.ticks(10);
			world.mouse(Common::EVENT_LBUTTONDOWN, 100, 100);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
			world.mouse(Common::EVENT_LBUTTONDOWN, 102, 101);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			world.act(QuickTimeModern::kActionPlay, 0);

			// Too late for a double press: the press is a first one again
			world.ticks(60);
			world.mouse(Common::EVENT_LBUTTONDOWN, 20, 20);
			world.ticks(40);
			world.mouse(Common::EVENT_LBUTTONDOWN, 20, 20);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			// With shift the movie plays the other way
			world.ticks(60);
			world.mouse(Common::EVENT_LBUTTONDOWN, 30, 30, Common::KBD_SHIFT);
			world.ticks(10);
			world.mouse(Common::EVENT_LBUTTONDOWN, 31, 30, Common::KBD_SHIFT);
			TS_ASSERT_EQUALS(world.movie().rate(), -0x10000);
		}
	}

	void test_the_filter_sees_the_press_and_may_take_it() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			Seen seen;
			world.controller().setActionFilter(QuickTimeModernControllerClickTest::watch, &seen);
			world.ticks(60);
			world.act(QuickTimeModern::kActionPlay, 0x10000);

			world.mouse(Common::EVENT_LBUTTONDOWN, 40, 30, Common::KBD_SHIFT);
			TS_ASSERT_EQUALS(seen.movieClicks, 1);
			TS_ASSERT_EQUALS(seen.where, Common::Point(40, 30));
			TS_ASSERT_EQUALS(seen.modifiers, (uint16)QuickTimeModern::kModifierShift);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);

			// A filter that takes the press leaves the movie alone
			seen.takeMovieClick = true;
			world.act(QuickTimeModern::kActionPlay, 0x10000);
			world.ticks(60);
			world.mouse(Common::EVENT_LBUTTONDOWN, 40, 30);
			TS_ASSERT_EQUALS(seen.movieClicks, 2);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		}
	}

	void test_a_press_outside_the_picture_is_not_a_press_on_the_movie() {
		World world;
		Seen seen;
		world.controller().setActionFilter(QuickTimeModernControllerClickTest::watch, &seen);
		world.ticks(60);
		world.act(QuickTimeModern::kActionPlay, 0x10000);

		// Under the bar is the bar, and beyond the picture is no movie
		world.mouse(Common::EVENT_LBUTTONDOWN, 200, 50);
		TS_ASSERT_EQUALS(seen.movieClicks, 0);
		TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
	}

	void test_the_flag_that_leaves_the_press_alone_counts_from_4_1_2_on() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			world.act(QuickTimeModern::kActionSetFlags, world.get<uint32>(QuickTimeModern::kActionGetFlags) | 0x200);
			world.ticks(60);
			world.act(QuickTimeModern::kActionPlay, 0x10000);
			world.mouse(Common::EVENT_LBUTTONDOWN, 50, 50);

			TS_ASSERT_EQUALS(world.movie().rate(), r == 0 ? 0 : 0x10000);
		}
	}

	// A controller that is hidden or was never shown

	void test_a_movie_whose_bar_was_never_shown_takes_the_presses_and_the_keys_once_the_host_asks_for_them() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			world.movie().setControllerVisible(false);
			TS_ASSERT(!world.movie().controllerVisible());
			world.ticks(60);

			TS_ASSERT(world.key(Common::KEYCODE_SPACE, ' '));
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
			world.mouse(Common::EVENT_LBUTTONDOWN, 50, 50);
			TS_ASSERT_EQUALS(world.movie().rate(), 0);
		}
	}

	void test_a_host_that_hides_the_controller_of_a_new_movie_has_the_keys_at_once() {
		for (int r = 0; r < 3; r++) {
			QuickTimeModernControllerClickTest::RawWorld world(QuickTimeModernControllerClickTest::kReleases[r]);
			TS_ASSERT(world.movie != nullptr);
			if (!world.movie)
				continue;

			world.movie->setControllerVisible(false);
			TS_ASSERT(!world.movie->controllerVisible());
			TS_ASSERT(world.space());
			TS_ASSERT_EQUALS(world.movie->rate(), 0x10000);
			TS_ASSERT(world.space());
			TS_ASSERT_EQUALS(world.movie->rate(), 0);
		}
	}

	// The badge

	void test_a_stopped_movie_with_a_hidden_bar_shows_the_badge_when_the_host_asks_for_it() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		for (int r = 0; r < 3; r++) {
			const QuickTime::Version version = QuickTimeModernControllerClickTest::kReleases[r];
			Common::Point inside, outside;
			if (!QuickTimeModernControllerClickTest::pointOfBadge(pack, version, inside, outside))
				continue;

			World world(version, 160, 120, 1200, false, 32, pack);
			world.movie().setControllerVisible(false);
			TS_ASSERT(!world.controller().badgeShown());
			world.movie().render();

			world.act(QuickTimeModern::kActionSetUseBadge, 1);
			TS_ASSERT(world.controller().badgeShown());
			TS_ASSERT_EQUALS(world.controller().badgeRect().left, 6);
			TS_ASSERT_EQUALS(world.controller().badgeRect().bottom, 114);
			TS_ASSERT(world.movie().needsRender());

			// The picture has the icon where the mask holds it
			const Common::Rect area = world.controller().badgeRect();
			Common::Array<uint32> drawn;
			const Graphics::Surface *with = world.movie().render();
			for (int y = area.top; y < area.bottom; y++) {
				for (int x = area.left; x < area.right; x++)
					drawn.push_back(*(const uint32 *)with->getBasePtr(x, y));
			}

			world.act(QuickTimeModern::kActionSetUseBadge, 0);
			TS_ASSERT(!world.controller().badgeShown());
			TS_ASSERT(world.movie().needsRender());
			const Graphics::Surface *without = world.movie().render();
			uint differing = 0;
			for (int y = area.top; y < area.bottom; y++) {
				for (int x = area.left; x < area.right; x++)
					differing += drawn[(y - area.top) * area.width() + (x - area.left)] != *(const uint32 *)without->getBasePtr(x, y) ? 1 : 0;
			}

			TS_ASSERT(differing > 100);

			// A movie that plays has no badge and one that is stopped again has it
			world.act(QuickTimeModern::kActionSetUseBadge, 1);
			world.act(QuickTimeModern::kActionPlay, 0x10000);
			TS_ASSERT(!world.controller().badgeShown());
			world.act(QuickTimeModern::kActionPlay, 0);
			TS_ASSERT(world.controller().badgeShown());
		}

		delete pack;
	}

	void test_the_badge_is_drawn_on_a_display_of_256_colours_too() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		World world(QuickTime::kVersion4_12, 160, 120, 1200, false, 8, pack);
		world.movie().setControllerVisible(false);
		const Common::Rect area(6, 82, 38, 114);

		Common::Array<byte> plain;
		const Graphics::Surface *before = world.movie().render();
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++)
				plain.push_back(*(const byte *)before->getBasePtr(x, y));
		}

		world.act(QuickTimeModern::kActionSetUseBadge, 1);
		TS_ASSERT(world.movie().needsRender());
		const Graphics::Surface *after = world.movie().render();
		uint differing = 0;
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++)
				differing += plain[(y - area.top) * area.width() + (x - area.left)] != *(const byte *)after->getBasePtr(x, y) ? 1 : 0;
		}

		TS_ASSERT(differing > 50);
		delete pack;
	}

	void test_the_badge_shows_the_bar_when_it_is_pressed_and_let_go_on_its_icon() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		for (int r = 0; r < 3; r++) {
			const QuickTime::Version version = QuickTimeModernControllerClickTest::kReleases[r];
			Common::Point inside, outside;
			if (!QuickTimeModernControllerClickTest::pointOfBadge(pack, version, inside, outside))
				continue;

			World world(version, 160, 120, 1200, false, 32, pack);
			world.movie().setControllerVisible(false);
			world.act(QuickTimeModern::kActionSetUseBadge, 1);
			Seen seen;
			world.controller().setActionFilter(QuickTimeModernControllerClickTest::watch, &seen);

			// A press on the icon that is let go elsewhere leaves the bar hidden
			world.mouse(Common::EVENT_LBUTTONDOWN, inside.x, inside.y);
			world.mouse(Common::EVENT_MOUSEMOVE, 150, 20);
			world.mouse(Common::EVENT_LBUTTONUP, 150, 20);
			TS_ASSERT_EQUALS(seen.badgeClicks, 1);
			TS_ASSERT_EQUALS(seen.movieClicks, 0);
			TS_ASSERT(!world.movie().controllerVisible());

			// Let go on the icon it shows the bar and the badge is gone
			world.mouse(Common::EVENT_LBUTTONDOWN, inside.x, inside.y);
			world.mouse(Common::EVENT_LBUTTONUP, inside.x, inside.y);
			TS_ASSERT(world.movie().controllerVisible());
			TS_ASSERT(!world.controller().badgeShown());
			TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 120, 160, 136));
		}

		delete pack;
	}

	void test_the_host_may_refuse_the_press_on_the_badge() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		Common::Point inside, outside;
		if (QuickTimeModernControllerClickTest::pointOfBadge(pack, QuickTime::kVersion4_12, inside, outside)) {
			World world(QuickTime::kVersion4_12, 160, 120, 1200, false, 32, pack);
			world.movie().setControllerVisible(false);
			world.act(QuickTimeModern::kActionSetUseBadge, 1);
			Seen seen;
			seen.refuseBadge = true;
			world.controller().setActionFilter(QuickTimeModernControllerClickTest::watch, &seen);

			world.mouse(Common::EVENT_LBUTTONDOWN, inside.x, inside.y);
			world.mouse(Common::EVENT_LBUTTONUP, inside.x, inside.y);
			TS_ASSERT_EQUALS(seen.badgeClicks, 1);
			TS_ASSERT(!world.movie().controllerVisible());
		}

		delete pack;
	}

	void test_a_movie_with_a_badge_that_plays_to_its_end_goes_back_to_the_start() {
		QuickTime::ResourcePack *pack = QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		World world(QuickTime::kVersion4_12, 160, 120, 1200, false, 32, pack);
		world.movie().setControllerVisible(false);
		world.movie().setActive(true);
		world.act(QuickTimeModern::kActionSetUseBadge, 1);
		world.ticks(60);
		world.act(QuickTimeModern::kActionPlay, 0x10000);

		// The movie lasts two seconds
		for (int i = 0; i < 10 && world.movie().rate() != 0; i++) {
			world.manualClock().advance(500);
			world.runtime().task();
		}

		TS_ASSERT_EQUALS(world.movie().rate(), 0);
		TS_ASSERT_EQUALS(world.movie().getCurrentTime(), 0);
		TS_ASSERT(world.controller().badgeShown());
		delete pack;
	}

	// The small answers

	void test_the_controller_info_says_that_the_movie_has_actions() {
		World plain;
		TS_ASSERT_EQUALS(plain.controller().info() & QuickTimeModern::kInfoMovieIsInteractive, 0u);

		World actions(QuickTime::kVersion4_12, 160, 120, 1200, false, 32, nullptr, 0x100, true);
		TS_ASSERT_EQUALS(actions.controller().info() & QuickTimeModern::kInfoMovieIsInteractive, (uint32)QuickTimeModern::kInfoMovieIsInteractive);
	}

	void test_the_movie_is_active_when_the_controller_is_in_front_and_not_suspended() {
		World world(QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetMovieActive), 1);
		world.act(QuickTimeModern::kActionSuspend);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetMovieActive), 0);
		world.act(QuickTimeModern::kActionResume);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetMovieActive), 1);
		world.act(QuickTimeModern::kActionDeactivate);
		TS_ASSERT_EQUALS(world.get<byte>(QuickTimeModern::kActionGetMovieActive), 0);
	}
};

#endif
