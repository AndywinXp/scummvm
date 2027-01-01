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

#include "video/quicktime/modern/capabilities.h"

// What differs between the releases in the import of AVI files, and which releases have an importer
// at all
class QuickTimeAviReleasesTestSuite : public CxxTest::TestSuite {
public:
	void test_the_modern_releases_that_import_avi_files_are_4_1_2_and_5_02() {
		TS_ASSERT(!QuickTimeModern::ModernCapabilities::forVersion(QuickTime::kVersion3_0).has(QuickTimeModern::kCapAviImport));
		TS_ASSERT(QuickTimeModern::ModernCapabilities::forVersion(QuickTime::kVersion4_12).has(QuickTimeModern::kCapAviImport));
		TS_ASSERT(QuickTimeModern::ModernCapabilities::forVersion(QuickTime::kVersion5_02).has(QuickTimeModern::kCapAviImport));
	}
};
