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

#include "video/quicktime/legacy/output.h"

// The picture of a movie at every display depth: the surface of the movie box, what is drawn into
// it, what is reported as changed and the palette of the indexed models.
class QuickTimeLegacyOutputTestSuite : public CxxTest::TestSuite {
	struct Depth {
		uint depth;
		int bytesPerPixel;
		uint32 white; // the pixel value of white in the display format; 0 for the 256 colors, where more than one entry is white
	};

	static const Depth *depths(uint &count) {
		static const Depth kDepths[] = {
			{1, 1, 1}, // index 1 of the black and white palette
			{2, 1, 3}, // the lightest of the four greys
			{4, 1, 15}, // the white of the sixteen Windows colors
			{8, 1, 0}, // the cube and the static colors of the system palette both have a white
			{15, 2, 0x7FFF},
			{16, 2, 0xFFFF},
			{24, 3, 0xFFFFFF},
			{32, 4, 0xFFFFFFFFu}
		};
		count = ARRAYSIZE(kDepths);
		return kDepths;
	}

	static bool isColor(const QuickTimeLegacy::MovieOutput &output, uint32 index, byte red, byte green, byte blue) {
		return index < 256 && output.palette()[index * 3] == red && output.palette()[index * 3 + 1] == green && output.palette()[index * 3 + 2] == blue;
	}

	// The pixel value that white has in a display: the table for the direct models and the 16
	// colors or fewer, a color of the palette otherwise
	static void checkWhite(const QuickTimeLegacy::MovieOutput &output, const Depth &depth, uint32 pixel) {
		if (depth.white != 0) {
			TS_ASSERT_EQUALS(pixel, depth.white);
		} else {
			TS_ASSERT(isColor(output, pixel, 255, 255, 255));
		}
	}

	static Common::Rect rectOf(int left, int top, int right, int bottom) {
		Common::Rect rect;
		rect.left = (int16)left;
		rect.top = (int16)top;
		rect.right = (int16)right;
		rect.bottom = (int16)bottom;
		return rect;
	}

	// The palette that the surface itself carries, 256 entries
	static void surfacePalette(const QuickTimeLegacy::MovieOutput &output, byte *colors) {
		memset(colors, 0xEE, 256 * 3);
		output.surface().grabPalette(colors, 0, 256);
	}

	// The pixel at a movie coordinate
	static uint32 pixelAt(const QuickTimeLegacy::MovieOutput &output, int x, int y) {
		return output.surface().rawSurface().getPixel(x - output.box().left, y - output.box().top);
	}

public:
	void test_the_surface_is_the_size_of_the_box_in_the_pixel_format_of_the_display() {
		uint count;
		const Depth *list = depths(count);

		for (uint i = 0; i < count; i++) {
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(list[i].depth);
			QuickTimeLegacy::MovieOutput output(display);
			TS_ASSERT_EQUALS(output.surface().w, 0);
			TS_ASSERT(!output.needsRender());

			output.setBox(rectOf(30, 20, 130, 90));
			TS_ASSERT_EQUALS(output.box(), rectOf(30, 20, 130, 90));
			TS_ASSERT_EQUALS(output.surface().w, 100);
			TS_ASSERT_EQUALS(output.surface().h, 70);
			TS_ASSERT_EQUALS(output.surface().format, display.frameFormat());
			TS_ASSERT_EQUALS(output.surface().format.bytesPerPixel, list[i].bytesPerPixel);
			TS_ASSERT_EQUALS(output.surface().format.bytesPerPixel == 1, display.isIndexed());
		}
	}

	void test_a_new_box_is_cleared_to_white_and_damaged() {
		uint count;
		const Depth *list = depths(count);

		for (uint i = 0; i < count; i++) {
			QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(list[i].depth));
			output.setBox(rectOf(30, 20, 130, 90));

			checkWhite(output, list[i], output.background());
			TS_ASSERT(output.needsRender());
			TS_ASSERT_EQUALS(output.damagedArea(), rectOf(30, 20, 130, 90));
			TS_ASSERT_EQUALS(pixelAt(output, 30, 20), output.background());
			TS_ASSERT_EQUALS(pixelAt(output, 129, 89), output.background());
			TS_ASSERT_EQUALS(pixelAt(output, 77, 41), output.background());

			output.clearDamage();
			TS_ASSERT(!output.needsRender());
			TS_ASSERT(output.damagedArea().isEmpty());
		}
	}

	void test_filling_writes_the_clipped_area_at_every_depth() {
		uint count;
		const Depth *list = depths(count);

		for (uint i = 0; i < count; i++) {
			QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(list[i].depth));
			output.setBox(rectOf(30, 20, 130, 90));
			output.clearDamage();

			uint32 color = output.colorOf(0xFF, 0, 0);
			uint32 white = output.background();
			output.fill(rectOf(10, 10, 40, 30), color); // reaches outside the box at the left and the top
			TS_ASSERT(output.needsRender());
			TS_ASSERT_EQUALS(output.damagedArea(), rectOf(30, 20, 40, 30));

			for (int y = 20; y < 90; y++) {
				for (int x = 30; x < 130; x++) {
					bool inside = x < 40 && y < 30;
					TS_ASSERT_EQUALS(pixelAt(output, x, y), inside ? color : white);
				}
			}

			output.fill(rectOf(100, 80, 200, 200), color);
			TS_ASSERT_EQUALS(output.damagedArea(), rectOf(30, 20, 130, 90));
			TS_ASSERT_EQUALS(pixelAt(output, 129, 89), color);
			TS_ASSERT_EQUALS(pixelAt(output, 99, 89), white);
			TS_ASSERT_EQUALS(pixelAt(output, 129, 79), white);
		}
	}

	void test_a_fill_outside_the_box_or_without_a_surface_changes_nothing() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(32));
		output.fill(rectOf(0, 0, 10, 10), 0x12345678);
		output.damage(rectOf(0, 0, 10, 10));
		TS_ASSERT(!output.needsRender());

		output.setBox(rectOf(0, 0, 10, 10));
		output.clearDamage();
		output.fill(rectOf(10, 0, 20, 10), 0x12345678);
		output.fill(rectOf(0, 10, 10, 20), 0x12345678);
		output.fill(rectOf(-5, -5, 0, 10), 0x12345678);
		output.fill(rectOf(5, 5, 5, 8), 0x12345678);
		output.fill(rectOf(8, 8, 2, 2), 0x12345678);
		output.damage(rectOf(20, 20, 30, 30));
		TS_ASSERT(!output.needsRender());
		TS_ASSERT_EQUALS(pixelAt(output, 5, 5), output.background());
	}

	void test_the_bytes_of_a_24_bit_pixel_are_red_green_blue() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(24));
		output.setBox(rectOf(0, 0, 4, 2));
		output.fill(rectOf(1, 0, 3, 2), output.colorOf(0x12, 0x34, 0x56));

		const byte *row = (const byte *)output.surface().getBasePtr(0, 1);
		TS_ASSERT_EQUALS(row[0], 0xFF);
		TS_ASSERT_EQUALS(row[3], 0x12);
		TS_ASSERT_EQUALS(row[4], 0x34);
		TS_ASSERT_EQUALS(row[5], 0x56);
		TS_ASSERT_EQUALS(row[6], 0x12);
		TS_ASSERT_EQUALS(row[8], 0x56);
		TS_ASSERT_EQUALS(row[9], 0xFF);
	}

	void test_the_colors_of_the_direct_models() {
		QuickTimeLegacy::MovieOutput x1r5g5b5(QuickTime::DisplayModel::forDepth(15));
		QuickTimeLegacy::MovieOutput r5g6b5(QuickTime::DisplayModel::forDepth(16));
		QuickTimeLegacy::MovieOutput argb(QuickTime::DisplayModel::forDepth(32));

		TS_ASSERT_EQUALS(x1r5g5b5.colorOf(0xFF, 0, 0), 0x7C00u);
		TS_ASSERT_EQUALS(x1r5g5b5.colorOf(0, 0xFF, 0), 0x03E0u);
		TS_ASSERT_EQUALS(x1r5g5b5.colorOf(0, 0, 0xFF), 0x001Fu);
		TS_ASSERT_EQUALS(r5g6b5.colorOf(0xFF, 0, 0), 0xF800u);
		TS_ASSERT_EQUALS(r5g6b5.colorOf(0, 0xFF, 0), 0x07E0u);
		TS_ASSERT_EQUALS(r5g6b5.colorOf(0, 0, 0xFF), 0x001Fu);
		TS_ASSERT_EQUALS(argb.colorOf(0x12, 0x34, 0x56), 0xFF123456u);
	}

	void test_the_nearest_color_of_the_indexed_models() {
		QuickTimeLegacy::MovieOutput blackAndWhite(QuickTime::DisplayModel::forDepth(1));
		QuickTimeLegacy::MovieOutput greys(QuickTime::DisplayModel::forDepth(2));
		QuickTimeLegacy::MovieOutput vga(QuickTime::DisplayModel::forDepth(4));
		QuickTimeLegacy::MovieOutput windows(QuickTime::DisplayModel::forDepth(8));

		TS_ASSERT_EQUALS(blackAndWhite.colorOf(0, 0, 0), 0u);
		TS_ASSERT_EQUALS(blackAndWhite.colorOf(127, 127, 127), 0u);
		TS_ASSERT_EQUALS(blackAndWhite.colorOf(128, 128, 128), 1u);
		TS_ASSERT_EQUALS(greys.colorOf(100, 100, 100), 1u);  // 85 is nearer than 170
		TS_ASSERT_EQUALS(greys.colorOf(130, 130, 130), 2u);  // the middle of 85 and 170 is 127.5
		TS_ASSERT_EQUALS(greys.colorOf(250, 0, 0), 1u);       // a red is as far from black as from the grey 85: the lowest index of equals
		TS_ASSERT_EQUALS(vga.colorOf(0xFF, 0, 0), 9u);
		TS_ASSERT_EQUALS(vga.colorOf(0x80, 0, 0), 1u);
		TS_ASSERT_EQUALS(vga.colorOf(0xFE, 0xFE, 0xFE), 15u);
		// the system palette has a cube of 6 x 6 x 6 colors and static colors: of equal entries the
		// lowest index is the answer
		TS_ASSERT_EQUALS(windows.colorOf(0, 0, 0), 0u);
		TS_ASSERT_EQUALS(windows.colorOf(255, 255, 255), 225u);
		TS_ASSERT_EQUALS(windows.colorOf(0xFF, 0, 0), 190u);
		TS_ASSERT_EQUALS(windows.colorOf(0x33, 0x66, 0x99), 10u + 1 * 36 + 2 * 6 + 3);
	}

	void test_the_colors_of_a_custom_palette() {
		byte palette[256 * 3];
		memset(palette, 0, sizeof(palette));
		palette[3] = 10;
		palette[4] = 20;
		palette[5] = 30;
		palette[6] = 200;
		palette[7] = 100;
		palette[8] = 50;

		QuickTime::DisplayModel display = QuickTime::DisplayModel::indexed8(palette);
		QuickTimeLegacy::MovieOutput output(display);
		TS_ASSERT_EQUALS(output.colorOf(10, 20, 30), 1u);
		TS_ASSERT_EQUALS(output.colorOf(190, 110, 40), 2u);
		TS_ASSERT_EQUALS(output.colorOf(1, 1, 1), 0u); // entry 0 and every entry above 2 are black and the nearest is the lowest
		// without white in the palette the background is the nearest to white
		TS_ASSERT_EQUALS(output.background(), 2u);
	}

	void test_the_output_owns_its_display_model_and_the_palette_of_the_model_is_its_palette() {
		byte colors[3] = {1, 2, 3};
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		QuickTimeLegacy::MovieOutput output(display);

		// a copy: the model that was given does not change, the one of the output follows
		// setPalette() and is where the palette lives
		TS_ASSERT(&output.display() != &display);
		TS_ASSERT_EQUALS((const void *)output.display().palette, (const void *)output.palette());
		output.setPalette(colors, 40, 1);
		TS_ASSERT_EQUALS(memcmp(output.display().palette + 120, colors, 3), 0);
		TS_ASSERT(memcmp(display.palette + 120, colors, 3) != 0);
		TS_ASSERT_EQUALS(output.display().depth, 8);
		TS_ASSERT_EQUALS(output.display().frameFormat(), display.frameFormat());
	}

	void test_a_new_palette_counts_the_seed_up_and_changes_the_surface() {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		QuickTimeLegacy::MovieOutput output(display);
		output.setBox(rectOf(0, 0, 40, 30));
		output.clearDamage();

		byte onSurface[256 * 3];
		TS_ASSERT_EQUALS(memcmp(output.palette(), display.palette, 256 * 3), 0);
		TS_ASSERT_EQUALS(output.paletteSeed(), 0);
		TS_ASSERT(!output.paletteChanged());
		TS_ASSERT(output.surface().hasPalette());
		surfacePalette(output, onSurface);
		TS_ASSERT_EQUALS(memcmp(onSurface, display.palette, 256 * 3), 0);

		// the same colors: nothing happens
		output.setPalette(display.palette + 10 * 3, 10, 5);
		TS_ASSERT_EQUALS(output.paletteSeed(), 0);
		TS_ASSERT(!output.paletteChanged());
		TS_ASSERT(!output.needsRender());

		const byte colors[] = {1, 2, 3, 4, 5, 6, 7, 8, 9};
		output.setPalette(colors, 10, 3);
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);
		TS_ASSERT(output.paletteChanged());
		TS_ASSERT(output.needsRender());
		TS_ASSERT_EQUALS(output.damagedArea(), rectOf(0, 0, 40, 30));
		TS_ASSERT_EQUALS(memcmp(output.palette() + 30, colors, 9), 0);
		TS_ASSERT_EQUALS(memcmp(output.palette() + 39, display.palette + 39, 256 * 3 - 39), 0);
		surfacePalette(output, onSurface);
		TS_ASSERT_EQUALS(memcmp(onSurface + 30, colors, 9), 0);
		TS_ASSERT_EQUALS(memcmp(onSurface, display.palette, 30), 0);

		output.clearPaletteChanged();
		TS_ASSERT(!output.paletteChanged());
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);

		output.setPalette(colors, 11, 1);
		TS_ASSERT_EQUALS(output.paletteSeed(), 2);
	}

	void test_a_palette_is_clipped_to_its_256_entries_and_ignores_bad_calls() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(8));
		byte colors[30];
		memset(colors, 0x77, sizeof(colors));

		output.setPalette(colors, 254, 10);
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);
		TS_ASSERT_EQUALS(output.palette()[254 * 3], 0x77);
		TS_ASSERT_EQUALS(output.palette()[255 * 3 + 2], 0x77);

		output.setPalette(colors, 256, 4);
		output.setPalette(colors, 4000, 4);
		output.setPalette(0, 0, 4);
		output.setPalette(colors, 0, 0);
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);
	}

	void test_the_seed_wraps_at_16_bits() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(8));
		byte colors[2][3] = {{1, 1, 1}, {2, 2, 2}};

		for (uint i = 0; i < 65536; i++)
			output.setPalette(colors[i & 1], 7, 1);

		TS_ASSERT_EQUALS(output.paletteSeed(), 0);
		output.setPalette(colors[0], 7, 1);
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);
	}

	void test_the_direct_models_have_no_palette_to_change() {
		const uint depths[] = {15, 16, 24, 32};
		for (uint i = 0; i < ARRAYSIZE(depths); i++) {
			QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(depths[i]));
			output.setBox(rectOf(0, 0, 8, 8));
			output.clearDamage();
			byte colors[3] = {9, 9, 9};

			output.setPalette(colors, 0, 1);
			TS_ASSERT_EQUALS(output.paletteSeed(), 0);
			TS_ASSERT(!output.paletteChanged());
			TS_ASSERT(!output.needsRender());
			TS_ASSERT_EQUALS(output.palette()[0], 0);
		}
	}

	void test_the_palette_survives_a_new_box() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(8));
		const byte colors[] = {9, 8, 7};
		output.setPalette(colors, 5, 1);
		output.setBox(rectOf(0, 0, 4, 4));

		byte onSurface[256 * 3];
		surfacePalette(output, onSurface);
		TS_ASSERT_EQUALS(memcmp(onSurface + 15, colors, 3), 0);
		TS_ASSERT_EQUALS(output.paletteSeed(), 1);
	}

	void test_a_box_that_cannot_be_drawn_leaves_the_surface_empty() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(32));
		output.setBox(rectOf(0, 0, 20, 10));
		TS_ASSERT_EQUALS(output.surface().w, 20);

		output.setBox(rectOf(5, 5, 5, 50)); // no width
		TS_ASSERT_EQUALS(output.surface().w, 0);
		TS_ASSERT_EQUALS(output.box(), rectOf(5, 5, 5, 50));
		TS_ASSERT(!output.needsRender());

		output.setBox(rectOf(20, 0, 10, 10)); // inverted
		TS_ASSERT_EQUALS(output.surface().w, 0);

		output.setBox(rectOf(-20000, -20000, 20000, 20000)); // 40000 x 40000: too large
		TS_ASSERT_EQUALS(output.surface().w, 0);

		output.fill(rectOf(-100, -100, 100, 100), 5);
		output.fillOutside(0, 0);
		TS_ASSERT(!output.needsRender());

		// and a box can be set again
		output.setBox(rectOf(-3, -4, 3, 4));
		TS_ASSERT_EQUALS(output.surface().w, 6);
		TS_ASSERT_EQUALS(output.surface().h, 8);
	}

	void test_a_new_box_forgets_what_was_drawn() {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(16));
		output.setBox(rectOf(0, 0, 10, 10));
		output.fill(rectOf(0, 0, 10, 10), 0x1234);
		output.setBackground(output.colorOf(0, 0xFF, 0));
		output.setBox(rectOf(0, 0, 12, 6));

		TS_ASSERT_EQUALS(pixelAt(output, 0, 0), 0x07E0u);
		TS_ASSERT_EQUALS(pixelAt(output, 11, 5), 0x07E0u);
	}

	// The brute force of fillOutside: every pixel of the box that no rectangle holds
	static bool isCovered(const Common::Rect *covered, uint count, int x, int y) {
		for (uint i = 0; i < count; i++) {
			if (x >= covered[i].left && x < covered[i].right && y >= covered[i].top && y < covered[i].bottom)
				return true;
		}

		return false;
	}

	void checkFillOutside(const Common::Rect &box, const Common::Rect *covered, uint count, uint depth) {
		QuickTimeLegacy::MovieOutput output(QuickTime::DisplayModel::forDepth(depth));
		output.setBox(box);
		uint32 marker = output.colorOf(0, 0, 0xFF);
		output.fill(box, marker);
		output.setBackground(output.colorOf(0xFF, 0xFF, 0));
		output.clearDamage();
		output.fillOutside(covered, count);

		Common::Rect expectedDamage;
		bool any = false;
		for (int y = box.top; y < box.bottom; y++) {
			for (int x = box.left; x < box.right; x++) {
				bool outside = !isCovered(covered, count, x, y);
				TS_ASSERT_EQUALS(pixelAt(output, x, y), outside ? output.background() : marker);

				if (outside) {
					Common::Rect pixel = rectOf(x, y, x + 1, y + 1);
					if (any) {
						expectedDamage.extend(pixel);
					} else {
						expectedDamage = pixel;
						any = true;
					}
				}
			}
		}

		TS_ASSERT_EQUALS(output.needsRender(), any);
		if (any)
			TS_ASSERT_EQUALS(output.damagedArea(), expectedDamage);
	}

	void test_the_part_of_the_box_outside_the_tracks_is_filled_with_the_background() {
		const Common::Rect box = rectOf(10, 5, 30, 25);
		const Common::Rect one[] = {rectOf(10, 5, 30, 25)};
		checkFillOutside(box, one, 1, 32);  // nothing is left
		checkFillOutside(box, one, 0, 32);  // nothing covers: all is filled

		const Common::Rect inner[] = {rectOf(15, 10, 25, 20)};
		checkFillOutside(box, inner, 1, 32);

		const Common::Rect two[] = {rectOf(10, 5, 20, 15), rectOf(18, 12, 30, 25)};
		checkFillOutside(box, two, 2, 16);

		// empty, inverted and distant rectangles cover nothing, and one reaches outside the box
		const Common::Rect odd[] = {rectOf(12, 8, 12, 20), rectOf(25, 20, 14, 9), rectOf(100, 100, 120, 120), rectOf(-50, -50, 14, 10), rectOf(26, 20, 90, 90)};
		checkFillOutside(box, odd, 5, 24);
	}

	void test_the_background_fill_agrees_with_the_brute_force_on_random_rectangles_at_every_depth() {
		uint count;
		const Depth *list = depths(count);
		uint32 state = 0x1F2E3D4Cu;

		for (uint round = 0; round < 24; round++) {
			Common::Rect covered[6];
			uint n = round % 7;
			for (uint i = 0; i < n; i++) {
				state = state * 1664525u + 1013904223u;
				int left = (int)((state >> 8) % 40) - 5;
				int top = (int)((state >> 14) % 30) - 5;
				state = state * 1664525u + 1013904223u;
				int width = (int)((state >> 8) % 25);
				int height = (int)((state >> 14) % 20);
				covered[i] = rectOf(left, top, left + width, top + height);
			}

			checkFillOutside(rectOf(0, 0, 33, 17), covered, n, list[round % count].depth);
		}
	}
};
