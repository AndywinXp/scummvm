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

#include "common/array.h"
#include "common/str.h"
#include "common/stream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_sound_script_player.h"

// What the movies with sound of MPEG audio, of QDesign Music 2 and of MACE play when a host plays them
// backward, forward at other rates, stops them and sets them to another time, against what the original
// played for the same calls (see modern_sound_script_player.h for the tables). Their folders are named by
// QUICKTIME_MP3_REFS, QUICKTIME_QDM2_REFS and QUICKTIME_MACE_REFS; the tests pass at once without them.

class QuickTimeModernSoundScriptsTestSuite : public CxxTest::TestSuite {
	static void expectSame(const char *variable) {
		Common::Array<Common::String> failures;
		const Common::String folder = QuickTimeAtomsFiles::environmentValue(variable);
		const uint played = QuickTimeModernSoundScripts::compareScripts(folder, failures);
		for (uint i = 0; i < failures.size(); i++)
			TS_FAIL(failures[i].c_str());

		if (!folder.empty())
			TS_WARN(Common::String::format("%u scripts played", played).c_str());
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_movies_with_mpeg_audio_play_like_the_original_when_a_host_plays_them_backward_and_at_other_rates() {
		expectSame("QUICKTIME_MP3_REFS");
	}

	void test_movies_with_qdesign_music_2_play_like_the_original_when_a_host_plays_them_backward_and_at_other_rates() {
		expectSame("QUICKTIME_QDM2_REFS");
	}

	void test_movies_with_mace_play_like_the_original_when_a_host_plays_them_backward_and_at_other_rates() {
		expectSame("QUICKTIME_MACE_REFS");
	}
};
