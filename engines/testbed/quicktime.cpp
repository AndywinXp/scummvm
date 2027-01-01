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

#include "testbed/quicktime.h"

#include "video/quicktime/types.h"

namespace Testbed {

TestExitStatus QuickTimetests::testReleases() {
	static const QuickTime::Version versions[] = {
		QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
		QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02
	};

	for (uint i = 0; i < ARRAYSIZE(versions); i++) {
		QuickTime::Version version = versions[i];
		Testsuite::logDetailedPrintf("Release %d: cinepak band multiple %d, task budget %d ms\n", (int)versions[i],
		                             (int)(version >= QuickTime::kVersion2_12 ? 8 : 4),
				(int)(version == QuickTime::kVersion1_1 ? 50 : (version < QuickTime::kVersion3_0 ? 35 : 0)));
	}

	return kTestPassed;
}

QuickTimeTestSuite::QuickTimeTestSuite() {
	_isTsEnabled = false;
	addTest("testReleases", &QuickTimetests::testReleases, false);
}

} // End of namespace Testbed
