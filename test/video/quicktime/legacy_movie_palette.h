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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_MOVIE_PALETTE_H
#define TEST_VIDEO_QUICKTIME_LEGACY_MOVIE_PALETTE_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_movie_fakes.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/legacy/video_description.h"

// The palette of the images of a video track when the colour table of the movie ('ctab') is there: the releases from 2.01 take it
// for the images that name a standard table, and keep the table that a description carries.

class QuickTimeLegacyMoviePaletteTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_color_table_of_the_movie_is_the_palette_in_place_of_a_standard_table() {
		QuickTimeLegacyTest::ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(8);
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(QuickTime::kVersion2_12, options));
		TS_ASSERT(runtime != nullptr);
		if (!runtime)
			return;

		QuickTimeLegacy::LegacyRuntime &legacy = static_cast<QuickTimeLegacy::LegacyRuntime &>(*runtime);
		QuickTime::SampleDescription entry;
		entry.kind = QuickTime::kMediaVideo;
		entry.format = MKTAG('r', 'l', 'e', ' ');
		entry.video.width = 16;
		entry.video.height = 16;
		entry.video.depth = 8;
		entry.video.clutId = -1;

		QuickTime::ColorTable table;
		QuickTime::ColorTableEntry red;
		red.value = 0;
		red.red = 0xFFFF;
		red.green = 0;
		red.blue = 0;
		table.entries.push_back(red);

		// Without the table of the movie the images take the standard table of their depth, which starts with white
		QuickTimeLegacy::VideoDescription standard(legacy.components(), entry, nullptr);
		TS_ASSERT(standard.isValid());
		TS_ASSERT(standard.palette() != nullptr);
		if (standard.palette()) {
			TS_ASSERT_EQUALS(standard.palette()[0], 0xFF);
			TS_ASSERT_EQUALS(standard.palette()[1], 0xFF);
		}

		QuickTimeLegacy::VideoDescription followed(legacy.components(), entry, &table);
		TS_ASSERT(followed.isValid());
		TS_ASSERT(followed.palette() != nullptr);
		if (followed.palette()) {
			TS_ASSERT_EQUALS(followed.palette()[0], 0xFF);
			TS_ASSERT_EQUALS(followed.palette()[1], 0);
			TS_ASSERT_EQUALS(followed.palette()[2], 0);
		}

		// A description that carries a table of its own keeps it
		entry.video.clutId = 0;
		entry.video.hasColorTable = true;
		QuickTime::ColorTableEntry green;
		green.value = 0;
		green.red = 0;
		green.green = 0xFFFF;
		green.blue = 0;
		entry.video.colorTable.entries.push_back(green);
		QuickTimeLegacy::VideoDescription own(legacy.components(), entry, &table);
		TS_ASSERT(own.isValid());
		if (own.palette()) {
			TS_ASSERT_EQUALS(own.palette()[0], 0);
			TS_ASSERT_EQUALS(own.palette()[1], 0xFF);
		}

		// The grey depths take the table of the movie as well
		QuickTime::SampleDescription grey;
		grey.kind = QuickTime::kMediaVideo;
		grey.format = MKTAG('r', 'l', 'e', ' ');
		grey.video.width = 16;
		grey.video.height = 16;
		grey.video.depth = 40;
		QuickTimeLegacy::VideoDescription greyFollowed(legacy.components(), grey, &table);
		if (greyFollowed.palette())
			TS_ASSERT_EQUALS(greyFollowed.palette()[1], 0);
	}
};

#endif
