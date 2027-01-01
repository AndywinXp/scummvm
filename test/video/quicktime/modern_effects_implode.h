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

// The implode and explode effects on a picture of eight pixels in a row: where each pixel takes its colour from, for the percent and the
// centre of the sample, and what the effect does with a sample that it cannot use.

namespace QuickTimeModernEffectsImplodeTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

// Two sources of eight pixels: the pixel x of the first has the blue byte 10 + x, the second one is all 200
class Context : public QuickTimeModern::EffectContext {
public:
	Context() {
		timing.scale = 600;
		timing.virtualDuration = 1200;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		_first.create(8, 1, format);
		_second.create(8, 1, format);
		for (int x = 0; x < 8; x++) {
			byte *a = static_cast<byte *>(_first.getBasePtr(x, 0));
			byte *b = static_cast<byte *>(_second.getBasePtr(x, 0));
			a[0] = (byte)(10 + x);
			a[1] = (byte)(100 + x);
			a[2] = 0;
			a[3] = 255;
			b[0] = 200;
			b[1] = 200;
			b[2] = 200;
			b[3] = 255;
		}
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
	Graphics::Surface _first;
	Graphics::Surface _second;
};

Bytes sample(QuickTime::OSType effect, const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(effect)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes fixed(const char *type, double value) {
	return QuickTimeModernSpriteTest::leaf(MKTAG(type[0], type[1], type[2], type[3]), 1, QuickTimeModernSpriteTest::bytes32((uint32)(int32)(value * 65536)));
}

// Where each pixel of the picture comes from: the number of the pixel of the first source, or -1 for the second source
Common::Array<int> origins(QuickTimeModern::EffectCodec *codec, QuickTime::OSType effect, Context &context, const Common::Array<Bytes> &extra,
		QuickTime::ComponentResult &result, uint32 accuracy = 512) {
	Common::ScopedPtr<QuickTimeModern::EffectCodec> owned(codec);
	const Bytes data = sample(effect, extra);
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = effect;
	description.video.width = 8;
	description.video.height = 1;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(8, 1, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;
	frame.accuracy = accuracy;
	uint16 completion = 0;
	result = owned->bandDecompress(nullptr, frame, completion);

	Common::Array<int> from;
	for (int x = 0; x < 8; x++) {
		const byte *pixel = static_cast<const byte *>(picture.getBasePtr(x, 0));
		from.push_back(pixel[0] == 200 ? -1 : pixel[0] - 10);
	}

	picture.free();
	return from;
}

} // End of namespace QuickTimeModernEffectsImplodeTest

class QuickTimeModernEffectsImplodeTestSuite : public CxxTest::TestSuite {
public:
	void test_without_travel_every_pixel_is_its_own_and_at_the_end_the_second_source_is_all_there_is() {
		using namespace QuickTimeModernEffectsImplodeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(fixed("pcnt", 0.0));
		Common::Array<int> from = origins(QuickTimeModern::createImplodeEffect(QuickTime::kVersion4_12), MKTAG('m', 'p', 'l', 'o'), context, extra, result);
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(from[x], x);

		extra[0] = fixed("pcnt", 1.0);
		from = origins(QuickTimeModern::createImplodeEffect(QuickTime::kVersion4_12), MKTAG('m', 'p', 'l', 'o'), context, extra, result);
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(from[x], -1);
	}

	void test_the_implode_takes_pixels_from_further_out_along_the_line_from_the_centre() {
		using namespace QuickTimeModernEffectsImplodeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(fixed("pcnt", 0.5));
		Common::Array<int> from = origins(QuickTimeModern::createImplodeEffect(QuickTime::kVersion3_0), MKTAG('m', 'p', 'l', 'o'), context, extra, result);

		// The centre is the pixel 4: it keeps its colour, the ones next to it on the right come from the far end of the row, and
		// the pixels that would come from outside show the second source
		const int expected[8] = {-1, -1, 0, 0, 4, 7, -1, -1};
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(from[x], expected[x]);
	}

	void test_the_explode_goes_the_other_way_and_leaves_a_hole_in_the_middle() {
		using namespace QuickTimeModernEffectsImplodeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(fixed("pcnt", 0.5));
		Common::Array<int> from = origins(QuickTimeModern::createExplodeEffect(QuickTime::kVersion4_12), MKTAG('x', 'p', 'l', 'o'), context, extra, result);
		const int expected[8] = {2, 2, 3, -1, -1, -1, 3, 4};
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(from[x], expected[x]);
	}

	void test_the_centre_moves_by_a_part_of_the_size() {
		using namespace QuickTimeModernEffectsImplodeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(fixed("pcnt", 0.0));
		extra.push_back(fixed("xcnt", 0.25));
		Common::Array<int> from = origins(QuickTimeModern::createImplodeEffect(QuickTime::kVersion4_12), MKTAG('m', 'p', 'l', 'o'), context, extra, result);
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(from[x], x);
	}

	void test_a_missing_source_is_an_error() {
		using namespace QuickTimeModernEffectsImplodeTest;

		Context context;
		context.second = false;
		QuickTime::ComponentResult result = 0;
		origins(QuickTimeModern::createImplodeEffect(QuickTime::kVersion4_12), MKTAG('m', 'p', 'l', 'o'), context, Common::Array<Bytes>(), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);
	}
};
