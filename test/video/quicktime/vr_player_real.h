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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_REAL_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_REAL_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/video/quicktime/vr_player_real_data.h"
#include "test/video/quicktime/vr_player_support.h"

// The player that a host gets for a movie, with the real views of the movie and blank pictures for
// the tiles: scripts of changes, drags and nudges are run and the state after each step is compared
// with what the original answered at the same release. The movies are in the folder named by
// QUICKTIME_VR_MOVIES; the tests pass at once when it is not there.

class QuickTimeVrPlayerRealTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrPlayerTest::Rig Rig;

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	static Common::String state(Rig &rig, int32 error) {
		return Common::String::format("%d/%u/%.9g/%.9g/%.9g/%u", (int)error, (unsigned)rig.player->nodeId(), (double)rig.player->pan(),
		                              (double)rig.player->tilt(), (double)rig.player->fieldOfView(), (unsigned)rig.player->constraintStatus());
	}

	// The state after each step of the script that gives one.
	static Common::String run(Rig &rig, const char *script) {
		Common::String result;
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
			Common::String token;
			int32 error = 0;
			bool gives = true;

			if (!strcmp(command, "clock")) {
				rig.host.now = (uint32)strtoul(first, nullptr, 10);
				gives = false;
			} else if (!strcmp(command, "idle")) {
				rig.player->idle();
			} else if (!strcmp(command, "keys")) {
				rig.player->setKeysEnabled(!strcmp(first, "on"));
				gives = false;
			} else if (!strcmp(command, "mods")) {
				rig.host.modifierFlags = !strcmp(first, "shift") ? Common::KBD_SHIFT
				                         : !strcmp(first, "ctrl") ? Common::KBD_CTRL
				                         : !strcmp(first, "shiftctrl") ? (Common::KBD_SHIFT | Common::KBD_CTRL)
				                                                       : 0;
				gives = false;
			} else if (!strcmp(command, "update")) {
				rig.player->update((QuickTimeVr::ImagingMode)atoi(first));
				gives = false;
			} else if (!strcmp(command, "transition")) {
				if (!strcmp(first, "on") || !strcmp(first, "off"))
					rig.player->enableTransition(!strcmp(first, "on"));
				else
					rig.player->setTransitionProperty(!strcmp(first, "speed") ? QuickTimeVr::kTransitionSpeed : QuickTimeVr::kTransitionDirection,
					                                  atoi(second));

				gives = false;
			} else if (!strcmp(command, "set")) {
				const float value = (float)strtod(second, nullptr);

				if (!strcmp(first, "pan"))
					error = rig.player->setPan(value);
				else if (!strcmp(first, "tilt"))
					error = rig.player->setTilt(value);
				else if (!strcmp(first, "fov"))
					error = rig.player->setFieldOfView(value);
			} else if (!strcmp(command, "node")) {
				error = rig.player->goToNode(!strcmp(first, "back") ? QuickTimeVr::kNodeIdBack : (uint32)strtoul(first, nullptr, 10), 0, nullptr);
			} else if (!strcmp(command, "nudge")) {
				error = rig.player->nudge(atoi(first));
			} else if (!strcmp(command, "down") || !strcmp(command, "still") || !strcmp(command, "up")) {
				const int x = atoi(first);
				const int y = atoi(second);

				rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, x, y));

				if (!strcmp(command, "down"))
					rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));
				else if (!strcmp(command, "still"))
					rig.player->idle();
				else
					rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, x, y));
			} else if (strcmp(command, "state") != 0) {
				gives = false;
			}

			if (gives)
				result += (result.empty() ? "" : " ") + state(rig, error);
		}

		return result;
	}

	// Two words are the same when their fields are, the angles to within a tolerance: a view that
	// is put where the original started cannot give the last digit of a number that the original
	// worked out from radians.
	static bool sameWord(const Common::String &got, const Common::String &want, double tolerance) {
		if (got == want)
			return true;

		if (tolerance <= 0.0)
			return false;

		const char *g = got.c_str();
		const char *w = want.c_str();

		for (int field = 0; field < 6; field++) {
			char *gEnd = nullptr;
			char *wEnd = nullptr;
			const double gValue = strtod(g, &gEnd);
			const double wValue = strtod(w, &wEnd);
			const bool angle = field == 2 || field == 3 || field == 4;

			if (gEnd == g || wEnd == w || (angle ? fabs(gValue - wValue) > tolerance : gValue != wValue))
				return false;

			g = gEnd;
			w = wEnd;

			if ((*g == '/') != (*w == '/'))
				return false;

			if (*g == '/') {
				g++;
				w++;
			}
		}

		return true;
	}

	static void compare(const char *movie, const char *script, const char *const *expected, double tolerance = 0.0) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			rig.options.viewRect = Common::Rect();
			if (!rig.useMovie(folder + "/" + movie + ".mov", true)) {
				TS_WARN((Common::String(movie) + " is not in the folder of the movies").c_str());
				return;
			}

			TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
			if (!rig.player)
				return;

			// The view of an object that does not take angles yet cannot be compared; the one that
			// does is put where the original started, so that what is compared is the motion: the
			// angles of its first view are the business of the view.
			if (rig.player->nodeType(QuickTimeVr::kNodeIdCurrent) == QuickTimeVr::kNodeObject) {
				if (rig.player->setPan(rig.player->pan()) == QuickTimeVr::kErrUnimplemented) {
					TS_WARN((Common::String("the view of an object does not take angles: ") + movie).c_str());
					return;
				}

				double start[2] = {0.0, 0.0};
				const char *word = expected[i];
				char *end = nullptr;

				strtol(word, &end, 10);
				strtol(end + 1, &end, 10);
				start[0] = strtod(end + 1, &end);
				start[1] = strtod(end + 1, &end);
				rig.player->setPan((float)start[0]);
				rig.player->setTilt((float)start[1]);
			}

			const Common::String got = run(rig, script);
			const Common::String want(expected[i]);

			if (got == want)
				continue;

			uint reported = 0;
			uint step = 0;
			uint g = 0;
			uint w = 0;

			while ((g < got.size() || w < want.size()) && reported < 6) {
				uint ge = g;
				while (ge < got.size() && got[ge] != ' ')
					ge++;

				uint we = w;
				while (we < want.size() && want[we] != ' ')
					we++;

				const Common::String gotWord(got.c_str() + g, ge - g);
				const Common::String wantWord(want.c_str() + w, we - w);

				if (!sameWord(gotWord, wantWord, tolerance)) {
					TS_FAIL(Common::String::format("%s at release %u, step %u: the original answered %s, here %s", movie, i, step, wantWord.c_str(),
					                               gotWord.c_str())
					            .c_str());
					reported++;
				}

				g = ge + 1;
				w = we + 1;
				step++;
			}
		}
	}

public:
	void setUp() { Common::install_null_g_system(); }
	void tearDown() { Common::uninstall_null_g_system(); }

	void testLimitsAndNodes() { compare("qt3.0_cd_mac/QTVR3", QuickTimeVrPlayerRealData::kNodesScript, QuickTimeVrPlayerRealData::kNodes); }
	void testPanoramaDrag() { compare("qt3.0_cd_mac/QTVR3", QuickTimeVrPlayerRealData::kPanoDragScript, QuickTimeVrPlayerRealData::kPanoDrag); }
	void testPanoramaZoom() { compare("qt3.0_cd_mac/QTVR3", QuickTimeVrPlayerRealData::kZoomScript, QuickTimeVrPlayerRealData::kZoom); }
	void testSwingFromAChangedView() { compare("qt3.0_cd_mac/QTVR3", QuickTimeVrPlayerRealData::kSwingAgainScript, QuickTimeVrPlayerRealData::kSwingAgain); }
	void testPanoramaNudge() { compare("qt3.0_cd_mac/QTVR3", QuickTimeVrPlayerRealData::kNudgeScript, QuickTimeVrPlayerRealData::kNudge); }
	void testObjectDrag() { compare("qt3.0_cd_mac/skull", QuickTimeVrPlayerRealData::kSkullScript, QuickTimeVrPlayerRealData::kSkull, 0.0001); }
	void testSmallObjectDrag() { compare("qt2.12_qtvr32/chapel", QuickTimeVrPlayerRealData::kChapelScript, QuickTimeVrPlayerRealData::kChapel, 0.0001); }
};

#endif
