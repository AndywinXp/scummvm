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

#include "common/ptr.h"

#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The alpha compositor effect on pictures of two pixels: the three blend modes, the multipliers of the pre-multiplied mode, the
// parameters that are missing or not understood, and the source layouts of the releases.

namespace QuickTimeModernEffectsAlphaCompositorTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

struct Argb {
	byte a, r, g, b;
};

// The track of an effect with two sources of two pixels; the sources have the layout that the test gives them
class Context : public QuickTimeModern::EffectContext {
public:
	Context(QuickTimeModern::PixelFormatTag layout, const Argb *first, const Argb *second) : _layout(layout) {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		makePicture(_first, first);
		makePicture(_second, second);
	}

	~Context() override {
		_first.free();
		_second.free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		if (name == MKTAG('s', 'r', 'c', 'A'))
			return &_first;

		return name == MKTAG('s', 'r', 'c', 'B') && second ? &_second : nullptr;
	}

	QuickTimeModern::EffectTime timing;
	bool second = true;

private:
	QuickTimeModern::PixelFormatTag _layout;
	Graphics::Surface _first;
	Graphics::Surface _second;

	void makePicture(Graphics::Surface &picture, const Argb *pixels) {
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(_layout, format);
		picture.create(2, 1, format);
		for (int x = 0; x < 2; x++) {
			const uint32 word = format.ARGBToColor(pixels[x].a, pixels[x].r, pixels[x].g, pixels[x].b);
			memcpy(picture.getBasePtr(x, 0), &word, 4);
		}
	}
};

Bytes sample(const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('b', 'l', 'n', 'd'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes mode(uint32 value) {
	return QuickTimeModernSpriteTest::leaf(MKTAG('b', 'M', 'o', 'd'), 1, QuickTimeModernSpriteTest::bytes32(value));
}

Bytes multipliers(int red, int green, int blue) {
	Bytes data = QuickTimeModernSpriteTest::bytes16(red);
	const Bytes g = QuickTimeModernSpriteTest::bytes16(green);
	const Bytes b = QuickTimeModernSpriteTest::bytes16(blue);
	data.push_back(g[0]);
	data.push_back(g[1]);
	data.push_back(b[0]);
	data.push_back(b[1]);
	return QuickTimeModernSpriteTest::leaf(MKTAG('p', 'M', 'u', 'l'), 1, data);
}

// The pixels of the picture that a frame makes, as red, green and blue; the destination holds 0x5A bytes before it
Common::Array<byte> render(Context &context, QuickTime::Version version, const Common::Array<Bytes> &extra, QuickTime::ComponentResult &result) {
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createAlphaCompositorEffect(version));
	const Bytes data = sample(extra);
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('b', 'l', 'n', 'd');
	description.video.width = 2;
	description.video.height = 1;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(2, 1, format);
	memset(picture.getPixels(), 0x5A, 8);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;
	uint16 completion = 0;
	result = codec->bandDecompress(nullptr, frame, completion);

	Common::Array<byte> colours;
	for (int x = 0; x < 2; x++) {
		const byte *pixel = static_cast<const byte *>(picture.getBasePtr(x, 0));
		colours.push_back(pixel[2]);
		colours.push_back(pixel[1]);
		colours.push_back(pixel[0]);
	}

	picture.free();
	return colours;
}

const Argb kFirst[2] = {{255, 10, 20, 30}, {128, 200, 100, 0}};
const Argb kSecond[2] = {{255, 200, 100, 50}, {255, 0, 100, 200}};

} // End of namespace QuickTimeModernEffectsAlphaCompositorTest

class QuickTimeModernEffectsAlphaCompositorTestSuite : public CxxTest::TestSuite {
public:
	void test_the_straight_mode_is_the_default_and_weighs_by_the_alpha_of_the_first_source() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		QuickTime::ComponentResult result = 1;
		Common::Array<byte> colours = render(context, QuickTime::kVersion4_12, Common::Array<Bytes>(), result);
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
		TS_ASSERT_EQUALS(colours.size(), 6u);

		// The weights are taken with a shift by 8, so that a fully opaque pixel loses one level
		TS_ASSERT_EQUALS(colours[0], 9);
		TS_ASSERT_EQUALS(colours[1], 19);
		TS_ASSERT_EQUALS(colours[2], 29);

		// (200 * 128 + 0 * 127) >> 8, (100 * 128 + 100 * 127) >> 8, (0 * 128 + 200 * 127) >> 8
		TS_ASSERT_EQUALS(colours[3], 100);
		TS_ASSERT_EQUALS(colours[4], 99);
		TS_ASSERT_EQUALS(colours[5], 99);
	}

	void test_the_reverse_mode_puts_the_second_source_over_the_first() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(mode(3));
		Common::Array<byte> colours = render(context, QuickTime::kVersion4_12, extra, result);
		TS_ASSERT_EQUALS(colours[0], 199);
		TS_ASSERT_EQUALS(colours[1], 99);
		TS_ASSERT_EQUALS(colours[2], 49);
		TS_ASSERT_EQUALS(colours[3], 99);
		TS_ASSERT_EQUALS(colours[4], 99);
		TS_ASSERT_EQUALS(colours[5], 100);
	}

	void test_the_pre_multiplied_mode_takes_the_multipliers_out_of_the_first_source() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(mode(2));

		// Without the multipliers they are 0: the first source counts in full and the second one by what is left of the alpha
		Common::Array<byte> colours = render(context, QuickTime::kVersion4_12, extra, result);
		TS_ASSERT_EQUALS(colours[0], 9);
		TS_ASSERT_EQUALS(colours[1], 19);
		TS_ASSERT_EQUALS(colours[2], 29);
		TS_ASSERT_EQUALS(colours[3], 199);
		TS_ASSERT_EQUALS(colours[4], 149);
		TS_ASSERT_EQUALS(colours[5], 99);

		// The high byte of a multiplier is the one that counts
		extra.push_back(multipliers(0xFF00, 0x00FF, 0));
		colours = render(context, QuickTime::kVersion4_12, extra, result);
		TS_ASSERT_EQUALS(colours[3], 72);
		TS_ASSERT_EQUALS(colours[4], 149);
		TS_ASSERT_EQUALS(colours[5], 99);
	}

	void test_the_older_releases_take_what_is_left_of_the_alpha_from_the_whole_pixel() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		// A pixel with no alpha whose colour is below 256 as a number
		const Argb first[2] = {{0, 0, 0, 100}, {255, 0, 0, 0}};
		Common::Array<Bytes> extra;
		extra.push_back(mode(2));
		QuickTime::ComponentResult result = 1;

		// The older releases do not convert a picture of the movie: the pixels are the bytes of the file
		Context older(QuickTimeModern::kPixel32ARGB, first, kSecond);
		Common::Array<byte> colours = render(older, QuickTime::kVersion3_0, extra, result);
		TS_ASSERT_EQUALS(colours[0], 0);
		TS_ASSERT_EQUALS(colours[1], 0);
		TS_ASSERT_EQUALS(colours[2], 99);

		Context newer(QuickTimeModern::kPixel32BGRA, first, kSecond);
		colours = render(newer, QuickTime::kVersion4_12, extra, result);
		TS_ASSERT_EQUALS(colours[0], 199);
		TS_ASSERT_EQUALS(colours[1], 99);
		TS_ASSERT_EQUALS(colours[2], 149);
	}

	void test_a_mode_that_is_not_known_gives_a_white_picture() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		const uint32 modes[3] = {0, 4, 0xFFFFFFFFu};
		for (int i = 0; i < 3; i++) {
			QuickTime::ComponentResult result = 1;
			Common::Array<Bytes> extra;
			extra.push_back(mode(modes[i]));
			Common::Array<byte> colours = render(context, QuickTime::kVersion4_12, extra, result);
			TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
			for (uint j = 0; j < colours.size(); j++)
				TS_ASSERT_EQUALS(colours[j], 0xFF);
		}
	}

	void test_a_mode_of_another_size_is_the_straight_mode() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('b', 'M', 'o', 'd'), 1, QuickTimeModernSpriteTest::bytes16(3)));
		Common::Array<byte> colours = render(context, QuickTime::kVersion4_12, extra, result);
		TS_ASSERT_EQUALS(colours[0], 9);
		TS_ASSERT_EQUALS(colours[3], 100);
	}

	void test_a_missing_source_is_an_error() {
		using namespace QuickTimeModernEffectsAlphaCompositorTest;

		Context context(QuickTimeModern::kPixel32BGRA, kFirst, kSecond);
		context.second = false;
		QuickTime::ComponentResult result = 0;
		render(context, QuickTime::kVersion4_12, Common::Array<Bytes>(), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);
	}
};
