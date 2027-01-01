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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_PROPS_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_PROPS_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_player_props_data.h"
#include "test/video/quicktime/vr_player_support.h"

// The interaction properties of the player over three real movies: a script of set and get calls is
// run and every answer is compared with what the original answered at the same release. The movies
// are in the folder named by QUICKTIME_VR_MOVIES; the tests pass at once when it is not there.

class QuickTimeVrPlayerPropertiesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrPlayerTest::Rig Rig;

	// The answers of the script, one word for each call that has one.
	static Common::String answers(Rig &rig, const char *script) {
		Common::String result;
		const char *position = script;

		while (*position) {
			const char *end = strchr(position, '\n');
			const Common::String text(position, end ? (uint)(end - position) : (uint)strlen(position));
			position = end ? end + 1 : position + strlen(position);

			char command[64] = {0};
			char first[64] = {0};
			char second[64] = {0};
			sscanf(text.c_str(), "%63s %63s %63s", command, first, second);

			if (!strcmp(command, "clock")) {
				rig.host.now = (uint32)strtoul(first, nullptr, 10);
			} else if (!strcmp(command, "idle")) {
				rig.player->idle();
			} else if (!strcmp(command, "node")) {
				uint32 id = (uint32)strtoul(first, nullptr, 10);

				if (!strcmp(first, "back"))
					id = QuickTimeVr::kNodeIdBack;

				const int32 error = rig.player->goToNode(id, 0, nullptr);
				result += Common::String::format("%sn%d", result.empty() ? "" : " ", (int)error);
			} else if (!strcmp(command, "setprop")) {
				const int32 error = rig.player->setInteractionProperty((uint32)strtoul(first, nullptr, 0), strtod(second, nullptr));
				result += Common::String::format("%s%d", result.empty() ? "" : " ", (int)error);
			} else if (!strcmp(command, "getprop")) {
				const uint32 property = (uint32)strtoul(first, nullptr, 0);
				double value = 0.0;
				const int32 error = rig.player->getInteractionProperty(property, value);
				result += Common::String::format("%s%d/", result.empty() ? "" : " ", (int)error);

				if ((property & 0x4FFFFFFFu) == 102)
					result += Common::String::format("%.9g", (double)(float)value);
				else
					result += Common::String::format("%d", (int)value);
			}
		}

		return result;
	}

	static void compare(const char *movie, const char *script, const char *const *expected) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			if (!rig.useMovie(folder + "/qt3.0_cd_mac/" + movie + ".mov")) {
				TS_WARN((Common::String(movie) + " is not in the folder of the movies").c_str());
				return;
			}

			TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
			const Common::String got = answers(rig, script);
			const Common::String want(expected[i]);

			if (got == want)
				continue;

			uint index = 0;
			uint word = 0;
			while (index < got.size() && index < want.size() && got[index] == want[index]) {
				if (got[index] == ' ')
					word++;

				index++;
			}

			uint begin = index;
			while (begin > 0 && want[begin - 1] != ' ')
				begin--;

			uint endWant = index;
			while (endWant < want.size() && want[endWant] != ' ')
				endWant++;

			uint endGot = index;
			while (endGot < got.size() && got[endGot] != ' ')
				endGot++;

			TS_FAIL(Common::String::format("%s at release %u, word %u: the original answered %s, here %s", movie, i, word,
			                               Common::String(want.c_str() + begin, endWant - begin).c_str(),
			                               Common::String(got.c_str() + begin, endGot - begin).c_str())
			            .c_str());
		}
	}

public:
	void setUp() { Common::install_null_g_system(); }
	void tearDown() { Common::uninstall_null_g_system(); }

	void testPanoramasAndObjects() { compare("QTVR3", QuickTimeVrPlayerPropsData::kScript, QuickTimeVrPlayerPropsData::kMixed); }
	void testPanoramasOnly() { compare("QTVR1", QuickTimeVrPlayerPropsData::kScript, QuickTimeVrPlayerPropsData::kPanoramas); }
	void testObjectsOnly() { compare("skull", QuickTimeVrPlayerPropsData::kScript, QuickTimeVrPlayerPropsData::kObjects); }
	void testWalkBetweenKinds() { compare("QTVR3", QuickTimeVrPlayerPropsData::kWalkScript, QuickTimeVrPlayerPropsData::kWalk); }
};

#endif
