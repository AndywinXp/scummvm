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

#include "video/quicktime/common/region.h"

// The regions that QuickDraw makes of a bitmap and the way that it maps them from a rectangle to
// another one, with the values that the original gives.
class QuickTimeRegionBitmapTestSuite : public CxxTest::TestSuite {
public:
	void test_a_bitmap_makes_the_pixels_that_are_set() {
		// Two rows of 16 pixels with 4 set from the third, and one with the first and the last
		static const byte kBits[] = {0x3C, 0x00, 0x3C, 0x00, 0x80, 0x01};

		QuickTime::Region region;
		region.setBitmap(kBits, 2, Common::Rect(10, 5, 26, 8));
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(10, 5, 26, 8));

		QuickTime::Region expected(Common::Rect(12, 5, 16, 7));
		expected.unionRect(Common::Rect(10, 7, 11, 8));
		expected.unionRect(Common::Rect(25, 7, 26, 8));
		TS_ASSERT(region == expected);

		for (int y = 4; y < 9; y++) {
			for (int x = 9; x < 27; x++)
				TS_ASSERT_EQUALS(region.contains(x, y), expected.contains(x, y));
		}
	}

	void test_a_run_goes_over_the_bytes_of_a_row() {
		static const byte kBits[] = {0x01, 0xFF, 0x80, 0x00, 0x00, 0x00};

		QuickTime::Region region;
		region.setBitmap(kBits, 3, Common::Rect(-4, 0, 20, 2));
		TS_ASSERT(region.contains(3, 0));
		TS_ASSERT(region.contains(11, 0));
		TS_ASSERT(region.contains(12, 0));
		TS_ASSERT(!region.contains(2, 0));
		TS_ASSERT(!region.contains(13, 0));
		TS_ASSERT(!region.contains(3, 1));
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(3, 0, 13, 1));
	}

	void test_a_bitmap_without_a_pixel_makes_an_empty_region() {
		static const byte kBits[] = {0, 0, 0, 0};

		QuickTime::Region region(Common::Rect(0, 0, 5, 5));
		region.setBitmap(kBits, 2, Common::Rect(0, 0, 16, 2));
		TS_ASSERT(region.isEmpty());
	}

	void test_a_rectangle_is_mapped_by_its_corners() {
		QuickTime::Region region(Common::Rect(10, 20, 30, 40));
		region.map(Common::Rect(0, 0, 100, 100), Common::Rect(0, 0, 50, 50));
		TS_ASSERT(region.isRect());
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(5, 10, 15, 20));

		// A distance is scaled and rounded: 5 of 3 goes to (5 * 4 + 1) / 3 = 7, 6 to 8
		QuickTime::Region pixel(Common::Rect(5, 5, 6, 6));
		pixel.map(Common::Rect(0, 0, 3, 3), Common::Rect(0, 0, 4, 4));
		TS_ASSERT_EQUALS(pixel.bounds(), Common::Rect(7, 7, 8, 8));

		// A rectangle of the same size is moved
		QuickTime::Region moved(Common::Rect(2, 3, 6, 9));
		moved.map(Common::Rect(0, 0, 10, 10), Common::Rect(20, 30, 30, 40));
		TS_ASSERT_EQUALS(moved.bounds(), Common::Rect(22, 33, 26, 39));
	}

	void test_a_region_that_is_not_a_rectangle_is_made_again_from_its_mapped_points() {
		// An L of two rectangles at twice the size
		QuickTime::Region region(Common::Rect(0, 0, 4, 2));
		region.unionRect(Common::Rect(0, 2, 2, 4));
		region.map(Common::Rect(0, 0, 4, 4), Common::Rect(0, 0, 8, 8));

		QuickTime::Region expected(Common::Rect(0, 0, 8, 4));
		expected.unionRect(Common::Rect(0, 4, 4, 8));
		TS_ASSERT(region == expected);
	}

	void test_points_that_fall_together_cancel() {
		// Two rectangles with one row between them, mapped to half the size: the row is gone
		QuickTime::Region region(Common::Rect(0, 0, 10, 3));
		region.unionRect(Common::Rect(0, 4, 10, 10));
		region.map(Common::Rect(0, 0, 10, 10), Common::Rect(0, 0, 5, 5));
		TS_ASSERT(region.isRect());
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(0, 0, 5, 5));
	}
};
