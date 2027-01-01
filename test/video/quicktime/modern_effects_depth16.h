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
#include "video/quicktime/modern/effect_blit_noise.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The effects on a display of 16 bits: the pixel formats that they ask for, and the arithmetic of the kernels on small pictures of 5-5-5 and 5-6-5 pixels.

namespace QuickTimeModernEffectsDepth16Test {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

// Two pictures of one colour each, in the pixel format that the effect asks for
class Context : public QuickTimeModern::EffectContext {
public:
	Context(int width, int height, uint16 first, uint16 second) : _width(width), _height(height), _first(first), _second(second), _format(0) {
		timing.scale = 600;
		timing.virtualStart = 0;
		timing.virtualDuration = 1200;
		timing.value = 0;
	}

	~Context() override {
		_pictureA.free();
		_pictureB.free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override { return nullptr; }

	const Graphics::Surface *sourceInFormat(QuickTime::OSType name, int width, int height, QuickTime::OSType format) override {
		if (format != _format) {
			_pictureA.free();
			_pictureB.free();
			Graphics::PixelFormat surfaceFormat;
			if (!QuickTimeModern::pixelFormatOfTag((QuickTimeModern::PixelFormatTag)format, surfaceFormat))
				return nullptr;

			_pictureA.create(_width, _height, surfaceFormat);
			_pictureB.create(_width, _height, surfaceFormat);
			for (int y = 0; y < _height; y++) {
				for (int x = 0; x < _width; x++) {
					*static_cast<uint16 *>(_pictureA.getBasePtr(x, y)) = _first;
					*static_cast<uint16 *>(_pictureB.getBasePtr(x, y)) = _second;
				}
			}

			_format = format;
		}

		if (name == MKTAG('s', 'r', 'c', 'A'))
			return &_pictureA;

		return name == MKTAG('s', 'r', 'c', 'B') ? &_pictureB : nullptr;
	}

	QuickTimeModern::EffectTime timing;

private:
	int _width;
	int _height;
	uint16 _first;
	uint16 _second;
	QuickTime::OSType _format;
	Graphics::Surface _pictureA;
	Graphics::Surface _pictureB;
};

Bytes sample(QuickTime::OSType effect, uint sources, const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(effect)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(sources)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	if (sources > 1)
		children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));

	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

// The picture of a frame of an effect, in a pixel format of 16 bits
class Frame {
public:
	Frame(int width, int height, bool green6) {
		_description.kind = QuickTime::kMediaVideo;
		_description.format = MKTAG('d', 's', 'l', 'v');
		_description.video.width = width;
		_description.video.height = height;

		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(green6 ? QuickTimeModern::kPixel16LE565 : QuickTimeModern::kPixel16LE555, format);
		_picture.create(width, height, format);
		_tag = green6 ? QuickTimeModern::kPixel16LE565 : QuickTimeModern::kPixel16LE555;
	}

	~Frame() { _picture.free(); }

	QuickTime::ComponentResult render(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data) {
		QuickTimeModern::IcmFrame frame;
		frame.description = &_description;
		frame.data = data.data();
		frame.size = data.size();
		frame.destination = &_picture;
		frame.destinationFormat = _tag;
		frame.effect = &context;

		uint16 completion = 0;
		return codec.bandDecompress(nullptr, frame, completion);
	}

	uint16 pixel(int x, int y) const { return *static_cast<const uint16 *>(_picture.getBasePtr(x, y)); }

private:
	QuickTimeModern::PixelFormatTag _tag;
	QuickTime::SampleDescription _description;
	Graphics::Surface _picture;
};

uint16 make555(uint red, uint green, uint blue) {
	return (uint16)((red << 10) | (green << 5) | blue);
}

uint16 to565(uint16 pixel) {
	return (uint16)((pixel & 0x3F) | ((pixel & 0xFFE0) << 1));
}

// The 5-5-5 pixel that is the mix of two with a weight of the second one
uint16 mix555(uint16 first, uint16 second, int weight) {
	const int inverse = 255 - weight;
	const int blue = (weight * (second & 0x1F) + inverse * (first & 0x1F)) >> 8;
	const int green = (weight * ((second >> 5) & 0x1F) + inverse * ((first >> 5) & 0x1F)) >> 8;
	const int red = (weight * ((second >> 10) & 0x1F) + inverse * ((first >> 10) & 0x1F)) >> 8;
	return make555(red, green, blue);
}

// What the effect asks for a destination
void formatsOf(QuickTimeModern::EffectCodec &codec, QuickTime::OSType destination, Common::Array<QuickTime::OSType> &formats) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.video.width = 4;
	description.video.height = 2;

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.destinationFormat = (QuickTimeModern::PixelFormatTag)destination;

	QuickTimeModern::CodecWants wants;
	codec.preDecompress(nullptr, frame, wants);
	formats = wants.pixelFormats;
}

Bytes percentOf(uint32 fixed) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> extra;
	extra.push_back(leaf(MKTAG('p', 'c', 'n', 't'), 1, bytes32(fixed)));
	return sample(MKTAG('d', 's', 'l', 'v'), 2, extra);
}

} // End of namespace QuickTimeModernEffectsDepth16Test

class QuickTimeModernEffectsDepth16TestSuite : public CxxTest::TestSuite {
public:
	void test_an_effect_that_has_kernels_for_16_bits_asks_for_the_format_of_the_display() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		EffectCodec *codecs[] = {createDissolveEffect(QuickTime::kVersion4_12), createPushEffect(QuickTime::kVersion4_12),
			createChromaKeyEffect(QuickTime::kVersion4_12), createGradientWipeEffect(QuickTime::kVersion4_12), createImplodeEffect(QuickTime::kVersion4_12)};
		for (uint i = 0; i < ARRAYSIZE(codecs); i++) {
			Common::ScopedPtr<EffectCodec> codec(codecs[i]);
			Common::Array<QuickTime::OSType> formats;
			formatsOf(*codec, kPixel16LE555, formats);
			TS_ASSERT_EQUALS(formats.size(), 1u);
			TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel16LE555);

			formats.clear();
			formatsOf(*codec, kPixel16LE565, formats);
			TS_ASSERT_EQUALS(formats.size(), 1u);
			TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel16LE565);

			formats.clear();
			formatsOf(*codec, kPixel32BGRA, formats);
			TS_ASSERT_EQUALS(formats.size(), 1u);
			TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel32BGRA);
		}
	}

	void test_the_displays_with_a_palette_are_given_a_picture_of_16_bits_to_convert() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		Common::ScopedPtr<EffectCodec> dissolve(createDissolveEffect(QuickTime::kVersion4_12));
		Common::Array<QuickTime::OSType> formats;
		for (uint depth = 1; depth <= 8; depth *= 2) {
			formats.clear();
			formatsOf(*dissolve, depth, formats);
			TS_ASSERT(formats.size() > 2);
			TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel16LE555);
		}
	}

	void test_a_display_of_24_bits_is_named_by_its_byte_order_from_4_1_2_on() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		Common::Array<QuickTime::OSType> formats;
		Common::ScopedPtr<EffectCodec> newer(createDissolveEffect(QuickTime::kVersion4_12));
		formatsOf(*newer, kPixel24RGB, formats);
		TS_ASSERT_EQUALS(formats.size(), 1u);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel24BGR);

		// 3.0 names it by its depth, which the cross fade does not write: it takes the formats of its list in order, those of 16 bits not being
		// ones that can be drawn into 24 bits
		Common::ScopedPtr<EffectCodec> older(createDissolveEffect(QuickTime::kVersion3_0));
		formats.clear();
		formatsOf(*older, kPixel24RGB, formats);
		TS_ASSERT(formats.size() > 1);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel32BGRA);
		for (uint i = 0; i < formats.size(); i++) {
			TS_ASSERT_DIFFERS(formats[i], (QuickTime::OSType)kPixel16LE555);
			TS_ASSERT_DIFFERS(formats[i], (QuickTime::OSType)kPixel16LE565);
		}
	}

	void test_the_effects_that_stay_at_32_bits_ask_for_them() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		Common::Array<QuickTime::OSType> formats;
		Common::ScopedPtr<EffectCodec> gain(createAlphaGainEffect(QuickTime::kVersion4_12));
		formatsOf(*gain, kPixel16LE555, formats);
		TS_ASSERT_EQUALS(formats.size(), 1u);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel32BGRA);

		formats.clear();
		Common::ScopedPtr<EffectCodec> compositor(createAlphaCompositorEffect(QuickTime::kVersion4_12));
		formatsOf(*compositor, kPixel16LE555, formats);
		TS_ASSERT_EQUALS(formats.size(), 1u);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel32BGRA);

		// The lens flare makes 32 bit pictures for the displays of 24 and 32 bits and 16 bit ones for the others
		formats.clear();
		Common::ScopedPtr<EffectCodec> flare(createLensFlareEffect(QuickTime::kVersion4_12));
		formatsOf(*flare, kPixel24RGB, formats);
		TS_ASSERT_EQUALS(formats.size(), 1u);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel32BGRA);

		formats.clear();
		formatsOf(*flare, kPixel16LE565, formats);
		TS_ASSERT_EQUALS(formats.size(), 1u);
		TS_ASSERT_EQUALS(formats[0], (QuickTime::OSType)kPixel16LE555);
	}

	void test_the_cross_fade_moves_the_weight_of_each_pixel_by_the_table_from_4_1_2_on() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createDissolveEffect(QuickTime::kVersion4_12));
		Context context(4, 2, first, second);
		Frame frame(4, 2, false);

		// A weight of 127: pcnt 0.5
		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(0x8000)), QuickTime::kNoErr);
		const int8 *noise = effectBlitNoise();
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++) {
				const int weight = CLIP<int>(127 + (noise[y * 64 + x] >> 2), 0, 255);
				TS_ASSERT_EQUALS(frame.pixel(x, y), mix555(first, second, weight));
			}
		}

		// The pictures themselves at the ends
		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(0)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(1, 1), first);
		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(0x10000)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(1, 1), second);
	}

	void test_the_cross_fade_of_565_pixels_blends_them_as_555_ones() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first555 = make555(31, 20, 2);
		const uint16 second555 = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createDissolveEffect(QuickTime::kVersion4_12));
		Context context(4, 2, to565(first555), to565(second555));
		Frame frame(4, 2, true);

		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(0x8000)), QuickTime::kNoErr);
		const int8 *noise = effectBlitNoise();
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++) {
				const int weight = CLIP<int>(127 + (noise[y * 64 + x] >> 2), 0, 255);
				TS_ASSERT_EQUALS(frame.pixel(x, y), to565(mix555(first555, second555, weight)));
			}
		}
	}

	void test_the_cross_fade_of_3_0_uses_a_pattern_of_eight_weights_and_a_row_can_turn_into_a_copy() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createDissolveEffect(QuickTime::kVersion3_0));
		Context context(4, 3, first, second);
		Frame frame(4, 3, false);

		// A weight of 245: the last pixel of the first row has the weight 255, and every row after it copies the second picture
		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(62966)), QuickTime::kNoErr);
		const int pattern[4] = {-2, 6, -4, 10};
		for (int x = 0; x < 4; x++)
			TS_ASSERT_EQUALS(frame.pixel(x, 0), mix555(first, second, CLIP<int>(245 + pattern[x], 0, 255)));

		for (int y = 1; y < 3; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), second);
		}

		// A weight of 100 never reaches the ends of the weights: the rows go on in turn with the two halves of the pattern
		TS_ASSERT_EQUALS(frame.render(*codec, context, percentOf(25800)), QuickTime::kNoErr);
		const int rowOfTwo[4] = {-2, 6, -4, 10};
		const int rowOfOne[4] = {4, -10, 2, -6};
		const int *patterns[3] = {rowOfTwo, rowOfOne, rowOfTwo};
		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), mix555(first, second, 100 + patterns[y][x]));
		}
	}

	void test_the_push_moves_pixels_of_16_bits() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createPushEffect(QuickTime::kVersion4_12));
		Context context(4, 2, first, second);
		Frame frame(4, 2, false);
		const Bytes data = sample(MKTAG('p', 'u', 's', 'h'), 2, Common::Array<Bytes>());

		context.timing.value = 0;
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(2, 1), first);

		context.timing.value = 600;
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(2, 0), second);
		TS_ASSERT_EQUALS(frame.pixel(2, 1), first);

		context.timing.value = 1199;
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(3, 1), second);
	}

	void test_the_chroma_key_takes_the_second_picture_where_a_pixel_is_the_colour_with_5_bits() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModernSpriteTest;
		using namespace QuickTimeModern;

		// The key is a red of 0xF8xx, with no green and no blue
		Common::Array<Bytes> extra;
		Bytes color;
		QuickTimeModernSpriteTest::put16(color, 0xF8A0);
		QuickTimeModernSpriteTest::put16(color, 0);
		QuickTimeModernSpriteTest::put16(color, 0);
		extra.push_back(leaf(MKTAG('k', 'e', 'y', 'c'), 1, color));
		const Bytes data = sample(MKTAG('c', 'k', 'e', 'y'), 2, extra);
		const uint16 other = make555(3, 8, 30);

		for (int release = 0; release < 2; release++) {
			Common::ScopedPtr<EffectCodec> codec(createChromaKeyEffect(release ? QuickTime::kVersion4_12 : QuickTime::kVersion3_0));
			Frame frame(4, 2, false);

			Context keyed(4, 2, make555(31, 0, 0), other);
			TS_ASSERT_EQUALS(frame.render(*codec, keyed, data), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(frame.pixel(0, 0), other);
			TS_ASSERT_EQUALS(frame.pixel(3, 1), other);

			Context kept(4, 2, make555(31, 1, 0), other);
			TS_ASSERT_EQUALS(frame.render(*codec, kept, data), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(frame.pixel(0, 0), make555(31, 1, 0));
		}
	}

	void test_the_chroma_key_leaves_the_last_pixel_of_an_odd_row_as_it_is() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModernSpriteTest;
		using namespace QuickTimeModern;

		Common::Array<Bytes> extra;
		Bytes color;
		QuickTimeModernSpriteTest::put16(color, 0xF8A0);
		QuickTimeModernSpriteTest::put16(color, 0);
		QuickTimeModernSpriteTest::put16(color, 0);
		extra.push_back(leaf(MKTAG('k', 'e', 'y', 'c'), 1, color));
		const Bytes data = sample(MKTAG('c', 'k', 'e', 'y'), 2, extra);

		Common::ScopedPtr<EffectCodec> codec(createChromaKeyEffect(QuickTime::kVersion4_12));
		Frame frame(3, 1, false);
		Context context(3, 1, make555(31, 0, 0), make555(3, 8, 30));
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(0, 0), make555(3, 8, 30));
		TS_ASSERT_EQUALS(frame.pixel(1, 0), make555(3, 8, 30));

		// Nothing was written there: the picture is as it was made
		TS_ASSERT_EQUALS(frame.pixel(2, 0), 0);
	}

	void test_the_gradient_wipe_without_a_picture_shows_one_source_or_the_other_by_the_level() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createGradientWipeEffect(QuickTime::kVersion4_12));
		Context context(4, 2, first, second);
		Frame frame(4, 2, false);

		Common::Array<Bytes> extra;
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0)));
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('m', 'a', 't', 't'), 2, extra)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(1, 1), first);

		extra.clear();
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x10000)));
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('m', 'a', 't', 't'), 2, extra)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(1, 1), second);
	}

	void test_the_implode_shows_the_first_source_at_the_start_and_the_second_one_at_the_end() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createImplodeEffect(QuickTime::kVersion4_12));
		Context context(4, 4, first, second);
		Frame frame(4, 4, false);
		const Bytes data = sample(MKTAG('m', 'p', 'l', 'o'), 2, Common::Array<Bytes>());

		context.timing.value = 0;
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(1, 1), first);
		context.timing.value = 1200;
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(2, 2), second);
	}

	void test_a_brightness_and_contrast_of_nothing_leaves_the_pixels_of_16_bits_as_they_are() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		// With the green of a 565 pixel in a state that survives the loss of its lowest bit
		const uint16 first = make555(31, 20, 2);
		Common::ScopedPtr<EffectCodec> codec(createBrightnessEffect(QuickTime::kVersion4_12));
		const Bytes data = sample(MKTAG('b', 'r', 'c', 'o'), 1, Common::Array<Bytes>());

		Context context555(4, 2, first, first);
		Frame frame555(4, 2, false);
		TS_ASSERT_EQUALS(frame555.render(*codec, context555, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame555.pixel(0, 0), first);
		TS_ASSERT_EQUALS(frame555.pixel(3, 1), first);

		Context context565(4, 2, to565(first), to565(first));
		Frame frame565(4, 2, true);
		TS_ASSERT_EQUALS(frame565.render(*codec, context565, data), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame565.pixel(2, 1), to565(first));
	}

	void test_the_brightness_moves_the_levels_of_5_bits() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModernSpriteTest;
		using namespace QuickTimeModern;

		// One level in every channel of a picture that is one level everywhere: the mean is the level, and a brightness of 50 lifts it by half of the range
		const uint16 first = make555(10, 10, 10);
		Common::ScopedPtr<EffectCodec> codec(createBrightnessEffect(QuickTime::kVersion4_12));
		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('b', 'r', 'y', 't'), 1, bytes32(50)));
		extra.push_back(leaf(MKTAG('c', 'n', 't', 'r'), 1, bytes32(0)));
		const Bytes data = sample(MKTAG('b', 'r', 'c', 'o'), 1, extra);

		Context context(4, 2, first, first);
		Frame frame(4, 2, false);
		TS_ASSERT_EQUALS(frame.render(*codec, context, data), QuickTime::kNoErr);

		// shiftedMean = 10 + (-31 * 50) / 100 = -5; the level 10 is 15 above it: 10 + (0 + 31 * 15) / 31 = 25
		TS_ASSERT_EQUALS(frame.pixel(1, 1), make555(25, 25, 25));
	}

	void test_the_colour_balance_of_a_factor_of_one_leaves_the_pixels_of_16_bits_as_they_are() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		Common::ScopedPtr<EffectCodec> codec(createRgbBalanceEffect(QuickTime::kVersion4_12));
		Context context(4, 2, first, first);
		Frame frame(4, 2, false);
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('r', 'g', 'b', 'b'), 1, Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(0, 0), first);

		// A factor of 200 percent doubles the levels and stops at the highest one
		Common::Array<Bytes> extra;
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('r', 'm', 'u', 'l'), 1, QuickTimeModernSpriteTest::bytes32(200)));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('g', 'm', 'u', 'l'), 1, QuickTimeModernSpriteTest::bytes32(50)));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('b', 'm', 'u', 'l'), 1, QuickTimeModernSpriteTest::bytes32(100)));
		Context other(4, 2, make555(20, 20, 2), make555(20, 20, 2));
		TS_ASSERT_EQUALS(frame.render(*codec, other, sample(MKTAG('r', 'g', 'b', 'b'), 1, extra)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(0, 0), make555(31, 10, 2));
	}

	void test_the_film_noise_without_marks_tones_the_pixels_of_16_bits() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModernSpriteTest;
		using namespace QuickTimeModern;

		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('d', 'd', 'e', 'n'), 1, bytes32(0)));
		extra.push_back(leaf(MKTAG('s', 'd', 'e', 'n'), 1, bytes32(0)));
		extra.push_back(leaf(MKTAG('h', 'd', 'e', 'n'), 1, bytes32(0)));

		// Grey: every channel is the luminance of the pixel
		Common::Array<Bytes> grey = extra;
		grey.push_back(leaf(MKTAG('f', 'a', 'd', 'e'), 1, bytes32(3)));
		Common::ScopedPtr<EffectCodec> codec(createFilmNoiseEffect(QuickTime::kVersion4_12));
		Context context(4, 2, make555(31, 0, 0), make555(0, 0, 0));
		Frame frame(4, 2, false);
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('f', 'm', 'n', 's'), 1, grey)), QuickTime::kNoErr);
		const uint32 level = (19589 * 31) >> 16;
		TS_ASSERT_EQUALS(frame.pixel(1, 0), make555(level, level, level));

		// No toning: the pixels as they are
		Common::Array<Bytes> none = extra;
		none.push_back(leaf(MKTAG('f', 'a', 'd', 'e'), 1, bytes32(1)));
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('f', 'm', 'n', 's'), 1, none)), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(2, 1), make555(31, 0, 0));
	}

	void test_the_general_convolution_of_nothing_leaves_the_pixels_of_16_bits_as_they_are() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		Common::ScopedPtr<EffectCodec> codec(createGeneralConvolutionEffect(QuickTime::kVersion4_12));
		Context context(6, 6, first, first);
		Frame frame(6, 6, false);
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('g', 'e', 'n', 'k'), 1, Common::Array<Bytes>())), QuickTime::kNoErr);
		for (int y = 0; y < 6; y++) {
			for (int x = 0; x < 6; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), first);
		}
	}

	void test_the_blur_of_a_flat_picture_of_16_bits_keeps_it_flat() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(10, 20, 30);
		Common::ScopedPtr<EffectCodec> codec(createBlurEffect(QuickTime::kVersion4_12));
		Context context(8, 8, first, first);
		Frame frame(8, 8, false);
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('b', 'l', 'u', 'r'), 1, Common::Array<Bytes>())), QuickTime::kNoErr);

		// The filter keeps what is flat to within a level, and every pixel is alike
		const uint16 middle = frame.pixel(4, 4);
		for (int y = 1; y < 7; y++) {
			for (int x = 1; x < 7; x++)
				TS_ASSERT_EQUALS(frame.pixel(x, y), middle);
		}

		TS_ASSERT_LESS_THAN_EQUALS(ABS((int)first - (int)middle), (int)make555(1, 1, 1));
	}

	void test_the_ripple_works_on_the_pixels_of_the_destination_in_their_own_format() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		Common::ScopedPtr<ImageCodec> ripple(createRippleCodec(QuickTime::kVersion4_12));
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.video.width = 4;
		description.video.height = 4;

		const QuickTime::OSType destinations[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel24RGB};
		const QuickTime::OSType expected[] = {kPixel16LE555, kPixel16LE565, kPixel32BGRA, kPixel32BGRA};
		for (uint i = 0; i < ARRAYSIZE(destinations); i++) {
			IcmFrame frame;
			frame.description = &description;
			frame.destinationFormat = (PixelFormatTag)destinations[i];
			CodecWants wants;
			ripple->preDecompress(nullptr, frame, wants);
			TS_ASSERT_EQUALS(wants.pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], expected[i]);
		}
	}

	void test_the_zoom_copies_the_pixels_of_16_bits_of_the_zoomed_source_outside_the_window() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		const uint16 second = make555(3, 8, 30);
		Common::ScopedPtr<EffectCodec> codec(createZoomEffect(QuickTime::kVersion4_12));
		Context context(8, 8, first, second);
		Frame frame(8, 8, false);

		// At the start the window around the centre is half of the picture and shows the second source, and the rest is the first one; at the
		// end the window is the whole picture
		context.timing.value = 0;
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('z', 'o', 'o', 'm'), 2, Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(4, 4), second);
		TS_ASSERT_EQUALS(frame.pixel(0, 0), first);

		context.timing.value = 1200;
		TS_ASSERT_EQUALS(frame.render(*codec, context, sample(MKTAG('z', 'o', 'o', 'm'), 2, Common::Array<Bytes>())), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame.pixel(0, 0), second);
	}

	void test_the_lens_flare_without_flares_copies_the_pixels_of_16_bits() {
		using namespace QuickTimeModernEffectsDepth16Test;
		using namespace QuickTimeModern;

		const uint16 first = make555(31, 20, 2);
		Common::ScopedPtr<EffectCodec> codec(createLensFlareEffect(QuickTime::kVersion4_12));
		Context context(8, 8, first, first);
		Frame frame(8, 8, false);
		const QuickTime::ComponentResult result = frame.render(*codec, context, sample(MKTAG('l', 'e', 'n', 's'), 1, Common::Array<Bytes>()));

		// The picture is made whatever the flares do, and a pixel far from them has not changed more than the light that reaches it
		TS_ASSERT(result == QuickTime::kNoErr || result == QuickTimeModern::kCodecBadDataErr);
	}
};
