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

#include "graphics/surface.h"

#include "video/quicktime/common/pixel/converter.h"
#include "video/quicktime/display.h"

class QuickTimePixelConverterTestSuite : public CxxTest::TestSuite {
public:
	void test_direct_sources_are_truncated_to_the_display() {
		Graphics::Surface src;
		src.create(1, 1, Graphics::PixelFormat::createFormatRGB24());
		byte *pixel = (byte *)src.getBasePtr(0, 0);
		pixel[0] = 255;
		pixel[1] = 128;
		pixel[2] = 7;

		TS_ASSERT_EQUALS(convertOne(src, 15), 0x7E00u);
		TS_ASSERT_EQUALS(convertOne(src, 16), 0xFC00u);
		TS_ASSERT_EQUALS(rgbAt(src, QuickTime::SourceInfo(), QuickTime::kVersion2_12, 24, 0), 0xFF8007u);
		TS_ASSERT_EQUALS(rgbAt(src, QuickTime::SourceInfo(), QuickTime::kVersion2_12, 32, 0), 0xFF8007u);
		src.free();
	}

	void test_15_bit_sources_expand_by_replication() {
		Graphics::Surface src;
		src.create(2, 1, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
		*((uint16 *)src.getBasePtr(0, 0)) = 0x7FFF;
		*((uint16 *)src.getBasePtr(1, 0)) = 0x0421;

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(24);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(2, 1, display.frameFormat());
		converter.convert(src, (const byte *)0, dst, 0, 1);

		TS_ASSERT_EQUALS(rgbOf(display, dst, 0), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rgbOf(display, dst, 1), 0x080808u);

		// The 5-6-5 display repeats the top bit of green in the extra bit
		src.setPixel(0, 0, 0x03E0);
		QuickTime::DisplayModel display565 = QuickTime::DisplayModel::forDepth(16);
		QuickTime::FrameConverter converter565(display565, version);
		Graphics::Surface dst565;
		dst565.create(2, 1, display565.frameFormat());
		converter565.convert(src, (const byte *)0, dst565, 0, 1);
		TS_ASSERT_EQUALS(dst565.getPixel(0, 0), 0x07E0u);

		dst.free();
		dst565.free();
		src.free();
	}

	void test_the_last_colour_of_a_table_is_left_out() {
		// A table of four colours: black, red, green, white
		static const byte palette[12] = { 0, 0, 0, 255, 0, 0, 0, 255, 0, 255, 255, 255 };
		Graphics::Surface src;
		src.create(4, 1, Graphics::PixelFormat::createFormatCLUT8());
		for (int x = 0; x < 4; x++)
			*((byte *)src.getBasePtr(x, 0)) = (byte)x;

		QuickTime::SourceInfo info;
		info.palette = palette;
		info.paletteSize = 4;
		info.depth = 2;

		// 24 bits: the last colour is white only where it is converted, and it never is
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 3), 0u);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion1_1, 24, 3), 0u);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 2), 0x00FF00u);

		// 32 bits: 2.12 converts all the colours
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 32, 3), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_01, 32, 3), 0u);

		// 4 bits: the same
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 4, 3), 15u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion1_1, 4, 3), 0u);
		src.free();
	}

	void test_one_bit_data_is_black_and_white_whatever_the_table_says() {
		// A set bit is black
		static const byte palette[6] = { 10, 20, 30, 200, 100, 50 };
		Graphics::Surface src;
		src.create(2, 1, Graphics::PixelFormat::createFormatCLUT8());
		*((byte *)src.getBasePtr(0, 0)) = 0;
		*((byte *)src.getBasePtr(1, 0)) = 1;

		QuickTime::SourceInfo info;
		info.palette = palette;
		info.paletteSize = 2;
		info.depth = 1;

		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 0), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 1), 0u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 1, 0), 1u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 1, 1), 0u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion1_1, 2, 0), 3u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion1_1, 2, 1), 0u);
		src.free();
	}

	void test_two_bit_display_picks_the_nearest_grey() {
		Graphics::Surface src;
		src.create(4, 1, Graphics::PixelFormat::createFormatRGB24());
		static const byte colors[4][3] = { { 0, 0, 0 }, { 255, 0, 0 }, { 0, 255, 0 }, { 255, 255, 255 } };
		for (int x = 0; x < 4; x++)
			memcpy(src.getBasePtr(x, 0), colors[x], 3);

		QuickTime::SourceInfo info;
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 2, 0), 0u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 2, 1), 1u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 2, 2), 2u);
		TS_ASSERT_EQUALS(convertAt(src, info, QuickTime::kVersion2_12, 2, 3), 3u);
		src.free();
	}

	void test_one_bit_display_dithers_flat_greys_with_four_by_four_patterns() {
		// A flat mid grey lights 8 of the 16 pixels of every 4x4 block
		Graphics::Surface src;
		src.create(8, 8, Graphics::PixelFormat::createFormatRGB24());
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				byte *pixel = (byte *)src.getBasePtr(x, y);
				pixel[0] = pixel[1] = pixel[2] = 128;
			}
		}

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(1);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(8, 8, display.frameFormat());
		converter.convert(src, (const byte *)0, dst, 0, 8);

		uint lit = 0;
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				lit += dst.getPixel(x, y);
		}

		TS_ASSERT_EQUALS(lit, 8u);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(dst.getPixel(x, y), dst.getPixel(x + 4, y + 4));
		}

		dst.free();
		src.free();
	}

	void test_dithered_displays_use_the_phase_of_the_row_and_the_column() {
		QuickTime::Version version = QuickTime::kVersion2_12;
		for (int depth = 4; depth <= 8; depth += 4) {
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth);
			QuickTime::FrameConverter converter(display, version);
			const QuickTime::DitherTable *table = converter.ditherTable();
			TS_ASSERT(table != 0);

			Graphics::Surface src;
			src.create(9, 9, Graphics::PixelFormat::createFormatRGB24());
			for (int y = 0; y < 9; y++) {
				for (int x = 0; x < 9; x++) {
					byte *pixel = (byte *)src.getBasePtr(x, y);
					pixel[0] = 70;
					pixel[1] = 130;
					pixel[2] = 90;
				}
			}

			Graphics::Surface dst;
			dst.create(9, 9, display.frameFormat());
			converter.convert(src, (const byte *)0, dst, 0, 9);

			uint16 cell = QuickTime::DitherTable::cell(70, 130, 90);
			for (int y = 0; y < 9; y++) {
				for (int x = 0; x < 9; x++)
					TS_ASSERT_EQUALS(dst.getPixel(x, y), table->lookup(QuickTime::DitherTable::plane(y, x), cell));
			}

			dst.free();
			src.free();
		}
	}

	void test_the_top_bit_of_a_16_bit_word_reaches_into_the_table_of_the_next_phase() {
		const Graphics::PixelFormat format555(2, 5, 5, 5, 0, 10, 5, 0, 0);
		for (int depth = 4; depth <= 8; depth += 4) {
			QuickTime::Version version = QuickTime::kVersion2_12;
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth);
			QuickTime::FrameConverter converter(display, version);
			const QuickTime::DitherTable *table = converter.ditherTable();

			// a colour whose entry is not the same in all four phases
			uint16 colour = 0;
			for (uint16 word = 0x0421; word < 0x7FFF; word += 0x0111) {
				const uint key = word >> 1;
				if (table->lookup(0, key) != table->lookup(1, key) && table->lookup(1, key) != table->lookup(2, key) &&
						table->lookup(2, key) != table->lookup(3, key)) {
					colour = word;
					break;
				}
			}

			TS_ASSERT(colour != 0);
			Graphics::Surface src, withBit;
			src.create(4, 4, format555);
			withBit.create(4, 4, format555);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					src.setPixel(x, y, colour);
					withBit.setPixel(x, y, colour | 0x8000);
				}
			}

			Graphics::Surface plain, high;
			plain.create(4, 4, display.frameFormat());
			high.create(4, 4, display.frameFormat());
			converter.convert(src, (const byte *)0, plain, 0, 4);
			converter.convert(withBit, (const byte *)0, high, 0, 4);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					const uint phase = QuickTime::DitherTable::plane(y, x);
					TS_ASSERT_EQUALS(plain.getPixel(x, y), table->lookup(phase, colour >> 1));

					// the bit selects the table of the next phase, and there is none after the last
					// one
					TS_ASSERT_EQUALS(high.getPixel(x, y), phase < 3 ? table->lookup(phase + 1, colour >> 1) : 0u);
				}
			}

			// a release without the converters of the original takes the word without its top bit
			QuickTime::FrameConverter ignoring(display, QuickTime::kVersion3_0);
			ignoring.convert(withBit, (const byte *)0, high, 0, 4);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++)
					TS_ASSERT_EQUALS(high.getPixel(x, y), plain.getPixel(x, y));
			}

			high.free();
			plain.free();
			withBit.free();
			src.free();
		}
	}

	void test_the_top_bit_of_a_16_bit_word_picks_the_pattern_of_the_next_row_on_a_one_bit_display() {
		const Graphics::PixelFormat format555(2, 5, 5, 5, 0, 10, 5, 0, 0);
		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(1);
		QuickTime::FrameConverter converter(display, version);

		// a mid grey, which has a different pattern in every row
		Graphics::Surface src, withBit;
		src.create(4, 8, format555);
		withBit.create(4, 8, format555);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 4; x++) {
				src.setPixel(x, y, 0x3DEF);
				withBit.setPixel(x, y, 0x3DEF | 0x8000);
			}
		}

		Graphics::Surface plain, high;
		plain.create(4, 8, display.frameFormat());
		high.create(4, 8, display.frameFormat());
		converter.convert(src, (const byte *)0, plain, 0, 8);
		converter.convert(withBit, (const byte *)0, high, 0, 8);

		bool different = false;
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 4; x++) {
				const uint32 expected = (y & 3) < 3 ? plain.getPixel(x, y + 1) : 0u;
				TS_ASSERT_EQUALS(high.getPixel(x, y), expected);
				different = different || high.getPixel(x, y) != plain.getPixel(x, y);
			}
		}

		TS_ASSERT(different);
		high.free();
		plain.free();
		withBit.free();
		src.free();
	}

	void test_the_movie_palette_passes_the_indices_through() {
		static const byte palette[9] = { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
		Graphics::Surface src;
		src.create(3, 1, Graphics::PixelFormat::createFormatCLUT8());
		for (int x = 0; x < 3; x++)
			*((byte *)src.getBasePtr(x, 0)) = (byte)(2 - x);

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		display.paletteMode = QuickTime::DisplayModel::kPaletteMovie;
		QuickTime::FrameConverter converter(display, version);

		QuickTime::SourceInfo info;
		info.palette = palette;
		info.paletteSize = 3;
		Graphics::Surface dst;
		dst.create(3, 1, display.frameFormat());
		converter.convert(src, info, dst, 0, 1);

		TS_ASSERT_EQUALS(dst.getPixel(0, 0), 2u);
		TS_ASSERT_EQUALS(dst.getPixel(2, 0), 0u);
		TS_ASSERT_EQUALS(memcmp(converter.outputPalette(), palette, 9), 0);

		dst.free();
		src.free();
	}

	void test_four_bit_data_loses_the_last_group_of_even_rows_on_a_one_bit_display() {
		// Two rows of 20 black pixels: the group of 16 that is not full is stored with its bytes
		// exchanged
		static const byte palette[6] = { 0, 0, 0, 255, 255, 255 };
		Graphics::Surface src;
		src.create(20, 2, Graphics::PixelFormat::createFormatCLUT8());
		src.fillRect(Common::Rect(20, 2), 0);

		QuickTime::SourceInfo info;
		info.palette = palette;
		info.paletteSize = 2;
		info.depth = 4;

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(1);
		Graphics::Surface dst;
		dst.create(20, 2, display.frameFormat());

		QuickTime::FrameConverter swapped(display, version);
		swapped.convert(src, info, dst, 0, 2);
		for (int x = 0; x < 20; x++) {
			TS_ASSERT_EQUALS(dst.getPixel(x, 0), x < 16 ? 0u : 1u);
			TS_ASSERT_EQUALS(dst.getPixel(x, 1), 0u);
		}

		QuickTime::FrameConverter plain(display, QuickTime::kVersion3_0);
		plain.convert(src, info, dst, 0, 2);
		for (int x = 0; x < 20; x++) {
			TS_ASSERT_EQUALS(dst.getPixel(x, 0), 0u);
			TS_ASSERT_EQUALS(dst.getPixel(x, 1), 0u);
		}

		dst.free();
		src.free();
	}

	void test_one_bit_data_keeps_its_set_pixels_when_it_shrinks() {
		// Four pixels with the second one set shrink to two: the second pixel merges the columns 1
		// and 2
		Graphics::Surface src;
		src.create(4, 1, Graphics::PixelFormat::createFormatCLUT8());
		src.fillRect(Common::Rect(4, 1), 0);
		*((byte *)src.getBasePtr(1, 0)) = 1;

		QuickTime::SourceInfo info;
		info.depth = 1;
		info.paletteSize = 2;

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(1);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(2, 1, display.frameFormat());
		converter.convertScaled(src, Common::Rect(4, 1), info, dst, Common::Rect(2, 1));

		// A set bit is black and shows as 0
		TS_ASSERT_EQUALS(dst.getPixel(0, 0), 1u);
		TS_ASSERT_EQUALS(dst.getPixel(1, 0), 0u);

		dst.free();
		src.free();
	}

	void test_one_bit_data_on_a_24_bit_display_has_the_defects_of_the_original() {
		// One set bit in a group of 32: the red of the first pixel of the bytes 1 to 3 follows the
		// bit before it
		Graphics::Surface src = oneBitRow(7);
		QuickTime::SourceInfo info;
		info.depth = 1;
		info.paletteSize = 2;

		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 7), 0x000000u);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 8), 0x00FFFFu);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 24, 16), 0xFFFFFFu);

		QuickTime::Version version = QuickTime::kVersion3_0;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(24);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(src.w, src.h, display.frameFormat());
		converter.convert(src, info, dst, 0, 1);
		TS_ASSERT_EQUALS(rgbOf(display, dst, 8), 0xFFFFFFu);

		dst.free();
		src.free();
	}

	void test_one_bit_data_on_a_32_bit_display_of_2_12_turns_black() {
		// Of a group with set and clear bits only the pixel 24 is right in 2.12; 2.01 converts
		// every pixel
		Graphics::Surface src = oneBitRow(7);
		QuickTime::SourceInfo info;
		info.depth = 1;
		info.paletteSize = 2;

		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 32, 3), 0x000000u);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_12, 32, 24), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_01, 32, 3), 0xFFFFFFu);
		TS_ASSERT_EQUALS(rgbAt(src, info, QuickTime::kVersion2_01, 32, 7), 0x000000u);
		src.free();
	}

	void test_stretch_steps_in_16_16() {
		Graphics::Surface src;
		src.create(3, 2, Graphics::PixelFormat::createFormatCLUT8());
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 3; x++)
				*((byte *)src.getBasePtr(x, y)) = (byte)(y * 10 + x);
		}

		QuickTime::Version version = QuickTime::kVersion2_12;
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(5, 3, Graphics::PixelFormat::createFormatCLUT8());
		converter.stretch(src, Common::Rect(3, 2), dst, Common::Rect(5, 3));

		// xStep = (3 << 16) / 5 selects the columns 0 0 1 1 2, yStep = (2 << 16) / 3 the rows 0 0 1
		static const byte expected[3][5] = { { 0, 0, 1, 1, 2 }, { 0, 0, 1, 1, 2 }, { 10, 10, 11, 11, 12 } };
		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 5; x++)
				TS_ASSERT_EQUALS(dst.getPixel(x, y), expected[y][x]);
		}

		dst.free();
		src.free();
	}

private:
	static Graphics::Surface oneBitRow(int setPixel) {
		Graphics::Surface row;
		row.create(32, 1, Graphics::PixelFormat::createFormatCLUT8());
		row.fillRect(Common::Rect(32, 1), 0);
		*((byte *)row.getBasePtr(setPixel, 0)) = 1;
		return row;
	}

	static uint32 convertOne(const Graphics::Surface &src, int depth) {
		QuickTime::SourceInfo info;
		return convertAt(src, info, QuickTime::kVersion2_12, depth, 0);
	}

	static uint32 rgbOf(const QuickTime::DisplayModel &display, const Graphics::Surface &frame, int x) {
		byte red, green, blue;
		display.format.colorToRGB(frame.getPixel(x, 0), red, green, blue);
		return (red << 16) | (green << 8) | blue;
	}

	// The converted pixel at x of the first row as 0xRRGGBB, for the truecolour displays
	static uint32 rgbAt(const Graphics::Surface &src, const QuickTime::SourceInfo &info, QuickTime::Version version, int depth, int x) {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(src.w, src.h, display.frameFormat());
		converter.convert(src, info, dst, 0, src.h);
		uint32 rgb = rgbOf(display, dst, x);
		dst.free();
		return rgb;
	}

	// The converted pixel at x of the first row. The destination of the models up to 8 bits holds
	// the palette indices.
	static uint32 convertAt(const Graphics::Surface &src, const QuickTime::SourceInfo &info, QuickTime::Version version, int depth, int x) {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(depth);
		QuickTime::FrameConverter converter(display, version);
		Graphics::Surface dst;
		dst.create(src.w, src.h, display.frameFormat());
		converter.convert(src, info, dst, 0, src.h);
		uint32 pixel = dst.getPixel(x, 0);
		dst.free();
		return pixel;
	}
};
