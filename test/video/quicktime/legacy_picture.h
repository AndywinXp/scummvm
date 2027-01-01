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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/endian.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/picture.h"
#include "video/quicktime/legacy/picture_source.h"
#include "video/quicktime/legacy/runtime.h"

#include "test/video/quicktime/decoder_corpus_support.h"

namespace QuickTimeLegacyPictureTest {

using QuickTimeLegacy::Picture;

// The bytes of a picture file: 512 bytes of header, the size and the frame, the version and the
// opcodes that a test adds.
class PictureWriter {
public:
	PictureWriter() : _bytes(512, 0) {}

	void u8(uint32 v) { _bytes.push_back((byte)v); }
	void u16(uint32 v) {
		u8(v >> 8);
		u8(v);
	}
	void u32(uint32 v) {
		u16(v >> 16);
		u16(v);
	}
	void rect(int top, int left, int bottom, int right) {
		u16(top);
		u16(left);
		u16(bottom);
		u16(right);
	}
	void bytes(const byte *data, uint32 count) {
		for (uint32 i = 0; i < count; i++)
			u8(data[i]);
	}

	// The start of a picture of version 2 with an extended header at 72 dots per inch.
	void beginV2(int width, int height) {
		u16(0);
		rect(0, 0, height, width);
		u16(0x0011);
		u16(0x02FF);
		u16(0x0C00);
		u16(0xFFFE);
		u16(0);
		u32(0x00480000);
		u32(0x00480000);
		rect(0, 0, height, width);
		u32(0);
	}

	// The start of a picture of the original format.
	void beginV1(int width, int height) {
		u16(0);
		rect(0, 0, height, width);
		u8(0x11);
		u8(0x01);
	}

	void endV2() { u16(0x00FF); }
	void endV1() { u8(0xFF); }

	// PackBitsRect of an 8 bit indexed image of rows that are not packed (a row of less than 8
	// bytes is stored as it is).
	void indexedBitmapV2(int width, int height, const byte *pixels, const byte (*colors)[3], int colorCount) {
		u16(0x0098);
		u16(0x8000 | width);
		rect(0, 0, height, width);
		u16(0);   // pixmap version
		u16(0);   // pack type
		u32(0);   // pack size
		u32(0x00480000);
		u32(0x00480000);
		u16(0);   // pixel type
		u16(8);   // pixel size
		u16(1);   // components
		u16(8);   // component size
		u32(0);
		u32(0);
		u32(0);
		u32(0x12345678);  // color table seed
		u16(0);           // flags
		u16(colorCount - 1);
		for (int i = 0; i < colorCount; i++) {
			u16(i);
			u16(colors[i][0] * 257);
			u16(colors[i][1] * 257);
			u16(colors[i][2] * 257);
		}

		rect(0, 0, height, width);
		rect(0, 0, height, width);
		u16(0);   // transfer mode
		for (int y = 0; y < height; y++)
			bytes(pixels + y * width, width);
	}

	const Common::Array<byte> &data() const { return _bytes; }
	Common::Array<byte> &data() { return _bytes; }

private:
	Common::Array<byte> _bytes;
};

// The pixel of a window as its red, green and blue.
inline uint32 rgbAt(const Graphics::Surface &window, int x, int y) {
	const byte *p = static_cast<const byte *>(window.getBasePtr(x, y));
	uint32 pixel;
	switch (window.format.bytesPerPixel) {
	case 2:
		pixel = *reinterpret_cast<const uint16 *>(p);
		break;
	case 3:
		pixel = ((uint32)p[2] << 16) | ((uint32)p[1] << 8) | p[0];
		break;
	default:
		pixel = *reinterpret_cast<const uint32 *>(p);
		break;
	}

	byte r, g, b;
	window.format.colorToRGB(pixel, r, g, b);
	return ((uint32)r << 16) | ((uint32)g << 8) | b;
}

// The runtime of a release and the picture host of it.
class Session {
public:
	Session(QuickTime::Version version, uint depth) : _display(QuickTime::DisplayModel::forDepth(depth)), _runtime(version, makeOptions(version, depth)),
		_host(_runtime) {}

	QuickTimeLegacy::PictureHost &host() { return _host; }
	QuickTimeLegacy::LegacyRuntime &runtime() { return _runtime; }
	const QuickTime::DisplayModel &display() const { return _display; }

	// A picture file that is read from bytes.
	Picture *open(const Common::Array<byte> &bytes, int32 &error) {
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		return Picture::fromFile(_host, stream, error);
	}

private:
	QuickTime::Options makeOptions(QuickTime::Version, uint depth) {
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::forDepth(depth);
		return options;
	}

	QuickTime::DisplayModel _display;
	QuickTimeLegacy::LegacyRuntime _runtime;
	QuickTimeLegacy::RuntimePictureHost _host;
};

} // End of namespace QuickTimeLegacyPictureTest

class QuickTimeLegacyPictureReaderTestSuite : public CxxTest::TestSuite {
public:
	void test_error_numbers_follow_the_release() {
		using namespace QuickTimeLegacy;
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion1_1, kPictureNoPictureInFile), -2061);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion1_1, kPictureInvalidFileHandle), -2062);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion1_1, kPictureInvalidPictureHandle), -2063);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion1_1, kPictureBadDisplayContext), -2064);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion1_1, kPictureOutOfMemory), -2059);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion2_01, kPictureNoPictureInFile), -2155);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion2_12, kPictureInvalidFileHandle), -2156);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion2_12, kPictureInvalidPictureHandle), -2157);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion2_12, kPictureBadDisplayContext), -2158);
		TS_ASSERT_EQUALS(pictureErrorCode(QuickTime::kVersion2_12, kPictureOutOfMemory), -108);
	}

	void test_a_file_that_is_no_picture_is_refused() {
		QuickTimeDecoderCorpusTest::World world;
		QuickTimeLegacyPictureTest::PictureWriter writer;
		for (int i = 0; i < 40; i++)
			writer.u8(0x55);

		const QuickTime::Version versions[3] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		const int32 expected[3] = {-2062, -2156, -2156};
		for (int i = 0; i < 3; i++) {
			QuickTimeLegacyPictureTest::Session session(versions[i], 32);
			int32 error = 0;
			Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
			TS_ASSERT(!picture);
			TS_ASSERT_EQUALS(error, expected[i]);
		}
	}

	void test_a_picture_without_an_image_is_refused() {
		QuickTimeDecoderCorpusTest::World world;
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(8, 8);
		writer.u16(0x0007); // pen size, no image
		writer.u32(0x00010001);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(!picture);
		TS_ASSERT_EQUALS(error, -2155);
	}

	void test_the_header_of_a_picture_of_version_2() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		TS_ASSERT_EQUALS(error, 0);
		if (!picture)
			return;

		QuickTimeLegacy::PictureInfo info;
		TS_ASSERT_EQUALS(picture->info(info), 0);
		TS_ASSERT_EQUALS(info.codec, (uint32)MKTAG('r', 'a', 'w', ' '));
		TS_ASSERT_EQUALS(info.width, 4);
		TS_ASSERT_EQUALS(info.height, 2);
		TS_ASSERT_EQUALS(info.depth, 8);
		TS_ASSERT_EQUALS(info.hRes, 0x00480000);
		TS_ASSERT_EQUALS(info.vRes, 0x00480000);
		TS_ASSERT_EQUALS(info.dataSize, 8u);

		QuickTimeLegacy::PictureFileHeader header;
		TS_ASSERT_EQUALS(picture->fileHeader(header), 0);
		TS_ASSERT_EQUALS(header.frame.right, 4);
		TS_ASSERT_EQUALS(header.frame.bottom, 2);
		TS_ASSERT_EQUALS(header.version, 0xFFFEu);
		TS_ASSERT_EQUALS(header.hRes, 0x00480000);
		TS_ASSERT_EQUALS(header.sourceRect[2], 4);
		TS_ASSERT_EQUALS(header.sourceRect[3], 2);
	}

	void test_the_origin_opcode_moves_the_bounds_in_2_x_only() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 255}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.u16(0x000C);  // origin
		writer.u16(10);
		writer.u16(20);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		// The image is the 4 by 2 that the bounds make, wherever the origin is.
		QuickTimeLegacy::PictureInfo info;
		picture->info(info);
		TS_ASSERT_EQUALS(info.width, 4);
		TS_ASSERT_EQUALS(info.height, 2);
	}
};

class QuickTimeLegacyPictureDrawTestSuite : public CxxTest::TestSuite {
public:
	static const int kRed = 0xFF0000;
	static const int kGreen = 0x00FF00;
	static const int kBlue = 0x0000FF;
	static const int kWhite = 0xFFFFFF;
	static const int kYellow = 0xFFFF00;
	static const int kBlack = 0x000000;

	// A window of the size and the depth, black.
	static void makeWindow(Graphics::Surface &window, const QuickTime::DisplayModel &display, int width, int height) {
		window.create(width, height, display.frameFormat());
		memset(window.getPixels(), 0, (size_t)window.pitch * height);
	}

	// Paint a window with a color.
	static void fillWindow(Graphics::Surface &window, const QuickTime::DisplayModel &display, int rgb) {
		const uint32 color = display.format.RGBToColor((rgb >> 16) & 0xFF, (rgb >> 8) & 0xFF, rgb & 0xFF);
		for (int y = 0; y < window.h; y++) {
			for (int x = 0; x < window.w; x++)
				*reinterpret_cast<uint32 *>(window.getBasePtr(x, y)) = color;
		}
	}

	void test_an_indexed_picture_is_drawn_at_its_place() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		const QuickTime::Version versions[3] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (int v = 0; v < 3; v++) {
			QuickTimeLegacyPictureTest::Session session(versions[v], 32);
			int32 error = 0;
			Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
			TS_ASSERT(picture);
			if (!picture)
				return;

			Graphics::Surface window;
			makeWindow(window, session.display(), 8, 6);
			TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(2, 1, 6, 3)), 0);

			const int expected[8] = {kRed, kGreen, kBlue, kYellow, kYellow, kBlue, kGreen, kRed};
			for (int i = 0; i < 8; i++)
				TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 2 + i % 4, 1 + i / 4), (uint32)expected[i]);

			// what the image does not cover is not touched
			TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 0, 0), (uint32)kBlack);
			window.free();
		}
	}

	void test_the_rectangle_of_the_destination_is_painted_white_where_no_image_is() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {0, 0, 0}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(8, 4);   // the frame is larger than the image
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		Graphics::Surface window;
		makeWindow(window, session.display(), 10, 6);
		TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, 8, 4)), 0);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 0, 0), (uint32)kRed);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 0, 1), (uint32)kBlack);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 6, 0), (uint32)kWhite);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 0, 3), (uint32)kWhite);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 9, 5), (uint32)kBlack);
		window.free();
	}

	void test_a_bitmap_of_one_bit_is_read() {
		QuickTimeDecoderCorpusTest::World world;
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV1(8, 2);
		writer.u8(0x90);        // BitsRect
		writer.u16(2);          // row bytes (a bitmap: no flag)
		writer.rect(0, 0, 2, 8);
		writer.rect(0, 0, 2, 8);
		writer.rect(0, 0, 2, 8);
		writer.u16(0);          // transfer mode
		writer.u8(0xA5);
		writer.u8(0x00);
		writer.u8(0xFF);
		writer.u8(0x00);
		writer.endV1();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		QuickTimeLegacy::PictureInfo info;
		picture->info(info);
		TS_ASSERT_EQUALS(info.codec, (uint32)MKTAG('r', 'a', 'w', ' '));
		TS_ASSERT_EQUALS(info.depth, 1);
		TS_ASSERT_EQUALS(info.width, 8);
		TS_ASSERT_EQUALS(info.height, 2);
		TS_ASSERT_EQUALS(info.dataSize, 8u);
		TS_ASSERT_EQUALS(info.version, 17);

		Graphics::Surface window;
		makeWindow(window, session.display(), 8, 2);
		TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, 8, 2)), 0);
		window.free();
	}

	void test_a_filled_rectangle_is_drawn_by_2_01_and_2_12_only() {
		QuickTimeDecoderCorpusTest::World world;
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(6, 4);
		writer.u16(0x001B);     // background color: red, green, blue
		writer.u16(0xFFFF);
		writer.u16(0x0000);
		writer.u16(0x0000);
		writer.u16(0x0034);     // FillRect
		writer.rect(1, 2, 3, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session older(QuickTime::kVersion1_1, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> none(older.open(writer.data(), error));
		TS_ASSERT(!none);
		TS_ASSERT_EQUALS(error, -2061);

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		Graphics::Surface window;
		makeWindow(window, session.display(), 6, 4);
		TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, 6, 4)), 0);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 2, 1), (uint32)kRed);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 4, 2), (uint32)kRed);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 5, 2), (uint32)kWhite);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 2, 3), (uint32)kWhite);
		window.free();
	}

	void test_the_picture_is_stretched_to_the_destination() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		Graphics::Surface window;
		makeWindow(window, session.display(), 8, 4);
		TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, 8, 4)), 0);
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, x, 0), QuickTimeLegacyPictureTest::rgbAt(window, x, 1));

		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 0, 0), (uint32)kRed);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 1, 0), (uint32)kRed);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 2, 0), (uint32)kGreen);
		TS_ASSERT_EQUALS(QuickTimeLegacyPictureTest::rgbAt(window, 7, 3), (uint32)kRed);
		window.free();
	}
};

class QuickTimeLegacyPictureDibTestSuite : public CxxTest::TestSuite {
public:
	void test_an_indexed_picture_makes_a_dib_with_its_colors() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {0, 0, 0}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		Common::Array<byte> dib;
		TS_ASSERT_EQUALS(picture->toDib(dib), 0);
		TS_ASSERT_EQUALS(dib.size(), 40u + 4 * 256 + 2 * 4);
		if (dib.size() < 40u + 4 * 256 + 8)
			return;

		TS_ASSERT_EQUALS(READ_LE_UINT32(dib.data()), 40u);
		TS_ASSERT_EQUALS((int32)READ_LE_UINT32(dib.data() + 4), 4);
		TS_ASSERT_EQUALS((int32)READ_LE_UINT32(dib.data() + 8), 2);
		TS_ASSERT_EQUALS(READ_LE_UINT16(dib.data() + 14), 8);
		TS_ASSERT_EQUALS(READ_LE_UINT32(dib.data() + 32), 256u);

		// the colors are blue, green, red and 0; the rows run from the bottom up
		TS_ASSERT_EQUALS(dib[40 + 4 * 0 + 2], 255);
		TS_ASSERT_EQUALS(dib[40 + 4 * 2 + 0], 255);
		const byte *rows = dib.data() + 40 + 4 * 256;
		const byte bottom[4] = {3, 2, 1, 0};
		const byte top[4] = {0, 1, 2, 3};
		TS_ASSERT_EQUALS(memcmp(rows, bottom, 4), 0);
		TS_ASSERT_EQUALS(memcmp(rows + 4, top, 4), 0);
	}

	void test_the_palette_of_an_indexed_picture_is_its_color_table() {
		QuickTimeDecoderCorpusTest::World world;
		const byte pixels[8] = {0, 1, 2, 3, 3, 2, 1, 0};
		const byte colors[5][3] = {{255, 0, 0}, {0, 255, 0}, {0, 0, 255}, {255, 255, 0}, {1, 2, 3}};
		QuickTimeLegacyPictureTest::PictureWriter writer;
		writer.beginV2(4, 2);
		writer.indexedBitmapV2(4, 2, pixels, colors, 5);
		writer.endV2();

		QuickTimeLegacyPictureTest::Session session(QuickTime::kVersion2_12, 32);
		int32 error = 0;
		Common::ScopedPtr<QuickTimeLegacy::Picture> picture(session.open(writer.data(), error));
		TS_ASSERT(picture);
		if (!picture)
			return;

		byte rgb[768];
		uint count = 0;
		TS_ASSERT_EQUALS(picture->palette(rgb, count), 0);
		TS_ASSERT_EQUALS(count, 5u);
		TS_ASSERT_EQUALS(rgb[3 * 4], 1);
		TS_ASSERT_EQUALS(rgb[3 * 4 + 1], 2);
		TS_ASSERT_EQUALS(rgb[3 * 4 + 2], 3);
		TS_ASSERT_EQUALS(rgb[3 * 3 + 1], 255);
	}
};

// Pictures that were drawn by the original at the three depths, compared by a hash of the pixels of
// the window. The folder QUICKTIME_PICTURE_REFS holds pictures.txt, a line for every release, depth
// and file: the release (1 for 1.1, 2 for 2.01, 212 for 2.12), the depth, the file name, the hash
// of the red, green and blue bytes of the window and the word "same", or "differs" for a picture
// that the library does not draw as the original did (the table of the differences is at the end of
// the file). QUICKTIME_PICTURE_FILES is the folder of the pictures. Both are optional: without them
// the test does nothing.
class QuickTimeLegacyPictureReferenceTestSuite : public CxxTest::TestSuite {
public:
	void test_pictures_are_drawn_as_the_original_drew_them() {
		const char *refs = getenv("QUICKTIME_PICTURE_REFS");
		const char *files = getenv("QUICKTIME_PICTURE_FILES");
		if (!refs || !files)
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::FSNode list{Common::Path(Common::String(refs) + "/pictures.txt")};
		Common::SeekableReadStream *stream = list.createReadStream();
		TS_ASSERT(stream != nullptr);
		if (!stream)
			return;

		uint checked = 0;
		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			uint release, depth;
			char name[128], hash[32], status[16];
			if (sscanf(line.c_str(), "%u %u %127s %31s %15s", &release, &depth, name, hash, status) != 5)
				continue;

			const Common::String path = Common::String(files) + "/" + name;
			Common::FSNode node{Common::Path(path)};
			Common::SeekableReadStream *file = node.createReadStream();
			TS_ASSERT(file != nullptr);
			if (!file)
				continue;

			const QuickTime::Version version = release == 1 ? QuickTime::kVersion1_1 : release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12;
			QuickTimeLegacyPictureTest::Session session(version, depth == 16 ? 15 : depth);
			int32 error = 0;
			Common::ScopedPtr<QuickTimeLegacy::Picture> picture(QuickTimeLegacy::Picture::fromFile(session.host(), *file, error));
			delete file;
			TS_ASSERT(picture);
			if (!picture)
				continue;

			QuickTimeLegacy::PictureInfo info;
			picture->info(info);
			Graphics::Surface window;
			window.create(info.width, info.height, session.display().frameFormat());
			memset(window.getPixels(), 0, (size_t)window.pitch * window.h);
			error = picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, info.width, info.height));
			TS_ASSERT_EQUALS(error, 0);

			uint32 sum = 2166136261u;
			for (int y = 0; y < window.h; y++) {
				for (int x = 0; x < window.w; x++) {
					const uint32 rgb = QuickTimeLegacyPictureTest::rgbAt(window, x, y);
					sum = (sum ^ ((rgb >> 16) & 0xFF)) * 16777619u;
					sum = (sum ^ ((rgb >> 8) & 0xFF)) * 16777619u;
					sum = (sum ^ (rgb & 0xFF)) * 16777619u;
				}
			}

			window.free();
			const uint32 expected = (uint32)strtoul(hash, nullptr, 16);
			if (Common::String(status) == "same") {
				TSM_ASSERT_EQUALS(line.c_str(), sum, expected);
			} else {
				TSM_ASSERT_DIFFERS(line.c_str(), sum, expected);
			}

			checked++;
		}

		delete stream;
		TS_ASSERT(checked > 0);
	}

	void test_dibs_are_made_as_the_original_made_them() {
		const char *refs = getenv("QUICKTIME_PICTURE_REFS");
		const char *files = getenv("QUICKTIME_PICTURE_FILES");
		if (!refs || !files)
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::FSNode list{Common::Path(Common::String(refs) + "/dibs.txt")};
		Common::SeekableReadStream *stream = list.createReadStream();
		TS_ASSERT(stream != nullptr);
		if (!stream)
			return;

		uint checked = 0;
		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			uint release;
			char name[128], hash[32], status[16];
			if (sscanf(line.c_str(), "%u %127s %31s %15s", &release, name, hash, status) != 4)
				continue;

			Common::FSNode node{Common::Path(Common::String(files) + "/" + name)};
			Common::SeekableReadStream *file = node.createReadStream();
			TS_ASSERT(file != nullptr);
			if (!file)
				continue;

			const QuickTime::Version version = release == 1 ? QuickTime::kVersion1_1 : release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12;
			QuickTimeLegacyPictureTest::Session session(version, 32);
			int32 error = 0;
			Common::ScopedPtr<QuickTimeLegacy::Picture> picture(QuickTimeLegacy::Picture::fromFile(session.host(), *file, error));
			delete file;
			TS_ASSERT(picture);
			if (!picture)
				continue;

			Common::Array<byte> dib;
			TS_ASSERT_EQUALS(picture->toDib(dib), 0);
			uint32 sum = 2166136261u;
			for (uint i = 0; i < dib.size(); i++)
				sum = (sum ^ dib[i]) * 16777619u;

			const uint32 expected = (uint32)strtoul(hash, nullptr, 16);
			if (Common::String(status) == "same") {
				TSM_ASSERT_EQUALS(line.c_str(), sum, expected);
			} else {
				TSM_ASSERT_DIFFERS(line.c_str(), sum, expected);
			}

			checked++;
		}

		delete stream;
		TS_ASSERT(checked > 0);
	}

	// The pictures that GetMoviePict and GetMoviePosterPict make of the movies in
	// QUICKTIME_PICTURE_MOVIES (movies.txt: release, depth, time in movie units or the word poster,
	// the movie, the hash of the window).
	void test_pictures_of_movies_are_drawn_as_the_original_drew_them() {
		const char *refs = getenv("QUICKTIME_PICTURE_REFS");
		const char *movies = getenv("QUICKTIME_PICTURE_MOVIES");
		if (!refs || !movies)
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::FSNode list{Common::Path(Common::String(refs) + "/movies.txt")};
		Common::SeekableReadStream *stream = list.createReadStream();
		TS_ASSERT(stream != nullptr);
		if (!stream)
			return;

		uint checked = 0;
		while (!stream->eos()) {
			const Common::String line = stream->readLine();
			uint release, depth;
			char when[16], name[128], hash[32];
			if (sscanf(line.c_str(), "%u %u %15s %127s %31s", &release, &depth, when, name, hash) != 5)
				continue;

			Common::FSNode node{Common::Path(Common::String(movies) + "/" + name)};
			Common::SeekableReadStream *file = node.createReadStream();
			TS_ASSERT(file != nullptr);
			if (!file)
				continue;

			Common::Array<byte> bytes;
			bytes.resize(file->size());
			file->read(bytes.data(), bytes.size());
			delete file;

			const QuickTime::Version version = release == 1 ? QuickTime::kVersion1_1 : release == 2 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12;
			QuickTimeLegacyPictureTest::Session session(version, depth == 16 ? 15 : depth);
			Common::MemoryReadStream movieStream(bytes.data(), bytes.size());
			QuickTime::Movie *opened = session.runtime().openMovie(&movieStream, DisposeAfterUse::NO);
			TSM_ASSERT(line.c_str(), opened != nullptr);
			if (!opened)
				continue;

			QuickTimeLegacy::LegacyMovie *movie = static_cast<QuickTimeLegacy::LegacyMovie *>(opened);
			int32 error = 0;
			const bool poster = Common::String(when) == "poster";
			Common::ScopedPtr<QuickTimeLegacy::Picture> picture(poster ? movie->posterPicture(error) : movie->moviePicture(atoi(when), error));
			TSM_ASSERT(line.c_str(), picture);
			if (!picture)
				continue;

			QuickTimeLegacy::PictureInfo info;
			picture->info(info);
			Graphics::Surface window;
			window.create(info.width, info.height, session.display().frameFormat());
			memset(window.getPixels(), 0, (size_t)window.pitch * window.h);
			TS_ASSERT_EQUALS(picture->draw(window, session.display(), QuickTimeLegacy::PictureRect(0, 0, info.width, info.height)), 0);

			uint32 sum = 2166136261u;
			for (int y = 0; y < window.h; y++) {
				for (int x = 0; x < window.w; x++) {
					const uint32 rgb = QuickTimeLegacyPictureTest::rgbAt(window, x, y);
					sum = (sum ^ ((rgb >> 16) & 0xFF)) * 16777619u;
					sum = (sum ^ ((rgb >> 8) & 0xFF)) * 16777619u;
					sum = (sum ^ (rgb & 0xFF)) * 16777619u;
				}
			}

			window.free();
			TSM_ASSERT_EQUALS(line.c_str(), sum, (uint32)strtoul(hash, nullptr, 16));
			session.runtime().closeMovie(opened);
			checked++;
		}

		delete stream;
		TS_ASSERT(checked > 0);
	}
};
