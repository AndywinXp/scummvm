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

// The alpha gain effect on a small picture: what its parameters do to the alpha of the pixels, and what it does with a parameter it cannot read.

namespace QuickTimeModernEffectsAlphaGainTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

// The track of an effect with one source: a picture of four pixels in a row whose alpha is the given one and whose colour is not
class Context : public QuickTimeModern::EffectContext {
public:
	Context() {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(4, 1, format);
		const byte alphas[4] = {0, 64, 128, 255};
		for (int x = 0; x < 4; x++) {
			byte *pixel = static_cast<byte *>(_picture.getBasePtr(x, 0));
			pixel[0] = 0x11;
			pixel[1] = 0x22;
			pixel[2] = 0x33;
			pixel[3] = alphas[x];
		}
	}

	~Context() override { _picture.free(); }

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		return name == MKTAG('s', 'r', 'c', 'A') && present ? &_picture : nullptr;
	}

	QuickTimeModern::EffectTime timing;
	bool present = true;

private:
	Graphics::Surface _picture;
};

Bytes sample(const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('g', 'a', 'i', 'n'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(1)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes number(const char *type, uint32 value) {
	return QuickTimeModernSpriteTest::leaf(MKTAG(type[0], type[1], type[2], type[3]), 1, QuickTimeModernSpriteTest::bytes32(value));
}

// The alphas of the four pixels after a frame; the error comes out in result
Common::Array<byte> alphasAfter(Context &context, const Common::Array<Bytes> &extra, QuickTime::ComponentResult &result) {
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createAlphaGainEffect(QuickTime::kVersion4_12));
	const Bytes data = sample(extra);
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('g', 'a', 'i', 'n');
	description.video.width = 4;
	description.video.height = 1;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(4, 1, format);
	memset(picture.getPixels(), 0x5A, 16);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;
	uint16 completion = 0;
	result = codec->bandDecompress(nullptr, frame, completion);

	Common::Array<byte> alphas;
	for (int x = 0; x < 4; x++) {
		const byte *pixel = static_cast<const byte *>(picture.getBasePtr(x, 0));
		alphas.push_back(pixel[3]);
		if (result == QuickTime::kNoErr && (pixel[0] != 0x11 || pixel[1] != 0x22 || pixel[2] != 0x33))
			alphas.push_back(0xEE); // a colour byte that was touched
	}

	picture.free();
	return alphas;
}

} // End of namespace QuickTimeModernEffectsAlphaGainTest

class QuickTimeModernEffectsAlphaGainTestSuite : public CxxTest::TestSuite {
public:
	void test_without_parameters_the_alpha_is_kept() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<byte> alphas = alphasAfter(context, Common::Array<Bytes>(), result);
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
		TS_ASSERT_EQUALS(alphas.size(), 4u);
		TS_ASSERT_EQUALS(alphas[0], 0);
		TS_ASSERT_EQUALS(alphas[1], 64);
		TS_ASSERT_EQUALS(alphas[2], 128);
		TS_ASSERT_EQUALS(alphas[3], 255);
	}

	void test_the_gain_multiplies_and_the_offset_is_added() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(number("gain", 0x20000));
		extra.push_back(number("offs", (uint32)-10));
		Common::Array<byte> alphas = alphasAfter(context, extra, result);
		TS_ASSERT_EQUALS(alphas.size(), 4u);
		TS_ASSERT_EQUALS(alphas[0], 0);
		TS_ASSERT_EQUALS(alphas[1], 118);
		TS_ASSERT_EQUALS(alphas[2], 246);
		TS_ASSERT_EQUALS(alphas[3], 255);
	}

	void test_the_pins_are_applied_in_order_before_the_limits_of_a_byte() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(number("bPin", 100));
		extra.push_back(number("tPin", 200));
		Common::Array<byte> alphas = alphasAfter(context, extra, result);
		TS_ASSERT_EQUALS(alphas[0], 100);
		TS_ASSERT_EQUALS(alphas[1], 100);
		TS_ASSERT_EQUALS(alphas[2], 128);
		TS_ASSERT_EQUALS(alphas[3], 200);

		// The bottom pin is applied last, so that it wins when the pins cross
		extra.clear();
		extra.push_back(number("bPin", 200));
		extra.push_back(number("tPin", 100));
		alphas = alphasAfter(context, extra, result);
		for (int x = 0; x < 4; x++)
			TS_ASSERT_EQUALS(alphas[x], 200);
	}

	void test_a_negative_gain_clips_at_zero() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(number("gain", (uint32)-0x10000));
		extra.push_back(number("offs", 100));
		Common::Array<byte> alphas = alphasAfter(context, extra, result);
		TS_ASSERT_EQUALS(alphas[0], 100);
		TS_ASSERT_EQUALS(alphas[1], 36);
		TS_ASSERT_EQUALS(alphas[2], 0);
		TS_ASSERT_EQUALS(alphas[3], 0);
	}

	void test_a_parameter_of_another_size_has_its_default() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('g', 'a', 'i', 'n'), 1, QuickTimeModernSpriteTest::bytes16(2)));
		Common::Array<byte> alphas = alphasAfter(context, extra, result);
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
		TS_ASSERT_EQUALS(alphas[1], 64);
		TS_ASSERT_EQUALS(alphas[2], 128);
	}

	void test_a_missing_source_is_an_error() {
		using namespace QuickTimeModernEffectsAlphaGainTest;

		Context context;
		context.present = false;
		QuickTime::ComponentResult result = 0;
		alphasAfter(context, Common::Array<Bytes>(), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);
	}
};
