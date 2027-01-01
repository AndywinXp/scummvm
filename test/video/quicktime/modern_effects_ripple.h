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

#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/component/instance.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The ripple codec: it moves the pixels that its destination holds.

namespace QuickTimeModernEffectsRippleTest {

const int kWidth = 40;
const int kHeight = 30;

// A picture in which no two pixels are alike
void fillPicture(Graphics::Surface &picture) {
	for (int y = 0; y < kHeight; y++) {
		for (int x = 0; x < kWidth; x++)
			*static_cast<uint32 *>(picture.getBasePtr(x, y)) =
				0xFF000000u | ((uint32)(y * 6) << 16) | ((uint32)(x * 6) << 8) | (uint32)(x + y);
	}
}

// The frame of the codec: the rectangle of the picture and a mask when the test has one
Common::Array<byte> frameData(const Common::Array<byte> &mask) {
	Common::Array<byte> data;
	const int values[4] = {0, 0, kHeight, kWidth};
	for (int i = 0; i < 4; i++) {
		data.push_back((byte)(values[i] >> 8));
		data.push_back((byte)values[i]);
	}

	for (uint i = 0; i < mask.size(); i++)
		data.push_back(mask[i]);

	return data;
}

// A mask of the Animation codec in which every line has the same words, for the picture's width
Common::Array<byte> maskOf(uint16 word) {
	Common::Array<byte> mask;
	for (int i = 0; i < 6; i++)
		mask.push_back(0);

	const int words = (kWidth + 15) / 16;
	for (int y = 0; y < kHeight; y++) {
		const uint16 token = (uint16)((y ? 0x8000 : 0) | words);
		mask.push_back((byte)(token >> 8));
		mask.push_back((byte)token);
		for (int i = 0; i < words; i++) {
			mask.push_back((byte)(word >> 8));
			mask.push_back((byte)word);
		}
	}

	mask.push_back(0x80);
	mask.push_back(0);
	return mask;
}

class Run {
public:
	explicit Run(QuickTime::Version version) : codec(QuickTimeModern::createRippleCodec(version)) {
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('r', 'i', 'p', 'l');
		description.video.width = kWidth;
		description.video.height = kHeight;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		picture.create(kWidth, kHeight, format);
	}

	~Run() {
		codec->close(&instance);
		delete codec;
		picture.free();
	}

	// Draw a frame over the picture as it is now
	QuickTime::ComponentResult draw(const Common::Array<byte> &data) {
		QuickTimeModern::IcmFrame frame;
		frame.description = &description;
		frame.data = data.data();
		frame.size = data.size();
		frame.destination = &picture;
		uint16 completion = 0;
		return codec->bandDecompress(&instance, frame, completion);
	}

	uint32 pixel(int x, int y) const { return *static_cast<const uint32 *>(picture.getBasePtr(x, y)); }

	QuickTimeModern::ImageCodec *codec;
	QuickTime::ComponentInstance instance;
	QuickTime::SampleDescription description;
	Graphics::Surface picture;
};

} // End of namespace QuickTimeModernEffectsRippleTest

class QuickTimeModernEffectsRippleTestSuite : public CxxTest::TestSuite {
public:
	void test_a_picture_of_one_colour_stays_as_it_is() {
		using namespace QuickTimeModernEffectsRippleTest;

		for (int release = 0; release < 2; release++) {
			Run run(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0);
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++)
					*static_cast<uint32 *>(run.picture.getBasePtr(x, y)) = 0xFF336699u;
			}

			TS_ASSERT_EQUALS(run.draw(frameData(Common::Array<byte>())), QuickTime::kNoErr);
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++)
					TS_ASSERT_EQUALS(run.pixel(x, y), 0xFF336699u);
			}
		}
	}

	void test_the_pixels_are_taken_from_the_picture_and_move_a_little() {
		using namespace QuickTimeModernEffectsRippleTest;

		Run run(QuickTime::kVersion4_12);
		fillPicture(run.picture);
		Graphics::Surface original;
		original.copyFrom(run.picture);
		TS_ASSERT_EQUALS(run.draw(frameData(Common::Array<byte>())), QuickTime::kNoErr);

		int moved = 0;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				const uint32 pixel = run.pixel(x, y);
				bool found = false;
				for (int dy = -2; dy <= 2 && !found; dy++) {
					for (int dx = -2; dx <= 2 && !found; dx++) {
						const int sx = x + dx;
						const int sy = y + dy;
						found = sx >= 0 && sx < kWidth && sy >= 0 && sy < kHeight && *static_cast<const uint32 *>(original.getBasePtr(sx, sy)) == pixel;
					}
				}

				TS_ASSERT(found);
				if (pixel != *static_cast<const uint32 *>(original.getBasePtr(x, y)))
					moved++;
			}
		}

		original.free();
		TS_ASSERT(moved > 0);
	}

	void test_the_water_moves_from_one_frame_to_the_next() {
		using namespace QuickTimeModernEffectsRippleTest;

		Run first(QuickTime::kVersion4_12);
		fillPicture(first.picture);
		first.draw(frameData(Common::Array<byte>()));

		// The second frame of a sequence starts again from the picture, the waves have moved on
		Run second(QuickTime::kVersion4_12);
		fillPicture(second.picture);
		second.draw(frameData(Common::Array<byte>()));
		fillPicture(second.picture);
		second.draw(frameData(Common::Array<byte>()));

		int different = 0;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				if (first.pixel(x, y) != second.pixel(x, y))
					different++;
			}
		}

		TS_ASSERT(different > 0);
	}

	void test_a_mask_chooses_the_pixels_that_move() {
		using namespace QuickTimeModernEffectsRippleTest;

		Run plain(QuickTime::kVersion4_12);
		fillPicture(plain.picture);
		plain.draw(frameData(Common::Array<byte>()));

		// With all the bits set every pixel moves as without a mask; with none set no pixel does
		Run all(QuickTime::kVersion4_12);
		fillPicture(all.picture);
		all.draw(frameData(maskOf(0xFFFF)));

		Run none(QuickTime::kVersion4_12);
		fillPicture(none.picture);
		none.draw(frameData(maskOf(0x0000)));

		Graphics::Surface original;
		original.create(kWidth, kHeight, plain.picture.format);
		fillPicture(original);
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				TS_ASSERT_EQUALS(all.pixel(x, y), plain.pixel(x, y));
				TS_ASSERT_EQUALS(none.pixel(x, y), *static_cast<const uint32 *>(original.getBasePtr(x, y)));
			}
		}

		original.free();
	}

	// Draw the frames of a run from the same picture each time, so that only the heights of the water differ
	static void drawFrames(QuickTimeModernEffectsRippleTest::Run &run, int count) {
		using namespace QuickTimeModernEffectsRippleTest;

		for (int i = 0; i < count; i++) {
			fillPicture(run.picture);
			run.draw(frameData(Common::Array<byte>()));
		}
	}

	static int differences(const QuickTimeModernEffectsRippleTest::Run &first, const QuickTimeModernEffectsRippleTest::Run &second) {
		int different = 0;
		for (int y = 0; y < QuickTimeModernEffectsRippleTest::kHeight; y++) {
			for (int x = 0; x < QuickTimeModernEffectsRippleTest::kWidth; x++) {
				if (first.pixel(x, y) != second.pixel(x, y))
					different++;
			}
		}

		return different;
	}

	// A click that is passed to the codec lets a drop fall where it is: the next frame has its wave. A test without the flag of a click finds
	// the picture and changes nothing.
	void test_a_click_on_the_picture_lets_a_drop_fall() {
		using namespace QuickTimeModernEffectsRippleTest;

		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Run plain(versions[i]);
			Run clicked(versions[i]);
			Run touched(versions[i]);
			drawFrames(plain, 1);
			drawFrames(clicked, 1);
			drawFrames(touched, 1);

			bool hit = false;
			TS_ASSERT_EQUALS(clicked.codec->hitTestData(&clicked.instance, 20, 15, 8, hit), QuickTime::kNoErr);
			TS_ASSERT(hit);
			hit = false;
			TS_ASSERT_EQUALS(touched.codec->hitTestData(&touched.instance, 20, 15, 2, hit), QuickTime::kNoErr);
			TS_ASSERT(hit);

			drawFrames(plain, 1);
			drawFrames(clicked, 1);
			drawFrames(touched, 1);
			TS_ASSERT(differences(plain, clicked) > 0);
			TS_ASSERT_EQUALS(differences(plain, touched), 0);
		}
	}

	// The wave of a drop has run out when the drop is 45 steps old: the heights that a profile gives are 0 from the step at which the position
	// of the wave, twice the step plus one, is past the half width of its window (90)
	void test_the_wave_of_a_drop_runs_out() {
		using namespace QuickTimeModernEffectsRippleTest;

		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Run plain(versions[i]);
			Run clicked(versions[i]);
			drawFrames(plain, 1);
			drawFrames(clicked, 1);

			bool hit = false;
			clicked.codec->hitTestData(&clicked.instance, 10, 10, 8, hit);

			// The frame that is made as the drop falls, and the one 46 frames after it
			drawFrames(plain, 1);
			drawFrames(clicked, 1);
			TS_ASSERT(differences(plain, clicked) > 0);

			drawFrames(plain, 45);
			drawFrames(clicked, 45);
			TS_ASSERT_EQUALS(differences(plain, clicked), 0);
		}
	}

	void test_the_ripple_is_there_from_the_first_release_and_is_not_an_effect() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTimeModernMovieTest::Rig rig(versions[i]);
			Common::Array<QuickTimeModern::CodecCandidate> list;
			TS_ASSERT_EQUALS(rig.runtime().icm().buildCandidates(MKTAG('r', 'i', 'p', 'l'), list), QuickTime::kNoErr);
			TS_ASSERT(!rig.runtime().icm().isEffectFormat(MKTAG('r', 'i', 'p', 'l')));
		}
	}
};
