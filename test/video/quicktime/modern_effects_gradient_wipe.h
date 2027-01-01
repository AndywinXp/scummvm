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

// The gradient wipe effect on pictures of eight pixels in a row: the level that the picture is compared with, the picture that is
// the matte, the soft edge of 4.1.2, and what the effect does with a sample that it cannot use.

namespace QuickTimeModernEffectsGradientWipeTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

void put16(Bytes &out, int value) {
	out.push_back((byte)(value >> 8));
	out.push_back((byte)value);
}

void put32(Bytes &out, uint32 value) {
	put16(out, (int)(value >> 16));
	put16(out, (int)(value & 0xFFFF));
}

// A picture of 8 bit pixels in a row whose palette is the grays: the pixel i has the gray of its value
Bytes pictureOfGrays(const byte *grays, int count) {
	Bytes p;
	put16(p, 0);
	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put16(p, 0x0011);
	put16(p, 0x02FF);
	put16(p, 0x0C00);
	put16(p, 0xFFFE);
	put16(p, 0);
	put32(p, 0x00480000);
	put32(p, 0x00480000);
	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put32(p, 0);
	put16(p, 0x0001);
	put16(p, 10);
	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put16(p, 0x0098);
	put16(p, 0x8000 | count);
	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put16(p, 0);
	put16(p, 0);
	put32(p, 0);
	put32(p, 0x00480000);
	put32(p, 0x00480000);
	put16(p, 0);
	put16(p, 8);
	put16(p, 1);
	put16(p, 8);
	put32(p, 0);
	put32(p, 0);
	put32(p, 0);
	put32(p, 0);
	put16(p, 0x8000);
	put16(p, 255);
	for (int i = 0; i < 256; i++) {
		put16(p, i);
		put16(p, i * 257);
		put16(p, i * 257);
		put16(p, i * 257);
	}

	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put16(p, 0);
	put16(p, 0);
	put16(p, 1);
	put16(p, count);
	put16(p, 0);
	p.push_back((byte)(count + 1));
	p.push_back((byte)(count - 1));
	for (int i = 0; i < count; i++)
		p.push_back(grays[i]);

	if (p.size() & 1)
		p.push_back(0);

	put16(p, 0x00FF);

	// The first two bytes are the size of the picture
	p[0] = (byte)(p.size() >> 8);
	p[1] = (byte)p.size();
	return p;
}

// Two sources of eight pixels: the first is blue and the second red, in the layout of the pixels of the effect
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
			a[0] = 200;
			a[1] = 0;
			a[2] = 0;
			a[3] = 255;
			b[0] = 0;
			b[1] = 0;
			b[2] = 100;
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

Bytes sample(const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('m', 'a', 't', 't'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes percent(double value) {
	return QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32((uint32)(int32)(value * 65536)));
}

Bytes number(const char *type, int32 value) {
	return QuickTimeModernSpriteTest::leaf(MKTAG(type[0], type[1], type[2], type[3]), 1, QuickTimeModernSpriteTest::bytes32((uint32)value));
}

Bytes matte(const byte *grays) {
	return QuickTimeModernSpriteTest::leaf(MKTAG('m', 'a', 't', 't'), 1, pictureOfGrays(grays, 8));
}

// Which pixels of the picture come from the second source (red): 'S' for the second, 'F' for the first, 'M' for a mix
Common::String showing(Context &context, QuickTime::Version version, const Common::Array<Bytes> &extra, QuickTime::ComponentResult &result) {
	Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createGradientWipeEffect(version));
	const Bytes data = sample(extra);
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('m', 'a', 't', 't');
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
	uint16 completion = 0;
	result = codec->bandDecompress(nullptr, frame, completion);

	Common::String text;
	for (int x = 0; x < 8; x++) {
		const byte *pixel = static_cast<const byte *>(picture.getBasePtr(x, 0));
		text += pixel[0] == 200 ? 'F' : pixel[2] == 100 ? 'S' : 'M';
	}

	picture.free();
	return text;
}

} // End of namespace QuickTimeModernEffectsGradientWipeTest

class QuickTimeModernEffectsGradientWipeTestSuite : public CxxTest::TestSuite {
public:
	void test_without_a_picture_the_level_is_compared_with_a_middle_gray() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(percent(0.4));
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FFFFFFFF");
		TS_ASSERT_EQUALS(result, QuickTime::kNoErr);

		extra.clear();
		extra.push_back(percent(0.6));
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "SSSSSSSS");
	}

	void test_the_second_source_shows_where_the_picture_is_darker_than_the_level() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		// The levels of the matte are 255 minus the gray: 255, 219, 182, 146, 109, 73, 36, 0
		const byte grays[8] = {0, 36, 73, 109, 146, 182, 219, 255};
		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(matte(grays));
		extra.push_back(percent(0.5));
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion3_0, extra, result), "FFFFSSSS");
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FFFFSSSS");

		extra[1] = percent(0.0);
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FFFFFFFS");
		extra[1] = percent(1.0);
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "SSSSSSSS");
	}

	void test_without_the_percent_the_level_goes_with_the_time_of_the_effect() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		const byte grays[8] = {0, 36, 73, 109, 146, 182, 219, 255};
		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(matte(grays));
		context.timing.value = 0;
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FFFFFFFS");
		context.timing.value = 600;
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FFFFSSSS");
		context.timing.value = 1199;
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FSSSSSSS");
	}

	void test_the_fuzz_of_the_newer_releases_mixes_the_sources_around_the_level() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		const byte grays[8] = {0, 36, 73, 109, 146, 182, 219, 255};
		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(matte(grays));
		extra.push_back(percent(0.5));
		extra.push_back(number("fuzz", 100));

		// Around the level 127 the weights follow 255 - 127 / (127 - level + 1) below it and 127 / (level - 127) above it
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "FMMMMMMS");
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion3_0, extra, result), "FFFFSSSS");
	}

	void test_a_picture_that_is_not_one_leaves_the_buffer_white() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		Context context;
		QuickTime::ComponentResult result = 1;
		Common::Array<Bytes> extra;
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('m', 'a', 't', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x12345678)));
		extra.push_back(percent(0.0));
		TS_ASSERT_EQUALS(showing(context, QuickTime::kVersion4_12, extra, result), "SSSSSSSS");
	}

	void test_a_missing_source_is_an_error() {
		using namespace QuickTimeModernEffectsGradientWipeTest;

		Context context;
		context.second = false;
		QuickTime::ComponentResult result = 0;
		showing(context, QuickTime::kVersion4_12, Common::Array<Bytes>(), result);
		TS_ASSERT_DIFFERS(result, QuickTime::kNoErr);
	}
};
