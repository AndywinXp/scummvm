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

#include "video/quicktime/types.h"

class QuickTimeReleasesTestSuite : public CxxTest::TestSuite {
public:
	void test_versions_are_ordered() {
		TS_ASSERT(QuickTime::kVersion1_1 < QuickTime::kVersion2_01);
		TS_ASSERT(QuickTime::kVersion2_01 < QuickTime::kVersion2_12);
		TS_ASSERT(QuickTime::kVersion2_12 < QuickTime::kVersion3_0);
		TS_ASSERT(QuickTime::kVersion3_0 < QuickTime::kVersion4_12);
		TS_ASSERT(QuickTime::kVersion4_12 < QuickTime::kVersion5_02);
		TS_ASSERT_EQUALS((int)QuickTime::kVersion4_12, 412);
	}

	void test_legacy_split() {
		TS_ASSERT(QuickTime::isLegacy(QuickTime::kVersion2_12));
		TS_ASSERT(!QuickTime::isLegacy(QuickTime::kVersion3_0));
	}
};
