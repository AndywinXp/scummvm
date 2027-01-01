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
#include "video/quicktime/common/region.h"
#include "video/quicktime/display.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/transfer.h"

class QuickTimeModernCompositorTestSuite : public CxxTest::TestSuite {
	static const uint32 kWhite = 0xFFFFFFFFu;
	static const uint32 kBlack = 0xFF000000u;

	struct Fixture {
		QuickTime::Version version;
		QuickTime::DisplayModel display;
		QuickTimeModern::Compositor compositor;

		explicit Fixture(QuickTime::Version version = QuickTime::kVersion4_12) : version(version),
				display(QuickTime::DisplayModel::forDepth(32)), compositor(display, version) {
			compositor.setBackground(kWhite);
		}
	};

	// A layer of 32 bit pixels with a different colour in every pixel: 0xFF000000 plus the column
	// in blue, the row in green
	static QuickTimeModern::Layer *makeLayer(QuickTimeModern::Compositor &compositor, int w, int h) {
		QuickTimeModern::Layer *layer = compositor.newLayer(Common::Rect(w, h), compositor.display().frameFormat());
		for (int y = 0; y < h; y++) {
			for (int x = 0; x < w; x++)
				*(uint32 *)layer->surface().getBasePtr(x, y) = kBlack | ((uint32)(y * 16) << 8) | (uint32)(x * 16);
		}

		return layer;
	}

	static uint32 pixel(const Graphics::ManagedSurface &surface, int x, int y) {
		return *(const uint32 *)surface.getBasePtr(x, y);
	}

	static QuickTime::Matrix translation(int dx, int dy) {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[2][0] = (QuickTime::Fixed)((uint32)dx << 16);
		matrix.m[2][1] = (QuickTime::Fixed)((uint32)dy << 16);
		return matrix;
	}

public:
	void test_a_new_box_is_filled_with_the_background_and_damaged() {
		Fixture f;
		f.compositor.setBox(Common::Rect(10, 20, 14, 23));
		TS_ASSERT_EQUALS(f.compositor.surface().w, 4);
		TS_ASSERT_EQUALS(f.compositor.surface().h, 3);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 2), kWhite);
		TS_ASSERT(f.compositor.needsRender());
		TS_ASSERT(f.compositor.damagedArea() == Common::Rect(4, 3));

		f.compositor.clearDamage();
		TS_ASSERT(!f.compositor.needsRender());
	}

	void test_an_empty_box_leaves_the_surface_empty() {
		Fixture f;
		f.compositor.setBox(Common::Rect(5, 5, 5, 9));
		TS_ASSERT_EQUALS(f.compositor.surface().w, 0);
	}

	void test_a_layer_drawn_with_a_translation_lands_at_the_offset() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 8, 8));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 3, 2);
		f.compositor.clearDamage();
		f.compositor.draw(*layer, Common::Rect(3, 2), translation(4, 5), nullptr, nullptr, QuickTimeModern::GraphicsMode());

		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 4, 5), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 6, 6), kBlack | (16u << 8) | 32u);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 5), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 7, 5), kWhite);
		TS_ASSERT(f.compositor.damagedArea() == Common::Rect(4, 5, 7, 7));
	}

	void test_the_origin_of_the_box_is_taken_from_movie_coordinates() {
		Fixture f;
		f.compositor.setBox(Common::Rect(100, 50, 108, 58));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 2, 2);
		f.compositor.draw(*layer, Common::Rect(2, 2), translation(101, 52), nullptr, nullptr, QuickTimeModern::GraphicsMode());
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 2), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kWhite);
	}

	void test_a_clip_region_keeps_the_rest_of_the_picture() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 6, 4));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 6, 4);
		QuickTime::Region clip(Common::Rect(2, 1, 4, 3));
		f.compositor.draw(*layer, Common::Rect(6, 4), translation(0, 0), &clip, nullptr, QuickTimeModern::GraphicsMode());

		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 1), pixel(layer->surface(), 2, 1));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 2), pixel(layer->surface(), 3, 2));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 1), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 4, 2), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 3), kWhite);
	}

	void test_a_double_scale_repeats_every_pixel() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 8, 4));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 2);
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0x20000;
		matrix.m[1][1] = 0x20000;
		f.compositor.draw(*layer, Common::Rect(4, 2), matrix, nullptr, nullptr, QuickTimeModern::GraphicsMode());

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS(pixel(f.compositor.surface(), x, y), pixel(layer->surface(), x / 2, y / 2));
		}
	}

	void test_a_half_scale_averages_every_two_by_two_pixels() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 2, 2));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 4);
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0x8000;
		matrix.m[1][1] = 0x8000;
		f.compositor.draw(*layer, Common::Rect(4, 4), matrix, nullptr, nullptr, QuickTimeModern::GraphicsMode());

		// the green of the pair of rows 2y and 2y + 1 is 32y + 8, the blue of the pair of columns
		// 2x and 2x + 1 is 32x + 8
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 2; x++)
				TS_ASSERT_EQUALS(pixel(f.compositor.surface(), x, y), kBlack | ((uint32)(y * 32 + 8) << 8) | (uint32)(x * 32 + 8));
		}
	}

	void test_a_horizontal_flip_mirrors_the_picture() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 4, 2));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 2);
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = -0x10000;
		matrix.m[2][0] = 4 << 16;
		f.compositor.draw(*layer, Common::Rect(4, 2), matrix, nullptr, nullptr, QuickTimeModern::GraphicsMode());

		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(pixel(f.compositor.surface(), x, y), pixel(layer->surface(), 3 - x, y));
		}
	}

	void test_a_quarter_turn_rotates_the_picture() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 2, 3));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 3, 2);
		// (x, y) goes to (2 - y, x)
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0;
		matrix.m[0][1] = 0x10000;
		matrix.m[1][0] = -0x10000;
		matrix.m[1][1] = 0;
		matrix.m[2][0] = 2 << 16;
		f.compositor.draw(*layer, Common::Rect(3, 2), matrix, nullptr, nullptr, QuickTimeModern::GraphicsMode());

		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 3; x++)
				TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1 - y, x), pixel(layer->surface(), x, y));
		}
	}

	void test_erase_fills_a_region_with_the_background() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 4, 4));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 4);
		f.compositor.draw(*layer, Common::Rect(4, 4), translation(0, 0), nullptr, nullptr, QuickTimeModern::GraphicsMode());
		f.compositor.clearDamage();

		QuickTime::Region area(Common::Rect(1, 1, 3, 3));
		f.compositor.erase(area);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 1), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 2), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), pixel(layer->surface(), 0, 0));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 3), pixel(layer->surface(), 3, 3));
		TS_ASSERT(f.compositor.damagedArea() == Common::Rect(1, 1, 3, 3));
	}

	void test_erase_of_an_area_that_is_not_a_rectangle_keeps_the_corners() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 4, 4));
		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 4);
		f.compositor.draw(*layer, Common::Rect(4, 4), translation(0, 0), nullptr, nullptr, QuickTimeModern::GraphicsMode());

		QuickTime::Region area(Common::Rect(0, 0, 4, 4));
		QuickTime::Region hole(Common::Rect(1, 1, 3, 3));
		area.subtract(hole);
		f.compositor.erase(area);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 1), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 1), pixel(layer->surface(), 1, 1));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 2), pixel(layer->surface(), 2, 2));
	}

	void test_the_composite_reaches_the_picture_only_through_the_mask() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 4, 2));
		f.compositor.setCompositeNeeded(true);
		TS_ASSERT(f.compositor.composite() != nullptr);

		QuickTimeModern::Layer *layer = makeLayer(f.compositor, 4, 2);
		f.compositor.draw(*layer, Common::Rect(4, 2), translation(0, 0), nullptr, nullptr, QuickTimeModern::GraphicsMode(), f.compositor.composite());
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 0), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.composite()->surface(), 1, 0), pixel(layer->surface(), 1, 0));

		QuickTime::Region mask(Common::Rect(1, 0, 3, 2));
		f.compositor.flushComposite(mask);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 0), pixel(layer->surface(), 1, 0));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 1), pixel(layer->surface(), 2, 1));
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 1), kWhite);

		f.compositor.setCompositeNeeded(false);
		TS_ASSERT(f.compositor.composite() == nullptr);
	}

	void test_a_matte_draws_the_picture_where_the_diffused_alpha_is_dark() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 4, 2));
		QuickTimeModern::Layer *layer = f.compositor.newLayer(Common::Rect(4, 2), f.compositor.display().frameFormat());
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++)
				*(uint32 *)layer->surface().getBasePtr(x, y) = kBlack;
		}

		// opaque, clear, and two values in the middle that the error of the pixel before decides
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(4, 2);
		static const byte alpha[8] = {255, 0, 129, 128, 255, 255, 0, 0};
		for (int i = 0; i < 8; i++)
			matte.alpha.push_back(alpha[i]);

		f.compositor.draw(*layer, Common::Rect(4, 2), translation(0, 0), nullptr, &matte, QuickTimeModern::GraphicsMode());

		// first row, left to right: 255 is drawn and 0 is not; the 129 is drawn and passes half of
		// what it left out of its pixel on, which is enough to keep the 128 after it clear
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 0), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 0), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 0), kWhite);

		// second row, right to left: the two clear pixels on the right stay clear, the opaque ones
		// on the left are drawn
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 1), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 1, 1), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 2, 1), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 3, 1), kWhite);
	}

	void test_a_layer_is_drawn_through_the_matte_row_by_row() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 1, 4));
		QuickTimeModern::Layer *layer = f.compositor.newLayer(Common::Rect(1, 4), f.compositor.display().frameFormat());
		for (int y = 0; y < 4; y++)
			*(uint32 *)layer->surface().getBasePtr(0, y) = kBlack;

		// a layer that a handler drew takes the rows of the matte one for one
		QuickTimeModern::Matte matte;
		matte.bounds = Common::Rect(1, 4);
		matte.shortRows = true;
		static const byte alpha[4] = {255, 0, 255, 0};
		for (int i = 0; i < 4; i++)
			matte.alpha.push_back(alpha[i]);

		f.compositor.draw(*layer, Common::Rect(1, 4), translation(0, 0), nullptr, &matte, QuickTimeModern::GraphicsMode());
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 0), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 1), kWhite);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 2), kBlack);
		TS_ASSERT_EQUALS(pixel(f.compositor.surface(), 0, 3), kWhite);
	}

	// A layer of 3 by 2 grays, 0, 100 and 200 over 40, 140 and 240
	static QuickTimeModern::Layer *grayLayer(QuickTimeModern::Compositor &compositor) {
		QuickTimeModern::Layer *layer = compositor.newLayer(Common::Rect(3, 2), compositor.display().frameFormat());
		static const byte levels[6] = {0, 100, 200, 40, 140, 240};
		for (int i = 0; i < 6; i++)
			*(uint32 *)layer->surface().getBasePtr(i % 3, i / 3) = kBlack | ((uint32)levels[i] << 16) | ((uint32)levels[i] << 8) | levels[i];

		return layer;
	}

	static QuickTime::Matrix doubleScale() {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = 0x20000;
		matrix.m[1][1] = 0x20000;
		return matrix;
	}

	static uint gray(const Graphics::ManagedSurface &surface, int x, int y) { return pixel(surface, x, y) & 0xFF; }

	void test_an_image_drawn_at_twice_its_size_is_smooth_and_in_3_0_mixes_the_diagonal_pair() {
		Fixture f(QuickTime::kVersion3_0);
		f.compositor.setBox(Common::Rect(0, 0, 6, 4));
		QuickTimeModern::Layer *layer = grayLayer(f.compositor);
		f.compositor.drawImage(*layer, Common::Rect(3, 2), doubleScale(), nullptr, nullptr, QuickTimeModern::GraphicsMode());
		const Graphics::ManagedSurface &out = f.compositor.surface();

		// the pixel at its place, the mean of it and the next one, the one below and the one on the
		// diagonal
		TS_ASSERT_EQUALS(gray(out, 0, 0), 0u);
		TS_ASSERT_EQUALS(gray(out, 1, 0), 50u);
		TS_ASSERT_EQUALS(gray(out, 0, 1), 20u);
		TS_ASSERT_EQUALS(gray(out, 1, 1), 70u);
		TS_ASSERT_EQUALS(gray(out, 3, 1), 170u);

		// the last column and the last row are repeated
		TS_ASSERT_EQUALS(gray(out, 4, 0), 200u);
		TS_ASSERT_EQUALS(gray(out, 5, 1), 200u);
		TS_ASSERT_EQUALS(gray(out, 1, 2), 40u);
		TS_ASSERT_EQUALS(gray(out, 3, 3), 140u);
	}

	void test_an_image_drawn_at_twice_its_size_in_4_1_2_mixes_the_four_pixels_around_a_new_one() {
		Fixture f(QuickTime::kVersion4_12);
		f.compositor.setBox(Common::Rect(0, 0, 6, 4));
		QuickTimeModern::Layer *layer = grayLayer(f.compositor);
		f.compositor.drawImage(*layer, Common::Rect(3, 2), doubleScale(), nullptr, nullptr, QuickTimeModern::GraphicsMode());
		const Graphics::ManagedSurface &out = f.compositor.surface();

		TS_ASSERT_EQUALS(gray(out, 1, 0), 50u);
		TS_ASSERT_EQUALS(gray(out, 0, 1), 20u);
		TS_ASSERT_EQUALS(gray(out, 1, 1), 70u);
		TS_ASSERT_EQUALS(gray(out, 3, 1), 170u);

		// the border has no pixel beyond it: the pixel is mixed with itself
		TS_ASSERT_EQUALS(gray(out, 5, 0), 200u);
		TS_ASSERT_EQUALS(gray(out, 4, 1), 220u);
		TS_ASSERT_EQUALS(gray(out, 5, 1), 220u);
		TS_ASSERT_EQUALS(gray(out, 1, 2), 90u);
		TS_ASSERT_EQUALS(gray(out, 0, 3), 40u);
	}

	void test_the_draw_that_copies_an_offscreen_picture_does_not_smooth_the_enlargement() {
		Fixture f(QuickTime::kVersion3_0);
		f.compositor.setBox(Common::Rect(0, 0, 6, 4));
		QuickTimeModern::Layer *layer = grayLayer(f.compositor);
		f.compositor.draw(*layer, Common::Rect(3, 2), doubleScale(), nullptr, nullptr, QuickTimeModern::GraphicsMode());
		const Graphics::ManagedSurface &out = f.compositor.surface();
		TS_ASSERT_EQUALS(gray(out, 1, 0), 0u);
		TS_ASSERT_EQUALS(gray(out, 3, 1), 100u);
	}

	void test_a_picture_that_is_flipped_takes_the_pixel_before_the_start_of_the_walk() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 3, 2));
		QuickTimeModern::Layer *layer = grayLayer(f.compositor);
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		matrix.m[0][0] = -0x10000;
		matrix.m[2][0] = 3 << 16;
		f.compositor.drawImage(*layer, Common::Rect(3, 2), matrix, nullptr, nullptr, QuickTimeModern::GraphicsMode());
		const Graphics::ManagedSurface &out = f.compositor.surface();
		TS_ASSERT_EQUALS(gray(out, 0, 0), 200u);
		TS_ASSERT_EQUALS(gray(out, 1, 0), 100u);
		TS_ASSERT_EQUALS(gray(out, 2, 0), 0u);
		TS_ASSERT_EQUALS(gray(out, 0, 1), 240u);
	}

	// The rows that the original covers when it draws a rectangle through a matrix that turns or
	// skews it: the row, the first pixel and the end of its pixels
	struct CoveredRow {
		int row;
		int left;
		int right;
	};

	static void checkOutline(const QuickTime::Matrix &matrix, int width, int height, const CoveredRow *rows, uint count) {
		QuickTime::Region region;
		QuickTimeModern::outlineRegion(matrix, Common::Rect(width, height), region);
		const Common::Rect bounds = region.bounds();
		TS_ASSERT_EQUALS(bounds.top, rows[0].row);
		TS_ASSERT_EQUALS(bounds.bottom, rows[count - 1].row + 1);

		for (uint i = 0; i < count; i++) {
			for (int x = bounds.left - 1; x <= bounds.right; x++)
				TS_ASSERT_EQUALS(region.contains(x, rows[i].row), x >= rows[i].left && x < rows[i].right);
		}
	}

	static QuickTime::Matrix turnedMatrix(double a, double b, double c, double d, double tx, double ty) {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		const double values[6] = {a, b, c, d, tx, ty};
		QuickTime::Fixed *fields[6] = {&matrix.m[0][0], &matrix.m[0][1], &matrix.m[1][0], &matrix.m[1][1], &matrix.m[2][0], &matrix.m[2][1]};
		for (int i = 0; i < 6; i++)
			*fields[i] = (QuickTime::Fixed)(values[i] >= 0 ? values[i] * 65536.0 + 0.5 : values[i] * 65536.0 - 0.5);

		return matrix;
	}

	void test_a_rectangle_turned_by_45_degrees_covers_the_rows_that_the_outline_of_its_corners_makes() {
		static const CoveredRow centred[] = {{4, 7, 8}, {5, 6, 9}, {6, 5, 10}, {7, 4, 11}, {8, 4, 11}, {9, 5, 10}, {10, 6, 9}, {11, 7, 8}};
		checkOutline(turnedMatrix(0.70710678, 0.70710678, -0.70710678, 0.70710678, 6.5355, 4.0), 6, 5, centred, ARRAYSIZE(centred));

		// a corner of the outline that is on the half of a pixel is rounded up, a side that is
		// steeper than a pixel for a row starts a pixel on
		static const CoveredRow steep[] = {{2, 8, 9}, {3, 7, 10}, {4, 6, 11}, {5, 5, 12}, {6, 4, 13}, {7, 5, 13}, {8, 6, 13}, {9, 7, 12}, {10, 8, 11},
			{11, 9, 10}};
		checkOutline(turnedMatrix(0.70710678, 0.70710678, -0.70710678, 0.70710678, 7.5, 2.0), 8, 6, steep, ARRAYSIZE(steep));
	}

	void test_a_rectangle_turned_by_30_degrees_covers_the_rows_that_the_outline_of_its_corners_makes() {
		static const CoveredRow rows[] = {{3, 5, 6}, {4, 4, 7}, {5, 4, 9}, {6, 3, 11}, {7, 4, 12}, {8, 6, 13}, {9, 8, 12}, {10, 10, 11}};
		checkOutline(turnedMatrix(0.8660254, 0.5, -0.5, 0.8660254, 5.125, 3.25), 9, 4, rows, ARRAYSIZE(rows));
	}

	void test_a_skewed_rectangle_covers_the_rows_that_the_outline_of_its_corners_makes() {
		static const CoveredRow rows[] = {{3, 3, 11}, {4, 4, 12}, {5, 4, 12}, {6, 4, 12}, {7, 5, 13}, {8, 5, 13}};
		checkOutline(turnedMatrix(1, 0, 0.3, 1, 3.125, 3.0), 8, 6, rows, ARRAYSIZE(rows));
	}

	void test_an_indexed_display_starts_with_the_default_colour_table_of_its_depth() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		static const uint depths[4] = {1, 2, 4, 8};

		for (uint i = 0; i < 4; i++) {
			QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(depths[i]);
			QuickTimeModern::Compositor compositor(model, version);
			const byte *table = QuickTimeModern::defaultIndexedPalette(depths[i]);
			TS_ASSERT_EQUALS(memcmp(compositor.palette(), table, (1u << depths[i]) * 3), 0);

			// white first and black last, where the display model of the older engines has black
			// first at 2 bits
			TS_ASSERT_EQUALS(compositor.palette()[0], 255);
			TS_ASSERT_EQUALS(compositor.palette()[((1u << depths[i]) - 1) * 3], 0);
		}
	}

	void test_a_display_with_a_palette_of_its_own_keeps_it() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(2);
		model.paletteMode = QuickTime::DisplayModel::kPaletteCustom;
		model.palette[0] = 1;
		model.palette[1] = 2;
		model.palette[2] = 3;
		QuickTimeModern::Compositor compositor(model, version);
		TS_ASSERT_EQUALS(compositor.palette()[0], 1);
		TS_ASSERT_EQUALS(compositor.palette()[2], 3);
	}

	void test_a_picture_on_the_four_grey_display_uses_the_colour_table_with_white_first() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTime::DisplayModel model = QuickTime::DisplayModel::forDepth(2);
		QuickTimeModern::Compositor compositor(model, version);
		compositor.setBackground(0);
		compositor.setBox(Common::Rect(0, 0, 2, 1));
		QuickTimeModern::Layer *layer = compositor.newLayer(Common::Rect(2, 1), Graphics::PixelFormat::createFormatRGB24());
		byte *pixels = (byte *)layer->surface().getBasePtr(0, 0);
		pixels[0] = pixels[1] = pixels[2] = 255;
		pixels[3] = pixels[4] = pixels[5] = 0;
		compositor.draw(*layer, Common::Rect(2, 1), translation(0, 0), nullptr, nullptr, QuickTimeModern::GraphicsMode());

		// white is the first entry of the table and black the last
		TS_ASSERT_EQUALS(*(const byte *)compositor.surface().getBasePtr(0, 0), 0);
		TS_ASSERT_EQUALS(*(const byte *)compositor.surface().getBasePtr(1, 0), 3);
	}

	void test_a_released_layer_is_gone() {
		Fixture f;
		f.compositor.setBox(Common::Rect(0, 0, 2, 2));
		f.compositor.setCompositeNeeded(true);
		QuickTimeModern::Layer *composite = f.compositor.composite();
		f.compositor.releaseLayer(composite);
		TS_ASSERT(f.compositor.composite() == nullptr);
	}

	void test_the_blend_mode_weights_the_source_by_the_opcolor() {
		Fixture f(QuickTime::kVersion3_0);
		f.compositor.setBox(Common::Rect(0, 0, 1, 1));
		QuickTimeModern::Layer *layer = f.compositor.newLayer(Common::Rect(1, 1), f.compositor.display().frameFormat());
		*(uint32 *)layer->surface().getBasePtr(0, 0) = kBlack | 0x400000u | 0x008000u | 0x0000C0u;

		QuickTimeModern::GraphicsMode mode;
		mode.mode = QuickTimeModern::kModeBlend;
		mode.opColor[0] = 0x4000;
		mode.opColor[1] = 0x4000;
		mode.opColor[2] = 0x4000;
		f.compositor.draw(*layer, Common::Rect(1, 1), translation(0, 0), nullptr, nullptr, mode);

		// a quarter of the source over three quarters of white
		uint32 result = pixel(f.compositor.surface(), 0, 0);
		TS_ASSERT_EQUALS((result >> 16) & 0xFF, (0x40u * 0x4000 + 255u * 0xC000) >> 16);
		TS_ASSERT_EQUALS((result >> 8) & 0xFF, (0x80u * 0x4000 + 255u * 0xC000) >> 16);
		TS_ASSERT_EQUALS(result & 0xFF, (0xC0u * 0x4000 + 255u * 0xC000) >> 16);
	}
};
