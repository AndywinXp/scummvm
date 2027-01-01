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

#include "common/array.h"
#include "common/endian.h"

#include "video/quicktime/modern/sprite_coverage.h"

// The pixels that the data of a picture of the run length codec writes, worked out from rows that
// are written out by hand: the skip that starts a row (the units to pass, plus one), the packets (a
// count of units that follow, a repeat of one unit, an end of the row) and the end of the data.

class QuickTimeModernSpriteCoverageTestSuite : public CxxTest::TestSuite {
	typedef Common::Array<byte> Bytes;

	static QuickTime::SampleDescription describe(uint32 format, int width, int height, int depth) {
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = format;
		description.video.width = (uint16)width;
		description.video.height = (uint16)height;
		description.video.depth = (uint16)depth;
		return description;
	}

	// The picture of the data of rows: the size of the whole, and a header that is empty
	static Bytes picture(const Bytes &rows) {
		Bytes data;
		const uint32 size = rows.size() + 6;
		data.push_back((byte)(size >> 24));
		data.push_back((byte)(size >> 16));
		data.push_back((byte)(size >> 8));
		data.push_back((byte)size);
		data.push_back(0);
		data.push_back(0);
		for (uint i = 0; i < rows.size(); i++)
			data.push_back(rows[i]);

		return data;
	}

	static void unit(Bytes &out, byte a, byte b, byte c, byte d) {
		out.push_back(a);
		out.push_back(b);
		out.push_back(c);
		out.push_back(d);
	}

	// The alpha of the pixel of a matte, 0 for a pixel outside of it
	static int alphaAt(const QuickTimeModern::Matte &matte, int x, int y) {
		return matte.alpha[(uint)(y * matte.bounds.width() + x)];
	}

	// The pixels of a row, written as 1 for a pixel that is written
	static Common::String rowOf(const QuickTimeModern::Matte &matte, int y) {
		Common::String row;
		for (int x = 0; x < matte.bounds.width(); x++)
			row += alphaAt(matte, x, y) ? '1' : '0';

		return row;
	}

	// Three rows of eight 32 bit pixels: units 2 and 3 of the first, 0 to 2 and 5 of the second,
	// and the data ends before the third
	static Bytes threeRows32() {
		Bytes rows;

		rows.push_back(3);
		rows.push_back(2);
		unit(rows, 1, 2, 3, 4);
		unit(rows, 5, 6, 7, 8);
		rows.push_back(0xFF);

		rows.push_back(1);
		rows.push_back(0xFD);
		unit(rows, 9, 9, 9, 9);
		rows.push_back(0);
		rows.push_back(3);
		rows.push_back(1);
		unit(rows, 1, 1, 1, 1);
		rows.push_back(0);
		rows.push_back(0);

		rows.push_back(0);
		return picture(rows);
	}

public:
	void test_the_pixels_that_the_rows_write_are_found() {
		const Bytes data = threeRows32();
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 8, 3, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT(!drawn.isEmpty());
		TS_ASSERT_EQUALS(drawn.bounds, Common::Rect(8, 3));
		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("00110000"));
		TS_ASSERT_EQUALS(rowOf(drawn, 1), Common::String("11100100"));
		TS_ASSERT_EQUALS(rowOf(drawn, 2), Common::String("00000000"));
	}

	void test_a_hit_test_of_the_pixels_of_a_picture_of_32_bits_finds_the_pixels_that_are_written() {
		const Bytes data = threeRows32();
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 8, 3, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT_EQUALS(rowOf(shape, 0), Common::String("00110000"));
		TS_ASSERT_EQUALS(rowOf(shape, 1), Common::String("11100100"));
	}

	void test_a_picture_that_writes_every_pixel_has_no_matte() {
		Bytes rows;
		for (int row = 0; row < 2; row++) {
			rows.push_back(1);
			rows.push_back(4);
			for (int i = 0; i < 4; i++)
				unit(rows, 1, 2, 3, 4);

			rows.push_back(0xFF);
		}

		rows.push_back(0);
		const Bytes data = picture(rows);
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 4, 2, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT(drawn.isEmpty());
		TS_ASSERT(shape.isEmpty());
	}

	void test_a_picture_of_16_bits_has_units_of_one_pixel_of_two_bytes() {
		Bytes rows;
		rows.push_back(2);
		rows.push_back(2);
		rows.push_back(1);
		rows.push_back(2);
		rows.push_back(3);
		rows.push_back(4);
		rows.push_back(0xFF);
		rows.push_back(0);

		const Bytes data = picture(rows);
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 5, 1, 16), data.data(), data.size(), drawn, shape);

		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("01100"));
		TS_ASSERT_EQUALS(rowOf(shape, 0), Common::String("01100"));
	}

	void test_a_picture_of_24_bits_has_units_of_three_bytes() {
		Bytes rows;
		rows.push_back(1);
		rows.push_back(1);
		rows.push_back(1);
		rows.push_back(2);
		rows.push_back(3);
		rows.push_back(0);
		rows.push_back(3);
		rows.push_back(0xFD);
		rows.push_back(4);
		rows.push_back(5);
		rows.push_back(6);
		rows.push_back(0xFF);
		rows.push_back(0);

		const Bytes data = picture(rows);
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 6, 1, 24), data.data(), data.size(), drawn, shape);

		// one pixel, a skip of two, and a pixel repeated three times
		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("100111"));
	}

	void test_a_picture_of_indexes_has_four_pixels_in_a_unit_and_a_hit_test_that_needs_an_index() {
		Bytes rows;
		rows.push_back(2);
		rows.push_back(2);
		unit(rows, 1, 2, 3, 4);
		unit(rows, 0, 0, 5, 0);
		rows.push_back(0xFF);
		rows.push_back(0);

		const Bytes data = picture(rows);
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 16, 1, 8), data.data(), data.size(), drawn, shape);

		// the first unit is passed over, the next two write pixels 4 to 11
		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("0000111111110000"));

		// a pixel is found when its index is not 0; the bytes of a unit are read from the last to
		// the first
		TS_ASSERT_EQUALS(rowOf(shape, 0), Common::String("0000111101000000"));
	}

	void test_a_picture_of_one_colour_per_unit_of_two_bits_has_no_test_of_pixels() {
		Bytes rows;
		rows.push_back(2);
		rows.push_back(1);
		unit(rows, 1, 2, 3, 4);
		rows.push_back(0xFF);
		rows.push_back(0);

		const Bytes data = picture(rows);
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 32, 1, 2), data.data(), data.size(), drawn, shape);

		TS_ASSERT(!drawn.isEmpty());
		TS_ASSERT(shape.isEmpty());
	}

	void test_the_header_may_say_which_rows_the_data_holds() {
		// the rows that the data holds are 2 and 3 of an image of four
		Bytes rows;
		for (int row = 0; row < 2; row++) {
			rows.push_back(2);
			rows.push_back(1);
			unit(rows, 1, 2, 3, 4);
			rows.push_back(0xFF);
		}

		rows.push_back(0);

		Bytes data;
		const uint32 size = rows.size() + 14;
		data.push_back((byte)(size >> 24));
		data.push_back((byte)(size >> 16));
		data.push_back((byte)(size >> 8));
		data.push_back((byte)size);
		data.push_back(0);
		data.push_back(8);      // the header is eight bytes long
		data.push_back(0);
		data.push_back(2);      // the first row
		data.push_back(0);
		data.push_back(0);
		data.push_back(0);
		data.push_back(2);      // the number of rows
		data.push_back(0);
		data.push_back(0);
		for (uint i = 0; i < rows.size(); i++)
			data.push_back(rows[i]);

		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 3, 4, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("000"));
		TS_ASSERT_EQUALS(rowOf(drawn, 1), Common::String("000"));
		TS_ASSERT_EQUALS(rowOf(drawn, 2), Common::String("010"));
		TS_ASSERT_EQUALS(rowOf(drawn, 3), Common::String("010"));
	}

	void test_chunks_that_are_not_pictures_are_passed_over() {
		Bytes data;
		// a chunk of 12 bytes with the top bit of its size set
		data.push_back(0x80);
		data.push_back(0);
		data.push_back(0);
		data.push_back(12);
		for (int i = 0; i < 8; i++)
			data.push_back(0);

		const Bytes image = threeRows32();
		for (uint i = 0; i < image.size(); i++)
			data.push_back(image[i]);

		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 8, 3, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("00110000"));
	}

	void test_data_that_stops_before_its_row_does_gives_no_matte() {
		Bytes data = threeRows32();
		data.resize(data.size() - 9);

		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 8, 3, 32), data.data(), data.size(), drawn, shape);
		TS_ASSERT(drawn.isEmpty());
		TS_ASSERT(shape.isEmpty());

		// a row that asks for more units than the picture is wide goes on to the edge and no
		// further, and the same for a skip beyond it
		Bytes rows;
		rows.push_back(3);
		rows.push_back(4);
		for (int i = 0; i < 4; i++)
			unit(rows, 1, 2, 3, 4);

		rows.push_back(0xFF);
		rows.push_back(0);
		const Bytes wide = picture(rows);
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 4, 1, 32), wide.data(), wide.size(), drawn, shape);
		TS_ASSERT_EQUALS(rowOf(drawn, 0), Common::String("0011"));
	}

	void test_another_codec_has_no_coverage() {
		const Bytes data = threeRows32();
		QuickTimeModern::Matte drawn, shape;
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'a', 'w', ' '), 8, 3, 32), data.data(), data.size(), drawn, shape);

		TS_ASSERT(drawn.isEmpty());
		TS_ASSERT(shape.isEmpty());

		// nor has a size of nothing, or a depth that the codec has no rows for
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 0, 3, 32), data.data(), data.size(), drawn, shape);
		TS_ASSERT(drawn.isEmpty());
		QuickTimeModern::buildImageCoverage(describe(MKTAG('r', 'l', 'e', ' '), 8, 3, 12), data.data(), data.size(), drawn, shape);
		TS_ASSERT(drawn.isEmpty());
	}
};
