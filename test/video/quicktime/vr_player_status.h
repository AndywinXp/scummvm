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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_STATUS_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_STATUS_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_bar_support.h"
#include "test/video/quicktime/vr_player_support.h"

// What the bar says of a movie that cannot be shown.

class QuickTimeVrPlayerStatusTestSuite : public CxxTest::TestSuite {
public:
	// A node that is neither a panorama nor an object leaves the bar with the message for a wrong version, which stays until
	// a node is entered, and the names of the hot spots do not replace it.
	void testANodeOfAnotherTypeLeavesAMessage() {
		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		QuickTimeVrBarTest::TestPack pack;

		for (int i = 0; i < 3; i++) {
			QuickTimeVrPlayerTest::Rig made(kReleases[i]);

			made.options.resources = pack.pack();
			made.nodes->add(1, QuickTimeVr::kNodePanorama);
			made.nodes->add(3, QuickTimeVr::kNodeObject);

			made.nodes->add(9, 0x41424344);
			made.nodes->setDefault(1);
			made.start();
			made.host.log.clear();

			TS_ASSERT_EQUALS(made.player->goToNode(9, 0, nullptr), QuickTimeVr::kErrInvalidNodeType);
			made.player->idle();
			TS_ASSERT(made.host.log.contains("status 'Status 2';"));

			made.host.log.clear();
			TS_ASSERT_EQUALS(made.player->goToNode(3, 0, nullptr), QuickTimeVr::kErrNone);
			made.player->idle();
			made.player->idle();
			TS_ASSERT(made.host.log.contains("status '';"));
		}
	}
};

#endif
