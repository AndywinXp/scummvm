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

#include "video/quicktime/modern/transfer.h"

class QuickTimeModernTransferTestSuite : public CxxTest::TestSuite {
	static Graphics::PixelFormat format32() { return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24); }
	static Graphics::PixelFormat format15() { return Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0); }

	// One pixel drawn over one pixel in the 32 bit format, as 0xAARRGGBB words; answers the colour that is left.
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

		// the dither flag and the pattern bit never reach the table; 3.0 keeps the blend bit, 4.1.2 drops it too
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x45, old), 5u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x45, newer), 5u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x20, old), 0x20u);
		TS_ASSERT_EQUALS(QuickTimeModern::indexedTransferMode(0x20, newer), 0u);
	}

	void test_a_weighted_blend_truncates_in_3_0_and_rounds_in_4_12() {
		// a quarter of 0x40 over three quarters of 0x11 is 16 + 12.75: 3.0 cuts it to 28, 4.1.2 rounds it to 29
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
		// alpha 0x80 of (0x40, 0x80, 0xC0) over (0x10, 0x90, 0x70); 3.0 divides by 255 and cuts the result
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
