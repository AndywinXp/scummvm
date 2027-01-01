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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_COMPONENT_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_COMPONENT_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller.h"
#include "video/quicktime/legacy/controller_component.h"

// The actions that a host gives a movie through Movie::doAction() and the standard controller as a
// component that the runtime registers.

class QuickTimeLegacyControllerComponentTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacyControllerTest::World World;

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_an_action_of_the_host_gives_a_movie_a_hidden_controller() {
		World world(QuickTime::kVersion2_12, false, true, 1200, 32, nullptr, false);
		TS_ASSERT(world.opened());

		world.movie().doAction(QuickTime::kMovieActionSetVolume, (void *)(intptr)100);
		TS_ASSERT(world.movie().controller() != nullptr);
		TS_ASSERT(!world.movie().controllerVisible());
		TS_ASSERT_EQUALS(world.movie().volume(), 100);

		uint32 flag = 7;
		world.movie().doAction(QuickTime::kMovieActionGetKeysEnabled, &flag);
		TS_ASSERT_EQUALS(flag, 1u);
	}

	// The controller as a component

	void test_the_runtime_has_the_standard_controller_as_a_component_and_opens_it_for_a_movie() {
		for (int r = 0; r < 3; r++) {
			World world(QuickTimeLegacyControllerTest::kReleases[r], false, true, 1200, 32, nullptr, false);
			QuickTime::ComponentManager &manager = world.runtime().components();
			const QuickTime::ComponentDescription criteria(MKTAG('p', 'l', 'a', 'y'), r == 0 ? 0 : MKTAG('s', 't', 'd', ' '), MKTAG('a', 'p', 'p', 'l'));
			TS_ASSERT_EQUALS(manager.count(criteria), 1u);

			QuickTime::ComponentInstance *instance = manager.openDefault(MKTAG('p', 'l', 'a', 'y'), 0);
			TS_ASSERT(instance != nullptr);
			if (!instance)
				continue;

			QuickTimeLegacy::ControllerCallMovie set;
			set.movie = &world.movie();
			TS_ASSERT_EQUALS(manager.call(instance, QuickTime::kControllerSetMovie, &set), QuickTime::kNoErr);
			TS_ASSERT(world.movie().controller() != nullptr);

			QuickTimeLegacy::ControllerCallMovie got;
			TS_ASSERT_EQUALS(manager.call(instance, QuickTime::kControllerGetMovie, &got), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(got.movie, &world.movie());

			int16 volume = 0;
			QuickTimeLegacy::ControllerCallAction call(QuickTimeLegacy::kActionGetVolume, &volume);
			TS_ASSERT_EQUALS(manager.call(instance, QuickTime::kControllerDoAction, &call), 0);

			// The release says that it can do no selector
			TS_ASSERT_EQUALS(manager.canDo(instance, QuickTime::kControllerDoAction), 0);

			TS_ASSERT_EQUALS(manager.call(instance, QuickTime::kControllerRemoveMovie, nullptr), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(manager.call(instance, QuickTime::kControllerDoAction, &call), QuickTime::kBadComponentInstance);
			manager.close(instance);
		}
	}
};

#endif
