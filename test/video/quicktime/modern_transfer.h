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

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/transfer.h"

class QuickTimeModernTransferTestSuite : public CxxTest::TestSuite {
	static Graphics::PixelFormat format32() { return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24); }
	static Graphics::PixelFormat format15() { return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0); }

	// One pixel drawn over one pixel in the 32 bit format, as 0xAARRGGBB words; answers the colour
	// that is left.
	static uint32 draw32(QuickTime::Version version, uint32 source, uint32 destination, uint16 mode, uint16 op0, uint16 op1, uint16 op2) {
		Graphics::Surface from, to;
		from.create(1, 1, format32());
		to.create(1, 1, format32());
		*(uint32 *)from.getBasePtr(0, 0) = source;
		*(uint32 *)to.getBasePtr(0, 0) = destination;

		QuickTimeModern::TransferOptions options;
		options.mode.mode = mode;
		options.mode.opColor[0] = op0;
		options.mode.opColor[1] = op1;
		options.mode.opColor[2] = op2;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(from), Common::Rect(1, 1), QuickTimeModern::TransferTarget(to), Common::Rect(1, 1),
			options, version);

		uint32 result = *(uint32 *)to.getBasePtr(0, 0);
		from.free();
		to.free();
		return result & 0xFFFFFF;
	}

public:
	void test_a_32_bit_copy_is_exact() {
		Graphics::Surface source;
		Graphics::Surface target;
		source.create(4, 2, format32());
		target.create(4, 2, format32());

		for (int i = 0; i < 8; i++)
			*(uint32 *)source.getBasePtr(i % 4, i / 4) = 0xFF000000u | (uint32)(i * 0x010203);

		QuickTime::Version version = QuickTime::kVersion3_0;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(4, 2), QuickTimeModern::TransferTarget(target), Common::Rect(4, 2),
			QuickTimeModern::TransferOptions(), version);

		for (int i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(i % 4, i / 4), 0xFF000000u | (uint32)(i * 0x010203));

		source.free();
		target.free();
	}

	void test_the_modes_belong_to_their_families() {
		using namespace QuickTimeModern;
		GraphicsMode mode;
		struct Row {
			uint16 mode;
			TransferFamily family;
		};
		static const Row rows[] = {
			{kModeSrcCopy, kFamilyCopy}, {kModeDitherCopy, kFamilyCopy}, {kModeSrcOr, kFamilyBoolean}, {kModeNotSrcBic, kFamilyBoolean},
			{kModeSrcBic | kModeDitherCopy, kFamilyBoolean},
			{kModeBlend, kFamilyArithmetic}, {kModeAddPin, kFamilyArithmetic}, {kModeAdMin, kFamilyArithmetic}, {kModeTransparent, kFamilyTransparent},
			{kModeStraightAlpha, kFamilyAlpha}, {kModeComposition | kModeDitherCopy, kFamilyAlpha}, {kModeStraightAlphaBlend, kFamilyAlpha},
			{1000, kFamilyUnknown}
		};

		for (uint i = 0; i < sizeof(rows) / sizeof(rows[0]); i++) {
			mode.mode = rows[i].mode;
			TS_ASSERT_EQUALS(transferFamily(mode), rows[i].family);
		}
	}

	void test_the_indexed_mode_mask_depends_on_the_release() {
		QuickTime::Version old = QuickTime::kVersion3_0;
		QuickTime::Version newer = QuickTime::kVersion4_12;

		// the dither flag and the pattern bit never reach the table; 3.0 keeps the blend bit, 4.1.2
		// drops it too
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x45, old), 5u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x45, newer), 5u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x20, old), 0x20u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x20, newer), 0u);
	}

	void test_a_weighted_blend_truncates_in_3_0_and_rounds_in_4_12() {
		// a quarter of 0x40 over three quarters of 0x11 is 16 + 12.75: 3.0 cuts it to 28, 4.1.2
		// rounds it to 29
		uint32 old = draw32(QuickTime::kVersion3_0, 0xFF404040u, 0xFF111111u, QuickTimeModern::kModeBlend, 0x4000, 0x4000, 0x4000);
		uint32 newer = draw32(QuickTime::kVersion4_12, 0xFF404040u, 0xFF111111u, QuickTimeModern::kModeBlend, 0x4000, 0x4000, 0x4000);
		TS_ASSERT_EQUALS(old, 0x1C1C1Cu);
		TS_ASSERT_EQUALS(newer, 0x1D1D1Du);
	}

	void test_equal_weights_near_a_half_average_the_channels() {
		// the average of 1 and 2 is 1 whatever the release rounds with
		uint32 result = draw32(QuickTime::kVersion4_12, 0xFF000001u, 0xFF000002u, QuickTimeModern::kModeBlend, 0x8000, 0x8000, 0x8000);
		TS_ASSERT_EQUALS(result & 0xFF, 1u);
	}

	void test_a_straight_alpha_blends_by_the_alpha_of_the_source() {
		// alpha 0x80 of (0x40, 0x80, 0xC0) over (0x10, 0x90, 0x70); 3.0 divides by 255 and cuts the
		// result
		uint32 source = 0x80000000u | 0x400000u | 0x008000u | 0x0000C0u;
		uint32 result = draw32(QuickTime::kVersion3_0, source, 0xFF109070u, QuickTimeModern::kModeStraightAlpha, 0, 0, 0);
		TS_ASSERT_EQUALS(result, 0x288798u);
	}

	void test_the_composition_mode_is_a_plain_copy() {
		uint32 source = 0x80000000u | 0x400000u | 0x008000u | 0x0000C0u;
		uint32 result = draw32(QuickTime::kVersion4_12, source, 0xFF109070u, QuickTimeModern::kModeComposition, 0, 0, 0);
		TS_ASSERT_EQUALS(result, 0x4080C0u);
	}

	void test_a_16_bit_copy_cuts_the_channels_and_the_dither_flag_adds_the_pattern() {
		Graphics::Surface source, plain, dithered;
		source.create(4, 4, Graphics::PixelFormat::createFormatRGB24());
		plain.create(4, 4, format15());
		dithered.create(4, 4, format15());

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				byte *p = (byte *)source.getBasePtr(x, y);
				p[0] = p[1] = p[2] = 0x45;
			}
		}

		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::TransferOptions options;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(4, 4), QuickTimeModern::TransferTarget(plain), Common::Rect(4, 4),
			options, version);
		options.mode.mode = QuickTimeModern::kModeDitherCopy;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(4, 4), QuickTimeModern::TransferTarget(dithered),
			Common::Rect(4, 4), options, version);

		static const byte pattern[4][4] = {{5, 1, 4, 0}, {3, 7, 2, 6}, {4, 0, 5, 1}, {2, 6, 3, 7}};
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				TS_ASSERT_EQUALS(*(uint16 *)plain.getBasePtr(x, y), (uint16)((0x45 >> 3) * 0x0421));
				uint32 channel = (0x45u + pattern[y][x]) >> 3;
				TS_ASSERT_EQUALS(*(uint16 *)dithered.getBasePtr(x, y), (uint16)(channel * 0x0421));
			}
		}

		source.free();
		plain.free();
		dithered.free();
	}

	void test_a_transparent_copy_leaves_the_pixels_of_the_key() {
		Graphics::Surface from, to;
		from.create(2, 1, Graphics::PixelFormat::createFormatRGB24());
		to.create(2, 1, format32());
		byte *p = (byte *)from.getBasePtr(0, 0);
		p[0] = 0x40;
		p[1] = 0x80;
		p[2] = 0xC0;
		p = (byte *)from.getBasePtr(1, 0);
		p[0] = 0x41;
		p[1] = 0x80;
		p[2] = 0xC0;
		*(uint32 *)to.getBasePtr(0, 0) = 0xFF111111u;
		*(uint32 *)to.getBasePtr(1, 0) = 0xFF111111u;

		QuickTimeModern::TransferOptions options;
		options.mode.mode = QuickTimeModern::kModeTransparent;
		options.mode.opColor[0] = 0x4000;
		options.mode.opColor[1] = 0x8000;
		options.mode.opColor[2] = 0xC000;
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(from), Common::Rect(2, 1), QuickTimeModern::TransferTarget(to), Common::Rect(2, 1),
			options, version);

		TS_ASSERT_EQUALS(*(uint32 *)to.getBasePtr(0, 0) & 0xFFFFFF, 0x111111u);
		TS_ASSERT_EQUALS(*(uint32 *)to.getBasePtr(1, 0) & 0xFFFFFF, 0x4180C0u);
		from.free();
		to.free();
	}

	// A picture with an alpha byte drawn with the transparent mode into a target of the same 32 bit format:
	// the converter of that pair looks at the colour alone, so an opaque pixel of the key colour is not
	// drawn; with a target of another format the alpha byte is part of the compared word and the pixel
	// is drawn
	static uint32 drawKeyedOpaque(bool sameFormat) {
		Graphics::Surface from, to;
		from.create(1, 1, format32());
		to.create(1, 1, format32());
		*(uint32 *)from.getBasePtr(0, 0) = 0xFFFFFFFFu;
		*(uint32 *)to.getBasePtr(0, 0) = 0xFF102030u;

		QuickTimeModern::TransferOptions options;
		options.mode.mode = QuickTimeModern::kModeTransparent;
		options.mode.opColor[0] = options.mode.opColor[1] = options.mode.opColor[2] = 0xFFFF;
		options.sameFormat32 = sameFormat;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(from), Common::Rect(1, 1), QuickTimeModern::TransferTarget(to), Common::Rect(1, 1),
			options, QuickTime::kVersion4_12);

		const uint32 result = *(uint32 *)to.getBasePtr(0, 0) & 0xFFFFFF;
		from.free();
		to.free();
		return result;
	}

	void test_a_transparent_copy_between_pictures_of_one_32_bit_format_ignores_the_alpha() {
		TS_ASSERT_EQUALS(drawKeyedOpaque(true), 0x102030u);
		TS_ASSERT_EQUALS(drawKeyedOpaque(false), 0xFFFFFFu);
	}

	// The red channel of a picture of 32 bit pixels drawn by CopyBits into a picture of the same
	// format, the pixels of the target as 0xAARRGGBB words
	static void stretch(const uint32 *source, int width, int height, uint32 *target, int targetWidth, int targetHeight, const Common::Rect &targetRect) {
		Graphics::Surface from, to;
		from.create(width, height, format32());
		to.create(targetWidth, targetHeight, format32());

		for (int i = 0; i < width * height; i++)
			*(uint32 *)from.getBasePtr(i % width, i / width) = source[i];

		QuickTimeModern::TransferOptions options;
		options.path = QuickTimeModern::kPathCopyBits;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(from), Common::Rect(width, height), QuickTimeModern::TransferTarget(to), targetRect,
			options, QuickTime::kVersion3_0);

		for (int i = 0; i < targetWidth * targetHeight; i++)
			target[i] = *(uint32 *)to.getBasePtr(i % targetWidth, i / targetWidth);

		from.free();
		to.free();
	}

	void test_a_reduction_by_copybits_averages_each_run_of_pixels() {
		// three pixels into two: the first two make the first pixel, rounded up from 1.5 to 2, the
		// third stands alone
		const uint32 source[3] = {0xFF010000u, 0xFF020000u, 0xFF040000u};
		uint32 target[2];
		stretch(source, 3, 1, target, 2, 1, Common::Rect(2, 1));
		TS_ASSERT_EQUALS(target[0] & 0xFFFFFF, 0x020000u);
		TS_ASSERT_EQUALS(target[1] & 0xFFFFFF, 0x040000u);
	}

	void test_a_reduction_averages_the_rows_of_a_run_before_its_columns() {
		// each mean is rounded to a whole level: a single 1 among zeros is 1 for the column (1 and
		// 0 make a half, rounded up) and then 1 for the row of columns, where a mean of the four
		// pixels at once is 0
		const uint32 source[4] = {0xFF010000u, 0xFF000000u, 0xFF000000u, 0xFF000000u};
		uint32 target[1];
		stretch(source, 2, 2, target, 1, 1, Common::Rect(1, 1));
		TS_ASSERT_EQUALS(target[0] & 0xFFFFFF, 0x010000u);
	}

	void test_a_stretch_whose_start_is_cut_by_the_picture_starts_where_the_cut_leaves_it() {
		// two pixels into three, starting a pixel to the left of the picture: the two that are left
		// are the second source pixel, as if the walk had gone on from the pixel that is cut
		const uint32 source[2] = {0xFF0A0000u, 0xFF140000u};
		uint32 target[2];
		stretch(source, 2, 1, target, 2, 1, Common::Rect(-1, 0, 2, 1));
		TS_ASSERT_EQUALS(target[0] & 0xFFFFFF, 0x140000u);
		TS_ASSERT_EQUALS(target[1] & 0xFFFFFF, 0x140000u);
	}

	// A row of gray pixels of 32 bits (alpha, red, green and blue in memory order) drawn at twice
	// its size into a picture of 15 bits with the converters of 4.1.2: the doubled picture is two
	// rows high for each row, the first pixel of the target at the column given
	static void doubleGray(const byte *levels, int width, int height, int column, Graphics::Surface &target, int targetWidth) {
		Graphics::Surface source;
		source.create(width, height, Graphics::PixelFormat(4, 8, 8, 8, 8, 8, 16, 24, 0));

		for (int i = 0; i < width * height; i++)
			*(uint32 *)source.getBasePtr(i % width, i / width) = 0xFFu | ((uint32)levels[i] << 8) | ((uint32)levels[i] << 16) | ((uint32)levels[i] << 24);

		target.create(targetWidth, 2 * height, format15());
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0x20000;
		matrix.m[1][1] = 0x20000;
		matrix.m[2][0] = column << 16;

		QuickTimeModern::TransferOptions options;
		options.smoothDouble = true;
		QuickTimeModern::transferWarp(QuickTimeModern::TransferSource(source), Common::Rect(width, height), matrix, QuickTimeModern::TransferTarget(target),
			options, QuickTime::kVersion4_12);
		source.free();
	}

	static uint16 pixel15(const Graphics::Surface &target, int x, int y) { return *(const uint16 *)target.getBasePtr(x, y); }

	void test_a_stretch_into_16_bits_that_starts_at_an_odd_column_lands_two_pixels_to_the_left() {
		// two pixels into four, the rectangle starting at the odd column 1: the pixels are put
		// together in pairs and the pair that follows the first pixel is written over it, so the
		// row shows the second pixel to the right of the first one's place and the last two columns
		// keep what they had
		Graphics::Surface from, to;
		from.create(2, 1, format32());
		to.create(8, 1, format15());
		*(uint32 *)from.getBasePtr(0, 0) = 0xFF101010u;
		*(uint32 *)from.getBasePtr(1, 0) = 0xFF202020u;

		for (int x = 0; x < 8; x++)
			*(uint16 *)to.getBasePtr(x, 0) = 0x7FFF;

		QuickTimeModern::TransferOptions options;
		options.path = QuickTimeModern::kPathCopyBits;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(from), Common::Rect(2, 1), QuickTimeModern::TransferTarget(to), Common::Rect(1, 0, 5, 1),
			options, QuickTime::kVersion3_0);

		const uint16 first = (2 << 10) | (2 << 5) | 2, second = (4 << 10) | (4 << 5) | 4;
		TS_ASSERT_EQUALS(pixel15(to, 0, 0), first);
		TS_ASSERT_EQUALS(pixel15(to, 1, 0), second);
		TS_ASSERT_EQUALS(pixel15(to, 2, 0), second);
		TS_ASSERT_EQUALS(pixel15(to, 3, 0), (uint16)0x7FFF);
		TS_ASSERT_EQUALS(pixel15(to, 4, 0), (uint16)0x7FFF);
		from.free();
		to.free();
	}

	void test_a_doubled_picture_of_32_bits_has_the_mean_of_each_pair_and_carries_two_bits_of_green() {
		// the mean of 0xC0 and 0x00 is 0x60, five bits 12; the two high bits of the green of the
		// first pixel (0xC0: five bits 24, bits 11) are carried into the green of the mean, which
		// becomes 12 | 24 & 0x18 = 28
		const byte levels[2] = {0xC0, 0x00};
		Graphics::Surface target;
		doubleGray(levels, 2, 1, 0, target, 4);
		TS_ASSERT_EQUALS(pixel15(target, 0, 0), (uint16)((24 << 10) | (24 << 5) | 24));
		TS_ASSERT_EQUALS(pixel15(target, 1, 0), (uint16)((12 << 10) | (28 << 5) | 12));
		TS_ASSERT_EQUALS(pixel15(target, 2, 0), (uint16)0);
		target.free();
	}

	void test_a_doubled_picture_that_starts_at_an_odd_column_puts_the_first_pixel_alone_and_writes_past_its_end() {
		// the first pixel alone, the mean (0x40, five bits 8) and the last pixel with the green bit
		// of the mean carried into it (bit 8); the row is the last one, so it ends with the mean,
		// the last pixel with the carry again and the last pixel, the last two beyond the four
		// columns of the rectangle
		const byte levels[2] = {0x80, 0x00};
		Graphics::Surface target;
		doubleGray(levels, 2, 1, 1, target, 8);
		TS_ASSERT_EQUALS(pixel15(target, 1, 0), (uint16)((16 << 10) | (16 << 5) | 16));
		TS_ASSERT_EQUALS(pixel15(target, 2, 0), (uint16)((8 << 10) | (8 << 5) | 8));
		TS_ASSERT_EQUALS(pixel15(target, 3, 0), (uint16)(1 << 8));
		TS_ASSERT_EQUALS(pixel15(target, 4, 0), (uint16)((8 << 10) | (8 << 5) | 8));
		TS_ASSERT_EQUALS(pixel15(target, 5, 0), (uint16)(1 << 8));
		TS_ASSERT_EQUALS(pixel15(target, 6, 0), (uint16)0);
		target.free();
	}

	// One pixel drawn into a device of one bit that holds white (0); answers the index that is
	// left, 1 being black
	static int drawOneBit(const Graphics::Surface &source, uint16 mode) {
		Graphics::Surface world;
		world.create(1, 1, Graphics::PixelFormat::createFormatCLUT8());
		*(byte *)world.getBasePtr(0, 0) = 0;

		QuickTimeModern::TransferOptions options;
		options.mode.mode = mode;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(1, 1),
			QuickTimeModern::TransferTarget(world, 1, QuickTimeModern::defaultIndexedPalette(1), 2), Common::Rect(1, 1), options, QuickTime::kVersion3_0);
		const int index = *(const byte *)world.getBasePtr(0, 0);
		world.free();
		return index;
	}

	void test_a_picture_of_16_bits_is_black_at_one_bit_below_16_levels_of_the_five_bit_sum() {
		// (15, 16, 16) weighs 5 * 15 + 9 * 16 + 2 * 16 = 251, below 256, though the same
		// colour at eight bits is a light grey of 129
		Graphics::Surface source;
		source.create(1, 1, format15());
		*(uint16 *)source.getBasePtr(0, 0) = (15 << 10) | (16 << 5) | 16;
		TS_ASSERT_EQUALS(drawOneBit(source, QuickTimeModern::kModeSrcCopy), 1);
		*(uint16 *)source.getBasePtr(0, 0) = (16 << 10) | (16 << 5) | 16;
		TS_ASSERT_EQUALS(drawOneBit(source, QuickTimeModern::kModeSrcCopy), 0);
		source.free();
	}

	void test_not_source_copy_at_one_bit_inverts_the_bit_that_the_colour_gives() {
		// (127, 127, 128) has a weighted sum of 127 levels, black as it is, so its
		// complement is white; the sum of the complemented colour is 127 as well
		Graphics::Surface source;
		source.create(1, 1, format32());
		*(uint32 *)source.getBasePtr(0, 0) = 0xFF7F7F80u;
		TS_ASSERT_EQUALS(drawOneBit(source, QuickTimeModern::kModeSrcCopy), 1);
		TS_ASSERT_EQUALS(drawOneBit(source, QuickTimeModern::kModeNotSrcCopy), 0);
		source.free();
	}

	// One pixel drawn into a device of the depth given that holds the entry `before`; answers the
	// entry that is left
	static int drawIndexedPixel(const Graphics::Surface &source, int depth, uint16 mode, int before) {
		Graphics::Surface world;
		world.create(1, 1, Graphics::PixelFormat::createFormatCLUT8());
		*(byte *)world.getBasePtr(0, 0) = (byte)before;

		QuickTimeModern::TransferOptions options;
		options.mode.mode = mode;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(1, 1),
			QuickTimeModern::TransferTarget(world, depth, QuickTimeModern::defaultIndexedPalette(depth), 1u << depth), Common::Rect(1, 1), options,
			QuickTime::kVersion3_0);
		const int index = *(const byte *)world.getBasePtr(0, 0);
		world.free();
		return index;
	}

	void test_source_xor_combines_the_entries_of_the_picture_and_of_the_pixel_at_every_depth() {
		// the colour (70, 0, 165) is the entry 5 of the sixteen colours, whose bits are combined
		// with those of the entry that is there
		Graphics::Surface source;
		source.create(1, 1, format32());
		*(uint32 *)source.getBasePtr(0, 0) = 0xFF4600A5u;
		TS_ASSERT_EQUALS(drawIndexedPixel(source, 4, QuickTimeModern::kModeSrcXor, 3), 6);
		TS_ASSERT_EQUALS(drawIndexedPixel(source, 4, QuickTimeModern::kModeSrcXor, 0), 5);
		source.free();
	}

	void test_a_pixel_of_15_bits_on_a_device_of_four_greys_takes_the_luminance_of_bytes_that_run_on_from_the_red() {
		// (0, 2, 31): the bytes are 0, 0x17 and 0xF8, a luminance of 41 that is the second
		// dark grey, where the channels taken whole would say the black
		Graphics::Surface source;
		source.create(1, 1, format15());
		*(uint16 *)source.getBasePtr(0, 0) = (0 << 10) | (2 << 5) | 31;
		TS_ASSERT_EQUALS(drawIndexedPixel(source, 2, QuickTimeModern::kModeSrcCopy, 0), 2);
		source.free();
	}

	// A diamond of 32 pixels (white edge, green inside) turned by 45 degrees and drawn through the
	// matte of the pixels that its data writes: what the original shows at the left and at the
	// bottom of the square that comes out is the black of the pixels that the data does not write,
	// where the turned matte reaches them, and nothing at the top and at the right.
	void test_a_turned_picture_shows_the_pixels_that_its_matte_reaches_outside_the_ones_that_are_written() {
		using namespace QuickTimeModern;
		Graphics::Surface source;
		Graphics::Surface target;
		source.create(32, 32, format32());
		target.create(160, 120, format32());
		target.fillRect(Common::Rect(160, 120), 0xFF0000FFu);

		Matte matte;
		matte.bounds = Common::Rect(32, 32);
		matte.alpha.resize(32 * 32);

		for (int y = 0; y < 32; y++) {
			for (int x = 0; x < 32; x++) {
				const double d = (x + 0.5 > 16 ? x + 0.5 - 16 : 16 - x - 0.5) + (y + 0.5 > 16 ? y + 0.5 - 16 : 16 - y - 0.5);
				const bool written = d <= 16;
				matte.alpha[(uint)(y * 32 + x)] = written ? 255 : 0;
				*(uint32 *)source.getBasePtr(x, y) = !written ? 0xFF000000u : (d > 13 ? 0xFFFFFFFFu : 0xFF40FF40u);
			}
		}

		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = matrix.m[0][1] = (QuickTime::Fixed)(0.7071 * 65536);
		matrix.m[1][1] = (QuickTime::Fixed)(0.7071 * 65536);
		matrix.m[1][0] = (QuickTime::Fixed)(-0.7071 * 65536);
		matrix.m[2][0] = 50 << 16;
		matrix.m[2][1] = 70 << 16;

		TransferOptions options;
		options.matte = &matte;
		options.raster = true;
		transferWarp(TransferSource(source), Common::Rect(32, 32), matrix, TransferTarget(target), options, QuickTime::kVersion3_0);

		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(38, 83), 0xFF000000u);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(39, 83), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(38, 90), 0xFF000000u);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(40, 105), 0xFF000000u);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(41, 81), 0xFF0000FFu);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(62, 84), 0xFF0000FFu);
		TS_ASSERT_EQUALS(*(uint32 *)target.getBasePtr(45, 90), 0xFF40FF40u);

		source.free();
		target.free();
	}

	// 4.1.2 draws the picture of a sprite world, which is in the order of the display, with a converter that takes the inverse alpha off the blue, green and
	// red bytes in one subtraction: the blue of 0x40 and the alpha of 1 borrow from the green and the red
	void test_a_picture_in_the_order_of_the_display_borrows_between_its_channels_in_premultiplied_white() {
		using namespace QuickTimeModern;
		Graphics::Surface from, to;
		from.create(1, 1, format32());
		to.create(1, 1, format32());
		*(uint32 *)from.getBasePtr(0, 0) = 0x01FFC040u;
		*(uint32 *)to.getBasePtr(0, 0) = 0x000060C0u;

		TransferOptions options;
		options.mode.mode = kModePreWhiteAlpha;
		options.displayOrder = true;
		transferRect(TransferSource(from), Common::Rect(1, 1), TransferTarget(to), Common::Rect(1, 1), options, QuickTime::kVersion4_12);
		TS_ASSERT_EQUALS(*(uint32 *)to.getBasePtr(0, 0) & 0xFFFFFF, 0x012201u);

		*(uint32 *)to.getBasePtr(0, 0) = 0x000060C0u;
		options.displayOrder = false;
		transferRect(TransferSource(from), Common::Rect(1, 1), TransferTarget(to), Common::Rect(1, 1), options, QuickTime::kVersion4_12);
		TS_ASSERT_DIFFERS(*(uint32 *)to.getBasePtr(0, 0) & 0xFFFFFF, 0x012201u);

		from.free();
		to.free();
	}

	void test_a_gray_palette_goes_from_white_to_black() {
		byte rgb[256 * 3];
		QuickTimeModern::grayPalette(2, rgb);
		TS_ASSERT_EQUALS(rgb[0], 255);
		TS_ASSERT_EQUALS(rgb[3], 170);
		TS_ASSERT_EQUALS(rgb[6], 85);
		TS_ASSERT_EQUALS(rgb[9], 0);
		QuickTimeModern::grayPalette(8, rgb);
		TS_ASSERT_EQUALS(rgb[0], 255);
		TS_ASSERT_EQUALS(rgb[255 * 3 + 2], 0);
	}
};
