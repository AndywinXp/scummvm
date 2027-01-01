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

#include "video/quicktime/common/pixel/yuv_video_range.h"
#include "video/quicktime/common/pixel/yvu9_rgb.h"

#include "test/video/quicktime/modern_icm_support.h"

// The Indeo decoders of the modern releases: the conversion of their pictures to red, green and
// blue, which each pixel size of the display has its own way to do, and what a release registers
// and asks the display for. The expected pictures were worked out apart from the code of the
// library, from the tables of the converters of the Indeo modules.

namespace QuickTimeCodec4IndeoTest {

const QuickTime::OSType kIndeo4 = MKTAG('I', 'V', '4', '1');

/*
 * Component video of the Indeo 3 decoder as red, green and blue: for each of eight colours its
 * luma, its blue and its red chroma (the three values in a byte as the decoder gives them), the
 * colour that the converter of 4.1.2 and 5.02 makes of it.
 */
const byte kVideoRangeInput[24] = {
	16, 128, 128, 235, 128, 128, 128, 40, 220, 255, 255, 0, 0, 0, 255, 100, 128, 128, 200, 90, 160, 60, 250, 10
};

const byte kVideoRangeExpected[24] = {
	0, 0, 0, 255, 255, 255, 255, 89, 0, 74, 255, 255,
	183, 0, 0, 97, 97, 97, 255, 202, 138, 0, 98, 255
};

/*
 * Pictures of 8 by 4 pixels, which are two blocks of 4 by 4 side by side, for the converters of the
 * Indeo 4 module: the luma of the rows is a ramp, a row of the brightest value, a row of the
 * darkest and a row of values that rise by one. The first picture has a grey block and a block of
 * mild colours, the second blocks of the extreme chroma, which bring the sums to the ends of the
 * tables of levels.
 */
const byte kIndeo4Luma[32] = {
	16, 40, 64, 90, 120, 150, 200, 235,
	255, 255, 255, 255, 255, 255, 255, 255,
	0, 0, 0, 0, 0, 0, 0, 0,
	128, 129, 130, 131, 132, 133, 134, 135
};

const byte kMildBlue[2] = {128, 200};
const byte kMildRed[2] = {128, 90};
const byte kExtremeBlue[2] = {255, 0};
const byte kExtremeRed[2] = {0, 255};

const byte kIndeo4MildRgb32[96] = {
	0, 0, 0, 30, 31, 29, 55, 54, 54, 87, 89, 88,
	58, 121, 255, 96, 160, 255, 152, 214, 255, 194, 255, 255,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	217, 255, 255, 216, 255, 255, 218, 255, 255, 215, 255, 255,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 126, 0, 0, 125, 0, 0, 128, 0, 0, 124,
	130, 132, 132, 132, 131, 130, 131, 132, 133, 136, 136, 133,
	73, 138, 255, 75, 137, 255, 74, 138, 255, 79, 142, 255
};

const byte kIndeo4MildRgb24[96] = {
	0, 0, 0, 30, 31, 29, 56, 54, 54, 87, 90, 88,
	255, 121, 59, 255, 161, 95, 255, 215, 151, 255, 255, 196,
	255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
	255, 255, 219, 255, 255, 216, 255, 255, 218, 255, 255, 217,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	128, 0, 0, 125, 0, 0, 127, 0, 0, 126, 0, 0,
	132, 130, 129, 132, 134, 134, 135, 135, 133, 133, 134, 135,
	255, 136, 72, 255, 140, 77, 255, 141, 75, 255, 140, 78
};

const uint16 kIndeo4MildRgb555[32] = {
	0x0000, 0x1083, 0x1CC6, 0x2D6B, 0x1DFF, 0x329F, 0x4F5F, 0x63FF,
	0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF, 0x6FFF, 0x6FFF, 0x6FFF, 0x6BFF,
	0x0000, 0x0000, 0x0000, 0x0000, 0x0010, 0x000F, 0x0010, 0x000F,
	0x4210, 0x4210, 0x4210, 0x4631, 0x263F, 0x263F, 0x263F, 0x2A5F
};

const uint16 kIndeo4MildRgb565[32] = {
	0x0000, 0x2103, 0x39A6, 0x5ACB, 0x3BDF, 0x651F, 0x9EBF, 0xC7FF,
	0xFFFF, 0xFFFF, 0xFFFF, 0xFFFF, 0xDFFF, 0xDFFF, 0xDFFF, 0xD7FF,
	0x0000, 0x0000, 0x0000, 0x0000, 0x0010, 0x000F, 0x0010, 0x000F,
	0x8430, 0x8430, 0x8430, 0x8C51, 0x4C5F, 0x4C5F, 0x4C5F, 0x549F
};

const byte kIndeo4ExtremeRgb32[96] = {
	0, 52, 255, 0, 84, 255, 0, 108, 255, 0, 143, 255,
	255, 65, 0, 255, 104, 0, 255, 158, 0, 255, 203, 0,
	74, 255, 255, 73, 255, 0, 75, 255, 255, 72, 255, 255,
	255, 223, 18, 255, 225, 22, 0, 225, 19, 255, 223, 20,
	0, 38, 238, 0, 33, 237, 0, 38, 239, 0, 33, 236,
	186, 0, 0, 182, 0, 0, 185, 0, 0, 183, 0, 0,
	0, 186, 255, 0, 185, 255, 0, 186, 255, 0, 189, 255,
	255, 82, 0, 255, 81, 0, 255, 82, 0, 255, 86, 0
};

const byte kIndeo4ExtremeRgb24[96] = {
	255, 52, 0, 255, 85, 0, 255, 108, 0, 255, 143, 0,
	0, 65, 255, 0, 105, 255, 0, 158, 255, 0, 204, 255,
	255, 255, 75, 255, 255, 72, 255, 255, 74, 255, 255, 73,
	19, 226, 255, 21, 224, 255, 18, 224, 255, 22, 226, 255,
	240, 38, 0, 237, 33, 0, 239, 38, 0, 238, 33, 0,
	0, 0, 185, 0, 0, 184, 0, 0, 187, 0, 0, 183,
	255, 184, 0, 255, 188, 0, 255, 189, 0, 255, 188, 0,
	0, 80, 255, 0, 84, 255, 0, 85, 255, 0, 84, 255
};

const uint16 kIndeo4ExtremeRgb555[32] = {
	0x00DF, 0x015F, 0x01BF, 0x025F, 0x7D00, 0x7DA0, 0x7E60, 0x7F20,
	0x27FF, 0x27FF, 0x27FF, 0x23FF, 0x7F82, 0x7F82, 0x7F82, 0x7F62,
	0x00BE, 0x009D, 0x009E, 0x009D, 0x5C00, 0x5800, 0x5C00, 0x5C00,
	0x02FF, 0x02FF, 0x02FF, 0x031F, 0x7D40, 0x7D40, 0x7D40, 0x7D60
};

const uint16 kIndeo4ExtremeRgb565[32] = {
	0x019F, 0x02BF, 0x037F, 0x049F, 0xFA00, 0xFB40, 0xFCE0, 0xFE60,
	0x4FFF, 0x4FFF, 0x4FFF, 0x47FF, 0xFF02, 0xFF02, 0xFF22, 0xFEE2,
	0x015E, 0x011D, 0x013E, 0x011D, 0xB800, 0xB000, 0xB800, 0xB800,
	0x05DF, 0x05DF, 0x05DF, 0x061F, 0xFA80, 0xFA80, 0xFA80, 0xFAC0
};

struct Rgb {
	byte red;
	byte green;
	byte blue;
};

/**
 * A display with the codecs of a release, a description and the sequence that draws with them.
 */
struct Drawing {
	QuickTimeModernIcmTest::IcmEnv env;
	QuickTime::SampleDescription description;
	Common::ScopedPtr<QuickTimeModern::DecompressionSequence> sequence;
	QuickTime::ComponentResult error;

	Drawing(QuickTime::Version version, uint depth, uint16 width, uint16 height, QuickTime::OSType format) : env(version, depth, width, height),
			description(QuickTimeModernIcmTest::fakeDescription(width, height, 24, format)), error(QuickTime::kNoErr) {
		QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
	}

	bool begin() {
		sequence.reset(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		return sequence != nullptr;
	}

	QuickTime::ComponentResult draw(const byte *data, uint32 size) {
		QuickTimeModern::FrameOutcome outcome;
		return sequence->decompressFrame(data, size, 0, outcome);
	}
};

} // End of namespace QuickTimeCodec4IndeoTest

class QuickTimeCodec4IndeoConvertTestSuite : public CxxTest::TestSuite {
public:
	void test_video_range_makes_levels_from_16_to_234_the_whole_range() {
		using namespace QuickTimeCodec4IndeoTest;
		QuickTime::VideoRangeYuvToRgb converter;
		for (uint i = 0; i < 8; i++) {
			byte red, green, blue;
			converter.convert(kVideoRangeInput[i * 3], kVideoRangeInput[i * 3 + 1], kVideoRangeInput[i * 3 + 2], red, green, blue);
			TS_ASSERT_EQUALS((uint)red, (uint)kVideoRangeExpected[i * 3]);
			TS_ASSERT_EQUALS((uint)green, (uint)kVideoRangeExpected[i * 3 + 1]);
			TS_ASSERT_EQUALS((uint)blue, (uint)kVideoRangeExpected[i * 3 + 2]);
		}
	}

	void test_the_converter_of_32_bits_of_indeo_4() {
		using namespace QuickTimeCodec4IndeoTest;
		check32(kMildRed, kMildBlue, kIndeo4MildRgb32);
		check32(kExtremeRed, kExtremeBlue, kIndeo4ExtremeRgb32);
	}

	void test_the_converter_of_24_bits_of_indeo_4_has_other_tables_and_a_pattern_two_columns_on() {
		using namespace QuickTimeCodec4IndeoTest;
		check24(kMildRed, kMildBlue, kIndeo4MildRgb24);
		check24(kExtremeRed, kExtremeBlue, kIndeo4ExtremeRgb24);
	}

	void test_the_converters_of_15_and_16_bits_of_indeo_4() {
		using namespace QuickTimeCodec4IndeoTest;
		check16(QuickTime::Yvu9ToRgb::kOutput555, kMildRed, kMildBlue, kIndeo4MildRgb555);
		check16(QuickTime::Yvu9ToRgb::kOutput555, kExtremeRed, kExtremeBlue, kIndeo4ExtremeRgb555);
		check16(QuickTime::Yvu9ToRgb::kOutput565, kMildRed, kMildBlue, kIndeo4MildRgb565);
		check16(QuickTime::Yvu9ToRgb::kOutput565, kExtremeRed, kExtremeBlue, kIndeo4ExtremeRgb565);
	}

	void test_a_picture_that_is_not_a_multiple_of_4_keeps_the_pixels_that_are_left_over() {
		using namespace QuickTimeCodec4IndeoTest;
		Graphics::Surface surface;
		surface.create(8, 4, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
		memset(surface.getPixels(), 0x5A, (size_t)surface.pitch * surface.h);
		QuickTime::Yvu9ToRgb converter(QuickTime::Yvu9ToRgb::kOutput555);
		converter.convert(kIndeo4Luma, 8, kMildRed, kMildBlue, 2, 6, 4, surface);
		for (int y = 0; y < 4; y++) {
			TS_ASSERT_EQUALS((uint)*(const uint16 *)surface.getBasePtr(6, y), 0x5A5Au);
			TS_ASSERT_EQUALS((uint)*(const uint16 *)surface.getBasePtr(7, y), 0x5A5Au);
			TS_ASSERT_DIFFERS((uint)*(const uint16 *)surface.getBasePtr(3, y), 0x5A5Au);
		}

		surface.free();
	}

private:
	static void check32(const byte *red, const byte *blue, const byte *expected) {
		Graphics::Surface surface;
		surface.create(8, 4, Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0));
		QuickTime::Yvu9ToRgb converter(QuickTime::Yvu9ToRgb::kOutput32);
		converter.convert(QuickTimeCodec4IndeoTest::kIndeo4Luma, 8, red, blue, 2, 8, 4, surface);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				byte r, g, b;
				surface.format.colorToRGB(surface.getPixel(x, y), r, g, b);
				TS_ASSERT_EQUALS((uint)r, (uint)expected[(y * 8 + x) * 3]);
				TS_ASSERT_EQUALS((uint)g, (uint)expected[(y * 8 + x) * 3 + 1]);
				TS_ASSERT_EQUALS((uint)b, (uint)expected[(y * 8 + x) * 3 + 2]);
			}
		}

		surface.free();
	}

	// the pixels are three bytes, blue first
	static void check24(const byte *red, const byte *blue, const byte *expected) {
		Graphics::Surface surface;
		surface.create(8, 4, Graphics::PixelFormat::createFormatBGR24());
		QuickTime::Yvu9ToRgb converter(QuickTime::Yvu9ToRgb::kOutput24);
		converter.convert(QuickTimeCodec4IndeoTest::kIndeo4Luma, 8, red, blue, 2, 8, 4, surface);
		for (int y = 0; y < 4; y++) {
			const byte *row = (const byte *)surface.getBasePtr(0, y);
			for (int x = 0; x < 24; x++)
				TS_ASSERT_EQUALS((uint)row[x], (uint)expected[y * 24 + x]);
		}

		surface.free();
	}

	static void check16(QuickTime::Yvu9ToRgb::Output output, const byte *red, const byte *blue, const uint16 *expected) {
		Graphics::Surface surface;
		surface.create(8, 4, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
		QuickTime::Yvu9ToRgb converter(output);
		converter.convert(QuickTimeCodec4IndeoTest::kIndeo4Luma, 8, red, blue, 2, 8, 4, surface);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++)
				TS_ASSERT_EQUALS((uint)*(const uint16 *)surface.getBasePtr(x, y), (uint)expected[y * 8 + x]);
		}

		surface.free();
	}
};

class QuickTimeCodec4IndeoIcmTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_indeo_3_is_there_from_4_1_2_on_in_each_of_its_four_names() {
		static const QuickTime::OSType kNames[4] = {MKTAG('I', 'V', '3', '1'), MKTAG('I', 'V', '3', '2'), MKTAG('i', 'v', '3', '1'), MKTAG('i', 'v', '3', '2')};
		static const QuickTime::Version kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			QuickTimeModernIcmTest::IcmEnv env(kVersions[v]);
			QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
			for (uint i = 0; i < ARRAYSIZE(kNames); i++) {
				QuickTimeModern::CodecCandidate candidate;
				const QuickTime::ComponentResult found = env.icm.selectCodec(kNames[i], 0, candidate);
				TS_ASSERT_EQUALS(found, kVersions[v] == QuickTime::kVersion3_0 ? QuickTimeModern::kNoCodecErr : QuickTime::kNoErr);
			}
		}
	}

	void test_indeo_4_is_there_in_every_release_with_the_speed_of_its_module() {
		using namespace QuickTimeCodec4IndeoTest;
		static const QuickTime::Version kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(kVersions); v++) {
			QuickTimeModernIcmTest::IcmEnv env(kVersions[v]);
			QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
			QuickTimeModern::CodecCandidate candidate;
			TS_ASSERT_EQUALS(env.icm.selectCodec(kIndeo4, 0, candidate), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(candidate.score, 100u);
		}
	}

	void test_indeo_4_writes_the_pixels_of_the_display_when_it_has_a_converter_for_them() {
		using namespace QuickTimeCodec4IndeoTest;
		static const struct {
			uint depth;
			QuickTime::OSType written;
		} kDisplays[6] = {{32, QuickTimeModern::kPixel32BGRA}, {24, QuickTimeModern::kPixel24BGR}, {16, QuickTimeModern::kPixel16LE565},
			{15, QuickTimeModern::kPixel16LE555}, {8, QuickTimeModern::kPixel16LE555}, {4, QuickTimeModern::kPixel16LE555}};
		for (uint i = 0; i < ARRAYSIZE(kDisplays); i++) {
			Drawing drawing(QuickTime::kVersion4_12, kDisplays[i].depth, 32, 32, kIndeo4);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], kDisplays[i].written);
		}
	}

	void test_indeo_3_writes_component_video_for_the_displays_that_it_lists() {
		static const struct {
			uint depth;
			QuickTime::OSType written;
		} kDisplays[5] = {{32, QuickTimeModern::kPixel32BGRA}, {24, QuickTimeModern::kPixel24RGB}, {15, QuickTimeModern::kPixel16LE555},
			{8, QuickTimeModern::kPixel16LE555}, {4, QuickTimeModern::kPixel16LE555}};
		for (uint i = 0; i < ARRAYSIZE(kDisplays); i++) {
			QuickTimeCodec4IndeoTest::Drawing drawing(QuickTime::kVersion4_12, kDisplays[i].depth, 32, 32, MKTAG('I', 'V', '3', '2'));
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], kDisplays[i].written);
		}
	}

	void test_samples_that_are_not_indeo_are_refused_and_draw_nothing() {
		using namespace QuickTimeCodec4IndeoTest;
		static const QuickTime::OSType kFormats[2] = {kIndeo4, MKTAG('I', 'V', '3', '2')};
		for (uint i = 0; i < ARRAYSIZE(kFormats); i++) {
			Drawing drawing(QuickTime::kVersion4_12, 32, 32, 32, kFormats[i]);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			// bytes that no frame starts with, a frame that is too short, and a sample of one byte
			byte zeros[96];
			memset(zeros, 0, sizeof(zeros));
			byte ones[96];
			memset(ones, 0xFF, sizeof(ones));
			TS_ASSERT(drawing.draw(zeros, sizeof(zeros)) != QuickTime::kNoErr);
			TS_ASSERT(drawing.draw(ones, sizeof(ones)) != QuickTime::kNoErr);
			TS_ASSERT(drawing.draw(zeros, 3) != QuickTime::kNoErr);
			TS_ASSERT(drawing.draw(zeros, 1) != QuickTime::kNoErr);
		}
	}

	void test_an_empty_frame_of_indeo_4_cannot_come_first() {
		using namespace QuickTimeCodec4IndeoTest;
		Drawing drawing(QuickTime::kVersion4_12, 32, 32, 32, kIndeo4);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		// the start code, a frame type of 5 (nothing in the frame) and the bits that say the rest
		// is not there
		byte empty[16];
		memset(empty, 0, sizeof(empty));
		empty[0] = 0xFF;
		empty[1] = 0xFE;
		empty[2] = 0x28;
		TS_ASSERT(drawing.draw(empty, sizeof(empty)) != QuickTime::kNoErr);
	}

private:
	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
