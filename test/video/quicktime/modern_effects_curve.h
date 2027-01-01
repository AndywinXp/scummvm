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

#include "common/array.h"
#include "common/str.h"

#include "graphics/managed_surface.h"

#include "test/video/quicktime/modern_sprite_support.h"
#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"
#include "video/quicktime/modern/effects.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/indexed_tables.h"
#include "video/quicktime/modern/shape_span16.h"
#include "video/quicktime/modern/shape_raster.h"
#include "video/quicktime/modern/shape_span8.h"

// The curve codec ('path' video tracks): the shapes of a stream of vector shapes drawn into a small picture, with the pen, the gradients,
// the transfer modes, the clip rectangle and the matrices that the stream may ask for.

namespace QuickTimeModernEffectsCurveTest {

typedef QuickTimeModernSpriteTest::Bytes Bytes;

// A filler that shows the blend of its pixels
class BlendProbe : public QuickTimeModern::PathFiller {
public:
	BlendProbe() : PathFiller(QuickTime::kVersion4_12, Common::Rect(1, 1)) {}

	uint32 mix(uint32 destination, uint32 color, int32 alpha) const { return blend(destination, color, alpha); }

protected:
	uint32 read(int32 x, int32 y) const override { return 0; }
	void write(int32 x, int32 y, uint32 value) override {}
};

const int kWidth = 16;
const int kHeight = 10;
const uint32 kBlank = 0xFF202020u;
const uint32 kRed = 0xFFFF0000u;

// The stream of vector shapes that a test makes: a chunk is a size, a tag and data that is padded to four bytes
class Stream {
public:
	Stream() {}

	void chunk(uint32 tag, const Bytes &data) {
		Bytes padded = data;
		while (padded.size() % 4)
			padded.push_back(0);

		QuickTimeModernSpriteTest::put32(_data, 8 + data.size());
		QuickTimeModernSpriteTest::put32(_data, tag);
		QuickTimeModernSpriteTest::append(_data, padded);
	}

	void number(uint32 tag, int32 value) {
		Bytes data;
		QuickTimeModernSpriteTest::put32(data, (uint32)value);
		chunk(tag, data);
	}

	// A colour from the high bytes of its components
	void color(byte alpha, byte red, byte green, byte blue) {
		Bytes data;
		QuickTimeModernSpriteTest::put16(data, alpha * 0x101u);
		QuickTimeModernSpriteTest::put16(data, red * 0x101u);
		QuickTimeModernSpriteTest::put16(data, green * 0x101u);
		QuickTimeModernSpriteTest::put16(data, blue * 0x101u);
		chunk(MKTAG('a', 'r', 'g', 'b'), data);
	}

	// A path of one contour of points on the curve, in whole pixels
	void path(const int (*points)[2], uint count) {
		Bytes data;
		QuickTimeModernSpriteTest::put32(data, 1);
		QuickTimeModernSpriteTest::put32(data, count);
		for (uint i = 0; i < (count + 31) / 32; i++)
			QuickTimeModernSpriteTest::put32(data, 0);

		for (uint i = 0; i < count; i++) {
			QuickTimeModernSpriteTest::put32(data, (uint32)points[i][0] << 16);
			QuickTimeModernSpriteTest::put32(data, (uint32)points[i][1] << 16);
		}

		chunk(MKTAG('p', 'a', 't', 'h'), data);
	}

	void rectangle(int left, int top, int right, int bottom) {
		const int points[4][2] = {{left, top}, {right, top}, {right, bottom}, {left, bottom}};
		path(points, 4);
	}

	Bytes finish() const {
		Bytes data = _data;
		QuickTimeModernSpriteTest::put32(data, 0);
		return data;
	}

private:
	Bytes _data;
};

// The destination of the codec: 32 bit pixels
class Picture {
public:
	Picture() {
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(QuickTimeModern::kPixel32BGRA, format);
		surface.create(kWidth, kHeight, format);
		clear(kBlank);
	}

	~Picture() { surface.free(); }

	void clear(uint32 value) { surface.fillRect(Common::Rect(kWidth, kHeight), value); }
	uint32 pixel(int x, int y) const { return *static_cast<const uint32 *>(surface.getBasePtr(x, y)); }
	void set(int x, int y, uint32 value) { *static_cast<uint32 *>(surface.getBasePtr(x, y)) = value; }

	// The pixels that are not what the picture started as, a letter for each, a row at a time
	Common::String shape() const {
		Common::String text;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				text += pixel(x, y) == kBlank ? '.' : '#';

			text += '\n';
		}

		return text;
	}

	// The same, with the pixels that were changed as eight digits
	Common::String dump() const {
		Common::String text;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				if (pixel(x, y) == kBlank)
					text += "........ ";
				else
					text += Common::String::format("%08X ", pixel(x, y));
			}

			text += '\n';
		}

		return text;
	}

	Graphics::Surface surface;
};

// What a test asks of the codec besides the stream
struct Options {
	QuickTime::Version version;
	QuickTime::Matrix matrix;
	const QuickTime::Region *mask;

	Options() : version(QuickTime::kVersion4_12), mask(nullptr) { QuickTime::matrixIdentity(matrix); }
};

QuickTime::ComponentResult draw(const Bytes &stream, Picture &picture, const Options &options, bool toBuffer = false) {
	Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(options.version));
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('p', 'a', 't', 'h');
	description.video.width = kWidth;
	description.video.height = kHeight;

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = stream.data();
	frame.size = stream.size();
	frame.destination = &picture.surface;
	frame.sourceRect = Common::Rect(kWidth, kHeight);
	frame.destinationRect = Common::Rect(kWidth, kHeight);
	frame.matrix = options.matrix;
	frame.mask = options.mask;
	frame.toImageBuffer = toBuffer;

	uint16 completion = 0;
	return codec->bandDecompress(nullptr, frame, completion);
}

// A matrix of a mirror or a turn: the image is mapped to the picture
QuickTime::Matrix matrixOf(int a, int b, int c, int d, int translateX, int translateY) {
	QuickTime::Matrix matrix;
	QuickTime::matrixIdentity(matrix);
	matrix.m[0][0] = a << 16;
	matrix.m[0][1] = b << 16;
	matrix.m[1][0] = c << 16;
	matrix.m[1][1] = d << 16;
	matrix.m[2][0] = translateX << 16;
	matrix.m[2][1] = translateY << 16;
	return matrix;
}

// The 16 bit components of a stop of a ramp as the bytes of the stream: alpha, red, green, blue and the position
Bytes stop(uint16 alpha, uint16 red, uint16 green, uint16 blue, int32 position) {
	Bytes data;
	const uint16 components[4] = {alpha, red, green, blue};
	for (int i = 0; i < 4; i++) {
		data.push_back((byte)components[i]);
		data.push_back((byte)(components[i] >> 8));
	}

	QuickTimeModernSpriteTest::put32(data, (uint32)position);
	return data;
}

} // End of namespace QuickTimeModernEffectsCurveTest

namespace QuickTimeModernEffectsCurveTest {

// The record of a transfer mode in the stream: the colour space, three matrices that change nothing, a flags number and four components that
// all do the same operation over the whole range of the numbers
Bytes transferRecord(uint32 space, byte operation) {
	Bytes data;
	QuickTimeModernSpriteTest::put32(data, space);
	QuickTimeModernSpriteTest::put32(data, 0);
	QuickTimeModernSpriteTest::put32(data, 0);
	for (int matrix = 0; matrix < 3; matrix++) {
		for (int element = 0; element < 20; element++)
			QuickTimeModernSpriteTest::put32(data, element % 5 == 0 && element < 16 ? 0x10000 : 0);
	}

	QuickTimeModernSpriteTest::put32(data, 0);
	for (int component = 0; component < 4; component++) {
		data.push_back(operation);
		data.push_back(0);
		QuickTimeModernSpriteTest::put16(data, 0);
		QuickTimeModernSpriteTest::put16(data, 0xFFFF);
		QuickTimeModernSpriteTest::put16(data, 0);
		QuickTimeModernSpriteTest::put16(data, 0xFFFF);
		QuickTimeModernSpriteTest::put16(data, 0);
		QuickTimeModernSpriteTest::put16(data, 0xFFFF);
		QuickTimeModernSpriteTest::put16(data, 0);
	}

	return data;
}

// A stream that fills a rectangle with the colour red, without anti-aliasing
Stream redShape() {
	Stream stream;
	stream.color(255, 255, 0, 0);
	stream.number(MKTAG('a', 'n', 't', 'i'), 0);
	return stream;
}

// The ramp of a gradient from a red stop to a blue one
Bytes redToBlue() {
	Bytes ramp;
	QuickTimeModernSpriteTest::append(ramp, stop(0xFFFF, 0xFFFF, 0, 0, 0));
	QuickTimeModernSpriteTest::append(ramp, stop(0xFFFF, 0, 0, 0xFFFF, 0x10000));
	return ramp;
}

byte redOf(uint32 pixel) {
	return (byte)(pixel >> 16);
}

byte blueOf(uint32 pixel) {
	return (byte)pixel;
}

} // End of namespace QuickTimeModernEffectsCurveTest

namespace QuickTimeModernEffectsCurveTest {

const uint16 kBlank16 = 0x1111;

// The destination of the codec when the display has 16 bit pixels
class Picture16 {
public:
	explicit Picture16(bool is565) : format565(is565) {
		Graphics::PixelFormat format;
		QuickTimeModern::pixelFormatOfTag(is565 ? QuickTimeModern::kPixel16LE565 : QuickTimeModern::kPixel16LE555, format);
		surface.create(kWidth, kHeight, format);
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				set(x, y, kBlank16);
		}
	}

	~Picture16() { surface.free(); }

	uint16 pixel(int x, int y) const { return *static_cast<const uint16 *>(surface.getBasePtr(x, y)); }
	void set(int x, int y, uint16 value) { *static_cast<uint16 *>(surface.getBasePtr(x, y)) = value; }

	// The pixels that are not what the picture started as
	Common::String shape() const {
		Common::String text;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				text += pixel(x, y) == kBlank16 ? '.' : '#';

			text += '\n';
		}

		return text;
	}

	Graphics::Surface surface;
	bool format565;
};

QuickTime::ComponentResult draw16(const Bytes &stream, Picture16 &picture, const Options &options) {
	Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(options.version));
	QuickTime::SampleDescription description;
	description.kind = QuickTime::kMediaVideo;
	description.format = MKTAG('p', 'a', 't', 'h');
	description.video.width = kWidth;
	description.video.height = kHeight;

	QuickTimeModern::IcmFrame frame;
	frame.description = &description;
	frame.data = stream.data();
	frame.size = stream.size();
	frame.destination = &picture.surface;
	frame.destinationFormat = picture.format565 ? QuickTimeModern::kPixel16LE565 : QuickTimeModern::kPixel16LE555;
	frame.sourceRect = Common::Rect(kWidth, kHeight);
	frame.destinationRect = Common::Rect(kWidth, kHeight);
	frame.matrix = options.matrix;
	frame.mask = options.mask;

	uint16 completion = 0;
	return codec->bandDecompress(nullptr, frame, completion);
}

// The ramp of a gradient that has the same grey at both ends
Bytes flatGrey() {
	Bytes ramp;
	QuickTimeModernSpriteTest::append(ramp, stop(0xFFFF, 0x8000, 0x8000, 0x8000, 0));
	QuickTimeModernSpriteTest::append(ramp, stop(0xFFFF, 0x8000, 0x8000, 0x8000, 0x10000));
	return ramp;
}

// A stream that starts with the hint of the depth that the shapes need
Bytes streamWithDepthHint(uint32 value) {
	Stream stream;
	stream.number(MKTAG('m', 'i', 'n', 'd'), (int32)value);
	stream.rectangle(0, 0, 4, 4);
	return stream.finish();
}

bool hasFormat(const Common::Array<QuickTime::OSType> &formats, QuickTime::OSType format) {
	for (uint i = 0; i < formats.size(); i++) {
		if (formats[i] == format)
			return true;
	}

	return false;
}

} // End of namespace QuickTimeModernEffectsCurveTest

class QuickTimeModernEffectsCurveTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernEffectsCurveTest::Bytes Bytes;

public:
	void test_a_closed_outline_is_a_line_of_the_width_of_the_pen_along_the_contour() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.number(MKTAG('f', 'i', 'l', 'l'), 2);
		stream.number(MKTAG('p', 'e', 'n', 't'), 2 << 16);
		stream.rectangle(4, 2, 12, 8);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"................\n"
			"...##########...\n"
			"...##########...\n"
			"...##......##...\n"
			"...##......##...\n"
			"...##......##...\n"
			"...##......##...\n"
			"...##########...\n"
			"...##########...\n"
			"................\n"));
		TS_ASSERT_EQUALS(picture.pixel(3, 1), kRed);
	}

	void test_an_open_outline_of_two_points_is_a_bar_with_flat_ends() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.number(MKTAG('f', 'i', 'l', 'l'), 0);
		stream.number(MKTAG('p', 'e', 'n', 't'), 2 << 16);
		const int line[2][2] = {{2, 4}, {10, 4}};
		stream.path(line, 2);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"................\n"
			"................\n"
			"................\n"
			"..########......\n"
			"..########......\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
	}

	void test_a_linear_gradient_goes_from_its_first_color_to_its_last_across_the_shape() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.chunk(MKTAG('g', 'r', 'a', 'd'), redToBlue());
		stream.number(MKTAG('g', 'r', 'd', 't'), 0);
		stream.number(MKTAG('a', 'n', 'g', 'l'), 90 << 16);
		stream.rectangle(0, 0, 16, 10);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// The first color is at the left and the last at the right; the colors in between go from one to the other
		for (int y = 0; y < kHeight; y++) {
			TS_ASSERT_LESS_THAN(0xE0, redOf(picture.pixel(0, y)));
			TS_ASSERT_LESS_THAN(blueOf(picture.pixel(0, y)), 0x20);
			TS_ASSERT_LESS_THAN(redOf(picture.pixel(kWidth - 1, y)), 0x10);
			for (int x = 1; x < kWidth; x++) {
				TS_ASSERT_LESS_THAN_EQUALS(redOf(picture.pixel(x, y)), redOf(picture.pixel(x - 1, y)) + 2);
				TS_ASSERT_LESS_THAN_EQUALS(blueOf(picture.pixel(x - 1, y)), blueOf(picture.pixel(x, y)) + 2);
			}
		}

		TS_ASSERT_LESS_THAN(0xE0, blueOf(picture.pixel(kWidth - 1, 4)));
	}

	void test_the_angle_of_a_linear_gradient_turns_its_direction() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.chunk(MKTAG('g', 'r', 'a', 'd'), redToBlue());
		stream.number(MKTAG('g', 'r', 'd', 't'), 0);
		stream.number(MKTAG('a', 'n', 'g', 'l'), 0);
		stream.rectangle(0, 0, 16, 10);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// An angle of 0 runs from the bottom to the top: the colors of a row are the same from end to end, and the rows differ
		for (int y = 1; y < kHeight; y++)
			TS_ASSERT_LESS_THAN(redOf(picture.pixel(8, y - 1)), redOf(picture.pixel(8, y)));

		TS_ASSERT_LESS_THAN(redOf(picture.pixel(0, 0)), 0x20);
		TS_ASSERT_LESS_THAN(0xD0, redOf(picture.pixel(0, kHeight - 1)));
		TS_ASSERT_LESS_THAN(redOf(picture.pixel(0, 5)) , redOf(picture.pixel(15, 5)) + 0x20u);
	}

	void test_a_radial_gradient_changes_with_the_distance_from_its_center() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.chunk(MKTAG('g', 'r', 'a', 'd'), redToBlue());
		stream.number(MKTAG('g', 'r', 'd', 't'), 1);
		stream.number(MKTAG('r', 'a', 'd', 'i'), 8 << 16);
		Bytes center;
		QuickTimeModernSpriteTest::put32(center, 8 << 16);
		QuickTimeModernSpriteTest::put32(center, 5 << 16);
		stream.chunk(MKTAG('c', 'e', 'n', 't'), center);
		stream.rectangle(0, 0, 16, 10);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// The pixels on a line through the center are the same on both sides and change monotonically along it
		for (int x = 2; x < 8; x++)
			TS_ASSERT_LESS_THAN(redOf(picture.pixel(8, 5)), redOf(picture.pixel(x - 1, 5)));

		TS_ASSERT_LESS_THAN(redOf(picture.pixel(8, 5)), 0x60);
		TS_ASSERT_LESS_THAN(0xF0, redOf(picture.pixel(0, 5)));
	}

	void test_the_components_of_a_ramp_are_in_the_order_of_the_machine_up_to_4_1_2() {
		using namespace QuickTimeModernEffectsCurveTest;

		// A ramp of one color, written big endian: the red is 0xFF00
		Bytes ramp;
		for (int i = 0; i < 2; i++) {
			const byte components[8] = {0xFF, 0xFF, 0xFF, 0x00, 0, 0, 0, 0};
			for (int j = 0; j < 8; j++)
				ramp.push_back(components[j]);

			QuickTimeModernSpriteTest::put32(ramp, i ? 0x10000 : 0);
		}

		const QuickTime::Version versions[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 2; v++) {
			Picture picture;
			Stream stream = redShape();
			stream.chunk(MKTAG('g', 'r', 'a', 'd'), ramp);
			stream.number(MKTAG('g', 'r', 'd', 't'), 0);
			stream.number(MKTAG('a', 'n', 'g', 'l'), 90 << 16);
			stream.rectangle(0, 0, 16, 10);
			Options options;
			options.version = versions[v];
			TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);

			// The component is read as 0x00FF up to 4.1.2 and as 0xFF00 from 5.02
			if (v == 0) {
				TS_ASSERT_LESS_THAN_EQUALS(redOf(picture.pixel(8, 4)), 1);
			} else {
				TS_ASSERT_LESS_THAN(0xFB, redOf(picture.pixel(8, 4)));
			}
		}
	}

	void test_a_shape_that_reaches_out_of_the_picture_is_cut_at_its_edge() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.rectangle(-4, -3, 6, 5);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"######..........\n"
			"######..........\n"
			"######..........\n"
			"######..........\n"
			"######..........\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
	}

	void test_the_pixels_at_the_cut_of_a_soft_shape_are_not_faded() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream;
		stream.color(255, 255, 0, 0);
		const int triangle[3][2] = {{4, -4}, {30, -4}, {4, 20}};
		stream.path(triangle, 3);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// The shape reaches out at the top and at the right. The row above the picture and the column after it do not fade the pixels
		// at the cut, and what is left of the shape is not drawn: its left edge is at the pixel 4, which it covers by a half
		for (int x = 5; x < kWidth; x++)
			TS_ASSERT_EQUALS(picture.pixel(x, 0), kRed);

		for (int y = 0; y < 8; y++)
			TS_ASSERT_EQUALS(picture.pixel(kWidth - 1, y), kRed);

		for (int x = 0; x < 4; x++)
			TS_ASSERT_EQUALS(picture.pixel(x, 0), kBlank);

		TS_ASSERT(picture.pixel(kWidth - 1, kHeight - 1) != kRed);
		TS_ASSERT(picture.pixel(4, 0) != kBlank && picture.pixel(4, 0) != kRed);
	}

	void test_the_pixels_at_the_border_of_a_soft_shape_are_blended_with_what_is_there() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream;
		stream.color(255, 255, 0, 0);
		const int diamond[4][2] = {{8, 1}, {13, 5}, {8, 9}, {3, 5}};
		stream.path(diamond, 4);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);

		TS_ASSERT_EQUALS(picture.pixel(8, 5), kRed);
		TS_ASSERT_EQUALS(picture.pixel(0, 0), kBlank);

		// Somewhere between the middle and the corners there are pixels that are neither the color of the shape nor the one under it
		uint blended = 0;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				const uint32 pixel = picture.pixel(x, y);
				if (pixel != kBlank && pixel != kRed) {
					blended++;
					TS_ASSERT_LESS_THAN(0x20, redOf(pixel));
					TS_ASSERT_LESS_THAN(redOf(pixel), 0xFF);
					TS_ASSERT_LESS_THAN_EQUALS((pixel >> 8) & 0xFF, 0x20u);
				}
			}
		}

		TS_ASSERT_LESS_THAN(8u, blended);
	}

	void test_a_matrix_that_flips_the_picture_flips_the_shapes() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.rectangle(1, 2, 4, 5);
		Options options;
		options.matrix = matrixOf(-1, 0, 0, 1, kWidth, 0);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"................\n"
			"................\n"
			"............###.\n"
			"............###.\n"
			"............###.\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
	}

	void test_a_matrix_that_turns_the_picture_a_quarter_turns_the_shapes() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.rectangle(2, 1, 6, 3);
		Options options;
		options.matrix = matrixOf(0, 1, -1, 0, 10, 0);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);

		// The point (x, y) goes to (10 - y, x)
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"................\n"
			"................\n"
			".......##.......\n"
			".......##.......\n"
			".......##.......\n"
			".......##.......\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
	}

	void test_the_buffer_of_the_codec_holds_the_picture_at_the_scale_of_the_image() {
		using namespace QuickTimeModernEffectsCurveTest;
		Stream stream = redShape();
		stream.rectangle(2, 1, 6, 4);

		// The matrix and the mask are for the blit that follows
		Options options;
		options.matrix = matrixOf(2, 0, 0, 2, 3, 3);
		const QuickTime::Region mask(Common::Rect(0, 0, 1, 1));
		options.mask = &mask;

		Picture direct;
		Picture buffer;
		TS_ASSERT_EQUALS(draw(stream.finish(), direct, options), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(draw(stream.finish(), buffer, options, true), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(buffer.shape(), Common::String(
			"................\n"
			"..####..........\n"
			"..####..........\n"
			"..####..........\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
		TS_ASSERT(direct.shape() != buffer.shape());
	}

	void test_a_shape_that_fills_the_outside_fills_what_the_outline_leaves_of_its_box() {
		using namespace QuickTimeModernEffectsCurveTest;
		const int triangle[3][2] = {{2, 1}, {10, 1}, {2, 7}};
		const char *inside =
			"................\n"
			"..#######.......\n"
			"..######........\n"
			"..#####.........\n"
			"..###...........\n"
			"..##............\n"
			"..#.............\n"
			"................\n"
			"................\n"
			"................\n";
		const char *outside =
			"................\n"
			".........#......\n"
			"........##......\n"
			".......###......\n"
			".....#####......\n"
			"....######......\n"
			"...#######......\n"
			"................\n"
			"................\n"
			"................\n";

		// The shape and its outside share the box of the shape, one the corner that the outline cuts off and the other the rest
		const int32 kinds[3] = {3, 5, 6};
		for (int k = 0; k < 3; k++) {
			Picture picture;
			Stream stream = redShape();
			stream.number(MKTAG('f', 'i', 'l', 'l'), kinds[k]);
			stream.path(triangle, 3);
			TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(picture.shape(), Common::String(k == 0 ? inside : outside));
		}
	}

	void test_a_transfer_mode_combines_the_pixels_of_the_picture_with_the_color_of_the_shape() {
		using namespace QuickTimeModernEffectsCurveTest;
		const QuickTime::Version versions[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (int v = 0; v < 2; v++) {
			Picture picture;
			picture.clear(0xFFFFFFFFu);
			picture.set(5, 3, 0xFF00FF00u);
			Stream stream = redShape();
			stream.chunk(MKTAG('x', 'f', 'e', 'r'), transferRecord(1, 0xA));
			stream.rectangle(4, 2, 8, 6);
			Options options;
			options.version = versions[v];
			TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);

			// The exclusive or of the pixel with the color of the shape
			TS_ASSERT_EQUALS(picture.pixel(4, 2), 0xFFFFFFFFu ^ kRed);
			TS_ASSERT_EQUALS(picture.pixel(5, 3), 0xFF00FF00u ^ kRed);
			TS_ASSERT_EQUALS(picture.pixel(8, 2), 0xFFFFFFFFu);
		}
	}

	void test_a_transfer_mode_that_copies_changes_nothing() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.chunk(MKTAG('x', 'f', 'e', 'r'), transferRecord(1, 1));
		stream.rectangle(4, 2, 8, 6);
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, Options()), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.pixel(5, 3), kRed);
	}

	void test_a_mask_that_is_a_rectangle_is_the_clip_of_the_shapes() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture picture;
		Stream stream = redShape();
		stream.rectangle(0, 0, 16, 10);
		const QuickTime::Region mask(Common::Rect(4, 2, 8, 6));
		Options options;
		options.mask = &mask;
		TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(picture.shape(), Common::String(
			"................\n"
			"................\n"
			"....####........\n"
			"....####........\n"
			"....####........\n"
			"....####........\n"
			"................\n"
			"................\n"
			"................\n"
			"................\n"));
	}

	void test_the_codec_asks_for_the_pixels_of_the_destination_and_takes_a_mask_that_is_a_rectangle_from_4_1_2() {
		using namespace QuickTimeModernEffectsCurveTest;
		const QuickTime::Region rectangle(Common::Rect(4, 2, 8, 6));
		QuickTime::Region other(Common::Rect(4, 2, 8, 6));
		other.subtract(QuickTime::Region(Common::Rect(5, 3, 6, 4)));

		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(versions[v]));
			QuickTimeModern::IcmFrame frame;
			QuickTimeModern::CodecWants wants;
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT(wants.flags & QuickTimeModern::kIcmWantsDestinationPixels);
			TS_ASSERT(wants.flags & QuickTimeModern::kIcmCanTransform);
			TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmCanMask));
			TS_ASSERT_EQUALS((wants.flags & QuickTimeModern::kIcmCanSrcExtract) != 0, versions[v] >= QuickTime::kVersion4_12);

			frame.mask = &rectangle;
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT_EQUALS((wants.flags & QuickTimeModern::kIcmCanMask) != 0, versions[v] >= QuickTime::kVersion4_12);

			frame.mask = &other;
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmCanMask));
		}
	}

	void test_a_16_bit_picture_takes_the_pair_of_pixels_of_the_color_of_the_shape() {
		using namespace QuickTimeModernEffectsCurveTest;
		const bool kinds[2] = {false, true};
		for (int k = 0; k < 2; k++) {
			Picture16 picture(kinds[k]);
			Stream stream = redShape();
			stream.rectangle(3, 2, 8, 5);
			TS_ASSERT_EQUALS(draw16(stream.finish(), picture, Options()), QuickTime::kNoErr);

			// Red as the 5 bits of the high bits of the component, and the top bit that the color of the original carries; the pixels of a
			// 5-6-5 picture are written with their two bytes the other way round
			const uint16 red = kinds[k] ? 0x00F8 : 0xFC00;
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++) {
					const bool inside = x >= 3 && x < 8 && y >= 2 && y < 5;
					TS_ASSERT_EQUALS(picture.pixel(x, y), inside ? red : kBlank16);
				}
			}
		}
	}

	void test_the_pixels_at_the_border_of_a_soft_shape_are_blended_in_5_bits_of_each_component_at_16_bits() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture16 picture(false);
		Stream stream;
		stream.color(255, 255, 0, 0);
		const int triangle[3][2] = {{1, 0}, {15, 9}, {1, 9}};
		stream.path(triangle, 3);
		TS_ASSERT_EQUALS(draw16(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// Along the slanting edge there are pixels that are neither the background nor the red
		int mixed = 0;
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++) {
				const uint16 value = picture.pixel(x, y);
				if (value != kBlank16 && (value & 0x7FFF) != 0x7C00)
					mixed++;
			}
		}

		TS_ASSERT_LESS_THAN(0, mixed);
	}

	void test_two_pixels_of_a_pair_are_mixed_by_the_halves_of_the_mask() {
		using namespace QuickTimeModern;
		// A weight of one half of 5 bit components: the blue, the green and the red are 15 or 16 steps from the end that they come from
		TS_ASSERT_EQUALS(Span16Writer::blendPair(0, 0xFFFF0000u, 0x7FFF7FFFu, 0x8000), 0x3DEF7FFFu);
		TS_ASSERT_EQUALS(Span16Writer::blendPair(0, 0x0000FFFFu, 0x7FFF7FFFu, 0x8000), 0x00003DEFu);
		TS_ASSERT_EQUALS(Span16Writer::blendPair(0x12345678u, 0xFFFFFFFFu, 0x7FFF7FFFu, 0x10000), 0x7FFF7FFFu);
		TS_ASSERT_EQUALS(Span16Writer::blendPair(0x12345678u, 0, 0x7FFF7FFFu, 0x4000), 0x7FFF7FFFu);
	}

	void test_a_pair_of_pixels_of_5_6_5_is_made_in_the_5_5_5_form_and_back() {
		using namespace QuickTimeModern;
		// A red pixel and a blue one, the first pixel of the pair in the low half of the word
		const uint32 word = (0x001Fu << 16) | 0xF800u;
		TS_ASSERT_EQUALS(Span16Writer::load565Pair(word), 0x7C00001Fu);
		TS_ASSERT_EQUALS(Span16Writer::store565Pair(0x7C00001Fu), word);
		TS_ASSERT_EQUALS(Span16Writer::store565Pair(Span16Writer::load565Pair(0xFFFFFFFFu)), 0xFFFFFFFFu);
		TS_ASSERT_EQUALS(Span16Writer::load565Pair(0), 0u);

		// The last bit of the green of 5 bits is the last two of the green of 6 bits
		TS_ASSERT_EQUALS(Span16Writer::store565Pair(0x00200020u), 0x00600060u);
	}

	void test_the_color_of_a_shape_is_the_5_bits_of_each_component_and_the_top_bit_of_the_alpha() {
		using namespace QuickTimeModern;
		TS_ASSERT_EQUALS(Span16Writer::pairOfColor(0xFFFF0000u), 0xFC00FC00u);
		TS_ASSERT_EQUALS(Span16Writer::pairOfColor(0x7F00FF00u), 0x03E003E0u);
		TS_ASSERT_EQUALS(Span16Writer::pairOfColor(0x800000FFu), 0x801F801Fu);
	}

	void test_the_pixels_of_a_gradient_at_16_bits_are_dithered_by_a_number_for_each_pixel_of_a_pair() {
		using namespace QuickTimeModernEffectsCurveTest;
		Picture16 picture(false);
		Stream stream = redShape();
		stream.chunk(MKTAG('g', 'r', 'a', 'd'), flatGrey());
		stream.number(MKTAG('g', 'r', 'd', 't'), 0);
		stream.number(MKTAG('a', 'n', 'g', 'l'), 90 << 16);
		stream.rectangle(0, 0, 16, 10);
		TS_ASSERT_EQUALS(draw16(stream.finish(), picture, Options()), QuickTime::kNoErr);

		// A grey of 0x8000 with the numbers that the pixels are moved by: the rows of an odd number start with the first of them
		for (int x = 0; x < kWidth; x += 2) {
			TS_ASSERT_EQUALS(picture.pixel(x, 1), 0x3DEF);
			TS_ASSERT_EQUALS(picture.pixel(x + 1, 1), 0x4210);
			TS_ASSERT_EQUALS(picture.pixel(x, 2), 0x4210);
			TS_ASSERT_EQUALS(picture.pixel(x + 1, 2), 0x3DEF);
		}
	}

	void test_a_gradient_of_a_kind_that_is_not_set_up_is_the_first_color_of_its_ramp() {
		using namespace QuickTimeModernEffectsCurveTest;
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Picture picture;
			Stream stream = redShape();
			Bytes ramp = redToBlue();
			if (versions[v] >= QuickTime::kVersion5_02) {
				// The components of the stops are big endian from 5.02
				ramp.clear();
				const uint16 first[4] = {0xFFFF, 0xFFFF, 0, 0};
				const uint16 last[4] = {0xFFFF, 0, 0, 0xFFFF};
				for (int i = 0; i < 4; i++)
					QuickTimeModernSpriteTest::put16(ramp, first[i]);

				QuickTimeModernSpriteTest::put32(ramp, 0);
				for (int i = 0; i < 4; i++)
					QuickTimeModernSpriteTest::put16(ramp, last[i]);

				QuickTimeModernSpriteTest::put32(ramp, 0x10000);
			}

			stream.chunk(MKTAG('g', 'r', 'a', 'd'), ramp);
			stream.number(MKTAG('g', 'r', 'd', 't'), 2);
			stream.number(MKTAG('r', 'a', 'd', 'i'), 8 << 16);
			stream.rectangle(0, 0, 16, 10);
			Options options;
			options.version = versions[v];
			TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);

			// Red with the dither of the row, whatever the place of the pixel
			for (int y = 0; y < kHeight; y++) {
				for (int x = 0; x < kWidth; x++) {
					TS_ASSERT(redOf(picture.pixel(x, y)) == 0xFF || redOf(picture.pixel(x, y)) == 0xFD);
					TS_ASSERT_LESS_THAN(blueOf(picture.pixel(x, y)), 2);
					TS_ASSERT_EQUALS(picture.pixel(x, y), picture.pixel(0, y));
				}
			}
		}
	}

	void test_the_space_of_xyz_does_not_move_the_components_of_the_colors() {
		using namespace QuickTimeModernEffectsCurveTest;

		// The darker of each component of the pixel and of the shape, in the RGB space and in the one of XYZ
		Picture rgb;
		Picture xyz;
		const uint32 spaces[2] = {1, 6};
		Picture *pictures[2] = {&rgb, &xyz};
		for (int i = 0; i < 2; i++) {
			pictures[i]->clear(0xFF80C0E0u);
			Stream stream = redShape();
			stream.color(255, 0x90, 0xFF, 0x50);
			stream.chunk(MKTAG('x', 'f', 'e', 'r'), transferRecord(spaces[i], 5));
			stream.rectangle(4, 2, 8, 6);
			TS_ASSERT_EQUALS(draw(stream.finish(), *pictures[i], Options()), QuickTime::kNoErr);
		}

		// The alpha of the pixel is not one of the components of the space
		TS_ASSERT_EQUALS(rgb.pixel(5, 3), 0x0080C050u);
		TS_ASSERT_EQUALS(xyz.pixel(5, 3), rgb.pixel(5, 3));
		TS_ASSERT_EQUALS(xyz.pixel(0, 0), 0xFF80C0E0u);
	}

	void test_the_cie_spaces_of_a_transfer_mode_make_the_pixels_as_the_original_does() {
		using namespace QuickTimeModernEffectsCurveTest;

		// A pixel of (200, 100, 50) with a shape of (80, 160, 220) over it, the mode being the darker of each component (5), the product (11)
		// or the sum (2) of them in the space of Yxy (5), XYZ (6), Luv (7), Lab (8) or YIQ (9). The pixels are the ones that the original
		// makes; the white point of its conversions has no Y that fits, which is why most of them are far from the colours.
		struct Case {
			uint32 space;
			byte operation;
			uint32 pixel;
		};

		const Case cases[] = {
			{5, 5, 0x003E64C6}, {5, 11, 0x00000000}, {5, 2, 0x00A97FB9},
			{6, 5, 0x00506432}, {6, 11, 0x003E3E2B}, {6, 2, 0x00FFFFFF},
			{7, 5, 0x00000000}, {7, 11, 0x00000000}, {7, 2, 0x00000000},
			{8, 5, 0x00070018}, {8, 11, 0x00F600F8}, {8, 2, 0x000F000D},
			{9, 5, 0x00000000}, {9, 11, 0x00000000}, {9, 2, 0x00000000}
		};

		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			for (uint c = 0; c < ARRAYSIZE(cases); c++) {
				Picture picture;
				Stream stream;
				stream.color(255, 200, 100, 50);
				stream.number(MKTAG('a', 'n', 't', 'i'), 0);
				stream.rectangle(0, 0, 16, 10);
				stream.chunk(MKTAG('x', 'f', 'e', 'r'), transferRecord(cases[c].space, cases[c].operation));
				stream.color(255, 80, 160, 220);
				stream.rectangle(4, 2, 8, 6);
				Options options;
				options.version = versions[v];
				TS_ASSERT_EQUALS(draw(stream.finish(), picture, options), QuickTime::kNoErr);
				TS_ASSERT_EQUALS(picture.pixel(5, 3), cases[c].pixel);
				TS_ASSERT_EQUALS(picture.pixel(0, 0), 0xFFC86432u);
			}
		}
	}

	void test_a_point_is_on_a_shape_when_a_shape_covers_its_pixel() {
		using namespace QuickTimeModernEffectsCurveTest;
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Stream stream;
			stream.color(255, 255, 0, 0);
			stream.number(MKTAG('a', 'n', 't', 'i'), 1);
			stream.rectangle(4, 2, 8, 6);
			const Bytes data = stream.finish();
			TS_ASSERT(QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 5, 3));
			TS_ASSERT(QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 4, 2));
			TS_ASSERT(QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 7, 5));
			TS_ASSERT(!QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 8, 5));
			TS_ASSERT(!QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 3, 3));
			TS_ASSERT(!QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 5, 6));
			TS_ASSERT(!QuickTimeModern::curveHitTest(versions[v], data.data(), data.size(), 100, 100));
		}
	}

	void test_the_pixels_that_a_hit_test_finds_are_the_ones_of_the_shapes() {
		using namespace QuickTimeModernEffectsCurveTest;
		Stream stream = redShape();
		stream.rectangle(4, 2, 8, 6);
		Bytes data = stream.finish();
		Common::Array<byte> alpha;
		QuickTimeModern::curveHitPixels(QuickTime::kVersion4_12, kWidth, kHeight, data.data(), data.size(), alpha);
		TS_ASSERT_EQUALS(alpha.size(), (uint)(kWidth * kHeight));
		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				TS_ASSERT_EQUALS(alpha[(uint)(y * kWidth + x)], x >= 4 && x < 8 && y >= 2 && y < 6 ? 255 : 0);
		}

		// A picture that is all shape has no list: every pixel is found
		Stream whole = redShape();
		whole.rectangle(0, 0, kWidth, kHeight);
		data = whole.finish();
		QuickTimeModern::curveHitPixels(QuickTime::kVersion4_12, kWidth, kHeight, data.data(), data.size(), alpha);
		TS_ASSERT(alpha.empty());
	}

	void test_the_hint_of_the_depth_decides_the_pixel_format_from_4_1_2_and_the_buffer_of_the_picture() {
		using namespace QuickTimeModernEffectsCurveTest;
		const Bytes hinted32 = streamWithDepthHint(32);
		const Bytes hinted16 = streamWithDepthHint(16 | 0x80000000u);
		const Bytes plain = streamWithDepthHint(0);

		// 4.1.2 and 5.02: one format, the one of the display or the one that the hint asks for when it is deeper
		const QuickTime::Version later[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 2; v++) {
			Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(later[v]));
			QuickTimeModern::IcmFrame frame;
			frame.destinationFormat = QuickTimeModern::kPixel16LE555;
			QuickTimeModern::CodecWants wants;

			frame.data = plain.data();
			frame.size = plain.size();
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(wants.pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel16LE555);
			TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmRequiresOffscreen));

			frame.data = hinted32.data();
			frame.size = hinted32.size();
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(wants.pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);

			// The top bit of the hint asks for a buffer of its own
			frame.data = hinted16.data();
			frame.size = hinted16.size();
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel16LE555);
			TS_ASSERT(wants.flags & QuickTimeModern::kIcmRequiresOffscreen);

			// A mode of the transfer that asks for the alpha channel needs the pixels of 32 bits
			frame.data = plain.data();
			frame.size = plain.size();
			frame.mode.mode = QuickTimeModern::kModeStraightAlpha;
			TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);
		}
	}

	void test_the_formats_up_to_3_0_are_the_ones_of_the_display_first_and_the_hint_is_only_the_buffer() {
		using namespace QuickTimeModernEffectsCurveTest;
		const Bytes hinted32 = streamWithDepthHint(32);
		Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(QuickTime::kVersion3_0));
		QuickTimeModern::IcmFrame frame;
		frame.destinationFormat = QuickTimeModern::kPixel16LE565;
		frame.data = hinted32.data();
		frame.size = hinted32.size();
		QuickTimeModern::CodecWants wants;
		TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
		TS_ASSERT(wants.pixelFormats.size() >= 2);
		TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel16LE565);
		TS_ASSERT(hasFormat(wants.pixelFormats, QuickTimeModern::kPixel16LE555));
		TS_ASSERT(hasFormat(wants.pixelFormats, QuickTimeModern::kPixel32BGRA));

		frame.destinationFormat = QuickTimeModern::kPixel32BGRA;
		TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(wants.pixelFormats[0], (QuickTime::OSType)QuickTimeModern::kPixel32BGRA);
	}

	void test_a_mask_that_is_a_rectangle_is_clipped_by_the_codec_at_3_0_when_the_picture_starts_at_its_first_pixel() {
		using namespace QuickTimeModernEffectsCurveTest;
		const QuickTime::Region rectangle(Common::Rect(4, 2, 8, 6));
		Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(QuickTime::kVersion3_0));
		QuickTimeModern::IcmFrame frame;
		QuickTimeModern::CodecWants wants;
		frame.mask = &rectangle;
		TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
		TS_ASSERT(wants.flags & QuickTimeModern::kIcmCanClipRectangular);
		TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmCanMask));

		// A picture that is drawn from a place that is not its first pixel has no such clip
		frame.sourceRect = Common::Rect(2, 0, 10, 10);
		TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
		TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmCanClipRectangular));

		frame.sourceRect = Common::Rect(0, 0, 10, 10);
		QuickTime::Region other(Common::Rect(4, 2, 8, 6));
		other.subtract(QuickTime::Region(Common::Rect(5, 3, 6, 4)));
		frame.mask = &other;
		TS_ASSERT_EQUALS(codec->preDecompress(nullptr, frame, wants), QuickTime::kNoErr);
		TS_ASSERT(!(wants.flags & QuickTimeModern::kIcmCanClipRectangular));
	}

	void test_a_span_at_8_bits_fills_the_pixels_with_the_entry_and_fades_only_the_first_pixel_and_the_one_after_it() {
		QuickTimeModern::IndexedDevice device(QuickTime::kVersion4_12);
		device.setPalette(8, QuickTimeModern::defaultIndexedPalette(8), 256);
		Graphics::ManagedSurface picture(16, 2, Graphics::PixelFormat::createFormatCLUT8());
		picture.fillRect(Common::Rect(16, 2), 0);
		Graphics::Surface &surface = *picture.surfacePtr();
		QuickTimeModern::Span8Writer writer(surface, device, 0, false);

		QuickTimeModern::SpanRow span;
		span.row = 1;
		span.start = 3;
		span.end = 11;
		span.leftPixels = 0;
		span.leftCoverage = 0x8000;
		span.rightPixels = 1;
		span.rightCoverage = 0x8000;
		writer.draw(span, 77, true);

		const byte *row = static_cast<const byte *>(surface.getBasePtr(0, 1));
		for (int x = 0; x < 16; x++) {
			if (x == 3 || x == 11) {
				TS_ASSERT(row[x] != 0 && row[x] != 77);
			} else if (x > 3 && x < 11) {
				TS_ASSERT_EQUALS(row[x], 77);
			} else {
				TS_ASSERT_EQUALS(row[x], 0);
			}
		}

		// The first row was not touched
		TS_ASSERT_EQUALS(*static_cast<const byte *>(surface.getBasePtr(5, 0)), 0);
	}

	void test_a_span_at_8_bits_without_soft_edges_has_no_faded_pixel() {
		QuickTimeModern::IndexedDevice device(QuickTime::kVersion4_12);
		device.setPalette(8, QuickTimeModern::defaultIndexedPalette(8), 256);
		Graphics::ManagedSurface picture(16, 1, Graphics::PixelFormat::createFormatCLUT8());
		picture.fillRect(Common::Rect(16, 1), 0);
		Graphics::Surface &surface = *picture.surfacePtr();
		QuickTimeModern::Span8Writer writer(surface, device, 0, false);

		QuickTimeModern::SpanRow span;
		span.row = 0;
		span.start = 2;
		span.end = 9;
		span.leftPixels = 0;
		span.leftCoverage = 0x8000;
		span.rightPixels = 0;
		span.rightCoverage = 0;
		writer.draw(span, 33, false);

		const byte *row = static_cast<const byte *>(surface.getBasePtr(0, 0));
		for (int x = 0; x < 16; x++)
			TS_ASSERT_EQUALS(row[x], (x >= 2 && x < 9) ? 33 : 0);
	}

	void test_a_pixel_at_8_bits_that_is_faded_by_all_of_its_colour_is_the_colour() {
		QuickTimeModern::IndexedDevice device(QuickTime::kVersion4_12);
		device.setPalette(8, QuickTimeModern::defaultIndexedPalette(8), 256);
		Graphics::ManagedSurface picture(4, 1, Graphics::PixelFormat::createFormatCLUT8());
		Graphics::Surface &surface = *picture.surfacePtr();
		QuickTimeModern::Span8Writer writer(surface, device, 0, false);
		TS_ASSERT_EQUALS(writer.blend(12, 200, 0x10000), 200);
		TS_ASSERT_EQUALS(writer.blend(12, 12, 0x8000), 12);
	}

	void test_a_pixel_that_fades_by_a_weight_outside_0_to_1_carries_into_the_channels_above() {
		using namespace QuickTimeModernEffectsCurveTest;
		BlendProbe probe;
		TS_ASSERT_EQUALS(probe.mix(0xFFFFFFFFu, 0xFFE09020u, 0x8000), 0xFFEFC78Fu);
		TS_ASSERT_EQUALS(probe.mix(0xFFFFFFFFu, 0xFFE09020u, 0x30000), 0xFFFFFE62u);
		TS_ASSERT_EQUALS(probe.mix(0xFFFFFFFFu, 0xFFE09020u, -0x18000), 0xFF2DA74Du);
		TS_ASSERT_EQUALS(probe.mix(0xFFFFFFFFu, 0xFFE09020u, 0x50000), 0xFFFFFCA4u);
		TS_ASSERT_EQUALS(probe.mix(0xFF000000u, 0xFFE09020u, 0x10000), 0xFFE09020u);
	}

	void test_a_stream_without_data_or_a_destination_is_refused() {
		using namespace QuickTimeModernEffectsCurveTest;
		Common::ScopedPtr<QuickTimeModern::ImageCodec> codec(QuickTimeModern::createCurveCodec(QuickTime::kVersion4_12));
		QuickTimeModern::IcmFrame frame;
		uint16 completion = 0;
		TS_ASSERT_EQUALS(codec->bandDecompress(nullptr, frame, completion), (QuickTime::ComponentResult)QuickTimeModern::kParamErr);
	}
};
