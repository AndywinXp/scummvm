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
#include "video/quicktime/modern/errors.h"

// The sprite handler over a track whose samples a test builds: the key sample, the samples that
// change it, what the properties of a sprite do and what a host or a source track can change. The
// picture is looked at in the movie, through the codec of raw pictures.

class QuickTimeModernSpriteHandlerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSpriteTest::Bytes Bytes;
	typedef QuickTimeModernSpriteTest::SpriteSpec Sprite;
	typedef QuickTimeModernSpriteTest::ImageSpec Image;
	typedef QuickTimeModernSpriteTest::HandlerRig Rig;
	typedef Common::Array<Bytes> Samples;
	typedef Common::Array<Sprite> Sprites;
	typedef Common::Array<Image> Images;

	enum { kRed = 0xFF0000, kGreen = 0x00FF00, kBlue = 0x0000FF, kBlack = 0x000000 };

	static Images twoImages() {
		Images images;
		images.push_back(Image(20, 20, 255, 0, 0));
		images.push_back(Image(10, 10, 0, 255, 0));
		images.push_back(Image(8, 8, 0, 0, 255));
		return images;
	}

	static Common::Array<uint32> firstIsKey() {
		Common::Array<uint32> keys;
		keys.push_back(0);
		return keys;
	}

	static Sprites oneSprite(Sprite sprite) {
		Sprites sprites;
		sprites.push_back(sprite);
		return sprites;
	}

	// The key sample of the tests: a red sprite of 20 by 20 at 10, 10 in layer 1 and a green one of
	// 10 by 10 at 15, 15 in front of it
	static Samples keyWithTwoSprites() {
		Sprites sprites;
		sprites.push_back(Sprite(1).showing(1).at(10, 10).inLayer(1).show(true));
		sprites.push_back(Sprite(2).showing(2).at(15, 15).inLayer(0).show(true));

		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), sprites));
		return samples;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_sprites_of_the_key_sample_are_drawn_in_the_movie() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		TS_ASSERT_EQUALS(rig.task(0), QuickTime::kNoErr);

		TS_ASSERT(rig.result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->displayedSample(), 0);
		TS_ASSERT_EQUALS(rig.handler->imageCount(), 3u);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);
		TS_ASSERT_EQUALS(rig.handler->spriteIdAt(1), 2);

		TS_ASSERT_EQUALS(rig.pixel(5, 5), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(29, 29), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(30, 30), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);
		TS_ASSERT_EQUALS(rig.pixel(24, 24), (uint32)kGreen);
		TS_ASSERT_EQUALS(rig.pixel(25, 25), (uint32)kRed);
	}

	void test_a_second_task_at_the_same_time_draws_nothing() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.task(0);
		TS_ASSERT(rig.result & QuickTimeModern::kResultDrew);

		rig.task(0);
		TS_ASSERT(!(rig.result & QuickTimeModern::kResultDrew));
		rig.task(5);
		TS_ASSERT(!(rig.result & QuickTimeModern::kResultDrew));
	}

	void test_the_registration_point_of_an_image_is_the_place_that_the_matrix_names() {
		Images images;
		images.push_back(Image(20, 20, 255, 0, 0).registeredAt(5, 5));

		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(images, oneSprite(Sprite(1).showing(1).at(40, 40).inLayer(0).show(true))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);

		TS_ASSERT_EQUALS(rig.pixel(34, 34), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(35, 35), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(54, 54), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(55, 55), (uint32)kBlack);
	}

	void test_a_sprite_that_the_key_sample_does_not_show_is_not_drawn() {
		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(1).at(10, 10))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);

		bool visible = true;
		TS_ASSERT_EQUALS(rig.handler->spriteVisible(1, visible), QuickTime::kNoErr);
		TS_ASSERT(!visible);
		TS_ASSERT_EQUALS(rig.pixel(15, 15), (uint32)kBlack);
	}

	void test_a_sample_that_changes_the_key_sample_changes_the_sprites_that_it_names() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(2).show(false))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(Sprites()));

		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kRed);

		rig.task(10);
		TS_ASSERT_EQUALS(rig.handler->displayedSample(), 1);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);

		// the sample after it changes the key sample again: the first sprite is back and the second
		// one is hidden
		rig.task(20);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kRed);

		// a sample that names nothing is the key sample
		rig.task(30);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);
	}

	void test_in_a_track_whose_samples_add_up_each_one_changes_what_the_one_before_left() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(2).at(100, 70))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(Sprites()));

		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasFormat = true;
		track.format = QuickTimeModern::kKeyFrameAndAllOverrides;
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey(), &track);

		// a jump to the third sample applies the ones in between
		rig.task(20);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(102, 72), (uint32)kGreen);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);

		// and one that changes nothing leaves them
		rig.task(30);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(102, 72), (uint32)kGreen);
	}

	void test_a_jump_across_a_key_sample_in_a_track_whose_samples_add_up_depends_on_the_release() {
		// two key samples: the first moves the sprite in the sample after it, the second one puts
		// it elsewhere
		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(1).at(10, 10).inLayer(1).show(true))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(1).at(100, 70).inLayer(1).show(true))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(Sprites()));

		Common::Array<uint32> keys;
		keys.push_back(0);
		keys.push_back(2);
		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasFormat = true;
		track.format = QuickTimeModern::kKeyFrameAndAllOverrides;

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			// the first time is the last sample: the samples from the start are applied to the
			// sprites of its key sample
			Rig rig(versions[i], samples, keys, &track);
			rig.task(30);

			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(rig.handler->spriteMatrix(1, matrix), QuickTime::kNoErr);

			// the key sample is among them: it puts the sprite where it says, except in 5.02, which
			// leaves it where the sample before it moved it
			TS_ASSERT_EQUALS(matrix.m[2][0] >> 16, versions[i] == QuickTime::kVersion5_02 ? 60 : 100);
		}
	}

	void test_a_seek_back_in_a_track_whose_samples_add_up_gives_the_key_sample_back() {
		Sprites sprites;
		sprites.push_back(Sprite(1).showing(1).at(10, 10).inLayer(1).show(true));
		sprites.push_back(Sprite(2).showing(2).at(15, 15).show(true));
		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), sprites));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(2).inLayer(7).at(100, 70))));

		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasFormat = true;
		track.format = QuickTimeModern::kKeyFrameAndAllOverrides;

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < 3; i++) {
			Rig rig(versions[i], samples, firstIsKey(), &track);
			rig.task(20);
			int16 layer = -1;
			TS_ASSERT_EQUALS(rig.handler->spriteLayer(2, layer), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(layer, 7);

			// back to the second sample: what the third one set is gone, the layer that the key
			// sample does not name being the default
			rig.task(10);
			TS_ASSERT_EQUALS(rig.handler->spriteLayer(2, layer), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(layer, 0);
			QuickTime::Matrix matrix;
			TS_ASSERT_EQUALS(rig.handler->spriteMatrix(2, matrix), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(matrix.m[2][0] >> 16, 15);
			TS_ASSERT_EQUALS(rig.handler->spriteMatrix(1, matrix), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(matrix.m[2][0] >> 16, 60);
		}
	}

	void test_what_a_host_sets_stays_until_the_next_key_sample() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(70, 20))));
		samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(1).at(100, 90).inLayer(0).show(true))));

		Common::Array<uint32> keys;
		keys.push_back(0);
		keys.push_back(3);
		Rig rig(QuickTime::kVersion3_0, samples, keys);
		rig.task(0);

		TS_ASSERT_EQUALS(rig.handler->setSpriteMatrix(1, QuickTimeModernSpriteTest::translation(30, 60)), QuickTime::kNoErr);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kRed);

		// the samples after it name the sprite, and the host has the last word
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kRed);
		rig.task(20);
		TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kRed);

		// a key sample makes new sprites
		rig.task(30);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 1u);
		TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(102, 92), (uint32)kRed);
	}

	void test_a_track_that_is_switched_off_lets_the_sprites_go_until_the_next_task() {
		for (int release = 0; release < 3; release++) {
			const QuickTime::Version version = release == 0 ? QuickTime::kVersion3_0 : (release == 1 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02);
			Rig rig(version, keyWithTwoSprites(), firstIsKey());
			rig.task(0);
			TS_ASSERT_EQUALS(rig.handler->setSpriteMatrix(1, QuickTimeModernSpriteTest::translation(30, 60)), QuickTime::kNoErr);
			rig.task(0);
			TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kRed);

			// the sprites are not there when something asks for them before the handler is tasked again
			rig.handler->trackReferencesChanged();
			TS_ASSERT_EQUALS(rig.handler->spriteCount(), 0u);
			int16 value = 0;
			TS_ASSERT_EQUALS(rig.handler->spriteImageIndex(1, value), (int32)QuickTimeModern::kInvalidSpriteId);
			TS_ASSERT_EQUALS(rig.handler->setSpriteImageIndex(1, 2), (int32)QuickTimeModern::kInvalidSpriteId);

			// the next task makes them again from the key sample, with what the host set
			rig.task(0);
			TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);
			TS_ASSERT_EQUALS(rig.handler->spriteImageIndex(1, value), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(value, 1);
			TS_ASSERT_EQUALS(rig.pixel(32, 62), (uint32)kRed);
			TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);
			TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);
		}
	}

	void test_the_properties_of_a_sprite_are_read_and_a_sprite_that_is_not_there_is_an_error() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.task(0);

		QuickTime::Matrix matrix;
		TS_ASSERT_EQUALS(rig.handler->spriteMatrix(2, matrix), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(matrix.m[2][0], 15 << 16);
		int16 value = 0;
		TS_ASSERT_EQUALS(rig.handler->spriteImageIndex(2, value), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(value, 2);
		TS_ASSERT_EQUALS(rig.handler->spriteLayer(1, value), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(value, 1);

		QuickTimeModern::GraphicsMode mode;
		TS_ASSERT_EQUALS(rig.handler->spriteGraphicsMode(1, mode), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(mode.mode, (uint16)QuickTimeModern::kModeDitherCopy);

		TS_ASSERT_EQUALS(rig.handler->spriteLayer(9, value), (int32)QuickTimeModern::kInvalidSpriteId);
		TS_ASSERT_EQUALS(rig.handler->setSpriteVisible(9, true), (int32)QuickTimeModern::kInvalidSpriteId);
		TS_ASSERT_EQUALS(rig.handler->spriteIndexOf(2), 1);
		TS_ASSERT_EQUALS(rig.handler->spriteIndexOf(9), -1);
	}

	void test_another_image_can_be_shown_and_an_image_that_does_not_exist_is_refused() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.task(0);

		TS_ASSERT_EQUALS(rig.handler->setSpriteImageIndex(1, 3), QuickTime::kNoErr);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlue);
		TS_ASSERT_EQUALS(rig.pixel(12, 17), (uint32)kBlue);
		TS_ASSERT_EQUALS(rig.pixel(12, 18), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(18, 12), (uint32)kBlack);

		TS_ASSERT_EQUALS(rig.handler->setSpriteImageIndex(1, 4), (int32)QuickTimeModern::kParamErr);
		int16 value = 0;
		TS_ASSERT_EQUALS(rig.handler->spriteImageIndex(1, value), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(value, 3);
	}

	void test_image_zero_shows_nothing_from_4_1_2_and_is_an_error_before() {
		for (int release = 0; release < 2; release++) {
			Rig rig(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
			rig.task(0);

			const QuickTime::ComponentResult error = rig.handler->setSpriteImageIndex(1, 0);
			if (release) {
				TS_ASSERT_EQUALS(error, QuickTime::kNoErr);
				rig.task(0);
				TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);
				TS_ASSERT_EQUALS(rig.pixel(28, 28), (uint32)kBlack);
				TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);
			} else {
				TS_ASSERT_EQUALS(error, (int32)QuickTimeModern::kParamErr);
			}
		}
	}

	void test_an_image_with_a_colour_table_of_its_own_is_drawn_from_4_1_2() {
		Images images;
		images.push_back(Image(16, 16, 200, 100, 50).withColorTable());
		Samples samples;
		samples.push_back(QuickTimeModernSpriteTest::keySample(images, oneSprite(Sprite(1).showing(1).at(10, 10).inLayer(0).show(true))));

		// the table is read as the file has it from 4.1.2 on; before, the numbers of it come out
		// wrong and no picture is made of the image
		Rig later(QuickTime::kVersion4_12, samples, firstIsKey());
		later.task(0);
		TS_ASSERT_EQUALS(later.pixel(12, 12), (uint32)0xC86432);
		TS_ASSERT_EQUALS(later.pixel(30, 30), (uint32)kBlack);

		Rig first(QuickTime::kVersion3_0, samples, firstIsKey());
		first.task(0);
		TS_ASSERT_EQUALS(first.pixel(12, 12), (uint32)kBlack);
		TS_ASSERT_EQUALS(first.handler->imageCount(), 1u);
	}

	void test_a_sample_that_names_an_image_that_is_not_there_is_an_error() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).showing(9))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);
		TS_ASSERT_EQUALS(rig.task(10), (int32)QuickTimeModern::kParamErr);
	}

	void test_the_layer_of_a_sprite_can_change_in_a_sample() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).inLayer(-1))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kGreen);

		// the red sprite is in front now
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kRed);
	}

	// The id of the sprite that is at a point of the movie, 0 for none, and -1 when the test cannot
	// be made
	static int32 spriteAt(Rig &rig, int x, int y, uint32 flags) {
		int32 id = -1;
		if (rig.handler->hitTestSprites(x, y, flags, id) != QuickTime::kNoErr)
			return -1;

		return id;
	}

	void test_the_hit_test_names_the_sprite_in_front() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.task(0);

		TS_ASSERT_EQUALS(spriteAt(rig, 12, 12, QuickTimeModern::kSpriteHitBounds), 1);
		TS_ASSERT_EQUALS(spriteAt(rig, 16, 16, QuickTimeModern::kSpriteHitBounds), 2);
		TS_ASSERT_EQUALS(spriteAt(rig, 60, 60, QuickTimeModern::kSpriteHitBounds), 0);

		bool hit = false;
		TS_ASSERT_EQUALS(rig.handler->hitTestSprite(1, 16, 16, QuickTimeModern::kSpriteHitBounds, hit), QuickTime::kNoErr);
		TS_ASSERT(hit);
		TS_ASSERT_EQUALS(rig.handler->hitTestSprite(2, 12, 12, QuickTimeModern::kSpriteHitBounds, hit), QuickTime::kNoErr);
		TS_ASSERT(!hit);
		TS_ASSERT_EQUALS(rig.handler->hitTestSprite(7, 12, 12, QuickTimeModern::kSpriteHitBounds, hit), (int32)QuickTimeModern::kInvalidSpriteId);

		// a sprite that is not shown is hit only when asked for
		rig.handler->setSpriteVisible(2, false);
		TS_ASSERT_EQUALS(spriteAt(rig, 16, 16, QuickTimeModern::kSpriteHitBounds), 1);
		TS_ASSERT_EQUALS(spriteAt(rig, 16, 16, QuickTimeModern::kSpriteHitBounds | QuickTimeModern::kSpriteHitInvisible), 2);
	}

	void test_a_hit_test_that_says_nothing_to_test_is_an_error() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.task(0);

		int32 id = 7;
		TS_ASSERT_EQUALS(rig.handler->hitTestSprites(12, 12, 0, id), (int32)QuickTimeModern::kParamErr);
		TS_ASSERT_EQUALS(id, 0);
		TS_ASSERT_EQUALS(rig.handler->hitTestSprites(12, 12, QuickTimeModern::kSpriteHitInvisible, id), (int32)QuickTimeModern::kParamErr);

		bool hit = true;
		TS_ASSERT_EQUALS(rig.handler->hitTestSprite(1, 12, 12, 0, hit), (int32)QuickTimeModern::kParamErr);
		TS_ASSERT(!hit);

		// the test of the image alone is a test too
		TS_ASSERT_EQUALS(rig.handler->hitTestSprites(12, 12, QuickTimeModern::kSpriteHitImage, id), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(id, 1);
	}

	void test_the_points_of_the_movie_are_taken_through_the_matrix_of_the_track() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.host.setMatrix(QuickTimeModernSpriteTest::translation(30, 40));
		rig.task(0);

		// the red sprite is at 10, 10 in the track and at 40, 50 in the movie
		TS_ASSERT_EQUALS(rig.pixel(42, 52), (uint32)kRed);
		TS_ASSERT_EQUALS(spriteAt(rig, 42, 52, QuickTimeModern::kSpriteHitBounds), 1);
		TS_ASSERT_EQUALS(spriteAt(rig, 12, 12, QuickTimeModern::kSpriteHitBounds), 0);

		bool hit = false;
		rig.handler->hitTestSprite(1, 12, 12, QuickTimeModern::kSpriteHitBounds, hit);
		TS_ASSERT(hit);
		rig.handler->hitTestSprite(1, 42, 52, QuickTimeModern::kSpriteHitBounds | QuickTimeModern::kSpriteHitInDisplayCoordinates, hit);
		TS_ASSERT(hit);
	}

	void test_the_properties_of_the_track_set_the_colour_behind_the_sprites() {
		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasBackground = true;
		track.background[0] = 0x1200;
		track.background[1] = 0x3400;
		track.background[2] = 0x5600;
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey(), &track);
		rig.task(0);

		TS_ASSERT_EQUALS(rig.pixel(100, 100), (uint32)0x123456);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kRed);
	}

	void test_a_track_that_is_not_visible_draws_nothing_and_composes_for_itself() {
		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasVisible = true;
		track.visible = false;
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey(), &track);
		rig.task(0);
		TS_ASSERT(!(rig.result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);

		bool opaque = true, composes = false;
		rig.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(composes);

		Rig other(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		other.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(!composes);
	}

	void test_a_task_that_only_asks_whether_a_frame_is_due_draws_nothing() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());

		rig.task(0, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(rig.result & QuickTimeModern::kResultDue);
		TS_ASSERT(!(rig.result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);

		rig.task(0);
		TS_ASSERT(rig.result & QuickTimeModern::kResultDrew);
		rig.task(0, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(!(rig.result & QuickTimeModern::kResultDue));
	}

	void test_only_the_cells_that_changed_are_drawn_into_the_movie() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(2).at(100, 90))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.task(0);

		// someone else writes on the movie where the sprites are not
		Graphics::ManagedSurface &surface = rig.host.compositor().surface();
		surface.fillRect(Common::Rect(120, 0, 160, 50), surface.format.RGBToColor(1, 2, 3));
		rig.task(10);
		TS_ASSERT(rig.result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.pixel(130, 20), (uint32)0x010203);
		TS_ASSERT_EQUALS(rig.pixel(102, 92), (uint32)kGreen);

		// a task that forces the picture draws all of it
		rig.task(10, QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(rig.pixel(130, 20), (uint32)kBlack);
	}

	void test_a_task_at_the_end_of_the_segment_shows_the_sample_of_the_tick_before_in_every_release() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < sizeof(versions) / sizeof(versions[0]); i++) {
			Samples samples = keyWithTwoSprites();
			samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(3).at(10, 10).inLayer(0).show(true))));
			samples.push_back(QuickTimeModernSpriteTest::keySample(twoImages(), oneSprite(Sprite(1).showing(1).at(60, 60).inLayer(0).show(true))));
			Common::Array<uint32> keys;
			keys.push_back(0);
			keys.push_back(1);
			keys.push_back(2);

			Rig rig(versions[i], samples, keys);
			rig.task(0);
			TS_ASSERT_EQUALS(rig.handler->displayedSample(), 0);

			// The segment ends with the second sample. The task of its end serves the tick before
			// the end, which is that sample, and not what the end of the movie names (nothing, for
			// 4.1.2 and 5.02, because the end of the movie is outside the segment)
			rig.host._segmentStart = 0;
			rig.host._segmentEnd = 20;
			rig.handler->setActiveSegment(0, 20);
			rig.task(20, QuickTimeModern::kTaskAtEnd);
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[i]).c_str(), rig.handler->displayedSample(), 1);
			TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlue);
		}
	}

	void test_a_time_outside_the_track_takes_the_sprites_away() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.host._segmentStart = 0;
		rig.host._segmentEnd = 5;
		rig.task(0);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 2u);

		rig.task(8);
		TS_ASSERT_EQUALS(rig.handler->spriteCount(), 0u);
		TS_ASSERT_EQUALS(rig.handler->displayedSample(), -1);
	}

	void test_a_track_that_compresses_its_samples_plays_the_same() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey(), nullptr, 160, 120, 32, true);

		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kRed);
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);
	}

	void test_a_source_drives_a_property_and_gives_it_back() {
		Samples samples = keyWithTwoSprites();
		samples.push_back(QuickTimeModernSpriteTest::changeSample(oneSprite(Sprite(1).at(60, 10))));
		Rig rig(QuickTime::kVersion3_0, samples, firstIsKey());
		rig.handler->defineInput(1, QuickTimeModern::kSpriteInputMatrix, 1);
		rig.handler->defineInput(2, QuickTimeModern::kSpriteInputVisible, 2);

		// the value that comes before the key sample is read is the sprite's from the start
		const QuickTime::Matrix moved = QuickTimeModernSpriteTest::translation(100, 80);
		TS_ASSERT_EQUALS(rig.handler->setInputMatrix(1, &moved), QuickTime::kNoErr);
		rig.task(0);
		TS_ASSERT_EQUALS(rig.pixel(102, 82), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(12, 12), (uint32)kBlack);

		// the samples do not take it back
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(102, 82), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kBlack);

		// the source lets go: the sprite goes back to what the sample says
		TS_ASSERT_EQUALS(rig.handler->setInputMatrix(1, nullptr), QuickTime::kNoErr);
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(102, 82), (uint32)kBlack);

		// another property
		const int16 hidden = 0;
		TS_ASSERT_EQUALS(rig.handler->setInputValue(2, &hidden), QuickTime::kNoErr);
		rig.task(10);
		TS_ASSERT_EQUALS(rig.pixel(16, 16), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(62, 12), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.handler->setInputValue(7, &hidden), (int32)QuickTimeModern::kInvalidSpriteId);
	}

	void test_a_track_whose_matrix_scales_draws_its_picture_scaled() {
		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey());
		rig.host.setMatrix(QuickTimeModernSpriteTest::scaling(2, 1));
		rig.task(0);

		// the red sprite at 10, 10 of 20 by 20 is at 20, 20 and 40 by 40 in the movie; the
		// enlargement to twice the size is smooth at 3.0, so that the pixel before the corner of
		// the red and the last pixel of the red are halfway between black and red
		TS_ASSERT_EQUALS(rig.pixel(18, 18), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(19, 19), (uint32)0x7F0000);
		TS_ASSERT_EQUALS(rig.pixel(20, 20), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(35, 35), (uint32)kGreen);
		TS_ASSERT_EQUALS(rig.pixel(55, 55), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(58, 58), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(59, 59), (uint32)0x7F0000);
		TS_ASSERT_EQUALS(rig.pixel(60, 60), (uint32)kBlack);
	}

	void test_a_track_whose_sprites_follow_its_matrix_draws_the_same_picture() {
		QuickTimeModernSpriteTest::TrackSpec track;
		track.hasScale = true;
		track.scale = true;

		Rig rig(QuickTime::kVersion3_0, keyWithTwoSprites(), firstIsKey(), &track);
		rig.host.setMatrix(QuickTimeModernSpriteTest::scaling(2, 1));
		rig.task(0);

		TS_ASSERT_EQUALS(rig.pixel(19, 19), (uint32)kBlack);
		TS_ASSERT_EQUALS(rig.pixel(20, 20), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(59, 20), (uint32)kRed);
		TS_ASSERT_EQUALS(rig.pixel(60, 20), (uint32)kBlack);
	}
};
