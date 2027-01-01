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

#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/codec3_vectors.h"
#include "video/quicktime/codecs/qt_codecs.h"
#include "video/quicktime/common/pixel/yuv.h"

// The decoders of the modern releases that read the pictures of a track, one at a time: what each
// of them makes of a sample whose picture is known (the samples and their pictures are in
// codec3_vectors.h).

namespace QuickTimeCodec3DecodersTest {

using namespace QuickTime;
using namespace QuickTimeCodec3Vectors;

class Decoder {
public:
	Decoder(OSType format, CodecFactory factory, uint16 width, uint16 height, uint16 depth, Version version = kVersion3_0) :
			_version(version), _profile(findBuiltinProfile(format)) {
		if (_profile)
			_codec.reset(factory(*_profile, width, height, depth, _version));
	}

	bool ready() const { return _profile && _codec; }

	/**
	 * Tell a decoder of Photo-JPEG what kind of display the picture goes to.
	 */
	void setDisplay(uint8 bitmapType) { static_cast<QtCodec *>(_codec.get())->setOutput(kOutputRaw, bitmapType); }

	const Graphics::Surface *decode(const byte *data, uint32 size) {
		Common::MemoryReadStream stream(data, size);
		return _codec->decodeFrame(stream);
	}

	/**
	 * The entries of a display of 256 colours, for a decoder that writes them.
	 */
	const Graphics::Surface *decodeIndexed(const byte *data, uint32 size, const DisplayEntries &display) {
		Common::MemoryReadStream stream(data, size);
		return static_cast<QtCodec *>(_codec.get())->decodeIndexed(stream, display);
	}

private:
	Version _version;
	const CodecProfile *_profile;
	Common::ScopedPtr<Image::Codec> _codec;
};

inline void rgbOf(const Graphics::Surface &surface, int x, int y, byte &red, byte &green, byte &blue) {
	surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
}

} // End of namespace QuickTimeCodec3DecodersTest

class QuickTimeCodec3DecodersTestSuite : public CxxTest::TestSuite {
public:
	void test_microsoft_video_1_draws_the_blocks_of_8_bit_pictures_from_the_bottom_left() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 8, 8, 8);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *picture = decoder.decode(kMsvc8Sample, sizeof(kMsvc8Sample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1u);
		TS_ASSERT_EQUALS(picture->w, 8);
		TS_ASSERT_EQUALS(picture->h, 8);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS(picture->getPixel(x, y), (uint32)kMsvc8Picture[y * 8 + x]);
		}
	}

	void test_microsoft_video_1_draws_15_bit_colours_and_ignores_the_top_bit() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 8, 8, 16);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *picture = decoder.decode(kMsvc16Sample, sizeof(kMsvc16Sample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 2u);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS(picture->getPixel(x, y), (uint32)kMsvc16Picture[y * 8 + x]);
		}
	}

	void test_microsoft_video_1_keeps_the_picture_where_a_run_of_blocks_is_skipped() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 8, 8, 8);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		decoder.decode(kMsvc8Sample, sizeof(kMsvc8Sample));

		// a run of the four blocks of the picture
		static const byte kAllSkipped[2] = {0x04, 0x84};
		const Graphics::Surface *picture = decoder.decode(kAllSkipped, sizeof(kAllSkipped));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS(picture->getPixel(x, y), (uint32)kMsvc8Picture[y * 8 + x]);
		}
	}

	void test_microsoft_video_1_makes_room_for_the_blocks_that_stick_out_of_the_picture() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 6, 6, 8);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		// four blocks of one colour each, the colours 1 to 4 from the bottom left
		static const byte kBlocks[8] = {1, 0x80, 2, 0x80, 3, 0x80, 4, 0x80};
		const Graphics::Surface *picture = decoder.decode(kBlocks, sizeof(kBlocks));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		// the width of the canvas is a multiple of four, the height is the one of the picture
		TS_ASSERT_EQUALS(picture->w, 8);
		TS_ASSERT_EQUALS(picture->h, 6);

		// the blocks are bottom aligned: the lowest row of the picture has the colours of the first
		// row of blocks
		TS_ASSERT_EQUALS(picture->getPixel(0, 5), 1u);
		TS_ASSERT_EQUALS(picture->getPixel(7, 5), 2u);
		TS_ASSERT_EQUALS(picture->getPixel(0, 2), 1u);
		TS_ASSERT_EQUALS(picture->getPixel(0, 1), 3u);
		TS_ASSERT_EQUALS(picture->getPixel(7, 1), 4u);
	}

	void test_autodesk_animator_makes_colours_of_the_table_and_keeps_them_where_it_does_not_draw() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('f', 'l', 'i', 'c'), createFlicCodec, 8, 4, 24);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *first = decoder.decode(kFlicFrame1, sizeof(kFlicFrame1));
		TS_ASSERT(first != nullptr);
		if (!first)
			return;

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				byte red, green, blue;
				rgbOf(*first, x, y, red, green, blue);
				TS_ASSERT_EQUALS(red, kFlicPicture1[(y * 8 + x) * 3]);
				TS_ASSERT_EQUALS(green, kFlicPicture1[(y * 8 + x) * 3 + 1]);
				TS_ASSERT_EQUALS(blue, kFlicPicture1[(y * 8 + x) * 3 + 2]);
			}
		}

		// the second frame names a colour after its pixels, the colour is in force for them, and
		// the pixels of the first frame keep theirs
		const Graphics::Surface *second = decoder.decode(kFlicFrame2, sizeof(kFlicFrame2));
		TS_ASSERT(second != nullptr);
		if (!second)
			return;

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				byte red, green, blue;
				rgbOf(*second, x, y, red, green, blue);
				TS_ASSERT_EQUALS(red, kFlicPicture2[(y * 8 + x) * 3]);
				TS_ASSERT_EQUALS(green, kFlicPicture2[(y * 8 + x) * 3 + 1]);
				TS_ASSERT_EQUALS(blue, kFlicPicture2[(y * 8 + x) * 3 + 2]);
			}
		}
	}

	void test_autodesk_animator_makes_entries_from_damaged_frames_without_leaving_the_picture() {
		using namespace QuickTimeCodec3DecodersTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		static const byte *const kFrames[2] = {kFlicFrame1, kFlicFrame2};
		static const uint32 kSizes[2] = {sizeof(kFlicFrame1), sizeof(kFlicFrame2)};

		// a lookup that has another number in every cell
		Common::Array<uint32> lookup;
		lookup.resize(16384);
		for (uint i = 0; i < lookup.size(); i++)
			lookup[i] = i * 2654435761u;

		DisplayEntries display;
		display.dither = lookup.data();

		uint32 seed = 12345;
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			for (uint f = 0; f < 2; f++) {
				QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('f', 'l', 'i', 'c'), createFlicCodec, 8, 4, 24, kVersions[v]);
				TS_ASSERT(decoder.ready());
				if (!decoder.ready())
					return;

				// the frame cut at every length, then with a few bytes changed
				for (uint32 length = 0; length <= kSizes[f]; length++)
					decoder.decodeIndexed(kFrames[f], length, display);

				for (uint round = 0; round < 300; round++) {
					Common::Array<byte> damaged(kFrames[f], kSizes[f]);
					for (uint change = 0; change < 4; change++) {
						seed = seed * 1664525u + 1013904223u;
						damaged[(seed >> 8) % damaged.size()] = (byte)(seed >> 24);
					}

					const Graphics::Surface *picture = decoder.decodeIndexed(damaged.data(), damaged.size(), display);
					if (picture) {
						TS_ASSERT_EQUALS(picture->w, 8);
						TS_ASSERT_EQUALS(picture->h, 4);
						TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1u);
					}
				}
			}
		}
	}

	void test_autodesk_animator_stops_at_a_frame_that_ends_too_soon_and_keeps_what_it_has() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('f', 'l', 'i', 'c'), createFlicCodec, 8, 4, 24);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		// a frame cut inside its first line of runs: the colours are known and the first line is
		// not drawn
		const Graphics::Surface *picture = decoder.decode(kFlicFrame1, 50);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		byte red, green, blue;
		rgbOf(*picture, 0, 0, red, green, blue);
		TS_ASSERT_EQUALS(red, 0u);
		TS_ASSERT_EQUALS(green, 0u);
		TS_ASSERT_EQUALS(blue, 0u);

		// a sample that is not even a header gives no picture
		TS_ASSERT(decoder.decode(kFlicFrame1, 8) == nullptr);
	}

	void test_component_video_converts_with_signed_chroma_and_a_gamma_table_that_lowers_some_levels() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('y', 'u', 'v', '2'), createYuv2Codec, 4, 4, 24);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *picture = decoder.decode(kYuv2Sample, sizeof(kYuv2Sample));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				byte red, green, blue;
				rgbOf(*picture, x, y, red, green, blue);
				TS_ASSERT_EQUALS(red, kYuv2Picture[(y * 4 + x) * 3]);
				TS_ASSERT_EQUALS(green, kYuv2Picture[(y * 4 + x) * 3 + 1]);
				TS_ASSERT_EQUALS(blue, kYuv2Picture[(y * 4 + x) * 3 + 2]);
			}
		}
	}

	void test_the_levels_of_a_picture_without_colour_go_through_the_table_of_the_display() {
		QuickTime::YuvToRgb converter(1.0);

		// 24 levels of the 255 come out one lower, because the table is made with floating point
		// numbers and cut
		static const byte kLowered[24] = {33, 37, 41, 45, 49, 53, 57, 61, 66, 74, 82, 90, 98, 106, 114, 122, 132, 148, 164, 180, 196, 212, 228, 244};
		uint lowered = 0;
		for (int level = 0; level < 256; level++) {
			byte red, green, blue;
			converter.convert(level, 0, 0, red, green, blue);
			TS_ASSERT_EQUALS(red, green);
			TS_ASSERT_EQUALS(green, blue);

			if (red != level) {
				TS_ASSERT_EQUALS(red, (byte)(level - 1));
				bool known = false;
				for (uint i = 0; i < ARRAYSIZE(kLowered); i++)
					known = known || kLowered[i] == level;

				TS_ASSERT(known);
				lowered++;
			}
		}

		TS_ASSERT_EQUALS(lowered, 24u);
	}

	void test_the_contribution_of_a_chroma_sample_is_cut_towards_zero() {
		QuickTime::YuvToRgb converter(1.0);
		byte red, green, blue;

		// 1.402 * 5 = 7.01, 1.772 * 5 = 8.86, and the two contributions to green are -1.72 and
		// -3.57: each of them is cut by itself
		converter.convert(100, 5, 5, red, green, blue);
		TS_ASSERT_EQUALS((uint)blue, 108u);
		TS_ASSERT_EQUALS((uint)red, 107u);
		TS_ASSERT_EQUALS((uint)green, 96u);

		// and the same for the negative ones: -7.01 becomes -7, -8.86 becomes -8, 1.72 becomes 1
		// and 3.57 becomes 3
		converter.convert(100, -5, -5, red, green, blue);
		TS_ASSERT_EQUALS((uint)blue, 92u);
		TS_ASSERT_EQUALS((uint)red, 93u);
		TS_ASSERT_EQUALS((uint)green, 104u);

		// the sums are kept between 0 and 255
		converter.convert(250, 127, 127, red, green, blue);
		TS_ASSERT_EQUALS((uint)red, 255u);
		TS_ASSERT_EQUALS((uint)blue, 255u);
		converter.convert(3, -128, -128, red, green, blue);
		TS_ASSERT_EQUALS((uint)red, 0u);
		TS_ASSERT_EQUALS((uint)blue, 0u);
	}

	void test_photo_jpeg_of_3_0_takes_the_colours_of_420_pictures_from_tables() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 16, 16, 24, kVersion3_0);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		decoder.setDisplay(kBitmapArgb32);
		const Graphics::Surface *picture = decoder.decode(kJpeg420, sizeof(kJpeg420));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		check420(*picture, kJpeg420Rows3);
	}

	void test_photo_jpeg_of_4_1_2_and_5_02_rounds_420_pictures_of_a_32_bit_display_once_more() {
		using namespace QuickTimeCodec3DecodersTest;
		static const Version kVersions[2] = {kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 16, 16, 24, kVersions[v]);
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			decoder.setDisplay(kBitmapArgb32);
			const Graphics::Surface *picture = decoder.decode(kJpeg420, sizeof(kJpeg420));
			TS_ASSERT(picture != nullptr);
			if (picture)
				check420(*picture, kJpeg420Rows4);

			// a display of 16 bits has the tables of 3.0 in every release
			QuickTimeCodec3DecodersTest::Decoder sixteen(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 16, 16, 24, kVersions[v]);
			sixteen.setDisplay(kBitmapRgb555);
			picture = sixteen.decode(kJpeg420, sizeof(kJpeg420));
			TS_ASSERT(picture != nullptr);
			if (picture)
				check420(*picture, kJpeg420Rows3);
		}
	}

	void test_photo_jpeg_works_the_colours_of_pictures_with_equal_components_out_the_same_in_every_release() {
		using namespace QuickTimeCodec3DecodersTest;
		static const Version kVersions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 8, 8, 24, kVersions[v]);
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			decoder.setDisplay(kBitmapArgb32);
			const Graphics::Surface *picture = decoder.decode(kJpeg444, sizeof(kJpeg444));
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			for (int y = 0; y < 8; y++) {
				for (int x = 0; x < 8; x++) {
					byte red, green, blue;
					rgbOf(*picture, x, y, red, green, blue);
					TS_ASSERT_EQUALS(red, kJpeg444Row[x * 3]);
					TS_ASSERT_EQUALS(green, kJpeg444Row[x * 3 + 1]);
					TS_ASSERT_EQUALS(blue, kJpeg444Row[x * 3 + 2]);
				}
			}
		}
	}

	void test_photo_jpeg_makes_grey_pictures_from_the_luma_alone() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 8, 8, 40, kVersion3_0);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		const Graphics::Surface *picture = decoder.decode(kJpegGrey, sizeof(kJpegGrey));
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				byte red, green, blue;
				rgbOf(*picture, x, y, red, green, blue);
				TS_ASSERT_EQUALS(red, kJpegGreyRow[x]);
				TS_ASSERT_EQUALS(green, kJpegGreyRow[x]);
				TS_ASSERT_EQUALS(blue, kJpegGreyRow[x]);
			}
		}
	}

	void test_photo_jpeg_gives_nothing_for_a_sample_that_is_not_a_picture() {
		using namespace QuickTimeCodec3DecodersTest;
		QuickTimeCodec3DecodersTest::Decoder decoder(MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 16, 16, 24, kVersion4_12);
		TS_ASSERT(decoder.ready());
		if (!decoder.ready())
			return;

		static const byte kGarbage[16] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0, 1, 2, 3, 4, 5, 6, 7, 8};
		TS_ASSERT(decoder.decode(kGarbage, sizeof(kGarbage)) == nullptr);
	}

	void test_damaged_and_cut_samples_make_no_trouble() {
		using namespace QuickTimeCodec3DecodersTest;

		// the samples of every codec with bytes changed and cut short, by a generator of numbers of
		// the test itself
		static const struct {
			OSType format;
			CodecFactory factory;
			uint16 width, height, depth;
			const byte *sample;
			uint32 size;
		} kSamples[7] = {
			{MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 8, 8, 8, kMsvc8Sample, sizeof(kMsvc8Sample)},
			{MKTAG('m', 's', 'v', 'c'), createMsvcCodec, 7, 5, 16, kMsvc16Sample, sizeof(kMsvc16Sample)},
			{MKTAG('f', 'l', 'i', 'c'), createFlicCodec, 8, 4, 24, kFlicFrame1, sizeof(kFlicFrame1)},
			{MKTAG('f', 'l', 'i', 'c'), createFlicCodec, 9, 3, 24, kFlicFrame2, sizeof(kFlicFrame2)},
			{MKTAG('y', 'u', 'v', '2'), createYuv2Codec, 5, 3, 24, kYuv2Sample, sizeof(kYuv2Sample)},
			{MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 16, 16, 24, kJpeg420, sizeof(kJpeg420)},
			{MKTAG('j', 'p', 'e', 'g'), createJpegCodec, 8, 8, 24, kJpeg444, sizeof(kJpeg444)}
		};

		uint32 seed = 12345;
		for (uint i = 0; i < ARRAYSIZE(kSamples); i++) {
			QuickTimeCodec3DecodersTest::Decoder decoder(kSamples[i].format, kSamples[i].factory, kSamples[i].width, kSamples[i].height, kSamples[i].depth, kVersion4_12);
			TS_ASSERT(decoder.ready());
			if (!decoder.ready())
				return;

			for (uint round = 0; round < 96; round++) {
				Common::Array<byte> sample(kSamples[i].sample, kSamples[i].size);
				for (uint change = 0; change < 1 + round % 4; change++) {
					seed = seed * 1103515245u + 12345u;
					sample[(seed >> 8) % sample.size()] = (byte)(seed >> 20);
				}

				seed = seed * 1103515245u + 12345u;
				const uint32 size = round % 3 == 0 ? (seed >> 8) % (sample.size() + 1) : sample.size();
				decoder.decode(sample.data(), size);
			}
		}
	}

private:
	// the rows 0 and 8 of a picture of 16 by 16 pixels hold the rows of the two rows of blocks
	static void check420(const Graphics::Surface &picture, const byte *rows) {
		using namespace QuickTimeCodec3DecodersTest;
		TS_ASSERT_EQUALS(picture.w, 16);
		TS_ASSERT_EQUALS(picture.h, 16);
		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 16; x++) {
				byte red, green, blue;
				rgbOf(picture, x, y, red, green, blue);
				const byte *expected = rows + ((y / 8) * 16 + x) * 3;
				TS_ASSERT_EQUALS(red, expected[0]);
				TS_ASSERT_EQUALS(green, expected[1]);
				TS_ASSERT_EQUALS(blue, expected[2]);
			}
		}
	}
};
