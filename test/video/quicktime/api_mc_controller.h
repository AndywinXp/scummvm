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

#ifndef TEST_VIDEO_QUICKTIME_API_MC_CONTROLLER_H
#define TEST_VIDEO_QUICKTIME_API_MC_CONTROLLER_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/api_mc.h"
#include "video/quicktime/modern/errors.h"

// The controller that newMovieController makes and the action filters, in the six releases.

namespace QuickTimeApiMcControllerTest {

typedef QuickTimeApiMcTest::ModernWorld ModernWorld;
typedef QuickTimeApiMcTest::LegacyWorld LegacyWorld;

// A world of any of the six releases: the runtime, the movie and the release
class AnyWorld {
public:
	explicit AnyWorld(int release) : _modern(nullptr), _legacy(nullptr) {
		if (release < 3)
			_modern = new ModernWorld(QuickTimeApiMcTest::kModern[release]);
		else
			_legacy = new LegacyWorld(QuickTimeApiMcTest::kLegacy[release - 3]);
	}

	~AnyWorld() {
		delete _modern;
		delete _legacy;
	}

	bool legacy() const { return _legacy != nullptr; }
	QuickTime::Runtime &runtime() { return _legacy ? (QuickTime::Runtime &)_legacy->runtime() : (QuickTime::Runtime &)_modern->runtime(); }
	QuickTime::Movie *movie() { return _legacy ? (QuickTime::Movie *)(&_legacy->movie()) : (QuickTime::Movie *)(&_modern->movie()); }
	QuickTime::Api &api() { return runtime().api(); }

private:
	ModernWorld *_modern;
	LegacyWorld *_legacy;
};

// What a filter saw
struct Seen {
	int plays;
	QuickTime::ComponentInstance *mc;
	void *refCon;
	bool take;
	int16 lastAction;

	Seen() : plays(0), mc(nullptr), refCon(nullptr), take(false), lastAction(0) {}
};

static Seen gOldSeen;

static bool takePlay(QuickTime::ComponentInstance *mc, int16 action, void *params, void *refCon) {
	Seen *seen = (Seen *)refCon;
	if (action != QuickTime::Api::kMcActionPlay)
		return false;

	seen->plays++;
	seen->mc = mc;
	seen->refCon = refCon;
	return seen->take;
}

// The filter of the releases from 3.0 that gets the action by address: it changes a volume to an idle
static bool changeVolumeToIdle(QuickTime::ComponentInstance *mc, int16 *action, void *params) {
	gOldSeen.mc = mc;
	if (*action == QuickTime::Api::kMcActionSetVolume) {
		gOldSeen.plays++;
		*action = QuickTime::Api::kMcActionIdle;
	}

	return false;
}

// The same change, tried by a filter that gets the action by value: it can only look at the action
static bool tryToChangeVolume(QuickTime::ComponentInstance *mc, int16 action, void *params, void *refCon) {
	((Seen *)refCon)->plays++;
	((Seen *)refCon)->lastAction = action;
	return false;
}

} // End of namespace QuickTimeApiMcControllerTest

class QuickTimeApiMcControllerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeApiMcControllerTest::AnyWorld AnyWorld;
	typedef QuickTimeApiMcControllerTest::Seen Seen;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// NewMovieController and DisposeMovieController

	void test_a_controller_made_for_a_movie_has_the_movie_and_shows_its_bar() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			const Common::Rect rect(0, 0, 160, 120);

			QuickTime::ComponentInstance *mc = api.newMovieController(world.movie(), rect, 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT(api.mcGetMovie(mc) == world.movie());
			TS_ASSERT_EQUALS(api.mcGetVisible(mc), 1);
			TS_ASSERT(world.movie()->controllerVisible());
			TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);

			api.disposeMovieController(mc);
			TS_ASSERT_EQUALS(api.mcIdle(mc), QuickTime::kBadComponentInstance);
			TS_ASSERT(api.mcGetMovie(mc) == nullptr);
		}
	}

	void test_the_flags_of_a_controller_choose_its_bar_its_badge_and_its_frame() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			const Common::Rect rect(0, 0, 160, 120);

			QuickTime::ComponentInstance *mc = api.newMovieController(world.movie(), rect, QuickTime::Api::kMcNotVisible | QuickTime::Api::kMcWithBadge);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcGetVisible(mc), 0);
			TS_ASSERT(!world.movie()->controllerVisible());

			uint32 badge = 0;
			TS_ASSERT_EQUALS(api.mcDoAction(mc, QuickTime::Api::kMcActionGetUseBadge, &badge), 0);
			TS_ASSERT_EQUALS(badge, 1u);
			api.disposeMovieController(mc);

			mc = api.newMovieController(world.movie(), rect, 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcGetVisible(mc), 1);
			badge = 7;
			api.mcDoAction(mc, QuickTime::Api::kMcActionGetUseBadge, &badge);
			TS_ASSERT_EQUALS(badge, 0u);

			// The frame is the flag of the releases from 3.0 that the controller keeps as its own
			if (!world.legacy()) {
				uint32 flags = 0;
				api.mcDoAction(mc, QuickTime::Api::kMcActionGetFlags, &flags);
				TS_ASSERT_EQUALS(flags & 1, 1u);
				api.disposeMovieController(mc);

				mc = api.newMovieController(world.movie(), rect, QuickTime::Api::kMcWithFrame);
				TS_ASSERT(mc != nullptr);
				if (mc) {
					api.mcDoAction(mc, QuickTime::Api::kMcActionGetFlags, &flags);
					TS_ASSERT_EQUALS(flags & 1, 0u);
				}
			}

			api.disposeMovieController(mc);
		}
	}

	void test_a_call_without_a_movie_is_an_invalid_movie_from_3_0_and_a_controller_without_a_movie_before() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();

			QuickTime::ComponentInstance *mc = api.newMovieController(nullptr, Common::Rect(), 0);
			if (world.legacy()) {
				TS_ASSERT(mc != nullptr);
				if (mc) {
					TS_ASSERT(api.mcGetMovie(mc) == nullptr);
					TS_ASSERT_EQUALS(api.getMoviesError(), QuickTime::kNoErr);
					api.disposeMovieController(mc);
				}
			} else {
				TS_ASSERT(mc == nullptr);
				TS_ASSERT_EQUALS(api.getMoviesError(), QuickTimeModern::kInvalidMovie);
			}
		}
	}

	void test_a_movie_that_the_runtime_does_not_hold_gives_no_controller_and_the_error_of_the_call() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			AnyWorld other(r);
			QuickTime::Api &api = world.api();
			const QuickTime::ComponentDescription play(MKTAG('p', 'l', 'a', 'y'), 0, 0);
			const QuickTime::ComponentID id = world.runtime().components().findNext(0, play);

			QuickTime::ComponentInstance *mc = api.newMovieController(other.movie(), Common::Rect(0, 0, 160, 120), 0);
			TS_ASSERT(mc == nullptr);

			// The bad instance of the call, as the 16 bit answer of the original
			TS_ASSERT_EQUALS(api.getMoviesError(), -32767);

			// The releases from 3.0 close the controller that failed; the older ones leave it open
			TS_ASSERT_EQUALS(world.runtime().components().countInstances(id), world.legacy() ? 1u : 0u);
		}
	}

	// What the testbed of the fork needs from a controller that newMovieController made

	void test_the_bar_the_keys_the_mouse_and_the_idle_work_on_a_controller_of_the_releases_from_3_0() {
		for (int r = 0; r < 3; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			QuickTime::Movie *movie = world.movie();

			QuickTime::ComponentInstance *mc = api.newMovieController(movie, Common::Rect(0, 0, 160, 120), 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcIdle(mc), QuickTime::kNoErr);

			// The bar goes away and comes back
			TS_ASSERT_EQUALS(api.mcSetVisible(mc, false), QuickTime::kNoErr);
			TS_ASSERT(!movie->controllerVisible());
			TS_ASSERT_EQUALS(api.mcSetVisible(mc, true), QuickTime::kNoErr);
			TS_ASSERT(movie->controllerVisible());

			// The keys
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)1);
			TS_ASSERT_EQUALS(api.mcKey(mc, ' ', 0), 1);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);

			// An event of the host: a press on the play button stops it
			Common::Event press;
			press.type = Common::EVENT_LBUTTONDOWN;
			press.mouse = Common::Point(8, 128);
			TS_ASSERT_EQUALS(api.mcIsPlayerEvent(mc, press), 1);
			TS_ASSERT_EQUALS(movie->rate(), 0);
			Common::Event release;
			release.type = Common::EVENT_LBUTTONUP;
			release.mouse = Common::Point(8, 128);
			api.mcIsPlayerEvent(mc, release);

			// A press on the picture, given as the original gives it
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(api.mcClick(mc, Common::Point(50, 50), 1000, 0), 1);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			api.disposeMovieController(mc);
		}
	}

	void test_the_bar_the_keys_the_mouse_and_the_idle_work_on_a_controller_of_the_older_releases() {
		for (int r = 3; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			QuickTime::Movie *movie = world.movie();

			QuickTime::ComponentInstance *mc = api.newMovieController(movie, Common::Rect(0, 0, 160, 120), 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			TS_ASSERT_EQUALS(api.mcIdle(mc), QuickTime::kNoErr);

			TS_ASSERT_EQUALS(api.mcSetVisible(mc, false), QuickTime::kNoErr);
			TS_ASSERT(!movie->controllerVisible());
			TS_ASSERT_EQUALS(api.mcSetVisible(mc, true), QuickTime::kNoErr);
			TS_ASSERT(movie->controllerVisible());

			// The keys, as the key message of the window system gives them
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetKeysEnabled, (void *)(intptr)1);
			api.mcKey(mc, QuickTimeLegacy::kVkSpace, 0);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);
			api.mcKey(mc, QuickTimeLegacy::kVkSpace, 0);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			// A key message of the player starts it as well
			api.mcIsPlayerMessage(mc, 0x100, QuickTimeLegacy::kVkSpace, 0);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			// Two presses on the picture play a standing movie, from the second release on
			if (r > 3) {
				api.mcClick(mc, Common::Point(40, 30), 2000, 0);
				api.mcClick(mc, Common::Point(41, 30), 2100, 0);
				TS_ASSERT_EQUALS(movie->rate(), 0x10000);
			}

			api.disposeMovieController(mc);
		}
	}

	// The action filters

	void test_a_filter_with_a_refcon_sees_the_action_and_takes_it_over() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			QuickTime::Movie *movie = world.movie();
			QuickTime::ComponentInstance *mc = api.newMovieController(movie, Common::Rect(0, 0, 160, 120), 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			Seen seen;
			seen.take = true;
			if (world.legacy()) {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kNoErr);
			} else {
				TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kNoErr);
			}

			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(seen.plays, 1);
			TS_ASSERT(seen.mc == mc);
			TS_ASSERT(seen.refCon == &seen);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			// A filter that leaves the action to the controller
			seen.take = false;
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(seen.plays, 2);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0);
			TS_ASSERT_EQUALS(seen.plays, 3);

			// No filter
			if (world.legacy()) {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, nullptr, nullptr), QuickTime::kNoErr);
			} else {
				TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(mc, nullptr, nullptr), QuickTime::kNoErr);
			}

			seen.take = true;
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(seen.plays, 3);
			TS_ASSERT_EQUALS(movie->rate(), 0x10000);

			api.disposeMovieController(mc);
		}
	}

	void test_the_filter_stays_with_the_controller_when_its_movie_goes_and_comes_back() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			QuickTime::Movie *movie = world.movie();
			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			// A controller without a movie takes a filter for the movie that it gets
			Seen seen;
			seen.take = true;
			if (world.legacy()) {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kNoErr);
			} else {
				TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kNoErr);
			}

			TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(seen.plays, 1);
			TS_ASSERT_EQUALS(movie->rate(), 0);

			TS_ASSERT_EQUALS(api.mcRemoveMovie(mc), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.mcSetMovie(mc, movie), QuickTime::kNoErr);
			api.mcDoAction(mc, QuickTime::Api::kMcActionPlay, (void *)(intptr)0x10000);
			TS_ASSERT_EQUALS(seen.plays, 2);

			api.disposeMovieController(mc);
		}
	}

	void test_an_instance_that_is_not_open_takes_no_filter_and_a_release_takes_only_its_own_call() {
		for (int r = 0; r < 6; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			Seen seen;

			if (world.legacy()) {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(nullptr, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kBadComponentInstance);
			} else {
				TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(nullptr, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kBadComponentInstance);
			}

			QuickTime::ComponentInstance *mc = QuickTimeApiMcTest::openController(world.runtime());
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			if (world.legacy()) {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, QuickTimeApiMcControllerTest::changeVolumeToIdle), QuickTime::kBadComponentSelector);
				TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kBadComponentSelector);
			} else {
				TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, QuickTimeApiMcControllerTest::takePlay, &seen), QuickTime::kBadComponentSelector);
			}

			world.runtime().components().close(mc);
		}
	}

	void test_the_older_filter_of_the_releases_from_3_0_can_change_the_action_and_the_one_with_a_refcon_cannot() {
		for (int r = 0; r < 3; r++) {
			AnyWorld world(r);
			QuickTime::Api &api = world.api();
			QuickTime::Movie *movie = world.movie();
			QuickTime::ComponentInstance *mc = api.newMovieController(movie, Common::Rect(0, 0, 160, 120), 0);
			TS_ASSERT(mc != nullptr);
			if (!mc)
				continue;

			QuickTimeApiMcControllerTest::gOldSeen = Seen();
			TS_ASSERT_EQUALS(api.mcSetActionFilter(mc, QuickTimeApiMcControllerTest::changeVolumeToIdle), QuickTime::kNoErr);
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetVolume, (void *)(intptr)100);
			TS_ASSERT_EQUALS(QuickTimeApiMcControllerTest::gOldSeen.plays, 1);
			TS_ASSERT(QuickTimeApiMcControllerTest::gOldSeen.mc == mc);
			TS_ASSERT_EQUALS(movie->volume(), 256);

			// The other call takes the place of the first
			Seen seen;
			TS_ASSERT_EQUALS(api.mcSetActionFilterWithRefCon(mc, QuickTimeApiMcControllerTest::tryToChangeVolume, &seen), QuickTime::kNoErr);
			api.mcDoAction(mc, QuickTime::Api::kMcActionSetVolume, (void *)(intptr)100);
			TS_ASSERT_EQUALS(QuickTimeApiMcControllerTest::gOldSeen.plays, 1);
			TS_ASSERT(seen.plays > 0);
			TS_ASSERT_EQUALS(seen.lastAction, QuickTime::Api::kMcActionSetVolume);
			TS_ASSERT_EQUALS(movie->volume(), 100);

			api.disposeMovieController(mc);
		}
	}
};

#endif
