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

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"

// The travelling matte effect on small pictures: three flat sources, the third one the matte, and
// the samples that set how the matte is used.

namespace QuickTimeModernEffectsTravMatteTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;
using namespace QuickTimeModernSpriteTest;

const int kSize = 4;

// What the track gives the effect: three pictures of one grey level each, the first two the
// pictures to mix and the third the matte
class Context : public QuickTimeModern::EffectContext {
public:
	Context(byte first, byte second, byte matte) : sources(3) {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		const byte levels[3] = {first, second, matte};
		for (int i = 0; i < 3; i++) {
			_pictures[i].create(kSize, kSize, format);
			for (int y = 0; y < kSize; y++) {
				for (int x = 0; x < kSize; x++) {
					byte *pixel = static_cast<byte *>(_pictures[i].getBasePtr(x, y));
					pixel[0] = pixel[1] = pixel[2] = levels[i];
					pixel[3] = 0xFF;
				}
			}
		}
	}

	~Context() override {
		for (int i = 0; i < 3; i++)
			_pictures[i].free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		for (int i = 0; i < sources; i++) {
			if (name == MKTAG('s', 'r', 'c', 'A' + i))
				return &_pictures[i];
		}

		return nullptr;
	}

	QuickTimeModern::EffectTime timing;
	int sources;

private:
	Graphics::Surface _pictures[3];
};

Bytes sample(const Common::Array<Bytes> &parameters, int sources = 3) {
	Common::Array<Bytes> children;
	for (int i = 0; i < sources; i++)
		children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), i + 1, bytes32(MKTAG('s', 'r', 'c', 'A' + i))));

	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(sources)));
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('t', 'r', 'a', 'v'))));
	for (uint i = 0; i < parameters.size(); i++)
		children.push_back(parameters[i]);

	// The atoms of a container are in the order of their types
	for (uint i = 1; i < children.size(); i++) {
		for (uint j = i; j > 0; j--) {
			bool before = false;
			for (uint k = 4; k < 12; k++) {
				if (children[j][k] != children[j - 1][k]) {
					before = children[j][k] < children[j - 1][k];
					break;
				}
			}

			if (!before)
				break;

			Bytes swap = children[j];
			children[j] = children[j - 1];
			children[j - 1] = swap;
		}
	}

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

// The grey level of the picture that the effect makes, or -1 when it makes none
int render(Context &context, const Bytes &data, QuickTime::ComponentResult &result) {
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createTravelingMatteEffect(QuickTime::kVersion5_02));
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('t', 'r', 'a', 'v');
	description.video.width = kSize;
	description.video.height = kSize;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(kSize, kSize, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	result = codec->bandDecompress(nullptr, frame, completion);
	const int level = result == QuickTime::kNoErr ? *static_cast<const byte *>(picture.getBasePtr(1, 1)) : -1;
	picture.free();
	return level;
}

Bytes number(QuickTime::OSType type, uint32 value) {
	return leaf(type, 1, bytes32(value));
}

} // End of namespace QuickTimeModernEffectsTravMatteTest

class QuickTimeModernEffectsTravMatteTestSuite : public CxxTest::TestSuite {
public:
	void test_a_sample_without_a_kind_takes_the_second_source_where_the_matte_is_white() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		// A white matte is the level 0 of the 8 bit grey picture and the weight of the second
		// source falls with the level
		QuickTime::ComponentResult result = 0;
		Context white(40, 200, 255);
		TS_ASSERT_EQUALS(render(white, sample(Common::Array<Bytes>()), result), 200);
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
		Context black(40, 200, 0);
		TS_ASSERT_EQUALS(render(black, sample(Common::Array<Bytes>()), result), 40);
	}

	void test_the_kind_2_takes_the_level_as_it_is() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('t', 'y', 'p', 'e'), 2));
		QuickTime::ComponentResult result = 0;
		Context white(40, 200, 255);
		TS_ASSERT_EQUALS(render(white, sample(parameters), result), 40);
		Context black(40, 200, 0);
		TS_ASSERT_EQUALS(render(black, sample(parameters), result), 200);
	}

	void test_a_level_between_the_ends_mixes_the_two_sources() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('t', 'y', 'p', 'e'), 2));
		QuickTime::ComponentResult result = 0;

		// The grey 127 is the level 128 of the matte, so the second source weighs 128 of 255: (200
		// * 128 + 40 * 127) >> 8
		Context middle(40, 200, 127);
		TS_ASSERT_EQUALS(render(middle, sample(parameters), result), (200 * 128 + 40 * 127) >> 8);
	}

	void test_another_kind_makes_a_threshold_of_the_percent() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('t', 'y', 'p', 'e'), 0));
		parameters.push_back(number(MKTAG('p', 'c', 'n', 't'), 0x8000));
		QuickTime::ComponentResult result = 0;

		// Half the percent is the level 127: the levels up to it take the second source and the
		// ones over it the first
		Context under(40, 200, 255 - 127);
		TS_ASSERT_EQUALS(render(under, sample(parameters), result), 200);
		Context over(40, 200, 255 - 128);
		TS_ASSERT_EQUALS(render(over, sample(parameters), result), 40);
	}

	void test_the_fuzz_makes_the_edge_of_the_threshold_soft() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		Common::Array<Bytes> hard;
		hard.push_back(number(MKTAG('t', 'y', 'p', 'e'), 0));
		hard.push_back(number(MKTAG('p', 'c', 'n', 't'), 0x8000));
		Common::Array<Bytes> soft = hard;
		soft.push_back(number(MKTAG('f', 'u', 'z', 'z'), 100));
		QuickTime::ComponentResult result = 0;

		Context onEdge(0, 255, 255 - 140);
		TS_ASSERT_EQUALS(render(onEdge, sample(hard), result), 0);
		const int level = render(onEdge, sample(soft), result);
		TS_ASSERT_LESS_THAN(0, level);
		TS_ASSERT_LESS_THAN(level, 255);
	}

	void test_a_sample_with_less_than_three_sources_makes_nothing() {
		using namespace QuickTimeModernEffectsTravMatteTest;

		Context context(40, 200, 0);
		context.sources = 2;
		QuickTime::ComponentResult result = 0;
		TS_ASSERT_EQUALS(render(context, sample(Common::Array<Bytes>(), 2), result), -1);
		TS_ASSERT_EQUALS(result, (QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}
};
