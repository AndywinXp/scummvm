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

// The brightness and contrast effect on a picture of two grey levels: what the atoms of the sample
// do to them and what they leave alone.

namespace QuickTimeModernEffectsBrightnessTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;
using namespace QuickTimeModernSpriteTest;

// What the track gives the effect: a picture two pixels wide of the level 64 and two of the level
// 192
class Context : public QuickTimeModern::EffectContext {
public:
	Context() {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_picture.create(4, 2, format);
		for (int y = 0; y < 2; y++) {
			for (int x = 0; x < 4; x++) {
				byte *pixel = static_cast<byte *>(_picture.getBasePtr(x, y));
				pixel[0] = pixel[1] = pixel[2] = x < 2 ? 64 : 192;
				pixel[3] = 0xFF;
			}
		}
	}

	~Context() override { _picture.free(); }

	const QuickTimeModern::EffectTime &frameTime() const override { return timing; }

	const Graphics::Surface *source(QuickTime::OSType name, int width, int height) override {
		return name == MKTAG('s', 'r', 'c', 'A') ? &_picture : nullptr;
	}

	QuickTimeModern::EffectTime timing;

private:
	Graphics::Surface _picture;
};

Bytes sample(const Common::Array<Bytes> &parameters) {
	Common::Array<Bytes> children;
	for (uint i = 0; i < parameters.size(); i++)
		children.push_back(parameters[i]);

	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(1)));
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('b', 'r', 'c', 'o'))));
	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

// The levels of the first pixel of the left half and of the right half of the picture that the
// effect makes
bool render(const Common::Array<Bytes> &parameters, int &low, int &high) {
	Context context;
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createBrightnessEffect(QuickTime::kVersion4_12));
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('b', 'r', 'c', 'o');
	description.video.width = 4;
	description.video.height = 2;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(4, 2, format);

	const Bytes data = sample(parameters);
	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	const bool done = codec->bandDecompress(nullptr, frame, completion) == QuickTime::kNoErr;
	low = *static_cast<const byte *>(picture.getBasePtr(0, 0));
	high = *static_cast<const byte *>(picture.getBasePtr(3, 1));
	picture.free();
	return done;
}

Bytes number(QuickTime::OSType type, int32 value) {
	return leaf(type, 1, bytes32((uint32)value));
}

} // End of namespace QuickTimeModernEffectsBrightnessTest

class QuickTimeModernEffectsBrightnessTestSuite : public CxxTest::TestSuite {
public:
	void test_a_sample_without_the_atoms_leaves_the_picture_as_it_is() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		int low = 0;
		int high = 0;
		TS_ASSERT(render(Common::Array<Bytes>(), low, high));
		TS_ASSERT_EQUALS(low, 64);
		TS_ASSERT_EQUALS(high, 192);
	}

	void test_the_brightness_moves_the_levels_from_their_mean() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('b', 'r', 'y', 't'), 50));
		parameters.push_back(number(MKTAG('c', 'n', 't', 'r'), 0));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 191);
		TS_ASSERT_EQUALS(high, 255);
	}

	void test_a_negative_brightness_darkens_the_picture() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('b', 'r', 'y', 't'), -50));
		parameters.push_back(number(MKTAG('c', 'n', 't', 'r'), 0));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_LESS_THAN(low, 64);
		TS_ASSERT_LESS_THAN(high, 192);
	}

	void test_a_positive_contrast_pushes_the_levels_away_from_the_mean() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('b', 'r', 'y', 't'), 0));
		parameters.push_back(number(MKTAG('c', 'n', 't', 'r'), 50));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 0);
		TS_ASSERT_EQUALS(high, 255);
	}

	void test_a_negative_contrast_brings_the_levels_to_the_mean() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('b', 'r', 'y', 't'), 0));
		parameters.push_back(number(MKTAG('c', 'n', 't', 'r'), -50));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_LESS_THAN(64, low);
		TS_ASSERT_LESS_THAN(high, 192);
	}

	void test_the_contrast_without_the_brightness_is_not_read() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('c', 'n', 't', 'r'), 50));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 64);
		TS_ASSERT_EQUALS(high, 192);
	}

	void test_the_brightness_without_the_contrast_holds_with_a_contrast_of_zero() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		parameters.push_back(number(MKTAG('b', 'r', 'y', 't'), 50));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 191);
		TS_ASSERT_EQUALS(high, 255);
	}

	void test_a_number_that_is_not_four_bytes_long_is_not_taken() {
		using namespace QuickTimeModernEffectsBrightnessTest;

		Common::Array<Bytes> parameters;
		Bytes eight = bytes32(50);
		append(eight, bytes32(60));
		parameters.push_back(leaf(MKTAG('b', 'r', 'y', 't'), 1, eight));
		int low = 0;
		int high = 0;
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 64);
		TS_ASSERT_EQUALS(high, 192);

		parameters.clear();
		parameters.push_back(leaf(MKTAG('b', 'r', 'y', 't'), 1, bytes16(50)));
		TS_ASSERT(render(parameters, low, high));
		TS_ASSERT_EQUALS(low, 64);
		TS_ASSERT_EQUALS(high, 192);
	}
};
