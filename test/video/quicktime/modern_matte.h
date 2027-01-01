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

#include "video/quicktime/modern/matte.h"

// The pixels that a picture shows through the matte of a track, against what the original QuickTime
// draws for the same picture and matte (the rows of the expected pictures are the pixels that it
// changed).
class QuickTimeModernMatteMaskTestSuite : public CxxTest::TestSuite {
	// A matte of 64 pixels in a row with one black column at 32, three rows, in the table of grays
	// that has white first
	static QuickTimeModern::Matte columnMatte() {
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(64, 3);
		matte.shortRows = true;
		matte.alpha.resize(64 * 3);
		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 64; x++)
				matte.alpha[(uint)(y * 64 + x)] = x == 32 ? 255 : 0;
		}

		return matte;
	}

	static Common::String row(const QuickTime::Region &shown, int y, int width) {
		Common::String text;
		for (int x = 0; x < width; x++)
			text += shown.contains(x, y) ? '#' : '.';

		return text;
	}

	void checkColumnMatte(int left, int pixelShift, const char *expected) {
		QuickTime::Region shown;
		const QuickTimeModern::Matte matte = columnMatte();
		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(64, 3), Common::Rect(left, 0, left + 64, 3), 0, nullptr, Common::Rect(44, 3),
			pixelShift, QuickTime::kVersion3_0, shown));

		for (int y = 0; y < 3; y++)
			TS_ASSERT_EQUALS(row(shown, y, 44), Common::String(expected));
	}

public:
	// The pixels are read from the bits in groups of 32 that start at a word of the surface: a
	// group whose bits come from two words has all the pixels before the second word shown if the
	// first bit of the second word is set
	void test_a_set_bit_at_the_start_of_a_word_shows_the_pixels_before_it() {
		checkColumnMatte(-20, 5, "#############...............................");
		checkColumnMatte(-19, 5, "##############..............................");
		checkColumnMatte(-5, 5, "############################................");
	}

	void test_the_pixels_of_a_surface_of_16_and_8_bits_are_read_the_same_way() {
		checkColumnMatte(-20, 4, "#############...............................");
		checkColumnMatte(-19, 4, "##############..............................");
		checkColumnMatte(-5, 3, "############################................");
	}

	void test_a_matte_of_white_shows_nothing_and_a_matte_of_black_all() {
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(10, 6);
		matte.shortRows = true;
		matte.alpha.resize(60, 0);

		QuickTime::Region shown;
		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(10, 6), Common::Rect(3, 2, 13, 8), 0, nullptr, Common::Rect(40, 20), 5,
			QuickTime::kVersion3_0, shown));
		TS_ASSERT(shown.isEmpty());

		for (uint i = 0; i < matte.alpha.size(); i++)
			matte.alpha[i] = 255;

		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(10, 6), Common::Rect(3, 2, 13, 8), 0, nullptr, Common::Rect(40, 20), 5,
			QuickTime::kVersion3_0, shown));
		TS_ASSERT_EQUALS(shown.bounds(), Common::Rect(3, 2, 13, 8));
		TS_ASSERT(shown.isRect());
	}

	// The matte is dithered only where the clip lets the picture through: the first row of the clip
	// starts at its left side
	void test_the_dither_is_made_inside_the_clip() {
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(16, 6);
		matte.shortRows = true;
		matte.alpha.resize(16 * 6, 100);

		static const char *const kExpected[6] = {
			"................",
			".....#..#..#....",
			"....#..#..#.....",
			".....#.#.#.#....",
			"....#.#.#.#.....",
			"................"
		};

		const QuickTime::Region clip(Common::Rect(4, 1, 12, 5));
		QuickTime::Region shown;
		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(16, 6), Common::Rect(16, 6), 0, &clip, Common::Rect(16, 6), 5,
			QuickTime::kVersion3_0, shown));

		for (int y = 0; y < 6; y++)
			TS_ASSERT_EQUALS(row(shown, y, 16), Common::String(kExpected[y]));
	}

	// The first release does not draw a picture that is scaled when it has a matte; the later ones
	// do, and what they draw is not made here
	void test_a_scaled_picture_has_nothing_shown_by_the_first_release() {
		QuickTimeModern::Matte matte = columnMatte();
		QuickTime::Region shown;
		shown.setRect(Common::Rect(0, 0, 3, 3));

		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(64, 3), Common::Rect(0, 0, 128, 6), 0, nullptr, Common::Rect(128, 6), 5,
			QuickTime::kVersion3_0, shown));
		TS_ASSERT(shown.isEmpty());
	}

	// The later releases stretch the bits: the one set bit of the column matte becomes two columns
	// of two rows
	void test_a_picture_that_is_scaled_has_its_bits_stretched_by_the_later_releases() {
		QuickTimeModern::Matte matte = columnMatte();
		QuickTime::Region shown;

		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(64, 3), Common::Rect(0, 0, 128, 6), 0, nullptr, Common::Rect(128, 6), 5,
			QuickTime::kVersion4_12, shown));
		TS_ASSERT_EQUALS(shown.bounds(), Common::Rect(64, 0, 66, 6));
		TS_ASSERT(shown.isRect());

		// A reduction takes a bit when one of the columns that go to a pixel has it: the column 32
		// is in the pixel 16 of 32
		TS_ASSERT(QuickTimeModern::MatteMask::ofSequence(matte, Common::Rect(64, 3), Common::Rect(0, 0, 32, 3), 0, nullptr, Common::Rect(128, 6), 5,
			QuickTime::kVersion5_02, shown));
		TS_ASSERT_EQUALS(shown.bounds(), Common::Rect(16, 0, 17, 3));
	}

	// A picture that a handler drew goes through the whole matte, dithered and made a region, moved
	// to the destination and cut by the clip
	void test_a_layer_is_drawn_through_the_region_of_the_dithered_matte() {
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(16, 6);
		matte.shortRows = true;
		matte.alpha.resize(16 * 6, 100);

		static const char *const kExpected[8] = {
			"........................",
			"........................",
			"......#..#.#..#..#......",
			"....#.#.#...#.#.#.#.....",
			".....#.#.#.#.#.#.#......",
			"....#...#.#...#...#.....",
			"........................",
			"........................"
		};

		const QuickTime::Region clip(Common::Rect(4, 2, 20, 6));
		QuickTime::Region shown;
		QuickTimeModern::MatteMask::ofImage(matte, Common::Rect(16, 6), Common::Rect(3, 1, 19, 7), &clip, QuickTime::kVersion3_0, shown);

		for (int y = 0; y < 8; y++)
			TS_ASSERT_EQUALS(row(shown, y, 24), Common::String(kExpected[y]));
	}
};
