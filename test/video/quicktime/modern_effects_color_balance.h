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
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The colour balance effects (RGB, HSL and tint) on a small picture of one colour.

namespace QuickTimeModernEffectsColorBalanceTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

class Context : public QuickTimeModern::EffectContext {
public:
	Context() {
		timing.scale = 600;
		timing.virtualStart = 0;
		timing.virtualDuration = 1200;
		timing.value = 0;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(4, 2, format);
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++) {
				byte *pixel = static_cast<byte *>(_picture.getBasePtr(x, y));
				pixel[0] = 0x10;
				pixel[1] = 0x20;
				pixel[2] = 0xF0;
				pixel[3] = 0;
			}
		}
	}

	~Context() override { _picture.free(); }

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override { return &_picture; }

	QuickTimeModern::EffectTime timing;

private:
	Graphics::Surface _picture;
};

// The sample of an effect with one source and the atoms that the test adds
Bytes sample(QuickTime::OSType effect, const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(effect)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(1)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes number(QuickTime::OSType type, int32 value) {
	return QuickTimeModernSpriteTest::leaf(type, 1, QuickTimeModernSpriteTest::bytes32((uint32)value));
}

// The pixel at (1, 1) of the picture of a frame; the error comes out in result
uint32 render(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data, QuickTime::ComponentResult &result) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('r', 'g', 'b', 'b');
	description.video.width = 4;
	description.video.height = 2;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(4, 2, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	result = codec.bandDecompress(nullptr, frame, completion);
	const uint32 pixel = *static_cast<const uint32 *>(picture.getBasePtr(1, 1));
	picture.free();
	return pixel;
}

uint32 pixelOf(byte blue, byte green, byte red) {
	return (uint32)blue | ((uint32)green << 8) | ((uint32)red << 16) | 0xFF000000u;
}

} // End of namespace QuickTimeModernEffectsColorBalanceTest

class QuickTimeModernEffectsColorBalanceTestSuite : public CxxTest::TestSuite {
public:
	void test_the_rgb_balance_multiplies_each_channel_by_its_percent() {
		using namespace QuickTimeModernEffectsColorBalanceTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createRgbBalanceEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;
		const QuickTime::OSType effect = MKTAG('r', 'g', 'b', 'b');

		// Without parameters every channel stays
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, Common::Array<Bytes>()), result), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('r', 'm', 'u', 'l'), 50));
		extra.push_back(number(MKTAG('g', 'm', 'u', 'l'), 200));
		extra.push_back(number(MKTAG('b', 'm', 'u', 'l'), 0));
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(0, 0x40, 0x78));
	}

	void test_the_rgb_balance_clips_to_the_range_of_a_channel() {
		using namespace QuickTimeModernEffectsColorBalanceTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createRgbBalanceEffect(QuickTime::kVersion3_0));
		Context context;
		QuickTime::ComponentResult result = 0;

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('r', 'm', 'u', 'l'), 300));
		extra.push_back(number(MKTAG('g', 'm', 'u', 'l'), -100));
		TS_ASSERT_EQUALS(render(*codec, context, sample(MKTAG('r', 'g', 'b', 'b'), extra), result), pixelOf(0x10, 0, 0xFF));
	}

	void test_a_parameter_that_is_not_a_number_stops_the_rgb_balance_unless_it_is_the_last() {
		using namespace QuickTimeModernEffectsColorBalanceTest;
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createRgbBalanceEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;
		const QuickTime::OSType effect = MKTAG('r', 'g', 'b', 'b');

		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('r', 'm', 'u', 'l'), 1, bytes16(50)));
		render(*codec, context, sample(effect, extra), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);

		// The last one is read as the first two bytes of the atom, in the order of the host
		extra.clear();
		Bytes half;
		half.push_back(50);
		half.push_back(0);
		extra.push_back(leaf(MKTAG('b', 'm', 'u', 'l'), 1, half));
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(0x08, 0x20, 0xF0));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
	}

	void test_the_hsl_balance_without_saturation_makes_grays_of_the_value() {
		using namespace QuickTimeModernEffectsColorBalanceTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createHslBalanceEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;
		const QuickTime::OSType effect = MKTAG('h', 's', 'l', 'b');

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('h', 'm', 'u', 'l'), 0));
		extra.push_back(number(MKTAG('s', 'm', 'u', 'l'), 0));
		extra.push_back(number(MKTAG('v', 'm', 'u', 'l'), 100));
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(0xF0, 0xF0, 0xF0));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		extra.clear();
		extra.push_back(number(MKTAG('h', 'm', 'u', 'l'), 0));
		extra.push_back(number(MKTAG('s', 'm', 'u', 'l'), 100));
		extra.push_back(number(MKTAG('v', 'm', 'u', 'l'), 0));
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(0, 0, 0));
	}

	void test_the_hsl_balance_turns_the_hue_by_sixths_of_the_wheel() {
		using namespace QuickTimeModernEffectsColorBalanceTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createHslBalanceEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		// A shift of 0 leaves a colour that is not gray as it is; 120 turns it all the way around
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('h', 'm', 'u', 'l'), 0));
		extra.push_back(number(MKTAG('s', 'm', 'u', 'l'), 100));
		extra.push_back(number(MKTAG('v', 'm', 'u', 'l'), 100));
		const uint32 same = render(*codec, context, sample(MKTAG('h', 's', 'l', 'b'), extra), result);
		TS_ASSERT_EQUALS(same & 0xFF0000, 0xF00000u);

		extra[0] = number(MKTAG('h', 'm', 'u', 'l'), 120);
		TS_ASSERT_EQUALS(render(*codec, context, sample(MKTAG('h', 's', 'l', 'b'), extra), result), same);
	}

	void test_the_tint_goes_from_the_background_to_the_foreground_by_the_brightness() {
		using namespace QuickTimeModernEffectsColorBalanceTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createTintEffect(QuickTime::kVersion3_0));
		Context context;
		QuickTime::ComponentResult result = 0;
		const QuickTime::OSType effect = MKTAG('t', 'i', 'n', 't');

		// The brightness of the picture is 92: the first tint (and the default one) shows it as a
		// gray, the second one reverses it
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, Common::Array<Bytes>()), result), pixelOf(92, 92, 92));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('t', 'i', 'n', 't'), 2));
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(163, 163, 163));

		// The third one has a foreground that is not gray
		extra[0] = number(MKTAG('t', 'i', 'n', 't'), 3);
		TS_ASSERT_EQUALS(render(*codec, context, sample(effect, extra), result), pixelOf(92 * 0xAD / 255, 92 * 0xDE / 255, 92));
	}

	void test_the_tint_takes_its_colours_from_the_sample_when_it_is_100() {
		using namespace QuickTimeModernEffectsColorBalanceTest;
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createTintEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		Bytes foreground;
		QuickTimeModernSpriteTest::put16(foreground, 0xFF00);
		QuickTimeModernSpriteTest::put16(foreground, 0x0000);
		QuickTimeModernSpriteTest::put16(foreground, 0x8000);
		Bytes background;
		QuickTimeModernSpriteTest::put16(background, 0x1000);
		QuickTimeModernSpriteTest::put16(background, 0x2000);
		QuickTimeModernSpriteTest::put16(background, 0x3000);

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('t', 'i', 'n', 't'), 100));
		extra.push_back(leaf(MKTAG('f', 'o', 'r', 'e'), 1, foreground));
		extra.push_back(leaf(MKTAG('b', 'a', 'c', 'k'), 1, background));

		// The background is the colour at brightness 0 and the foreground the one at 255; this
		// picture is at 92
		const int lit = 92;
		const int red = 0x10 + (0xFF - 0x10) * lit / 255;
		const int green = 0x20 + (0x00 - 0x20) * lit / 255;
		const int blue = 0x30 + (0x80 - 0x30) * lit / 255;
		TS_ASSERT_EQUALS(render(*codec, context, sample(MKTAG('t', 'i', 'n', 't'), extra), result), pixelOf(blue, green, red));
	}

	void test_the_effects_are_registered_from_the_first_release() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTimeModernMovieTest::Rig rig(versions[i]);
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('r', 'g', 'b', 'b')));
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('h', 's', 'l', 'b')));
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('t', 'i', 'n', 't')));
		}
	}
};
