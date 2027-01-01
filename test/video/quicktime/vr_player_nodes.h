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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_NODES_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_NODES_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/video/quicktime/vr_player_nodes_data.h"
#include "test/video/quicktime/vr_player_support.h"

// The changes of node of the player over the nodes of a real movie, with the views of the fakes: a
// script of changes of node and of angles is run and every answer is compared with what the
// original answered for the same script at the same release. The movie is QTVR3 of the folder named
// by QUICKTIME_VR_MOVIES, a movie of six nodes; the tests pass at once when it is not there.

class QuickTimeVrPlayerNodesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrPlayerTest::Rig Rig;

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	// The keys of a call of the original that took them as the flags of its own system.
	static int modifiersOf(uint32 flags) {
		return ((flags & 0x200) ? Common::KBD_SHIFT : 0) | ((flags & 0x1000) ? Common::KBD_CTRL : 0) | ((flags & 0x100) ? Common::KBD_META : 0) |
		       ((flags & 0x800) ? Common::KBD_ALT : 0);
	}

	static Common::String numbers(float pan, float tilt, float fieldOfView) {
		return Common::String::format("pan %.9g tilt %.9g fov %.9g", (double)pan, (double)tilt, (double)fieldOfView);
	}

	// What the host was told since the last step, in the words of the transcript.
	static Common::String callbacks(Rig &rig) {
		Common::String lines;
		const Common::String log = rig.host.log;
		rig.host.log.clear();

		uint start = 0;
		while (start < log.size()) {
			uint end = start;
			while (end < log.size() && log[end] != ';')
				end++;

			const Common::String entry(log.c_str() + start, end - start);
			unsigned from, to;
			if (sscanf(entry.c_str(), "leave %u>%u", &from, &to) == 2)
				lines += Common::String::format("callback leaving %u > %u\n", from, to);
			else if (sscanf(entry.c_str(), "enter %u", &from) == 1)
				lines += Common::String::format("callback entering %u\n", from);

			start = end + 1;
		}

		return lines;
	}

	static Common::String line(Rig &rig, const char *what, int error) {
		return Common::String::format("%s error %d node %u ", what, error, (unsigned)rig.player->nodeId()) +
		       numbers(rig.player->pan(), rig.player->tilt(), rig.player->fieldOfView()) + "\n";
	}

	// Run a script and write the transcript in the words of the original's.
	static Common::String run(Rig &rig, const char *script) {
		Common::String transcript;
		const char *position = script;

		while (*position) {
			const char *end = strchr(position, '\n');
			const Common::String text(position, end ? (uint)(end - position) : (uint)strlen(position));
			position = end ? end + 1 : position + strlen(position);

			char command[64] = {0};
			char first[64] = {0};
			char second[64] = {0};
			char third[64] = {0};
			sscanf(text.c_str(), "%63s %63s %63s %63s", command, first, second, third);
			transcript += "> " + text + "\n";

			if (!strcmp(command, "clock")) {
				rig.host.now = (uint32)strtoul(first, nullptr, 10);
			} else if (!strcmp(command, "down") || !strcmp(command, "still") || !strcmp(command, "up")) {
				const int x = atoi(first);
				const int y = atoi(second);

				rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, x, y));

				if (!strcmp(command, "down")) {
					rig.host.modifierFlags = modifiersOf((uint32)strtoul(third, nullptr, 10));
					rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));
				} else if (!strcmp(command, "still")) {
					rig.player->idle();
				} else {
					rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, x, y));
				}

				transcript += callbacks(rig) + line(rig, command, 0);
			} else if (!strcmp(command, "state")) {
				transcript += line(rig, "state", 0);
			} else if (!strcmp(command, "idle")) {
				rig.player->idle();
				transcript += callbacks(rig) + line(rig, "idle", 0);
			} else if (!strcmp(command, "set")) {
				const float value = (float)strtod(second, nullptr);
				int32 error = 0;

				if (!strcmp(first, "pan"))
					error = rig.player->setPan(value);
				else if (!strcmp(first, "tilt"))
					error = rig.player->setTilt(value);
				else if (!strcmp(first, "fov"))
					error = rig.player->setFieldOfView(value);

				transcript += callbacks(rig) + line(rig, "set", error);
			} else if (!strcmp(command, "node")) {
				uint32 id = (uint32)strtoul(first, nullptr, 10);

				if (!strcmp(first, "back"))
					id = QuickTimeVr::kNodeIdBack;
				else if (!strcmp(first, "default"))
					id = QuickTimeVr::kNodeIdDefault;
				else if (!strcmp(first, "current"))
					id = QuickTimeVr::kNodeIdCurrent;

				const int32 error = rig.player->goToNode(id, 0, nullptr);
				transcript += callbacks(rig) + line(rig, "node", error);
			} else if (!strcmp(command, "trigger")) {
				const int32 error = rig.player->triggerHotSpot((uint32)strtoul(first, nullptr, 10));
				transcript += callbacks(rig) + line(rig, "trigger", error);
			} else if (!strcmp(command, "leaving")) {
				rig.host.allowLeaving = strcmp(first, "cancel") != 0;
			}
		}

		return transcript;
	}

	static bool movieFolder(Common::String &path) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");

		if (folder.empty())
			return false;

		path = folder + "/qt3.0_cd_mac/QTVR3.mov";
		return true;
	}

	static void compare(QuickTime::Version version, const char *script, const char *expected, bool realViews = false) {
		Common::String path;
		if (!movieFolder(path))
			return;

		Rig rig(version);
		rig.options.viewRect = Common::Rect(0, 0, 366, 252);
		if (!rig.useMovie(path, realViews)) {
			TS_WARN("QTVR3 is not in the folder of the movies");
			return;
		}

		TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
		rig.host.log.clear();

		const Common::String got = run(rig, script);
		const Common::String want(expected);

		if (got == want)
			return;

		uint index = 0;
		while (index < got.size() && index < want.size() && got[index] == want[index])
			index++;

		uint begin = index;
		while (begin > 0 && want[begin - 1] != '\n')
			begin--;

		uint endWant = index;
		while (endWant < want.size() && want[endWant] != '\n')
			endWant++;

		uint endGot = index;
		while (endGot < got.size() && got[endGot] != '\n')
			endGot++;

		TS_FAIL((Common::String("the transcripts differ; the original: ") + Common::String(want.c_str() + begin, endWant - begin) + " | here: " +
		         Common::String(got.c_str() + begin, endGot - begin))
		            .c_str());
	}

public:
	void setUp() { Common::install_null_g_system(); }
	void tearDown() { Common::uninstall_null_g_system(); }

	void testFirstRelease() { compare(QuickTime::kVersion3_0, QuickTimeVrPlayerNodesData::kScript, QuickTimeVrPlayerNodesData::kFirstRelease); }
	void testSecondRelease() { compare(QuickTime::kVersion4_12, QuickTimeVrPlayerNodesData::kScript, QuickTimeVrPlayerNodesData::kLaterReleases); }
	void testLastRelease() { compare(QuickTime::kVersion5_02, QuickTimeVrPlayerNodesData::kScript, QuickTimeVrPlayerNodesData::kLaterReleases); }

	void testDragFirstRelease() { compare(QuickTime::kVersion3_0, QuickTimeVrPlayerNodesData::kDragScript, QuickTimeVrPlayerNodesData::kDrag); }
	void testDragSecondRelease() { compare(QuickTime::kVersion4_12, QuickTimeVrPlayerNodesData::kDragScript, QuickTimeVrPlayerNodesData::kDrag); }
	void testDragLastRelease() { compare(QuickTime::kVersion5_02, QuickTimeVrPlayerNodesData::kDragScript, QuickTimeVrPlayerNodesData::kDrag); }
};

#endif
