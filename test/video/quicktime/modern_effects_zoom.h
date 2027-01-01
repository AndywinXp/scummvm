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

// The zoom effect on small pictures of one colour each.

namespace QuickTimeModernEffectsZoomTest {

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
		makePicture(_first, format, 0x10, 0x20, 0xF0);
		makePicture(_second, format, 0xF0, 0x80, 0x00);
	}

	~Context() override {
		_first.free();
		_second.free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		return name == MKTAG('s', 'r', 'c', 'A') ? &_first : &_second;
	}

	QuickTimeModern::EffectTime timing;

private:
	Graphics::Surface _first;
	Graphics::Surface _second;

	static void makePicture(Graphics::Surface &picture, const Graphics::PixelFormat &format, byte blue, byte green, byte red) {
		picture.create(8, 4, format);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				byte *pixel = static_cast<byte *>(picture.getBasePtr(x, y));
				pixel[0] = blue;
				pixel[1] = green;
				pixel[2] = red;
				pixel[3] = 0;
			}
		}
	}
};

// The sample of the effect with two sources and the atoms that the test adds
Bytes sample(const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('z', 'o', 'o', 'm'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes number(QuickTime::OSType type, int32 value) {
	return QuickTimeModernSpriteTest::leaf(type, 1, QuickTimeModernSpriteTest::bytes32((uint32)value));
}

// The pixel in the corner of the picture of a frame; the error comes out in result
uint32 render(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data, QuickTime::ComponentResult &result) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('z', 'o', 'o', 'm');
	description.video.width = 8;
	description.video.height = 4;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(8, 4, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	result = codec.bandDecompress(nullptr, frame, completion);
	const uint32 pixel = *static_cast<const uint32 *>(picture.getBasePtr(0, 0));
	picture.free();
	return pixel;
}

uint32 pixelOf(byte blue, byte green, byte red) {
	return (uint32)blue | ((uint32)green << 8) | ((uint32)red << 16) | 0xFF000000u;
}

const int32 kOne = 0x10000;

} // End of namespace QuickTimeModernEffectsZoomTest

class QuickTimeModernEffectsZoomTestSuite : public CxxTest::TestSuite {
public:
	void test_a_zoom_that_is_over_shows_the_other_source() {
		using namespace QuickTimeModernEffectsZoomTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createZoomEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		// Once the effect is over the first variant has a window that is the whole picture and
		// shows the second source in it; the second variant has a window that is half the picture
		// around the centre and the corner is its zoomed second source
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('p', 'c', 'n', 't'), kOne));
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), result), pixelOf(0xF0, 0x80, 0x00));
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		extra.push_back(number(MKTAG('z', 'v', 'a', 'r'), 2));
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), result), pixelOf(0xF0, 0x80, 0x00));
	}

	void test_a_zoom_that_has_not_begun_shows_the_zoomed_source() {
		using namespace QuickTimeModernEffectsZoomTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createZoomEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('p', 'c', 'n', 't'), 0));
		extra.push_back(number(MKTAG('z', 'v', 'a', 'r'), 2));
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), result), pixelOf(0x10, 0x20, 0xF0));
	}

	void test_the_variants_that_only_scale_show_the_zoomed_source_everywhere() {
		using namespace QuickTimeModernEffectsZoomTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createZoomEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('p', 'c', 'n', 't'), kOne / 2));
		extra.push_back(number(MKTAG('z', 'v', 'a', 'r'), 5));
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), result), pixelOf(0x10, 0x20, 0xF0));
		extra[1] = number(MKTAG('z', 'v', 'a', 'r'), 6);
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), result), pixelOf(0xF0, 0x80, 0x00));
	}

	void test_a_parameter_that_is_not_a_number_stops_the_zoom() {
		using namespace QuickTimeModernEffectsZoomTest;
		using namespace QuickTimeModernSpriteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createZoomEffect(QuickTime::kVersion4_12));
		Context context;
		QuickTime::ComponentResult result = 0;

		Common::Array<Bytes> extra;
		extra.push_back(leaf(MKTAG('p', 'c', 'n', 't'), 1, bytes16(2)));
		render(*codec, context, sample(extra), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);
	}

	void test_the_zoom_is_there_from_the_fourth_release() {
		TS_ASSERT_EQUALS(registered(QuickTime::kVersion3_0), false);
		TS_ASSERT_EQUALS(registered(QuickTime::kVersion4_12), true);
		TS_ASSERT_EQUALS(registered(QuickTime::kVersion5_02), true);
	}

private:
	static bool registered(QuickTime::Version version) {
		QuickTimeModernMovieTest::Rig rig(version);
		return rig.runtime().icm().isEffectFormat(MKTAG('z', 'o', 'o', 'm'));
	}
};
