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

#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/sprite_world.h"

// The map of the cells that a sprite world draws again, and the world that draws sprites into its
// picture. The expected numbers of the map are worked out by hand from the rule of the cells (at
// most 32 by 32 of them, a side of 16 pixels or a power of two times it); the drawing is looked at
// in the pixels of the picture, through the codec of raw pictures.

class QuickTimeModernSpriteWorldTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SpriteDirtyMap Map;
	typedef QuickTimeModern::SpriteWorld World;
	typedef QuickTimeModern::Sprite Sprite;
	typedef QuickTimeModern::SpriteImage SpriteImage;
	typedef QuickTimeModern::SpriteImagePtr ImagePtr;

	// A picture of one colour as the image of a sprite, 'raw ' data of 32 bits
	static ImagePtr makeImage(int width, int height, byte red, byte green, byte blue, byte alpha = 255) {
		ImagePtr image(new SpriteImage());
		image->description.kind = QuickTime::kMediaVideo;
		image->description.format = MKTAG('r', 'a', 'w', ' ');
		image->description.dataRefIndex = 1;
		image->description.video.width = (uint16)width;
		image->description.video.height = (uint16)height;
		image->description.video.depth = 32;
		image->description.video.clutId = -1;
		for (int i = 0; i < width * height; i++) {
			image->data.push_back(alpha);
			image->data.push_back(red);
			image->data.push_back(green);
			image->data.push_back(blue);
		}

		image->ready = true;
		return image;
	}

	static QuickTime::Matrix identity() {
		QuickTime::Matrix matrix;
		QuickTime::matrixIdentity(matrix);
		return matrix;
	}

	static uint32 pixelOf(World &world, int x, int y) {
		const Graphics::ManagedSurface &surface = world.picture()->surface();
		byte red, green, blue;
		surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
		return ((uint32)red << 16) | ((uint32)green << 8) | blue;
	}

	static QuickTimeModern::GraphicsMode copyMode() {
		QuickTimeModern::GraphicsMode mode;
		mode.mode = QuickTimeModern::kModeDitherCopy;
		return mode;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_cells_are_sixteen_pixels_for_a_small_picture() {
		Map map;
		map.setup(160, 120);
		TS_ASSERT_EQUALS(map.cellSize(), 16);
		TS_ASSERT_EQUALS(map.cellShift(), 4);

		// 32 cells of 16 are 512 pixels: a picture that is 512 wide still has cells of 16
		map.setup(512, 100);
		TS_ASSERT_EQUALS(map.cellSize(), 16);

		map.setup(513, 100);
		TS_ASSERT_EQUALS(map.cellSize(), 32);
		TS_ASSERT_EQUALS(map.cellShift(), 5);

		// the longer side decides
		map.setup(100, 1024);
		TS_ASSERT_EQUALS(map.cellSize(), 32);
		map.setup(640, 480);
		TS_ASSERT_EQUALS(map.cellSize(), 32);
		map.setup(2000, 10);
		TS_ASSERT_EQUALS(map.cellSize(), 64);
	}

	void test_a_rectangle_covers_the_cells_that_it_touches() {
		Map map;
		map.setup(160, 120);

		// the whole picture: 10 columns and 8 rows, the first of them the highest bit
		Map::Mask all = map.maskForRect(Common::Rect(0, 0, 160, 120));
		TS_ASSERT_EQUALS(all.columns, 0xFFC00000u);
		TS_ASSERT_EQUALS(all.rows, 0xFF000000u);

		// 20 to 39 is the cells 1 and 2 of the 16 pixels
		Map::Mask part = map.maskForRect(Common::Rect(20, 20, 40, 40));
		TS_ASSERT_EQUALS(part.columns, 0x60000000u);
		TS_ASSERT_EQUALS(part.rows, 0x60000000u);

		// a rectangle that ends on the edge of a cell does not take the next one
		Map::Mask edge = map.maskForRect(Common::Rect(0, 0, 16, 16));
		TS_ASSERT_EQUALS(edge.columns, 0x80000000u);
		TS_ASSERT_EQUALS(edge.rows, 0x80000000u);

		// what is past the picture is not counted
		Map::Mask past = map.maskForRect(Common::Rect(150, 110, 400, 400));
		TS_ASSERT_EQUALS(past.columns, 0x00400000u);
		TS_ASSERT_EQUALS(past.rows, 0x03000000u);
	}

	void test_an_image_that_is_moved_covers_the_cells_of_its_corner_and_its_far_edge() {
		Map map;
		map.setup(160, 120);

		// 32 wide at 20: the pixels 20 to 51, the cells 1 to 3
		Map::Mask moved = map.maskForImage(32, 32, QuickTimeModernSpriteTest::translation(20, 20));
		TS_ASSERT_EQUALS(moved.columns, 0x70000000u);
		TS_ASSERT_EQUALS(moved.rows, 0x70000000u);

		// the far edge is taken as the cell that it falls in: an image that ends on the edge of a
		// cell has that one too
		Map::Mask exact = map.maskForImage(16, 16, QuickTimeModernSpriteTest::translation(16, 16));
		TS_ASSERT_EQUALS(exact.columns, 0x60000000u);
		TS_ASSERT_EQUALS(exact.rows, 0x60000000u);

		// a scaled image has the cells of its bounds
		Map::Mask scaled = map.maskForImage(20, 20, QuickTimeModernSpriteTest::scaling(2, 1));
		TS_ASSERT_EQUALS(scaled.columns, 0xE0000000u);
		TS_ASSERT_EQUALS(scaled.rows, 0xE0000000u);
	}

	void test_cells_are_marked_only_inside_the_picture_and_listed_by_runs() {
		Map map;
		map.setup(100, 100);

		Map::Mask outside = map.maskForRect(Common::Rect(0, 0, 100, 100));
		Map::Mask toTheRight;
		toTheRight.columns = 0x01FF0000u;   // cells that the picture does not have
		toTheRight.rows = outside.rows;
		map.merge(toTheRight);
		Common::Array<Common::Rect> rects;
		map.rectangles(rects);
		TS_ASSERT(rects.empty());

		// the cells of the edge are cut to the picture
		map.merge(map.maskForRect(Common::Rect(90, 90, 100, 100)));
		map.merge(map.maskForRect(Common::Rect(0, 16, 40, 20)));
		map.rectangles(rects);
		TS_ASSERT_EQUALS(rects.size(), 3u);
		TS_ASSERT_EQUALS(rects[0], Common::Rect(0, 16, 48, 32));
		TS_ASSERT_EQUALS(rects[1], Common::Rect(80, 80, 100, 96));
		TS_ASSERT_EQUALS(rects[2], Common::Rect(80, 96, 100, 100));

		map.clear();
		rects.clear();
		map.rectangles(rects);
		TS_ASSERT(rects.empty());
	}

	void test_a_mask_meets_the_cells_that_are_marked() {
		Map map;
		map.setup(160, 120);
		map.merge(map.maskForRect(Common::Rect(100, 50, 120, 60)));

		TS_ASSERT(map.intersects(map.maskForRect(Common::Rect(90, 40, 110, 70))));
		TS_ASSERT(!map.intersects(map.maskForRect(Common::Rect(0, 0, 40, 40))));

		// the cells are taken by their row and their column together: a mask of the cells (6, 3)
		// and (0, 0) also names (0, 3), which is not marked
		Map::Mask cross;
		cross.columns = 0x80000000u | (0x80000000u >> 6);
		cross.rows = 0x80000000u | (0x80000000u >> 3);
		TS_ASSERT(map.intersects(cross));
	}

	void test_a_sprite_is_drawn_over_the_colour_of_the_background() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 blueish[3] = {0, 0, 0xFF00};
		World world(host.compositor(), host.icm(), 160, 120, blueish, false);

		world.newSprite(makeImage(20, 10, 200, 100, 50), QuickTimeModernSpriteTest::translation(30, 40), true, 0, copyMode());
		TS_ASSERT(world.isDirty());
		TS_ASSERT(world.render());

		TS_ASSERT_EQUALS(pixelOf(world, 0, 0), 0x0000FFu);
		TS_ASSERT_EQUALS(pixelOf(world, 29, 40), 0x0000FFu);
		TS_ASSERT_EQUALS(pixelOf(world, 30, 40), 0xC86432u);
		TS_ASSERT_EQUALS(pixelOf(world, 49, 49), 0xC86432u);
		TS_ASSERT_EQUALS(pixelOf(world, 50, 49), 0x0000FFu);
		TS_ASSERT_EQUALS(pixelOf(world, 49, 50), 0x0000FFu);
	}

	void test_the_sprites_of_the_higher_layer_number_are_behind() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		// made in this order: the red one in layer 1, the green one in layer 0 and the blue one in
		// layer 1 again
		world.newSprite(makeImage(30, 30, 255, 0, 0), QuickTimeModernSpriteTest::translation(10, 10), true, 1, copyMode());
		world.newSprite(makeImage(30, 30, 0, 255, 0), QuickTimeModernSpriteTest::translation(20, 20), true, 0, copyMode());
		world.newSprite(makeImage(30, 30, 0, 0, 255), QuickTimeModernSpriteTest::translation(30, 30), true, 1, copyMode());
		world.render();

		// layer 0 is in front of both of layer 1, and of two sprites of a layer the later one is in
		// front
		TS_ASSERT_EQUALS(pixelOf(world, 15, 15), 0xFF0000u);
		TS_ASSERT_EQUALS(pixelOf(world, 25, 25), 0x00FF00u);
		TS_ASSERT_EQUALS(pixelOf(world, 35, 35), 0x00FF00u);
		TS_ASSERT_EQUALS(pixelOf(world, 55, 55), 0x0000FFu);
		TS_ASSERT_EQUALS(pixelOf(world, 45, 55), 0x0000FFu);
		TS_ASSERT_EQUALS(pixelOf(world, 45, 25), 0x00FF00u);
	}

	void test_a_sprite_that_is_hidden_or_moved_gives_back_the_background() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 gray[3] = {0x8000, 0x8000, 0x8000};
		World world(host.compositor(), host.icm(), 160, 120, gray, false);

		Sprite *sprite = world.newSprite(makeImage(20, 20, 255, 255, 255), QuickTimeModernSpriteTest::translation(10, 10), true, 0, copyMode());
		world.render();
		TS_ASSERT_EQUALS(pixelOf(world, 15, 15), 0xFFFFFFu);

		world.setMatrix(sprite, QuickTimeModernSpriteTest::translation(100, 80));
		world.render();
		TS_ASSERT_EQUALS(pixelOf(world, 15, 15), 0x808080u);
		TS_ASSERT_EQUALS(pixelOf(world, 105, 85), 0xFFFFFFu);

		world.setVisible(sprite, false);
		world.render();
		TS_ASSERT_EQUALS(pixelOf(world, 105, 85), 0x808080u);

		world.setVisible(sprite, true);
		world.render();
		TS_ASSERT_EQUALS(pixelOf(world, 105, 85), 0xFFFFFFu);
	}

	void test_only_the_cells_that_changed_are_put_into_the_movie() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		Sprite *sprite = world.newSprite(makeImage(16, 16, 255, 0, 0), QuickTimeModernSpriteTest::translation(0, 0), true, 0, copyMode());
		world.render();
		world.compose(identity(), nullptr, copyMode(), nullptr);
		TS_ASSERT(!world.isDirty());

		// the movie is written over by someone else; a cell that nothing touches keeps what is
		// written
		QuickTimeModern::Compositor &compositor = host.compositor();
		compositor.surface().fillRect(Common::Rect(0, 0, 160, 120), compositor.surface().format.RGBToColor(1, 2, 3));

		world.setMatrix(sprite, QuickTimeModernSpriteTest::translation(64, 64));
		TS_ASSERT(world.render());
		world.compose(identity(), nullptr, copyMode(), nullptr);

		byte red, green, blue;
		const Graphics::ManagedSurface &surface = compositor.surface();
		surface.format.colorToRGB(surface.getPixel(150, 10), red, green, blue);
		TS_ASSERT_EQUALS((int)red * 65536 + green * 256 + blue, 1 * 65536 + 2 * 256 + 3);

		// the cells of the old place and of the new one were put in again
		surface.format.colorToRGB(surface.getPixel(8, 8), red, green, blue);
		TS_ASSERT_EQUALS((int)red + green + blue, 0);
		surface.format.colorToRGB(surface.getPixel(70, 70), red, green, blue);
		TS_ASSERT_EQUALS((int)red, 255);
	}

	void test_a_sprite_whose_picture_changes_by_itself_is_drawn_again_by_the_next_idle() {
		for (int release = 0; release < 2; release++) {
			QuickTimeModernSpriteTest::SpriteHost host(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0);
			const uint16 black[3] = {0, 0, 0};
			World world(host.compositor(), host.icm(), 160, 120, black, false);

			// a codec that makes a picture of its own and says that it changes at every idle
			ImagePtr flames(new SpriteImage());
			flames->description.kind = QuickTime::kMediaVideo;
			flames->description.format = MKTAG('f', 'i', 'r', 'e');
			flames->description.dataRefIndex = 1;
			flames->description.video.width = 40;
			flames->description.video.height = 30;
			flames->description.video.depth = 32;
			flames->description.video.clutId = -1;
			flames->ready = true;
			Sprite *fire = world.newSprite(flames, QuickTimeModernSpriteTest::translation(10, 10), true, 0, copyMode());
			TS_ASSERT(fire->canDraw());

			for (int idle = 0; idle < 3; idle++) {
				TS_ASSERT(world.render());
				world.compose(identity(), nullptr, copyMode(), nullptr);
				TS_ASSERT(world.isDirty());
			}

			// without the sprite nothing changes by itself
			world.disposeSprite(fire);
			world.render();
			world.compose(identity(), nullptr, copyMode(), nullptr);
			TS_ASSERT(!world.isDirty());
		}
	}

	void test_a_sprite_that_touches_a_changed_cell_is_drawn_whole() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		// a sprite of 40 by 40 that blends white over the background, behind a small one that moves
		// in the first cell
		QuickTimeModern::GraphicsMode blend;
		blend.mode = QuickTimeModern::kModeBlend;
		blend.opColor[0] = blend.opColor[1] = blend.opColor[2] = 0x8000;
		world.newSprite(makeImage(40, 40, 255, 255, 255), QuickTimeModernSpriteTest::translation(0, 0), true, 5, blend);
		Sprite *small = world.newSprite(makeImage(4, 4, 255, 0, 0), QuickTimeModernSpriteTest::translation(2, 2), true, 0, copyMode());
		world.render();
		world.compose(identity(), nullptr, copyMode(), nullptr);

		const uint32 beforeInOtherCell = pixelOf(world, 20, 20) & 0xFF;
		const uint32 beforeInFirstCell = pixelOf(world, 10, 10) & 0xFF;
		TS_ASSERT(beforeInOtherCell > 0 && beforeInOtherCell < 255);
		TS_ASSERT_EQUALS(beforeInOtherCell, beforeInFirstCell);

		// the small sprite moves inside the first cell: only that cell is restored, and the sprite
		// that blends is drawn again over all its cells
		world.setMatrix(small, QuickTimeModernSpriteTest::translation(6, 6));
		world.render();

		TS_ASSERT_EQUALS(pixelOf(world, 10, 10) & 0xFF, beforeInFirstCell);
		TS_ASSERT(pixelOf(world, 20, 20) % 256 > beforeInOtherCell);
	}

	void test_the_sprite_in_front_answers_a_hit_test() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		Sprite *back = world.newSprite(makeImage(40, 40, 255, 0, 0), QuickTimeModernSpriteTest::translation(10, 10), true, 3, copyMode());
		Sprite *front = world.newSprite(makeImage(40, 40, 0, 255, 0), QuickTimeModernSpriteTest::translation(30, 30), true, 1, copyMode());
		Sprite *hidden = world.newSprite(makeImage(40, 40, 0, 0, 255), QuickTimeModernSpriteTest::translation(90, 10), false, 0, copyMode());

		TS_ASSERT_EQUALS(world.hitTest(15 << 16, 15 << 16, 1), back);
		TS_ASSERT_EQUALS(world.hitTest(35 << 16, 35 << 16, 1), front);
		TS_ASSERT_EQUALS(world.hitTest(75 << 16, 75 << 16, 1), (Sprite *)nullptr);

		// a sprite that is not shown is hit only when the test asks for them
		TS_ASSERT_EQUALS(world.hitTest(95 << 16, 15 << 16, 1), (Sprite *)nullptr);
		TS_ASSERT_EQUALS(world.hitTest(95 << 16, 15 << 16, 1 | 4), hidden);

		// the edges: the first pixel is in, the one after the last is out
		TS_ASSERT_EQUALS(world.hitTest(10 << 16, 10 << 16, 1), back);
		TS_ASSERT_EQUALS(world.hitTest(9 << 16, 10 << 16, 1), (Sprite *)nullptr);
	}

	// An image of 32 by 32 whose hit test finds every pixel but the one at 10, 10 and the ones of
	// the last column
	static ImagePtr makeImageWithHoles(int depth) {
		ImagePtr image = makeImage(32, 32, 255, 255, 255);
		image->description.video.depth = (uint16)depth;
		image->shape.bounds = Common::Rect(32, 32);
		image->shape.alpha.resize(32 * 32);
		for (uint i = 0; i < image->shape.alpha.size(); i++)
			image->shape.alpha[i] = 255;

		image->shape.alpha[10 * 32 + 10] = 0;
		for (int y = 0; y < 32; y++)
			image->shape.alpha[(uint)(y * 32 + 31)] = 0;

		return image;
	}

	void test_a_hit_test_of_the_image_leaves_out_the_pixels_that_the_codec_does_not_find() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		// the image is moved to 20, 40, so the pixel at 10, 10 is at 30, 50
		world.newSprite(makeImageWithHoles(16), QuickTimeModernSpriteTest::translation(20, 40), true, 0, copyMode());
		TS_ASSERT(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitBounds) != nullptr);
		TS_ASSERT(world.hitTest(31 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage) != nullptr);
		TS_ASSERT(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage) == nullptr);
		TS_ASSERT(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage | QuickTimeModern::kSpriteHitBounds) == nullptr);
		TS_ASSERT(world.hitTest((20 + 31) << 16, 60 << 16, QuickTimeModern::kSpriteHitImage) == nullptr);

		// outside of the bounds there is nothing to ask the codec
		TS_ASSERT(world.hitTest(19 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage) == nullptr);
	}

	void test_the_pixels_of_a_picture_of_24_and_32_bits_are_told_by_the_releases_that_can() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);
		Sprite *sprite = world.newSprite(makeImageWithHoles(32), QuickTimeModernSpriteTest::translation(20, 40), true, 0, copyMode());

		world.setHitRules(false, true);
		TS_ASSERT_EQUALS(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage), (Sprite *)nullptr);

		// the codec of the first release has no test for them, and a point that it cannot test
		// counts
		world.setHitRules(false, false);
		TS_ASSERT_EQUALS(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage), sprite);

		// the pictures of 8 and 16 bits it can
		world.setImage(sprite, makeImageWithHoles(8));
		TS_ASSERT_EQUALS(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitImage), (Sprite *)nullptr);
	}

	void test_a_sprite_that_no_codec_draws_is_found_by_its_bounds_before_4_1_2() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, false);

		ImagePtr image = makeImage(32, 32, 255, 255, 255);
		image->description.format = MKTAG('n', 'o', 'n', 'e');
		Sprite *sprite = world.newSprite(image, QuickTimeModernSpriteTest::translation(20, 40), true, 0, copyMode());
		TS_ASSERT(!sprite->canDraw());

		world.setHitRules(false, true);
		TS_ASSERT_EQUALS(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitBounds), sprite);

		world.setHitRules(true, true);
		TS_ASSERT_EQUALS(world.hitTest(30 << 16, 50 << 16, QuickTimeModern::kSpriteHitBounds), (Sprite *)nullptr);
	}

	void test_sprites_of_the_background_layer_are_drawn_behind_the_others() {
		QuickTimeModernSpriteTest::SpriteHost host;
		const uint16 black[3] = {0, 0, 0};
		World world(host.compositor(), host.icm(), 160, 120, black, true);

		world.newSprite(makeImage(160, 120, 10, 20, 30), QuickTimeModernSpriteTest::translation(0, 0), true, QuickTimeModern::kBackgroundSpriteLayer,
			copyMode());
		world.newSprite(makeImage(20, 20, 200, 0, 0), QuickTimeModernSpriteTest::translation(50, 50), true, 0, copyMode());
		world.render();

		TS_ASSERT_EQUALS(pixelOf(world, 5, 5), 0x0A141Eu);
		TS_ASSERT_EQUALS(pixelOf(world, 60, 60), 0xC80000u);
		TS_ASSERT_EQUALS(pixelOf(world, 100, 100), 0x0A141Eu);
	}
};
