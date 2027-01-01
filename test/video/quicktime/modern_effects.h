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

// The effect codecs: what a frame of an effect makes of its sources, with the sources and the time of the frame given by the test.

class QuickTimeModernEffectsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSpriteTest::Bytes Bytes;

	// What the track of an effect gives to the codec: two pictures of one colour and a time
	class Context : public QuickTimeModern::EffectContext {
	public:
		Context() : second(true) {
			timing.scale = 600;
			timing.virtualStart = 0;
			timing.virtualDuration = 1200;
			timing.value = 0;
			Graphics::PixelFormat format;
			QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
			makePicture(_first, format, 0x10, 0x20, 0xF0);
			makePicture(_second, format, 0xF0, 0x80, 0x00);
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
		bool second;

	private:
		Graphics::Surface _first;
		Graphics::Surface _second;

		static void makePicture(Graphics::Surface &picture, const Graphics::PixelFormat &format, byte blue, byte green, byte red) {
			picture.create(4, 2, format);
			for (int y = 0; y < 2; y++) {
				for (int x = 0; x < 4; x++) {
					byte *pixel = static_cast<byte *>(picture.getBasePtr(x, y));
					pixel[0] = blue;
					pixel[1] = green;
					pixel[2] = red;
					pixel[3] = 0;
				}
			}
		}
	};

	// The sample of an effect with two sources and the atoms that the test adds
	static Bytes sample(const QuickTime::OSType effect, uint sources, const Common::Array<Bytes> &extra) {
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

	// Run a frame of the effect and answer a pixel of its picture; the error comes out in result
	static uint32 render(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data, QuickTime::ComponentResult &result, int x = 1, int y = 1) {
		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('d', 's', 'l', 'v');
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
		const uint32 pixel = *static_cast<const uint32 *>(picture.getBasePtr(x, y));
		picture.free();
		return pixel;
	}

	static uint32 pixelOf(byte blue, byte green, byte red) {
		return (uint32)blue | ((uint32)green << 8) | ((uint32)red << 16) | 0xFF000000u;
	}

public:
	void test_the_cross_fade_goes_from_the_first_source_to_the_second_over_the_sample() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('d', 's', 'l', 'v'), 2, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		// The weight of the second source is 255 times the part of the sample that is over, cut down; a weight of 0 shows the first source
		// as it is and a weight of 255 the second one
		context.timing.value = 0;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		context.timing.value = 300;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf((0x10 * 192 + 0xF0 * 63) >> 8, (0x20 * 192 + 0x80 * 63) >> 8, (0xF0 * 192) >> 8));

		context.timing.value = 600;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf((0x10 * 128 + 0xF0 * 127) >> 8, (0x20 * 128 + 0x80 * 127) >> 8, (0xF0 * 128) >> 8));

		context.timing.value = 1199;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf((0x10 * 1 + 0xF0 * 254) >> 8, (0x20 * 1 + 0x80 * 254) >> 8, (0xF0 * 1) >> 8));

		// A time past the end of the sample shows the second source as it is
		context.timing.value = 5000;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf(0xF0, 0x80, 0x00));
	}

	void test_the_time_is_counted_from_the_start_of_the_sample() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('d', 's', 'l', 'v'), 2, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		context.timing.virtualStart = 600;
		context.timing.virtualDuration = 600;
		context.timing.value = 900;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf((0x10 * 128 + 0xF0 * 127) >> 8, (0x20 * 128 + 0x80 * 127) >> 8, (0xF0 * 128) >> 8));
	}

	void test_a_percent_that_the_sample_gives_holds_for_the_whole_sample() {
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('p', 'c', 'n', 't'), 1, bytes32(0x8000)));
		const Bytes data = sample(MKTAG('d', 's', 'l', 'v'), 2, extra);
		QuickTime::ComponentResult result = 0;

		context.timing.value = 0;
		const uint32 early = render(*codec, context, data, result);
		context.timing.value = 1100;
		const uint32 late = render(*codec, context, data, result);
		TS_ASSERT_EQUALS(early, late);
		TS_ASSERT_EQUALS(early, pixelOf((0x10 * 128 + 0xF0 * 127) >> 8, (0x20 * 128 + 0x80 * 127) >> 8, (0xF0 * 128) >> 8));
	}

	void test_a_cross_fade_of_one_source_shows_it() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('d', 's', 'l', 'v'), 1, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		context.timing.value = 900;
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
	}

	void test_a_source_that_has_no_picture_leaves_nothing_to_draw() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		context.second = false;
		const Bytes data = sample(MKTAG('d', 's', 'l', 'v'), 2, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		render(*codec, context, data, result);
		TS_ASSERT_EQUALS(result, (QuickTime::ComponentResult)QuickTime::kCodecNothingToBlitErr);
	}

	void test_a_sample_that_is_not_a_container_is_refused() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
		Context context;
		Bytes data;
		for (uint i = 0; i < 20; i++)
			data.push_back(0xFF);

		QuickTime::ComponentResult result = 0;
		render(*codec, context, data, result);
		TS_ASSERT_EQUALS(result, (QuickTime::ComponentResult)QuickTimeModern::kCodecBadDataErr);
	}

	void test_the_push_moves_both_pictures_by_the_part_of_the_sample_that_is_over() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createPushEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('p', 'u', 's', 'h'), 2, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		// The picture is two rows high and the push goes down by default: at the start the first picture is whole, at the middle the last
		// row of the second picture is over the first row of the first one, at the end the second picture is whole
		context.timing.value = 0;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0x10, 0x20, 0xF0));

		context.timing.value = 600;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0x10, 0x20, 0xF0));

		context.timing.value = 1199;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0xF0, 0x80, 0x00));
	}

	void test_the_push_goes_the_way_that_from_says() {
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createPushEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('f', 'r', 'o', 'm'), 1, bytes32(4)));
		const Bytes data = sample(MKTAG('p', 'u', 's', 'h'), 2, extra);
		QuickTime::ComponentResult result = 0;

		// From the left the first picture goes to the right by half of its width and the second one comes in on its left
		context.timing.value = 600;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 0, 0), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 2, 0), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 3, 0), pixelOf(0x10, 0x20, 0xF0));
	}

	void test_the_slide_brings_the_second_picture_over_the_first() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSlideEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('s', 'l', 'i', 'd'), 2, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		context.timing.value = 0;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0x10, 0x20, 0xF0));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0x10, 0x20, 0xF0));

		// The first picture stays where it is and the second one slides over it from the top
		context.timing.value = 600;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 0), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0x10, 0x20, 0xF0));

		context.timing.value = 1199;
		TS_ASSERT_EQUALS(render(*codec, context, data, result, 1, 1), pixelOf(0xF0, 0x80, 0x00));
	}

	void test_the_solarize_turns_the_levels_above_the_threshold_back() {
		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSolarizeEffect(QuickTime::kVersion4_12));
		Context context;
		const Bytes data = sample(MKTAG('s', 'o', 'l', 'r'), 1, Common::Array<Bytes>());
		QuickTime::ComponentResult result = 0;

		// Blue and green are below the threshold of 128 and stay, red is above it and goes to 255 less itself
		TS_ASSERT_EQUALS(render(*codec, context, data, result), pixelOf(0x10, 0x20, 0x0F));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
	}

	void test_the_brightness_moves_the_levels_and_without_parameters_leaves_them() {
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createBrightnessEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;
		TS_ASSERT_EQUALS(render(*codec, context, sample(MKTAG('b', 'r', 'c', 'o'), 1, Common::Array<Bytes>()), result), pixelOf(0x10, 0x20, 0xF0));

		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('b', 'r', 'y', 't'), 1, bytes32(50)));
		extra.push_back(leaf(MKTAG('c', 'n', 't', 'r'), 1, bytes32(0)));
		TS_ASSERT_EQUALS(render(*codec, context, sample(MKTAG('b', 'r', 'c', 'o'), 1, extra), result), pixelOf(0x10 + 127, 0x20 + 127, 255));
	}

	// A chunk of a stream of vector shapes
	static Bytes shapeChunk(uint32 tag, const Bytes &data) {
		Bytes chunk;
		Bytes padded = data;
		while (padded.size() % 4)
			padded.push_back(0);

		QuickTimeModernSpriteTest::put32(chunk, 8 + padded.size());
		QuickTimeModernSpriteTest::put32(chunk, tag);
		QuickTimeModernSpriteTest::append(chunk, padded);
		return chunk;
	}

	// The path of one contour of points on the curve, in whole pixels
	static Bytes shapePath(const int (*points)[2], uint count) {
		Bytes path;
		QuickTimeModernSpriteTest::put32(path, 1);
		QuickTimeModernSpriteTest::put32(path, count);
		QuickTimeModernSpriteTest::put32(path, 0);
		for (uint i = 0; i < count; i++) {
			QuickTimeModernSpriteTest::put32(path, (uint32)points[i][0] << 16);
			QuickTimeModernSpriteTest::put32(path, (uint32)points[i][1] << 16);
		}

		return path;
	}

	void test_a_shape_of_the_curve_codec_fills_the_pixels_that_it_covers() {
		Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(QuickTime::kVersion4_12));
		const int rectangle[4][2] = {{2, 1}, {6, 1}, {6, 5}, {2, 5}};
		Bytes stream;
		Bytes color;
		QuickTimeModernSpriteTest::put16(color, 0xFFFF);
		QuickTimeModernSpriteTest::put16(color, 0xFFFF);
		QuickTimeModernSpriteTest::put16(color, 0);
		QuickTimeModernSpriteTest::put16(color, 0);
		QuickTimeModernSpriteTest::append(stream, shapeChunk(MKTAG('a', 'r', 'g', 'b'), color));
		QuickTimeModernSpriteTest::append(stream, shapeChunk(MKTAG('a', 'n', 't', 'i'), QuickTimeModernSpriteTest::bytes32(0)));
		QuickTimeModernSpriteTest::append(stream, shapeChunk(MKTAG('p', 'a', 't', 'h'), shapePath(rectangle, 4)));
		QuickTimeModernSpriteTest::put32(stream, 0);

		QuickTime::SampleDescription description;
		description.kind = QuickTime::kMediaVideo;
		description.format = MKTAG('p', 'a', 't', 'h');
		description.video.width = 8;
		description.video.height = 6;

		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		Graphics::Surface picture;
		picture.create(8, 6, format);
		picture.fillRect(Common::Rect(8, 6), 0xFFFFFFFFu);

		QuickTimeModern::IcmFrame frame;
		frame.description = &description;
		frame.data = stream.data();
		frame.size = stream.size();
		frame.destination = &picture;
		QuickTime::matrixIdentity(frame.matrix);

		uint16 completion = 0;
		TS_ASSERT_EQUALS(codec->bandDecompress(nullptr, frame, completion), QuickTime::kNoErr);

		for (int y = 0; y < 6; y++) {
			for (int x = 0; x < 8; x++) {
				const bool inside = x >= 2 && x < 6 && y >= 1 && y < 5;
				TS_ASSERT_EQUALS(*static_cast<const uint32 *>(picture.getBasePtr(x, y)), inside ? 0xFFFF0000u : 0xFFFFFFFFu);
			}
		}

		picture.free();
	}

	void test_the_effects_that_a_release_has_are_registered() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTimeModernMovieTest::Rig rig(versions[i]);
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('d', 's', 'l', 'v')));
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('p', 'u', 's', 'h')));
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('s', 'l', 'i', 'd')));
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('s', 'o', 'l', 'r')));
			TS_ASSERT_EQUALS(rig.runtime().icm().isEffectFormat(MKTAG('b', 'r', 'c', 'o')), versions[i] >= QuickTime::kVersion4_12);
			TS_ASSERT(!rig.runtime().icm().isEffectFormat(MKTAG('p', 'a', 't', 'h')));
			TS_ASSERT(!rig.runtime().icm().isEffectFormat(MKTAG('c', 'v', 'i', 'd')));
			TS_ASSERT(!rig.runtime().icm().isEffectFormat(MKTAG('z', 'z', 'z', 'z')));
		}
	}
};
