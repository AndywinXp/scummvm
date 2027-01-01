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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_BADGE_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_BADGE_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_controller.h"
#include "test/video/quicktime/legacy_controller_script.h"

// The badge of the standard controller of the legacy releases and a movie that has no controller yet.
// The badge is the icon of the release that a stopped movie with a hidden bar shows when the host asks
// for it; the place that takes the press is 13 by 15 pixels, 9 pixels from the left and 22 above the
// bottom of the movie.

namespace QuickTimeLegacyControllerBadgeTest {

typedef QuickTimeLegacyControllerTest::World World;
typedef QuickTimeLegacy::StandardController StandardController;

struct Seen {
	int badgeClicks;
	int movieClicks;
	bool refuse;
	bool wide;   // The release answers in 32 bits.

	Seen() : badgeClicks(0), movieClicks(0), refuse(false), wide(false) {}
};

static bool watch(StandardController &controller, int16 action, void *parameter, void *refCon) {
	Seen *seen = static_cast<Seen *>(refCon);
	if (action == QuickTimeLegacy::kActionBadgeClick) {
		seen->badgeClicks++;
		if (seen->refuse && parameter) {
			if (seen->wide)
				*static_cast<int32 *>(parameter) = 0;
			else
				*static_cast<int16 *>(parameter) = 0;
		}
	}

	if (action == QuickTimeLegacy::kActionMovieClick)
		seen->movieClicks++;

	return false;
}

// Whether two pictures differ in the rectangle of the badge
static bool differInBadge(const Graphics::Surface &first, const Graphics::Surface &second) {
	for (int y = 98; y < 120; y++) {
		for (int x = 9; x < 41; x++) {
			if (*(const uint32 *)first.getBasePtr(x, y) != *(const uint32 *)second.getBasePtr(x, y))
				return true;
		}
	}

	return false;
}

} // End of namespace QuickTimeLegacyControllerBadgeTest

class QuickTimeLegacyControllerBadgeTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacyControllerBadgeTest::World World;
	typedef QuickTimeLegacyControllerBadgeTest::Seen Seen;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_stopped_movie_with_a_hidden_bar_shows_the_badge_once_the_controller_drew_it() {
		QuickTime::ResourcePack *pack = QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r], false, true, 1200, 32, pack);
			world.movie().setControllerVisible(false);
			TS_ASSERT(!world.controller().badgeShown());

			Graphics::Surface plain;
			plain.copyFrom(*world.movie().render());

			// The badge is not there before the host asks for it
			world.act(QuickTimeLegacy::kActionSetUseBadge, 1);
			TS_ASSERT(world.controller().badgeShown());
			TS_ASSERT(world.movie().needsRender());

			const Graphics::Surface *with = world.movie().render();
			TS_ASSERT(QuickTimeLegacyControllerBadgeTest::differInBadge(plain, *with));

			// A movie that plays has none
			world.act(QuickTimeLegacy::kActionPlay, 0x10000);
			TS_ASSERT(!world.controller().badgeShown());
			TS_ASSERT(world.movie().needsRender());

			world.act(QuickTimeLegacy::kActionPlay, 0);
			world.act(QuickTimeLegacy::kActionSetUseBadge, 0);
			TS_ASSERT(!world.controller().badgeShown());
			plain.free();
		}

		delete pack;
	}

	void test_a_press_on_the_badge_shows_the_bar_and_the_host_may_refuse_it_from_2_01_on() {
		QuickTime::ResourcePack *pack = QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r], false, true, 1200, 32, pack);
			world.movie().setControllerVisible(false);
			world.act(QuickTimeLegacy::kActionSetUseBadge, 1);
			Seen seen;
			seen.refuse = true;
			seen.wide = r == 2;
			world.controller().setActionFilter(QuickTimeLegacyControllerBadgeTest::watch, &seen);

			// 13 by 15 pixels at 9 and 98 of the picture
			world.manualClock().advance(2000);
			world.press(15, 100);
			world.release(15, 100);
			TS_ASSERT_EQUALS(seen.badgeClicks, 1);

			// 1.1 has no answer to give: the bar is shown
			if (r == 0) {
				TS_ASSERT(world.movie().controllerVisible());
				continue;
			}

			TS_ASSERT(!world.movie().controllerVisible());
			TS_ASSERT_EQUALS(seen.movieClicks, 0);

			seen.refuse = false;
			world.manualClock().advance(2000);
			world.press(21, 110);
			world.release(21, 110);
			TS_ASSERT_EQUALS(seen.badgeClicks, 2);
			TS_ASSERT(world.movie().controllerVisible());
			TS_ASSERT_EQUALS(world.movie().controllerRect(), Common::Rect(0, 120, 160, 138));
		}

		delete pack;
	}

	void test_a_press_beside_the_badge_is_a_press_on_the_movie() {
		QuickTime::ResourcePack *pack = QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		World world(QuickTime::kVersion2_12, false, true, 1200, 32, pack);
		world.movie().setControllerVisible(false);
		world.act(QuickTimeLegacy::kActionSetUseBadge, 1);
		Seen seen;
		world.controller().setActionFilter(QuickTimeLegacyControllerBadgeTest::watch, &seen);

		world.manualClock().advance(2000);
		world.press(60, 60);
		world.release(60, 60);
		TS_ASSERT_EQUALS(seen.badgeClicks, 0);
		TS_ASSERT_EQUALS(seen.movieClicks, 1);
		TS_ASSERT(!world.movie().controllerVisible());
		delete pack;
	}

	// A movie that has no controller yet

	void test_the_host_hides_the_controller_of_a_new_movie_and_has_the_keys_and_the_actions() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r], false, true, 1200, 32, nullptr, false);
			TS_ASSERT(world.opened());
			TS_ASSERT(world.movie().controller() == nullptr);

			world.movie().setControllerVisible(false);
			TS_ASSERT(world.movie().controller() != nullptr);
			TS_ASSERT(!world.movie().controllerVisible());
			TS_ASSERT(world.key(Common::KEYCODE_SPACE));
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);
		}
	}
};

#endif
