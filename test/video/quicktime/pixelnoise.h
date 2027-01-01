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
#include "common/md5.h"
#include "common/memstream.h"
#include "graphics/surface.h"

#include "video/quicktime/common/pixel/dither_noise.h"
#include "video/quicktime/common/pixel/yuv9.h"

// The pictures of planes that QuickTime 4.1.2 and 5.02 draw to a display of 15 or 16 bits: the
// converter adds an offset from a table of noise to the luma of each pixel before it cuts the
// colours to 5 bits. The expected values were worked out apart from the code of the library, one
// rule at a time, from the routines of the original: the table comes from the numbers of the
// generator of QuickDraw, the picture is made in two passes over the rows, each pass takes the
// offsets in order from a place of its own in the table and goes back into the table near its end,
// and a row is cut into a head, blocks of four pixels and a tail by the address of the row. The
// picture of the first frame of the movie of the corpus is the one that the original drew, and it
// is in the tests of the codec.

namespace QuickTimePixelNoiseTest {

const int8 kFirstOffsets4[16] = {2, 2, -3, 0, -2, -1, -4, 0, 1, 0, -3, 2, 0, -1, -1, 1};
const int8 kFirstOffsets8[16] = {4, 3, -6, 0, -5, -3, -8, 0, 2, 0, -7, 3, 1, -3, -3, 3};

/*
 * A grey picture of 16 by 4 pixels, with the luma 100 and no colour. The words alternate between
 * the two levels that the offsets reach, in the order of the table: the rows 0 and 2 take the
 * offsets from the entry 1024 of the table, the rows 1 and 3 from the entry 2048.
 */
const uint16 kGreyWords[64] = {
	0x2D6B, 0x2D6B, 0x318C, 0x2D6B, 0x2D6B, 0x318C, 0x318C, 0x318C,
	0x318C, 0x318C, 0x2D6B, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C,
	0x2D6B, 0x318C, 0x318C, 0x318C, 0x2D6B, 0x318C, 0x2D6B, 0x2D6B,
	0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C,
	0x318C, 0x2D6B, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C,
	0x318C, 0x2D6B, 0x318C, 0x318C, 0x318C, 0x318C, 0x2D6B, 0x318C,
	0x318C, 0x318C, 0x318C, 0x2D6B, 0x318C, 0x318C, 0x318C, 0x2D6B,
	0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C, 0x318C
};

/*
 * A picture of 20 by 4 pixels in a buffer that is 2 bytes past a multiple of 16, with 44 bytes from
 * a row to the next: the head of a row is 3 pixels in the first and the third row and 1 pixel in
 * the others, so that the blocks of four pixels start at an odd column and the second pixel of each
 * pair has the colour of the first.
 */
const byte kHeadLuma[80] = {
	0x3C, 0x43, 0x4A, 0x51, 0x58, 0x5F, 0x66, 0x6D, 0x74, 0x7B, 0x82, 0x89, 0x90, 0x97, 0x9E, 0xA5,
	0xAC, 0xB3, 0xBA, 0xC1, 0x47, 0x4E, 0x55, 0x5C, 0x63, 0x6A, 0x71, 0x78, 0x7F, 0x86, 0x8D, 0x94,
	0x9B, 0xA2, 0xA9, 0xB0, 0xB7, 0xBE, 0xC5, 0xCC, 0x52, 0x59, 0x60, 0x67, 0x6E, 0x75, 0x7C, 0x83,
	0x8A, 0x91, 0x98, 0x9F, 0xA6, 0xAD, 0xB4, 0xBB, 0xC2, 0xC9, 0xD0, 0xD7, 0x5D, 0x64, 0x6B, 0x72,
	0x79, 0x80, 0x87, 0x8E, 0x95, 0x9C, 0xA3, 0xAA, 0xB1, 0xB8, 0xBF, 0xC6, 0xCD, 0xD4, 0xDB, 0xE2
};

const byte kHeadBlue[5] = {	0x64, 0x78, 0x8C, 0xA0, 0xB4};
const byte kHeadRed[5] = {	0xA0, 0x96, 0x8C, 0x82, 0x78};

const uint16 kHeadWords[80] = {
	0x3080, 0x34A0, 0x38E4, 0x38E4, 0x3D05, 0x4149, 0x414A, 0x416D,
	0x498F, 0x45B2, 0x49D3, 0x4E17, 0x5238, 0x525C, 0x565C, 0x569F,
	0x5ABF, 0x56BF, 0x5EDF, 0x631F, 0x34A0, 0x3CE1, 0x4103, 0x4126,
	0x4527, 0x456B, 0x498B, 0x49AF, 0x51D1, 0x4DF4, 0x5215, 0x5639,
	0x5659, 0x5A9D, 0x5A9E, 0x5ABF, 0x5EDF, 0x5EFF, 0x631F, 0x673F,
	0x40E2, 0x4523, 0x4547, 0x4968, 0x4D89, 0x498C, 0x51CE, 0x51F1,
	0x5612, 0x5635, 0x5636, 0x5A7A, 0x5E9B, 0x5EBE, 0x5EBF, 0x62FF,
	0x671F, 0x673F, 0x6B5F, 0x6F5F, 0x4524, 0x4945, 0x5166, 0x4D69,
	0x55AB, 0x51CE, 0x55EF, 0x5612, 0x5E34, 0x5A57, 0x6298, 0x62BC,
	0x66DD, 0x62DF, 0x6B1F, 0x671F, 0x6F3F, 0x6B5F, 0x737F, 0x77BF
};

/*
 * A picture of 10 by 5 pixels, whose rows are 12 bytes apart and whose planes of chroma have 3
 * samples in a row: the first pass makes the rows 0, 2 and 4, the second the rows 1 and 3.
 */
const byte kOddLuma[60] = {
	0x28, 0x35, 0x42, 0x4F, 0x5C, 0x69, 0x76, 0x83, 0x90, 0x9D, 0x00, 0x00, 0x31, 0x3E, 0x4B, 0x58,
	0x65, 0x72, 0x7F, 0x8C, 0x99, 0xA6, 0x00, 0x00, 0x3A, 0x47, 0x54, 0x61, 0x6E, 0x7B, 0x88, 0x95,
	0xA2, 0xAF, 0x00, 0x00, 0x43, 0x50, 0x5D, 0x6A, 0x77, 0x84, 0x91, 0x9E, 0xAB, 0xB8, 0x00, 0x00,
	0x4C, 0x59, 0x66, 0x73, 0x80, 0x8D, 0x9A, 0xA7, 0xB4, 0xC1, 0x00, 0x00
};

const byte kOddBlue[8] = {	0x5A, 0x73, 0x8C, 0x00, 0x78, 0x91, 0xAA, 0x00};
const byte kOddRed[8] = {	0xAA, 0x99, 0x88, 0x00, 0x96, 0x85, 0x74, 0x00};

const uint16 kOddWords[50] = {
	0x2C00, 0x3440, 0x38A1, 0x3CC2, 0x3D07, 0x496A, 0x45AE, 0x4DF0,
	0x5235, 0x5A57, 0x3020, 0x3C80, 0x3CC2, 0x4504, 0x4548, 0x4D8B,
	0x4DCF, 0x5611, 0x5A57, 0x5E98, 0x3060, 0x38C2, 0x3D07, 0x4149,
	0x418E, 0x49D0, 0x4A15, 0x5236, 0x529C, 0x5ADE, 0x34A1, 0x40E3,
	0x3D28, 0x496A, 0x49AF, 0x4DF1, 0x5236, 0x5678, 0x5ABD, 0x5EFF,
	0x34E6, 0x3D29, 0x3D6D, 0x45AF, 0x45F5, 0x4A16, 0x4E7B, 0x56BD,
	0x56FF, 0x5F1F
};

/*
 * A picture of 16 by 4 pixels with colour, for a display of 16 bits: the red has the bits 11 to 15,
 * the green the bits 6 to 10, which is its 5 bits in the top of the field of 6, and the blue the
 * bits 0 to 4.
 */
const byte k565Luma[64] = {
	0x64, 0x64, 0x64, 0x64, 0x6D, 0x6D, 0x6D, 0x6D, 0x76, 0x76, 0x76, 0x76, 0x64, 0x64, 0x64, 0x64,
	0x64, 0x64, 0x64, 0x64, 0x6D, 0x6D, 0x6D, 0x6D, 0x76, 0x76, 0x76, 0x76, 0x64, 0x64, 0x64, 0x64,
	0x64, 0x64, 0x64, 0x64, 0x6D, 0x6D, 0x6D, 0x6D, 0x76, 0x76, 0x76, 0x76, 0x64, 0x64, 0x64, 0x64,
	0x64, 0x64, 0x64, 0x64, 0x6D, 0x6D, 0x6D, 0x6D, 0x76, 0x76, 0x76, 0x76, 0x64, 0x64, 0x64, 0x64
};

const byte k565Blue[4] = {	0x80, 0x96, 0x64, 0x80};
const byte k565Red[4] = {	0x80, 0x64, 0xAA, 0x80};

const uint16 k565Words[64] = {
	0x5ACB, 0x5ACB, 0x4B4F, 0x4B0E, 0x3BD2, 0x43D3, 0x730C, 0x730C,
	0xBB07, 0xBAC7, 0x934A, 0x9B4B, 0x630C, 0x630C, 0x630C, 0x630C,
	0x5ACB, 0x630C, 0x4B4F, 0x4B4F, 0x3BD2, 0x43D3, 0x730C, 0x730C,
	0xBB08, 0xBAC7, 0x9B4B, 0x9B4B, 0x630C, 0x630C, 0x630C, 0x630C,
	0x630C, 0x5ACB, 0x4B4E, 0x4B4F, 0x43D3, 0x43D3, 0x7B4D, 0x7B4D,
	0xBB08, 0xBAC7, 0x9B4B, 0x9B4B, 0x630C, 0x630C, 0x5ACB, 0x630C,
	0x630C, 0x630C, 0x4B4F, 0x4B0E, 0x43D3, 0x43D3, 0x7B4D, 0x730C,
	0xBB08, 0xBB07, 0x9B4B, 0x9B4B, 0x630C, 0x630C, 0x630C, 0x630C
};

/**
 * A surface of words over a buffer whose first row starts at a distance from a multiple of 16
 * bytes.
 */
class AlignedWords {
public:
	AlignedWords(int width, int height, int pitch, int offset, const Graphics::PixelFormat &format) : _store(pitch * height + 32) {
		byte *base = (byte *)(((uintptr)_store.data() + 15) & ~(uintptr)15) + offset;
		memset(base, 0, pitch * height);
		_surface.init(width, height, pitch, base, format);
	}

	Graphics::Surface &surface() { return _surface; }

	uint16 word(int x, int y) const { return *(const uint16 *)_surface.getBasePtr(x, y); }

private:
	Common::Array<byte> _store;
	Graphics::Surface _surface;
};

const Graphics::PixelFormat kFormat555(2, 5, 5, 5, 0, 10, 5, 0, 0);
const Graphics::PixelFormat kFormat565(2, 5, 6, 5, 0, 11, 5, 0, 0);

} // End of namespace QuickTimePixelNoiseTest

class QuickTimePixelNoiseTestSuite : public CxxTest::TestSuite {
public:
	void test_the_offsets_come_from_the_generator_of_quickdraw() {
		using namespace QuickTimePixelNoiseTest;
		const QuickTime::LumaNoise four(4);
		const QuickTime::LumaNoise eight(8);
		for (uint i = 0; i < ARRAYSIZE(kFirstOffsets4); i++) {
			TS_ASSERT_EQUALS((int)four.offsets()[i], (int)kFirstOffsets4[i]);
			TS_ASSERT_EQUALS((int)eight.offsets()[i], (int)kFirstOffsets8[i]);
		}
	}

	void test_no_offset_is_larger_than_the_strength() {
		for (int strength = 0; strength <= 12; strength++) {
			const QuickTime::LumaNoise noise(strength);
			int largest = 0;
			for (int i = 0; i < QuickTime::LumaNoise::kSize; i++)
				largest = MAX<int>(largest, ABS<int>(noise.offsets()[i]));

			TS_ASSERT_EQUALS(largest, strength);
		}
	}

	void test_a_grey_picture_is_made_in_two_passes_that_take_the_noise_from_places_of_their_own() {
		using namespace QuickTimePixelNoiseTest;
		const byte luma[64] = {
			100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
			100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
			100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100,
			100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100, 100
		};
		const byte none[4] = {128, 128, 128, 128};
		AlignedWords picture(16, 4, 32, 0, kFormat555);
		QuickTime::Yuv9ToRgb converter;
		converter.convertDithered(luma, 16, none, none, 4, 16, 4, picture.surface());
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS((uint)picture.word(x, y), (uint)kGreyWords[y * 16 + x]);
		}
	}

	void test_the_noise_goes_back_into_its_table_near_the_end() {
		using namespace QuickTimePixelNoiseTest;

		// every pass of a picture of 64 by 140 pixels takes 4480 offsets, from the entry 1024 or
		// 2048 of a table of 4096
		Common::Array<byte> luma(64 * 140);
		memset(luma.data(), 100, luma.size());
		Common::Array<byte> none(16 * 35);
		memset(none.data(), 128, none.size());
		AlignedWords picture(64, 140, 128, 0, kFormat555);
		QuickTime::Yuv9ToRgb converter;
		converter.convertDithered(luma.data(), 64, none.data(), none.data(), 16, 64, 140, picture.surface());

		Common::MemoryReadStream stream((const byte *)picture.surface().getPixels(), 128 * 140);
		TS_ASSERT_EQUALS(Common::computeStreamMD5AsString(stream), "a051c7b791028ef8d18d635a4664a28e");
	}

	void test_a_row_that_does_not_start_at_a_multiple_of_8_bytes_has_a_head_of_pixels() {
		using namespace QuickTimePixelNoiseTest;
		AlignedWords picture(20, 4, 44, 2, kFormat555);
		QuickTime::Yuv9ToRgb converter;
		converter.convertDithered(kHeadLuma, 20, kHeadBlue, kHeadRed, 5, 20, 4, picture.surface());
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 20; x++)
				TS_ASSERT_EQUALS((uint)picture.word(x, y), (uint)kHeadWords[y * 20 + x]);
		}
	}

	void test_a_picture_that_is_not_a_multiple_of_four_in_size() {
		using namespace QuickTimePixelNoiseTest;
		AlignedWords picture(10, 5, 24, 0, kFormat555);
		QuickTime::Yuv9ToRgb converter;
		converter.convertDithered(kOddLuma, 12, kOddBlue, kOddRed, 4, 10, 5, picture.surface());
		for (int y = 0; y < 5; y++) {
			for (int x = 0; x < 10; x++)
				TS_ASSERT_EQUALS((uint)picture.word(x, y), (uint)kOddWords[y * 10 + x]);
		}
	}

	void test_a_display_of_16_bits_has_the_5_bits_of_green_in_the_top_of_its_field() {
		using namespace QuickTimePixelNoiseTest;
		AlignedWords picture(16, 4, 32, 0, kFormat565);
		QuickTime::Yuv9ToRgb converter;
		converter.convertDithered(k565Luma, 16, k565Blue, k565Red, 4, 16, 4, picture.surface());
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS((uint)picture.word(x, y), (uint)k565Words[y * 16 + x]);
		}
	}

	void test_the_pictures_of_32_bits_have_no_noise() {
		// the same grey picture on a display of 32 bits is the same level everywhere: the noise is
		// only for the displays of 15 and 16 bits
		byte luma[64];
		memset(luma, 100, sizeof(luma));
		const byte none[4] = {128, 128, 128, 128};
		Graphics::Surface surface;
		surface.create(16, 4, Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0));
		QuickTime::Yuv9ToRgb converter;
		converter.convert(luma, 16, none, none, 4, 16, 4, surface);
		const uint32 first = surface.getPixel(0, 0);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS(surface.getPixel(x, y), first);
		}

		surface.free();
	}
};
