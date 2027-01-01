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

#include "common/util.h"

#include "video/quicktime/common/region.h"

class QuickTimePixelRegionTestSuite : public CxxTest::TestSuite {
public:
	void test_empty_and_rectangular_regions() {
		QuickTime::Region region;
		TS_ASSERT(region.isEmpty());
		TS_ASSERT(!region.contains(0, 0));
		TS_ASSERT(region.bounds().isEmpty());

		region.setRect(Common::Rect(2, 3, 12, 8));
		TS_ASSERT(!region.isEmpty());
		TS_ASSERT(region.isRect());
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(2, 3, 12, 8));
		TS_ASSERT(region.contains(2, 3));
		TS_ASSERT(region.contains(11, 7));
		TS_ASSERT(!region.contains(12, 7));
		TS_ASSERT(!region.contains(11, 8));

		QuickTime::Region empty(Common::Rect(5, 5, 5, 9));
		TS_ASSERT(empty.isEmpty());
	}

	void test_union_of_touching_rectangles_is_one_rectangle() {
		QuickTime::Region region(Common::Rect(0, 0, 10, 4));
		region.unionRect(Common::Rect(0, 4, 10, 9));
		TS_ASSERT(region.isRect());
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(0, 0, 10, 9));

		region.unionRect(Common::Rect(10, 0, 14, 9));
		TS_ASSERT(region.isRect());
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(0, 0, 14, 9));
	}

	void test_intersection_and_difference() {
		QuickTime::Region region(Common::Rect(0, 0, 10, 10));
		region.subtract(QuickTime::Region(Common::Rect(3, 3, 7, 7)));
		TS_ASSERT(!region.isRect());
		TS_ASSERT(!region.contains(5, 5));
		TS_ASSERT(region.contains(2, 5));
		TS_ASSERT(region.contains(7, 5));

		QuickTime::Region ring = region;
		ring.intersectRect(Common::Rect(2, 2, 9, 5));
		TS_ASSERT_EQUALS(ring.bounds(), Common::Rect(2, 2, 9, 5));
		TS_ASSERT(!ring.contains(4, 4));
		TS_ASSERT(ring.contains(4, 2));
	}

	void test_offset_and_rectangle_test() {
		QuickTime::Region region(Common::Rect(0, 0, 4, 4));
		region.unionRect(Common::Rect(10, 10, 14, 14));
		TS_ASSERT(region.intersects(Common::Rect(3, 3, 11, 11)));
		TS_ASSERT(!region.intersects(Common::Rect(4, 0, 10, 10)));
		TS_ASSERT(!region.intersects(Common::Rect(2, 2, 2, 9)));

		region.offset(-5, 7);
		TS_ASSERT(region.contains(-5, 7));
		TS_ASSERT(region.contains(8, 20));
		TS_ASSERT(!region.contains(0, 7));
		TS_ASSERT_EQUALS(region.bounds(), Common::Rect(-5, 7, 9, 21));
	}

	void test_random_operations_against_a_bitmap() {
		uint32 state = 987654321;
		for (int round = 0; round < 400; round++) {
			bool first[kSize][kSize];
			bool second[kSize][kSize];
			QuickTime::Region a, b;
			randomRegion(state, a, first);
			randomRegion(state, b, second);
			checkCanonical(a);
			checkCanonical(b);

			for (int operation = 0; operation < 3; operation++) {
				QuickTime::Region result = a;
				if (operation == 0)
					result.unionWith(b);
				else if (operation == 1)
					result.intersectWith(b);
				else
					result.subtract(b);

				checkCanonical(result);
				for (int y = 0; y < kSize; y++) {
					for (int x = 0; x < kSize; x++) {
						if (result.contains(x, y) != expectedPixel(operation, first[y][x], second[y][x])) {
							TS_FAIL("a region operation gives the wrong pixels");
							return;
						}
					}
				}
			}

			for (int test = 0; test < 6; test++) {
				int left = next(state) % kSize, top = next(state) % kSize;
				Common::Rect rect(left, top, left + next(state) % kSize, top + next(state) % kSize);
				bool expected = false;
				for (int y = MAX<int>(rect.top, 0); y < MIN<int>(rect.bottom, kSize); y++) {
					for (int x = MAX<int>(rect.left, 0); x < MIN<int>(rect.right, kSize); x++)
						expected = expected || first[y][x];
				}

				TS_ASSERT_EQUALS(a.intersects(rect), expected);
			}

			// Equal pixels, equal regions
			QuickTime::Region again;
			for (int y = 0; y < kSize; y++) {
				for (int x = 0; x < kSize; x++) {
					if (first[y][x])
						again.unionRect(Common::Rect(x, y, x + 1, y + 1));
				}
			}

			TS_ASSERT(again == a);
		}
	}

private:
	static const int kSize = 20;

	static bool expectedPixel(int operation, bool first, bool second) {
		if (operation == 0)
			return first || second;

		return operation == 1 ? first && second : first && !second;
	}

	static uint32 next(uint32 &state) {
		state = state * 1103515245 + 12345;
		return (state >> 16) & 0x7FFF;
	}

	static void randomRegion(uint32 &state, QuickTime::Region &region, bool pixels[kSize][kSize]) {
		for (int y = 0; y < kSize; y++) {
			for (int x = 0; x < kSize; x++)
				pixels[y][x] = false;
		}

		int rects = next(state) % 6;
		for (int i = 0; i < rects; i++) {
			int left = next(state) % kSize;
			int top = next(state) % kSize;
			Common::Rect rect(left, top, MIN<int>(kSize, left + 1 + next(state) % 8), MIN<int>(kSize, top + 1 + next(state) % 8));
			region.unionRect(rect);
			for (int y = rect.top; y < rect.bottom; y++) {
				for (int x = rect.left; x < rect.right; x++)
					pixels[y][x] = true;
			}
		}
	}

	static void checkCanonical(const QuickTime::Region &region) {
		// Rebuild the region from its bounds row by row and compare: equal pixels must give equal
		// regions, and an empty region has no bounds
		if (region.isEmpty()) {
			TS_ASSERT(region.bounds().isEmpty());
			return;
		}

		QuickTime::Region rows;
		Common::Rect bounds = region.bounds();
		for (int y = bounds.top; y < bounds.bottom; y++) {
			int start = -1;
			for (int x = bounds.left; x <= bounds.right; x++) {
				bool inside = x < bounds.right && region.contains(x, y);
				if (inside && start < 0)
					start = x;
				else if (!inside && start >= 0) {
					rows.unionRect(Common::Rect(start, y, x, y + 1));
					start = -1;
				}
			}
		}

		TS_ASSERT(rows == region);
	}
};
