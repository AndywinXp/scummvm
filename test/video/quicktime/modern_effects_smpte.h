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
#include "video/quicktime/modern/shape_clip.h"
#include "video/quicktime/modern/shape_raster.h"
#include "video/quicktime/modern/shape_stroke.h"
#include "video/quicktime/modern/smpte_wipes.h"

// The standard wipes ('smpt'): the shapes of the wipes, what the geometry code does at the ends, and what the effect makes of its sources.

namespace QuickTimeModernEffectsSmpteTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

const int kWidth = 16;
const int kHeight = 8;

// The pictures of the effect: the first source is one colour and the second source another
class Context : public QuickTimeModern::EffectContext {
public:
	Context() : second(true) {
		timing.scale = 600;
		timing.virtualStart = 0;
		timing.virtualDuration = 1200;
		timing.value = 0;
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		makePicture(_first, format, 0x10);
		makePicture(_second, format, 0xF0);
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

	static void makePicture(Graphics::Surface &picture, const Graphics::PixelFormat &format, byte level) {
		picture.create(kWidth, kHeight, format);
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				*static_cast<uint32 *>(picture.getBasePtr(x, y)) = 0xFF000000u | ((uint32)level << 16) | ((uint32)level << 8) | level;
		}
	}
};

Bytes sample(const Common::Array<Bytes> &extra) {
	using namespace QuickTimeModernSpriteTest;

	Common::Array<Bytes> children;
	children.push_back(leaf(MKTAG('w', 'h', 'a', 't'), 1, bytes32(MKTAG('s', 'm', 'p', 't'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', 's'), 1, bytes32(2)));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 1, bytes32(MKTAG('s', 'r', 'c', 'A'))));
	children.push_back(leaf(MKTAG('s', 'r', 'c', ' '), 2, bytes32(MKTAG('s', 'r', 'c', 'B'))));
	for (uint i = 0; i < extra.size(); i++)
		children.push_back(extra[i]);

	return container(node(MKTAG('s', 'e', 'a', 'n'), 1, children));
}

Bytes number(QuickTime::OSType type, uint32 value) {
	return QuickTimeModernSpriteTest::leaf(type, 1, QuickTimeModernSpriteTest::bytes32(value));
}

// Run a frame and answer the picture: a 32 bit pixel for each position, 0 for the first source and 1 for the second
QuickTime::ComponentResult render(QuickTimeModern::EffectCodec &codec, Context &context, const Bytes &data, Common::Array<uint32> &pixels) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('s', 'm', 'p', 't');
	description.video.width = kWidth;
	description.video.height = kHeight;

	Graphics::PixelFormat format;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
	Graphics::Surface picture;
	picture.create(kWidth, kHeight, format);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	uint16 completion = 0;
	const QuickTime::ComponentResult result = codec.bandDecompress(nullptr, frame, completion);
	pixels.clear();
	for (int y = 0; y < kHeight; y++) {
		for (int x = 0; x < kWidth; x++)
			pixels.push_back(*static_cast<const uint32 *>(picture.getBasePtr(x, y)));
	}

	picture.free();
	return result;
}

int secondCount(const Common::Array<uint32> &pixels) {
	int count = 0;
	for (uint i = 0; i < pixels.size(); i++)
		count += (pixels[i] & 0xFF) == 0xF0 ? 1 : 0;

	return count;
}

class TileFiller : public QuickTimeModern::PathFiller {
public:
	TileFiller(const Common::Rect &clip, int width) : PathFiller(QuickTime::kVersion4_12, clip), _width(width) {
		_plane.resize((uint)(width * 32));
		memset(_plane.data(), 0, _plane.size());
	}

	int set() const {
		int count = 0;
		for (uint i = 0; i < _plane.size(); i++)
			count += _plane[i] ? 1 : 0;

		return count;
	}

	bool at(int x, int y) const { return _plane[y * _width + x] != 0; }

protected:
	uint32 read(int32 x, int32 y) const override { return _plane[y * _width + x]; }
	void write(int32 x, int32 y, uint32 value) override { _plane[y * _width + x] = (byte)value; }

private:
	Common::Array<byte> _plane;
	int _width;
};

// The same frame through a component of the manager, for an effect that is registered under a name of its own
QuickTime::ComponentResult renderThrough(QuickTime::ComponentManager &manager, QuickTime::ComponentInstance *instance, QuickTime::OSType format, Context &context,
		const Bytes &data, Common::Array<uint32> &pixels) {
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = format;
	description.video.width = kWidth;
	description.video.height = kHeight;

	Graphics::PixelFormat pixelFormat;
	QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, pixelFormat);
	Graphics::Surface picture;
	picture.create(kWidth, kHeight, pixelFormat);

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = data.data();
	frame.size = data.size();
	frame.destination = &picture;
	frame.effect = &context;

	QuickTimeModern::ImageCodecBandParams params;
	params.frame = &frame;
	const QuickTime::ComponentResult result = manager.call(instance, QuickTimeModern::kImageCodecBandDecompress, &params);
	pixels.clear();
	for (int y = 0; y < kHeight; y++) {
		for (int x = 0; x < kWidth; x++)
			pixels.push_back(*static_cast<const uint32 *>(picture.getBasePtr(x, y)));
	}

	picture.free();
	return result;
}

} // End of namespace QuickTimeModernEffectsSmpteTest

class QuickTimeModernEffectsSmpteTestSuite : public CxxTest::TestSuite {
public:
	void test_the_wipe_from_the_left_moves_its_edge_with_the_percent() {
		using namespace QuickTimeModern::SmpteWipes;

		int32 path[kPathWords];
		int32 mode = 4;
		const int32 words = buildWipePath(QuickTime::kVersion4_12, 1, &mode, 0x8000, 0, 0, 160 << 16, 120 << 16, path, nullptr);
		TS_ASSERT_EQUALS(words, 11);
		TS_ASSERT_EQUALS(path[0], 1);
		TS_ASSERT_EQUALS(path[1], 4);
		// The corners of the left side and the two points of the edge, which is at half of the width
		TS_ASSERT_EQUALS(path[3], 0);
		TS_ASSERT_EQUALS(path[7], 80 << 16);
		TS_ASSERT_EQUALS(path[9], 80 << 16);
	}

	void test_a_border_is_an_open_outline_and_a_fill_is_closed() {
		using namespace QuickTimeModern::SmpteWipes;

		int32 path[kPathWords];
		int32 mode = 1;
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion4_12, 1, &mode, 0x8000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 7);
		TS_ASSERT_EQUALS(mode, 1);
		TS_ASSERT_EQUALS(path[1], 2);
	}

	void test_the_ends_of_the_percent_cover_nothing_or_everything() {
		using namespace QuickTimeModern::SmpteWipes;

		int32 path[kPathWords];
		int32 mode = 4;
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion3_0, 105, &mode, 0, 0, 0, 160 << 16, 120 << 16, path, nullptr), 2);
		TS_ASSERT_EQUALS(path[1], 0);
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion3_0, 105, &mode, 0x10000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 11);
		TS_ASSERT_EQUALS(path[1], 4);

		mode = 1;
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion3_0, 105, &mode, 0x10000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 2);
	}

	void test_a_wipe_that_the_family_does_not_have_draws_nothing() {
		using namespace QuickTimeModern::SmpteWipes;

		int32 path[kPathWords];
		int32 mode = 4;
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion4_12, 0, &mode, 0x8000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 0);
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion4_12, 100, &mode, 0x8000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 0);
		TS_ASSERT_EQUALS(buildWipePath(QuickTime::kVersion4_12, 450, &mode, 0x8000, 0, 0, 160 << 16, 120 << 16, path, nullptr), 0);
	}

	void test_the_random_wipes_come_from_their_family_and_follow_the_seed() {
		using namespace QuickTimeModern::SmpteWipes;

		uint32 seed = 0x1234567;
		for (int i = 0; i < 50; i++) {
			const int32 second = pickRandomWipeID(QuickTime::kVersion4_12, &seed, 502);
			TS_ASSERT((second >= 102 && second <= 131) || second == 201);
			const int32 third = pickRandomWipeID(QuickTime::kVersion4_12, &seed, 503);
			TS_ASSERT((third >= 202 && third <= 264) || third == 301);
			const int32 any = pickRandomWipeID(QuickTime::kVersion4_12, &seed, 0);
			TS_ASSERT(any >= 1 && any <= 353);
		}

		uint32 first = 99, again = 99;
		TS_ASSERT_EQUALS(pickRandomWipeID(QuickTime::kVersion4_12, &first, 0), pickRandomWipeID(QuickTime::kVersion4_12, &again, 0));
		TS_ASSERT_EQUALS(first, again);
	}

	void test_the_toolbox_arithmetic_of_the_shapes() {
		using namespace QuickTimeModern::SmpteWipes;

		// A quarter turn is 0x19220 radians in 16.16: the sine is 1 and the cosine 0 in 2.30
		TS_ASSERT_EQUALS(fracSin(0), 0);
		TS_ASSERT(fracSin(0x19220) > 0x3FFFFF00);
		TS_ASSERT(fracCos(0x19220) > -0x100 && fracCos(0x19220) < 0x100);
		TS_ASSERT_EQUALS(fracSin(-0x19220), -fracSin(0x19220));
		TS_ASSERT_EQUALS(compSquareRoot(25), 5u);
		TS_ASSERT_EQUALS(compSquareRoot(24), 5u);
		TS_ASSERT_EQUALS(compSquareRoot(((uint64)3 << 32) | 0x12345678u) > 0, true);
		TS_ASSERT_EQUALS(x2Fix(1.5), 0x18000);
		TS_ASSERT_EQUALS(x2Fix(-2.0), -0x20000);
		TS_ASSERT_EQUALS(multiplyDivide(10, 3, 4), 8);
		TS_ASSERT_EQUALS(fractMultiply(0x40000000, 0x10000), 0x10000);
	}

	void test_two_lines_meet_where_they_cross() {
		using namespace QuickTimeModern::SmpteWipes;

		const LineSegment horizontal = {0, 5 << 16, 10 << 16, 5 << 16};
		const LineSegment diagonal = {0, 0, 10 << 16, 10 << 16};
		int32 point[2] = {0, 0};
		TS_ASSERT_EQUALS(intersectLines(&horizontal, &diagonal, point), 1);
		TS_ASSERT_EQUALS(point[0], 5 << 16);
		TS_ASSERT_EQUALS(point[1], 5 << 16);
	}

	void test_a_line_inside_the_clip_stays_and_one_outside_follows_the_border() {
		using namespace QuickTimeModern::ShapeClip;

		const int32 clip[4] = {0, 0, 10 << 16, 10 << 16};
		int32 output[10];
		const int32 inside[4] = {1 << 16, 1 << 16, 9 << 16, 9 << 16};
		TS_ASSERT_EQUALS(clipLine(inside, output, clip), 1);
		TS_ASSERT_EQUALS(output[0], 1 << 16);
		TS_ASSERT_EQUALS(output[1], 1 << 16);
		TS_ASSERT_EQUALS(output[2], 9 << 16);
		TS_ASSERT_EQUALS(output[3], 9 << 16);

		// A line that goes from the left of the rectangle across it comes out at the border where it crosses
		const int32 across[4] = {-5 * 65536, 5 << 16, 15 << 16, 5 << 16};
		const int pieces = clipLine(across, output, clip);
		TS_ASSERT(pieces >= 1);
		for (int i = 0; i <= pieces; i++) {
			TS_ASSERT(output[2 * i] >= 0 && output[2 * i] <= 10 << 16);
			TS_ASSERT(output[2 * i + 1] >= 0 && output[2 * i + 1] <= 10 << 16);
		}
	}

	void test_a_curve_inside_the_clip_is_left_as_it_is() {
		using namespace QuickTimeModern::ShapeClip;

		const int32 clip[4] = {0, 0, 10 << 16, 10 << 16};
		const int32 curve[6] = {1 << 16, 1 << 16, 5 << 16, 9 << 16, 9 << 16, 1 << 16};
		int32 output[2 * kCurvePoints];
		int32 mask = 0;
		TS_ASSERT_EQUALS(clipCurve(curve, clip, &mask, output), 3);
		TS_ASSERT_EQUALS(mask, 0x40000000);
		TS_ASSERT_EQUALS(output[2], 5 << 16);
	}

	void test_the_filler_covers_the_pixels_whose_centres_are_inside_the_outline() {
		using namespace QuickTimeModernEffectsSmpteTest;

		// A square from 2 to 6 in both directions: the pixels 2 to 5 are inside, a pixel being the one that has its number at its centre
		const int32 path[11] = {1, 4, 0, 2 << 16, 2 << 16, 6 << 16, 2 << 16, 6 << 16, 6 << 16, 2 << 16, 6 << 16};
		TileFiller filler(Common::Rect(0, 0, 16, 16), 16);
		filler.fill(path, 11, 1, false, true);
		TS_ASSERT_EQUALS(filler.set(), 16);
		TS_ASSERT(filler.at(2, 2));
		TS_ASSERT(filler.at(5, 5));
		TS_ASSERT(!filler.at(6, 3));
		TS_ASSERT(!filler.at(1, 3));
	}

	void test_the_filler_stays_inside_its_clip() {
		using namespace QuickTimeModernEffectsSmpteTest;

		const int32 path[11] = {1, 4, 0, -4 * 65536, -4 * 65536, 40 << 16, -4 * 65536, 40 << 16, 40 << 16, -4 * 65536, 40 << 16};
		TileFiller filler(Common::Rect(2, 3, 9, 7), 16);
		filler.fill(path, 11, 1, false, true);
		TS_ASSERT_EQUALS(filler.set(), 7 * 4);
		TS_ASSERT(filler.at(2, 3));
		TS_ASSERT(filler.at(8, 6));
		TS_ASSERT(!filler.at(9, 6));
		TS_ASSERT(!filler.at(2, 7));
	}

	void test_the_stroke_of_a_line_is_a_band_of_the_width_of_the_pen() {
		using namespace QuickTimeModern;

		// One open contour of two points, a horizontal line of length 10, with a pen of 2
		const int32 path[7] = {1, 2, 0, 0, 0, 10 << 16, 0};
		Common::Array<int32> outline;
		TS_ASSERT(ShapeStroke::strokePath(path, 7, false, 2 << 16, outline));
		TS_ASSERT_EQUALS(outline[0], 1);
		TS_ASSERT_EQUALS(outline[1], 4);

		int32 minY = 0x7FFFFFFF, maxY = -0x7FFFFFFF;
		for (int i = 0; i < 4; i++) {
			minY = MIN(minY, outline[3 + 2 * i + 1]);
			maxY = MAX(maxY, outline[3 + 2 * i + 1]);
		}

		TS_ASSERT_EQUALS(minY, -(1 << 16));
		TS_ASSERT_EQUALS(maxY, 1 << 16);
	}

	void test_the_wipe_shows_the_second_source_where_the_shape_covers_it() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'p', 'I', 'D'), 1));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x8000)));
		Common::Array<uint32> pixels;

		// The second source comes in from the left: half of the width at half of the percent
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(secondCount(pixels), kWidth / 2 * kHeight);
		TS_ASSERT_EQUALS(pixels[0] & 0xFF, 0xF0u);
		TS_ASSERT_EQUALS(pixels[kWidth - 1] & 0xFF, 0x10u);
	}

	void test_a_wipe_that_is_not_named_is_the_wipe_from_the_top() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		Common::Array<uint32> pixels;
		context.timing.value = 600;
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kNoErr);

		// Wipe 2 at half of the effect: the upper half of the picture
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(pixels[y * kWidth + 3] & 0xFF, y < kHeight / 2 ? 0xF0u : 0x10u);
	}

	void test_the_percent_goes_from_nothing_to_everything_over_the_sample() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion3_0));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'p', 'I', 'D'), 1));
		Common::Array<uint32> pixels;
		context.timing.value = 0;
		render(*codec, context, sample(extra), pixels);
		TS_ASSERT_EQUALS(secondCount(pixels), 0);
		context.timing.value = 1199;
		render(*codec, context, sample(extra), pixels);
		TS_ASSERT_EQUALS(secondCount(pixels), kWidth * kHeight);
	}

	void test_the_shape_is_repeated_in_a_grid() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'p', 'I', 'D'), 2));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x8000)));
		extra.push_back(number(MKTAG('v', 'e', 'r', 't'), 2));
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kNoErr);

		// The wipe from the top of each of two tiles: the first rows of both halves
		for (int y = 0; y < kHeight; y++)
			TS_ASSERT_EQUALS(pixels[y * kWidth] & 0xFF, (y % (kHeight / 2)) < kHeight / 4 ? 0xF0u : 0x10u);
	}

	void test_a_repeat_of_nothing_leaves_the_first_source() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('h', 'o', 'r', 'i'), 0));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x8000)));
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(secondCount(pixels), 0);
	}

	void test_a_border_is_drawn_in_its_colour_along_the_edge() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		Common::Array<Bytes> extra;
		extra.push_back(number(MKTAG('w', 'p', 'I', 'D'), 1));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x8000)));
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('w', 'i', 'd', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x20000)));
		Common::Array<byte> color;
		color.push_back(0xFF);
		color.push_back(0xFF);
		color.push_back(0);
		color.push_back(0);
		color.push_back(0);
		color.push_back(0);
		extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('b', 'c', 'l', 'r'), 1, color));
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kNoErr);

		// Red along the edge at half of the width
		const uint32 red = 0xFFFF0000u;
		TS_ASSERT_EQUALS(pixels[3 * kWidth + kWidth / 2], red);
		TS_ASSERT_EQUALS(pixels[3 * kWidth + kWidth / 2 - 1], red);
		TS_ASSERT_EQUALS(pixels[3 * kWidth + 1] & 0xFF, 0xF0u);
		TS_ASSERT_EQUALS(pixels[3 * kWidth + kWidth - 2] & 0xFF, 0x10u);
	}

	void test_a_missing_source_leaves_nothing_to_draw() {
		using namespace QuickTimeModernEffectsSmpteTest;

		Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(QuickTime::kVersion4_12));
		Context context;
		context.second = false;
		Common::Array<Bytes> extra;
		Common::Array<uint32> pixels;
		TS_ASSERT_EQUALS(render(*codec, context, sample(extra), pixels), QuickTime::kCodecNothingToBlitErr);
	}

	void test_the_wipe_is_registered_from_the_first_release() {
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTimeModernMovieTest::Rig rig(versions[i]);
			TS_ASSERT(rig.runtime().icm().isEffectFormat(MKTAG('s', 'm', 'p', 't')));
		}
	}

	void test_the_wipe_is_registered_under_the_names_of_its_aliases_and_draws_as_it_does() {
		using namespace QuickTimeModernEffectsSmpteTest;

		static const struct {
			QuickTime::OSType effect;
			const char *name;
		} aliases[] = {{MKTAG('s', 'm', 'p', '2'), "Iris"}, {MKTAG('s', 'm', 'p', '3'), "Radial"}, {MKTAG('s', 'm', 'p', '4'), "Matrix Wipe"}};
		const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			QuickTimeModernMovieTest::Rig rig(versions[v]);
			QuickTime::ComponentManager &manager = rig.runtime().components();

			Common::ScopedPtr<QuickTimeModern::EffectCodec> codec(QuickTimeModern::createSmpteEffect(versions[v]));
			Context context;
			Common::Array<Bytes> extra;
			extra.push_back(number(MKTAG('w', 'p', 'I', 'D'), 1));
			extra.push_back(QuickTimeModernSpriteTest::leaf(MKTAG('p', 'c', 'n', 't'), 1, QuickTimeModernSpriteTest::bytes32(0x8000)));
			Common::Array<uint32> expected;
			TS_ASSERT_EQUALS(render(*codec, context, sample(extra), expected), QuickTime::kNoErr);

			for (uint i = 0; i < ARRAYSIZE(aliases); i++) {
				TS_ASSERT(rig.runtime().icm().isEffectFormat(aliases[i].effect));

				const QuickTime::ComponentID id = manager.findNext(0, QuickTime::ComponentDescription(QuickTimeModern::kImageCodecComponentType, aliases[i].effect, 0));
				QuickTime::ComponentDescription description;
				QuickTime::ComponentInfo info;
				TS_ASSERT(id != 0);
				if (!id || !manager.describe(id, description, info))
					return;

				TS_ASSERT(info.name == aliases[i].name);
				TS_ASSERT_EQUALS(description.manufacturer, MKTAG('a', 'p', 'p', 'l'));

				// the component draws the wipe of the standard effect
				QuickTime::ComponentInstance *instance = manager.open(id);
				TS_ASSERT(instance != nullptr);
				if (!instance)
					return;

				Common::Array<uint32> pixels;
				TS_ASSERT_EQUALS(renderThrough(manager, instance, aliases[i].effect, context, sample(extra), pixels), QuickTime::kNoErr);
				TS_ASSERT(pixels == expected);
				manager.close(instance);
			}
		}
	}
};
