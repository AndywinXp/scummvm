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
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/component/instance.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The codec of the flames: the picture that it makes, the rates that a frame gives it, what it asks
// of the ICM and what it says when a frame is done.

namespace QuickTimeModernEffectsFireTest {

const int kWidth = 40;
const int kHeight = 30;

class Run {
public:
	explicit Run(QuickTime::Version version, QuickTimeModern::PixelFormatTag format = QuickTimeModern::kPixel32BGRA) :
			codec(QuickTimeModern::createFireCodec(version)), completion(0), frameNumber(0), _format(format) {
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('f', 'i', 'r', 'e');
		description.video.width = kWidth;
		description.video.height = kHeight;
		Graphics::PixelFormat surfaceFormat;
		QuickTimeModern::pixelFormatOfTag(format, surfaceFormat);
		picture.create(kWidth, kHeight, surfaceFormat);
		memset(picture.getPixels(), 0, picture.pitch * picture.h);
		codec->open(&instance);
	}

	~Run() {
		codec->close(&instance);
		delete codec;
		picture.free();
	}

	QuickTimeModern::IcmFrame frame(const QuickTimeModernSpriteTest::Bytes &data) {
		QuickTimeModern::IcmFrame frame;
		frame.description = &description;
		frame.data = data.empty() ? nullptr : data.data();
		frame.size = data.size();
		frame.destination = &picture;
		frame.destinationFormat = _format;
		frame.destinationRect = Common::Rect(kWidth, kHeight);
		frame.frameNumber = frameNumber++;
		QuickTime::matrixIdentity(frame.matrix);
		return frame;
	}

	// Draw a frame; the completion that the codec answers goes to the member
	QuickTime::ComponentResult draw(const QuickTimeModernSpriteTest::Bytes &data = QuickTimeModernSpriteTest::Bytes()) {
		return codec->bandDecompress(&instance, frame(data), completion);
	}

	uint32 pixel(int x, int y) const { return *static_cast<const uint32 *>(picture.getBasePtr(x, y)); }

	QuickTimeModern::ImageCodec *codec;
	QuickTime::ComponentInstance instance;
	QuickTime::SampleDescription description;
	Graphics::Surface picture;
	uint16 completion;
	int32 frameNumber;

private:
	QuickTimeModern::PixelFormatTag _format;
};

// The frame of the codec that sets the decay rate of the fire
QuickTimeModernSpriteTest::Bytes decayFrame(uint32 rate) {
	QuickTimeModernSpriteTest::Bytes value;
	QuickTimeModernSpriteTest::put32(value, rate);
	Common::Array<QuickTimeModernSpriteTest::Bytes> children;
	children.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('d', 'e', 'c', 'y'), 1, value));
	return QuickTimeModernSpriteTest::container(QuickTimeModernSpriteTest::node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

} // End of namespace QuickTimeModernEffectsFireTest

class QuickTimeModernEffectsFireTestSuite : public CxxTest::TestSuite {
public:
	void test_the_fire_is_a_codec_of_every_release() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTimeModernMovieTest::Rig rig(versions[i]);
			Common::Array<QuickTimeModern::CodecCandidate> list;
			TS_ASSERT_EQUALS(rig.runtime().icm().buildCandidates(MKTAG('f', 'i', 'r', 'e'), list), QuickTime::kNoErr);
			TS_ASSERT(!rig.runtime().icm().isEffectFormat(MKTAG('f', 'i', 'r', 'e')));
		}
	}

	void test_the_heat_of_the_fuel_climbs_one_row_with_every_step() {
		using namespace QuickTimeModernEffectsFireTest;

		Run run(QuickTime::kVersion4_12);
		TS_ASSERT_EQUALS(run.draw(), QuickTime::kNoErr);

		// The row above the fuel has the heat of the fuel, the rows above that are cold
		for (int x = 1; x < kWidth; x++) {
			TS_ASSERT_EQUALS(run.pixel(x, kHeight - 2), run.pixel(x, kHeight - 1));
			TS_ASSERT_EQUALS(run.pixel(x, 0), run.pixel(1, 0));
		}

		TS_ASSERT_DIFFERS(run.pixel(1, kHeight - 2), run.pixel(1, 0));
	}

	void test_the_last_colour_is_clear_and_the_others_have_an_alpha_in_their_pixels() {
		using namespace QuickTimeModernEffectsFireTest;

		Run run(QuickTime::kVersion4_12);
		run.draw();
		TS_ASSERT_EQUALS(run.pixel(1, 0), 0u);

		// The first heat of the fuel is 127: a little over the half of the way to opaque
		TS_ASSERT_EQUALS(run.pixel(1, kHeight - 1) >> 24, 0xC0u);
	}

	void test_a_decay_rate_that_leaves_nothing_to_spread_keeps_the_flames_down() {
		using namespace QuickTimeModernEffectsFireTest;

		Run run(QuickTime::kVersion4_12);
		run.draw(decayFrame(255));
		for (int x = 1; x < kWidth; x++)
			TS_ASSERT_EQUALS(run.pixel(x, kHeight - 2), run.pixel(x, 0));
	}

	void test_the_rates_are_read_again_when_the_frame_number_changes_in_the_later_releases_only() {
		using namespace QuickTimeModernEffectsFireTest;

		for (int release = 0; release < 2; release++) {
			Run run(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0);
			run.draw();

			// The second frame gives a rate that keeps the flames down
			run.draw(decayFrame(255));
			run.draw(decayFrame(255));
			bool cold = true;
			for (int x = 1; x < kWidth; x++)
				cold = cold && run.pixel(x, kHeight - 3) == run.pixel(x, 0);

			// 4.1.2 takes the rate from the second frame: the flames did not get up to the row
			TS_ASSERT_EQUALS(cold, release == 1);
		}
	}

	void test_the_picture_is_drawn_again_with_every_idle() {
		using namespace QuickTimeModernEffectsFireTest;

		Run old(QuickTime::kVersion3_0);
		TS_ASSERT_EQUALS(old.draw(), QuickTime::kNoErr);
		TS_ASSERT_EQUALS((uint32)old.completion & (QuickTimeModern::kCompletionUpdateOnTimeChange | QuickTimeModern::kCompletionUpdateOnNextIdle),
			(uint32)QuickTimeModern::kCompletionUpdateOnTimeChange);

		Run later(QuickTime::kVersion4_12);
		TS_ASSERT_EQUALS(later.draw(), QuickTime::kNoErr);
		TS_ASSERT_EQUALS((uint32)later.completion & (QuickTimeModern::kCompletionUpdateOnTimeChange | QuickTimeModern::kCompletionUpdateOnNextIdle),
			(uint32)(QuickTimeModern::kCompletionUpdateOnTimeChange | QuickTimeModern::kCompletionUpdateOnNextIdle));
	}

	void test_the_codec_writes_the_pixel_format_of_the_destination_when_it_has_a_kernel_for_it() {
		using namespace QuickTimeModernEffectsFireTest;

		Run run(QuickTime::kVersion3_0, QuickTimeModern::kPixel32ABGR);
		QuickTimeModern::CodecWants wants;
		TS_ASSERT_EQUALS(run.codec->preDecompress(&run.instance, run.frame(QuickTimeModernSpriteTest::Bytes()), wants), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(wants.pixelFormats.size(), 1u);
		TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel32ABGR);
		TS_ASSERT_EQUALS(wants.flags, 0u);

		// A display of 24 bits in the other order has no kernel: the codec lists 32 bit formats, then 16 bit ones
		Run other(QuickTime::kVersion3_0, QuickTimeModern::kPixel24RGB);
		TS_ASSERT_EQUALS(other.codec->preDecompress(&other.instance, other.frame(QuickTimeModernSpriteTest::Bytes()), wants), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(wants.pixelFormats.size(), 8u);
		TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);
		TS_ASSERT_EQUALS(wants.pixelFormats[7], (QuickTime::OSType)QuickTimeModern::kPixel24BGR);
	}

	void test_the_mode_with_the_alpha_of_the_source_lets_the_codec_blend_unless_the_matrix_turns_the_picture() {
		using namespace QuickTimeModernEffectsFireTest;

		for (int release = 0; release < 2; release++) {
			Run run(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0);
			QuickTimeModern::IcmFrame frame = run.frame(QuickTimeModernSpriteTest::Bytes());
			frame.mode.mode = QuickTimeModern::kModeStraightAlpha | QuickTimeModern::kModeDitherCopy;

			QuickTimeModern::CodecWants wants;
			run.codec->preDecompress(&run.instance, frame, wants);
			TS_ASSERT_EQUALS(wants.flags, (uint32)QuickTimeModern::kIcmCanTransferMode);

			// A turned picture: 4.1.2 asks for 32 bit pixels and does not blend; 3.0 blends all the same
			frame.matrix.m[0][1] = 0x8000;
			run.codec->preDecompress(&run.instance, frame, wants);
			TS_ASSERT_EQUALS(wants.flags, release ? 0u : (uint32)QuickTimeModern::kIcmCanTransferMode);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)(release ? QuickTimeModern::kPixel32ARGB : QuickTimeModern::kPixel32BGRA));
		}
	}

	void test_the_blend_leaves_what_is_below_where_the_colour_is_clear_and_mixes_where_it_is_not() {
		using namespace QuickTimeModernEffectsFireTest;

		Run run(QuickTime::kVersion3_0);
		run.picture.fillRect(Common::Rect(kWidth, kHeight), 0xFF336699u);
		QuickTimeModern::IcmFrame frame = run.frame(QuickTimeModernSpriteTest::Bytes());
		frame.mode.mode = QuickTimeModern::kModeStraightAlpha;
		TS_ASSERT_EQUALS(run.codec->bandDecompress(&run.instance, frame, run.completion), QuickTime::kNoErr);

		// The cold top rows have the clear colour: the pixels are as they were
		TS_ASSERT_EQUALS(run.pixel(1, 0), 0xFF336699u);

		// The fuel is opaque: its colour is written with an alpha of 0
		TS_ASSERT_EQUALS(run.pixel(1, kHeight - 1) >> 24, 0u);
		TS_ASSERT_DIFFERS(run.pixel(1, kHeight - 1), 0xFF336699u);
	}

	// The codec of the flames has no hit test of its own in any release: the test of a point and the click that a sprite passes to
	// the codec come back with the answer of a selector that it does not have, and the sprite is hit by what the picture says
	void test_a_click_on_the_flames_finds_no_hit_test_in_the_codec() {
		using namespace QuickTimeModernEffectsFireTest;

		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Run run(versions[i]);
			TS_ASSERT_EQUALS(run.draw(), QuickTime::kNoErr);

			bool hit = true;
			TS_ASSERT_EQUALS(run.codec->hitTestData(&run.instance, 20, 15, 8, hit), QuickTime::kBadComponentSelector);
			TS_ASSERT_EQUALS(run.codec->hitTestData(&run.instance, 20, 15, 2, hit), QuickTime::kBadComponentSelector);
			TS_ASSERT(!run.codec->canDo(QuickTimeModern::kImageCodecHitTestDataWithFlags));
		}
	}
};
