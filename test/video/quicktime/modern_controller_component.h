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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_COMPONENT_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_COMPONENT_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_controller.h"
#include "test/video/quicktime/modern_controller_click.h"
#include "video/quicktime/modern/controller_component.h"
#include "video/quicktime/modern/runtime.h"

// The actions that a host gives a movie through Movie::doAction() and the standard controller as a
// component that the runtime registers.

class QuickTimeModernControllerComponentTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerTest::ControllerWorld World;
	typedef QuickTimeModernControllerClickTest::RawWorld RawWorld;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_movie_that_never_had_a_controller_is_given_a_hidden_one_by_the_host_and_its_keys_come_when_they_are_asked_for() {
		RawWorld world(QuickTime::kVersion4_12);
		TS_ASSERT(world.movie != nullptr);
		if (!world.movie)
			return;

		// The keys are off until the host turns them on, and the movie has no bar
		TS_ASSERT(!world.space());
		TS_ASSERT_EQUALS(world.movie->rate(), 0);

		world.movie->doAction(QuickTime::kMovieActionSetKeysEnabled, (void *)(intptr)1);
		byte enabled = 0;
		world.movie->doAction(QuickTime::kMovieActionGetKeysEnabled, &enabled);
		TS_ASSERT_EQUALS(enabled, 1);
		TS_ASSERT(world.space());
		TS_ASSERT_EQUALS(world.movie->rate(), 0x10000);
		TS_ASSERT(!world.movie->controllerVisible());

		world.movie->doAction(QuickTime::kMovieActionSetVolume, (void *)(intptr)100);
		int16 volume = 0;
		world.movie->doAction(QuickTime::kMovieActionGetVolume, &volume);
		TS_ASSERT_EQUALS(volume, 100);
		TS_ASSERT_EQUALS(world.movie->volume(), 100);

		world.movie->doAction(QuickTime::kMovieActionPlay, (void *)(intptr)0);
		TS_ASSERT_EQUALS(world.movie->rate(), 0);
	}

	// The controller as a component

	void test_the_runtime_has_the_standard_controller_as_a_component_and_opens_it_for_a_movie() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeModernControllerClickTest::kReleases[r]);
			QuickTime::ComponentManager &manager = world.runtime().components();
			const QuickTime::ComponentDescription criteria(MKTAG('p', 'l', 'a', 'y'), MKTAG(0, 's', 't', 'd'), MKTAG('a', 'p', 'p', 'l'));
			TS_ASSERT_EQUALS(manager.count(criteria), 1u);

			QuickTime::ComponentInstance *instance = manager.openDefault(MKTAG('p', 'l', 'a', 'y'), MKTAG(0, 's', 't', 'd'));
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			QuickTime::ComponentDescription description;
			QuickTime::ComponentInfo info;
			TS_ASSERT(manager.describe(manager.findNext(0, criteria), description, info));
			TS_ASSERT_EQUALS(info.name, "Movie Controller");
			TS_ASSERT_EQUALS(info.version, r == 0 ? 0x30009u : (r == 1 ? 0x30011u : 0x30015u));

			// Without a movie there is nothing to act on
			int16 volume = 0;
			QuickTimeModern::ControllerCallAction call(QuickTimeModern::kActionGetVolume, &volume);
			TS_ASSERT_EQUALS(manager.call(instance, 9, &call), QuickTime::kBadComponentInstance);

			QuickTimeModern::ControllerCallMovie set;
			set.movie = &world.movie();
			TS_ASSERT_EQUALS(manager.call(instance, 2, &set), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(manager.call(instance, 9, &call), 0);
			TS_ASSERT_EQUALS(volume, 256);

			QuickTimeModern::ControllerCallMovie got;
			TS_ASSERT_EQUALS(manager.call(instance, 4, &got), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(got.movie, &world.movie());

			// The host hides the bar through the selector and the movie follows
			bool hide = false;
			TS_ASSERT_EQUALS(manager.call(instance, 14, &hide), QuickTime::kNoErr);
			TS_ASSERT(!world.movie().controllerVisible());
			TS_ASSERT_EQUALS(manager.call(instance, 15, nullptr), 0);

			QuickTimeModern::ControllerCallKey key;
			key.key = QuickTimeModern::kKeySpace;
			world.act(QuickTimeModern::kActionSetKeysEnabled, 1);
			manager.call(instance, 27, &key);
			TS_ASSERT_EQUALS(world.movie().rate(), 0x10000);

			// It says that it can do what it answers and nothing else
			TS_ASSERT_EQUALS(manager.canDo(instance, 2), 1);
			TS_ASSERT_EQUALS(manager.canDo(instance, 27), 1);
			TS_ASSERT_EQUALS(manager.canDo(instance, 5), 0);
			TS_ASSERT_EQUALS(manager.canDo(instance, 38), 0);
			TS_ASSERT_EQUALS(manager.call(instance, 38, nullptr), QuickTime::kBadComponentSelector);

			QuickTimeModern::ControllerCallMovie none;
			TS_ASSERT_EQUALS(manager.call(instance, 3, &none), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(manager.call(instance, 9, &call), QuickTime::kBadComponentInstance);
			manager.close(instance);
		}
	}

	void test_a_movie_that_the_runtime_does_not_hold_is_refused_by_the_component() {
		World world;
		World other;
		QuickTime::ComponentManager &manager = world.runtime().components();
		QuickTime::ComponentInstance *instance = manager.openDefault(MKTAG('p', 'l', 'a', 'y'), MKTAG(0, 's', 't', 'd'));
		TS_ASSERT(instance != nullptr);
		if (!instance)
			return;

		QuickTimeModern::ControllerCallMovie set;
		set.movie = &other.movie();
		TS_ASSERT_EQUALS(manager.call(instance, 2, &set), QuickTime::kBadComponentInstance);
		manager.close(instance);
	}
};

#endif
