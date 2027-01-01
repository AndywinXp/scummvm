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

// Samples whose sources are effects of their own, and samples that name another effect than the
// codec that draws them: the original draws a picture from raw sources only and takes the effect
// from the codec, not from the sample.

namespace QuickTimeModernEffectsNestedTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;
using namespace QuickTimeModernSpriteTest;

class Context : public QuickTimeModern::EffectContext {
public:
	Context() {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		timing.value = 600;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_pictures[0].create(2, 2, format);
		_pictures[1].create(2, 2, format);
		for (int i = 0; i < 2; i++) {
			for (int y = 0; y < 2; y++) {
				for (int x = 0; x < 2; x++) {
					byte *pixel = static_cast<byte *>(_pictures[i].getBasePtr(x, y));
					pixel[0] = pixel[1] = pixel[2] = i ? 200 : 40;
					pixel[3] = 0xFF;
				}
			}
		}
	}

	~Context() override {
		_pictures[0].free();
		_pictures[1].free();
	}

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		if (name == MKTAG('s', 'r', 'c', 'A'))
			return &_pictures[0];

		return name == MKTAG('s', 'r', 'c', 'B') ? &_pictures[1] : nullptr;
	}

	QuickTimeModern::EffectTime timing;

private:
	Graphics::Surface _pictures[2];
};

Bytes source(int32 id, const char *name) {
	return leaf(MKTAG('s', 'r', 'c', ' '), id, bytes32(MKTAG(name[0], name[1], name[2], name[3])));
}

// The sample of a dissolve whose first source is the one given and whose second one is the picture
// B
Bytes sample(const Bytes &first, uint32 what) {
	Common::Array<Bytes> children;
	children.push_back(first);
	children.push_back(source(2, "srcB"));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(what)));
	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

QuickTime::ComponentResult render(const Bytes &data, int &level) {
	Context context;
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createDissolveEffect(QuickTime::kVersion4_12));
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('d', 's', 'l', 'v');
	description.video.width = 2;
	description.video.height = 2;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(2, 2, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	const QuickTime::ComponentResult result = codec->bandDecompress(nullptr, frame, completion);
	level = *static_cast<const byte *>(picture.getBasePtr(0, 0));
	picture.free();
	return result;
}

} // End of namespace QuickTimeModernEffectsNestedTest

class QuickTimeModernEffectsNestedTestSuite : public CxxTest::TestSuite {
public:
	void test_the_sources_of_raw_pictures_make_the_picture() {
		using namespace QuickTimeModernEffectsNestedTest;

		int level = 0;
		TS_ASSERT_EQUALS(render(sample(source(1, "srcA"), MKTAG('d', 's', 'l', 'v')), level), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(level, (40 * 128 + 200 * 127) >> 8);
	}

	void test_a_source_that_is_an_effect_of_its_own_makes_nothing() {
		using namespace QuickTimeModernEffectsNestedTest;

		Common::Array<Bytes> nested;
		nested.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('b', 'r', 'c', 'o'))));
		nested.push_back(source(1, "srcA"));
		int level = 0;
		TS_ASSERT_EQUALS(render(sample(node(MKTAG('s', 'r', 'c', ' '), 1, nested), MKTAG('d', 's', 'l', 'v')), level),
			(QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}

	void test_a_source_that_is_an_effect_of_effects_makes_nothing() {
		using namespace QuickTimeModernEffectsNestedTest;

		Common::Array<Bytes> inner;
		inner.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('s', 'o', 'l', 'r'))));
		inner.push_back(source(1, "srcA"));
		Common::Array<Bytes> nested;
		nested.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('b', 'r', 'c', 'o'))));
		nested.push_back(node(MKTAG('s', 'r', 'c', ' '), 1, inner));
		int level = 0;
		TS_ASSERT_EQUALS(render(sample(node(MKTAG('s', 'r', 'c', ' '), 1, nested), MKTAG('d', 's', 'l', 'v')), level),
			(QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}

	void test_the_effect_that_the_sample_names_does_not_choose_the_codec() {
		using namespace QuickTimeModernEffectsNestedTest;

		int level = 0;
		TS_ASSERT_EQUALS(render(sample(source(1, "srcA"), MKTAG('g', 'e', 'f', 'f')), level), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(level, (40 * 128 + 200 * 127) >> 8);
	}
};
