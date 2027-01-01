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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_EVENTS_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_EVENTS_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller_script.h"

// The actions, the mouse and the keys of the standard controller of the legacy releases against the
// original QuickTime engine: a script of actions, presses, drags with the pointer inside and
// outside the parts of the bar, held step buttons, keys with and without shift and control,
// messages of the player and clicks on the movie is played on movies of the corpus in the original
// and in the library. What is compared is what the original printed: the answer of each call, the
// time, the rate, the volume, the rectangle and the flags of the controller, and the md5 of the bar
// while a button is down (QUICKTIME_LEGACY_CONTROLLER_REFERENCE holds the scripts and the output of
// the original for 1.1, 2.01 and 2.12 on a display of 32 and of 16 bits). The time is left out
// where the original ran in real time. The tests pass at once when the folder, the corpus or the
// resource pack is not there.

class QuickTimeLegacyControllerEventsTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_actions_answer_and_change_the_movie_as_in_the_original() {
		static const char *const families[] = {"actions", "bounds"};
		compareFamilies(families, ARRAYSIZE(families));
	}

	void test_the_mouse_moves_the_movie_and_draws_the_bar_as_in_the_original() {
		static const char *const families[] = {"buttons", "buttonsout", "slider", "sliderkeys", "volume", "repeat", "zones"};
		compareFamilies(families, ARRAYSIZE(families));
	}

	void test_the_keys_the_messages_of_the_player_and_the_end_of_the_movie_are_handled_as_in_the_original() {
		static const char *const families[] = {"keys", "messages", "movieclick", "playsel", "playend", "everyframe"};
		compareFamilies(families, ARRAYSIZE(families));
	}

private:
	void compareFamilies(const char *const *families, uint count) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_LEGACY_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = folder.empty() ? nullptr : QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		Common::String report;
		uint compared = 0, equal = 0;
		QuickTimeLegacyControllerScript::compareReferences(folder, families, count, pack, compared, equal, report);

		delete pack;
		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal == compared);
	}
};

#endif
