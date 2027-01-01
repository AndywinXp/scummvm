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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_FRAMES_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_FRAMES_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller_script.h"

// The bar of the standard controller of the legacy releases against the original QuickTime engine:
// the movies of the corpus are shown with their controller in the original and in the library, the
// state of the movie is changed (the time, the volume, the flags, the selection, the width of the
// bar) and the rows of the bar are compared by their md5 on a display of 32 and of 16 bits
// (QUICKTIME_LEGACY_CONTROLLER_REFERENCE holds the scripts and what the original printed for them
// for 1.1, 2.01 and 2.12). The tests pass at once when the folder, the corpus or the resource pack
// is not there.

class QuickTimeLegacyControllerFramesTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_bar_looks_as_the_bar_of_the_original_in_every_state_of_the_movie() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_LEGACY_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = folder.empty() ? nullptr : QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		static const char *const families[] = {"frames", "keysel", "widths"};
		Common::String report;
		uint compared = 0, equal = 0;
		QuickTimeLegacyControllerScript::compareReferences(folder, families, ARRAYSIZE(families), pack, compared, equal, report);

		delete pack;
		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal == compared);
	}
};

#endif
