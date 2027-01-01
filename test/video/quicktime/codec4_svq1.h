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

#include "video/quicktime/codecs/svq1_decoder.h"
#include "video/quicktime/codecs/svq1_tables.h"
#include "video/quicktime/common/pixel/yuv9.h"

#include "test/video/quicktime/modern_icm_support.h"

// Sorenson Video 1: the codes of its tables, the frames of a stream made by hand, the converters of
// its pictures to red, green and blue and the way that a release draws them. The frames were
// written with the codes of the tables of the Sorenson module, one bit at a time; the converters
// were worked out apart from the code of the library, one rule at a time.

namespace QuickTimeCodec4Svq1Test {

/*
 * A key frame of 16 by 16 pixels where every sample of a plane is the same: luma 200, the blue
 * chroma 100 and the red chroma 128. The plain one, the one with the checksum of the planes (96B4
 * for these planes), the same with a wrong checksum, the frame in the form of the codes whose
 * header is scrambled, and the forms that a decoder without the key and without the logo cannot
 * draw.
 */
const byte kKeyFrame[20] = {
	0x00, 0x00, 0x80, 0x00, 0x17, 0x01, 0x00, 0x10, 0x11, 0x8B, 0x49, 0x49, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameChecksum[23] = {
	0x00, 0x00, 0x80, 0x00, 0x17, 0x01, 0x00, 0x10, 0xA1, 0x18, 0xB4, 0x94, 0x90, 0x96, 0xB4, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameBadChecksum[23] = {
	0x00, 0x00, 0x80, 0x00, 0x17, 0x01, 0x00, 0x10, 0xA1, 0x18, 0xB4, 0x94, 0x90, 0x96, 0xB5, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameScrambled[36] = {
	0x00, 0x00, 0xC0, 0x00, 0x00, 0x10, 0x17, 0x01, 0x49, 0x49, 0x11, 0x8B, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameWithLogoChecksum[36] = {
	0x00, 0x01, 0x40, 0x00, 0x00, 0x10, 0x17, 0x01, 0x49, 0x49, 0x11, 0x8B, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameWithAccessKey[36] = {
	0x00, 0x01, 0x00, 0x00, 0x00, 0x10, 0x17, 0x01, 0x49, 0x49, 0x11, 0x8B, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

/*
 * The frames that follow a key frame: the luma of the picture raised by 20 (a macroblock with a
 * vector of zero and a mean), the same as a frame that is not kept as a reference, lowered by 10,
 * and a frame where every macroblock is skipped. A key frame of 32 by 16 follows them.
 */
const byte kPredictedLuma20[15] = {
	0x00, 0x00, 0x80, 0x01, 0x1C, 0x82, 0xD8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const byte kDroppableLumaMinus10[15] = {
	0x00, 0x00, 0x80, 0x02, 0x1C, 0x88, 0x60, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const byte kPredictedSkip[13] = {
	0x00, 0x00, 0x80, 0x01, 0x38, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

const byte kKeyFrameOtherSize[20] = {
	0x00, 0x00, 0x80, 0x00, 0x17, 0x02, 0x00, 0x10, 0x11, 0x8B, 0x49, 0x49, 0x00, 0x00, 0x00, 0x00,
	0x00, 0x00, 0x00, 0x00
};

/*
 * A picture of 8 by 8 pixels with a chroma of 2 by 2 samples, and the red, green and blue that the
 * converter of 4.1.2 and 5.02 makes of it.
 */
const byte kPlanarPicture[192] = {
	0x88, 0x00, 0x00, 0x97, 0x00, 0x00, 0x0F, 0x15, 0x17, 0x1E, 0x24, 0x26, 0x00, 0x65, 0xC4, 0x00,
	0x74, 0xD3, 0x00, 0x84, 0xE2, 0x00, 0x93, 0xF1, 0xAA, 0x00, 0x00, 0xB9, 0x00, 0x00, 0x31, 0x37,
	0x39, 0x40, 0x46, 0x48, 0x00, 0x87, 0xE5, 0x00, 0x96, 0xF5, 0x00, 0xA5, 0xFF, 0x00, 0xB4, 0xFF,
	0x82, 0x21, 0x00, 0x92, 0x30, 0x03, 0x61, 0x56, 0x45, 0x70, 0x65, 0x54, 0x41, 0x89, 0x97, 0x50,
	0x99, 0xA7, 0x5F, 0xA8, 0xB6, 0x6F, 0xB7, 0xC5, 0xA4, 0x42, 0x16, 0xB3, 0x52, 0x25, 0x82, 0x78,
	0x66, 0x92, 0x87, 0x76, 0x63, 0xAB, 0xB9, 0x72, 0xBA, 0xC8, 0x81, 0xC9, 0xD7, 0x90, 0xD9, 0xE7,
	0x7D, 0x7D, 0x7D, 0x8C, 0x8C, 0x8C, 0xB4, 0x95, 0x74, 0xC4, 0xA4, 0x84, 0xEC, 0xAF, 0x6C, 0xFC,
	0xBE, 0x7B, 0xFF, 0xCD, 0x8B, 0xFF, 0xDC, 0x9A, 0x9E, 0x9E, 0x9E, 0xAD, 0xAD, 0xAD, 0xD6, 0xB7,
	0x96, 0xE5, 0xC6, 0xA5, 0xFF, 0xD0, 0x8E, 0xFF, 0xE0, 0x9D, 0xFF, 0xEF, 0xAC, 0xFF, 0xFE, 0xBB,
	0xC0, 0xC0, 0xC0, 0xCF, 0xCF, 0xCF, 0xF8, 0xD9, 0xB8, 0xFF, 0xE8, 0xC7, 0xFF, 0xF2, 0xB0, 0xFF,
	0xFF, 0xBF, 0x24, 0x00, 0x00, 0x33, 0x00, 0x00, 0xE2, 0xE2, 0xE2, 0xF1, 0xF1, 0xF1, 0xFF, 0xFA,
	0xDA, 0xFF, 0xFF, 0xE9, 0x28, 0x00, 0x00, 0x37, 0x00, 0x00, 0x46, 0x08, 0x00, 0x55, 0x17, 0x00
};

/**
 * Bits that a table can read: codes put one after the other, most significant bit first, with room
 * for the window of the reader.
 */
class PackedBits {
public:
	PackedBits() : _count(0) { memset(_bytes, 0, sizeof(_bytes)); }

	void put(uint32 code, uint length) {
		for (int i = (int)length - 1; i >= 0; i--) {
			if ((code >> i) & 1)
				_bytes[_count >> 3] |= (byte)(0x80 >> (_count & 7));

			_count++;
		}
	}

	QuickTime::Svq1BitReader reader() const {
		QuickTime::Svq1BitReader bits;
		bits.reset(_bytes, (_count + 7) / 8);
		return bits;
	}

private:
	byte _bytes[64];
	uint _count;
};

const QuickTime::OSType kSvq1 = MKTAG('S', 'V', 'Q', '1');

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

	Rgb colorAt(int x, int y) {
		const Graphics::Surface &surface = env.compositor.surface();
		Rgb color;
		surface.format.colorToRGB(surface.getPixel(x, y), color.red, color.green, color.blue);
		return color;
	}
};

Rgb rgb(byte red, byte green, byte blue) {
	Rgb color;
	color.red = red;
	color.green = green;
	color.blue = blue;
	return color;
}

} // End of namespace QuickTimeCodec4Svq1Test

class QuickTimeCodec4Svq1DecoderTestSuite : public CxxTest::TestSuite {
public:
	void test_the_bit_reader_reads_the_most_significant_bit_first_and_zeros_past_the_end() {
		static const byte kData[5 + 8] = {0xA5, 0x0F, 0xFF, 0x00, 0x80, 0, 0, 0, 0, 0, 0, 0, 0};
		QuickTime::Svq1BitReader bits;
		bits.reset(kData, 5);
		TS_ASSERT_EQUALS(bits.getBits(4), 0xAu);
		TS_ASSERT_EQUALS(bits.getBits(8), 0x50u);
		TS_ASSERT_EQUALS(bits.getBits(12), 0xFFFu);
		TS_ASSERT_EQUALS(bits.peek32(), 0x00800000u);
		TS_ASSERT_EQUALS(bits.getBits(9), 1u);
		TS_ASSERT(bits.padToByte());
		TS_ASSERT_EQUALS(bits.position(), 40u);
		TS_ASSERT(!bits.overrun());
		TS_ASSERT_EQUALS(bits.getBit(), 0u);
		TS_ASSERT(bits.overrun());
	}

	void test_the_padding_of_the_reader_has_to_be_zero() {
		static const byte kData[2 + 8] = {0xF0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0};
		QuickTime::Svq1BitReader bits;
		bits.reset(kData, 2);
		bits.skip(4);
		TS_ASSERT(bits.padToByte());
		bits.skip(7);
		TS_ASSERT(!bits.padToByte());
	}

	void test_the_codes_of_the_tables_are_the_ones_of_the_module() {
		using QuickTimeCodec4Svq1Test::PackedBits;
		QuickTime::Svq1Tables tables;

		// (code, length, symbol): the mean of a key frame, the types of macroblock, a stage count
		// and a component of a vector
		static const struct {
			uint32 code;
			uint length;
			int symbol;
		} kIntraMean[] = {{55, 6, 0}, {82, 7, 100}, {73, 8, 128}, {49, 9, 200}, {1, 14, 255}, {1, 16, 16}};
		for (uint i = 0; i < ARRAYSIZE(kIntraMean); i++) {
			PackedBits packed;
			packed.put(kIntraMean[i].code, kIntraMean[i].length);
			QuickTime::Svq1BitReader bits = packed.reader();
			TS_ASSERT_EQUALS(tables.mean(true).decode(bits), kIntraMean[i].symbol);
			TS_ASSERT_EQUALS(bits.position(), kIntraMean[i].length);
		}

		static const struct {
			uint32 code;
			uint length;
			int symbol;
		} kBlockTypes[] = {{1, 1, QuickTime::Svq1Tables::kBlockSkip}, {1, 2, QuickTime::Svq1Tables::kBlockInter}, {1, 3, QuickTime::Svq1Tables::kBlockInter4V},
			{0, 3, QuickTime::Svq1Tables::kBlockIntra}};
		for (uint i = 0; i < ARRAYSIZE(kBlockTypes); i++) {
			PackedBits packed;
			packed.put(kBlockTypes[i].code, kBlockTypes[i].length);
			QuickTime::Svq1BitReader bits = packed.reader();
			TS_ASSERT_EQUALS(tables.blockTypes().decode(bits), kBlockTypes[i].symbol);
			TS_ASSERT_EQUALS(bits.position(), kBlockTypes[i].length);
		}

		// the stage counts of a key frame at the level of 16 by 16 and of 8 by 8, and the
		// components of a vector (zero, one, minus one)
		PackedBits stages;
		stages.put(1, 1);
		stages.put(3, 5);
		QuickTime::Svq1BitReader bits = stages.reader();
		TS_ASSERT_EQUALS(tables.stages(true, 5).decode(bits), 1);
		TS_ASSERT_EQUALS(tables.stages(true, 4).decode(bits), 3);

		PackedBits motion;
		motion.put(1, 1);
		motion.put(2, 3);
		motion.put(3, 3);
		bits = motion.reader();
		TS_ASSERT_EQUALS(tables.motion().decode(bits), 32);
		TS_ASSERT_EQUALS(tables.motion().decode(bits), 33);
		TS_ASSERT_EQUALS(tables.motion().decode(bits), 31);
	}

	void test_two_codes_of_the_mean_of_a_predicted_block_are_not_the_ones_of_the_common_tables() {
		using QuickTimeCodec4Svq1Test::PackedBits;
		QuickTime::Svq1Tables tables;

		// the means of -128 and of 128 swap their codes against the tables that other decoders
		// have; the symbols are the means from -256
		PackedBits low;
		low.put(142, 21);
		QuickTime::Svq1BitReader bits = low.reader();
		TS_ASSERT_EQUALS(tables.mean(false).decode(bits) + QuickTime::Svq1Tables::kInterMeanBase, -128);

		PackedBits high;
		high.put(127, 22);
		bits = high.reader();
		TS_ASSERT_EQUALS(tables.mean(false).decode(bits) + QuickTime::Svq1Tables::kInterMeanBase, 128);

		PackedBits plain;
		plain.put(22, 10);
		plain.put(16, 8);
		bits = plain.reader();
		TS_ASSERT_EQUALS(tables.mean(false).decode(bits) + QuickTime::Svq1Tables::kInterMeanBase, 20);
		TS_ASSERT_EQUALS(tables.mean(false).decode(bits) + QuickTime::Svq1Tables::kInterMeanBase, -10);
	}

	void test_a_key_frame_of_flat_planes() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);
		TS_ASSERT(!decoder.hasPicture());
		TS_ASSERT(decoder.decodeFrame(kKeyFrame, sizeof(kKeyFrame)));
		TS_ASSERT(decoder.hasPicture());
		TS_ASSERT_EQUALS(decoder.frameType(), 0);
		expectFlat(decoder, 200, 100, 128);
	}

	void test_the_frame_in_the_scrambled_form_gives_the_same_picture() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);
		TS_ASSERT(decoder.decodeFrame(kKeyFrameScrambled, sizeof(kKeyFrameScrambled)));
		expectFlat(decoder, 200, 100, 128);
	}

	void test_the_checksum_of_the_planes_is_checked() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder good(16, 16);
		TS_ASSERT(good.decodeFrame(kKeyFrameChecksum, sizeof(kKeyFrameChecksum)));
		expectFlat(good, 200, 100, 128);

		QuickTime::Svq1Decoder bad(16, 16);
		TS_ASSERT(!bad.decodeFrame(kKeyFrameBadChecksum, sizeof(kKeyFrameBadChecksum)));
		TS_ASSERT(!bad.hasPicture());
	}

	void test_frames_that_cannot_be_drawn_are_refused() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);

		// the frames of a stream with a key and the ones with the checksum of a logo
		TS_ASSERT(!decoder.decodeFrame(kKeyFrameWithAccessKey, sizeof(kKeyFrameWithAccessKey)));
		TS_ASSERT(!decoder.decodeFrame(kKeyFrameWithLogoChecksum, sizeof(kKeyFrameWithLogoChecksum)));

		// a picture of another size than the description's, a frame that is too short, and the type
		// of frame that does not exist
		TS_ASSERT(!decoder.decodeFrame(kKeyFrameOtherSize, sizeof(kKeyFrameOtherSize)));
		TS_ASSERT(!decoder.decodeFrame(kKeyFrame, 7));
		TS_ASSERT(!decoder.decodeFrame(kKeyFrame, 0));

		byte typeThree[sizeof(kKeyFrame)];
		memcpy(typeThree, kKeyFrame, sizeof(kKeyFrame));
		typeThree[3] |= 3;
		TS_ASSERT(!decoder.decodeFrame(typeThree, sizeof(typeThree)));

		// a key frame that stops in the middle of the first plane
		TS_ASSERT(!decoder.decodeFrame(kKeyFrame, 9));
		TS_ASSERT(!decoder.hasPicture());
	}

	void test_a_refused_frame_leaves_the_picture_and_the_reference_as_they_were() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);
		TS_ASSERT(decoder.decodeFrame(kKeyFrame, sizeof(kKeyFrame)));
		TS_ASSERT(!decoder.decodeFrame(kKeyFrameBadChecksum, sizeof(kKeyFrameBadChecksum)));
		expectFlat(decoder, 200, 100, 128);
		TS_ASSERT(decoder.decodeFrame(kPredictedLuma20, sizeof(kPredictedLuma20)));
		expectFlat(decoder, 220, 100, 128);
	}

	void test_predicted_frames_add_the_mean_to_the_block_they_copy() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);
		TS_ASSERT(decoder.decodeFrame(kKeyFrame, sizeof(kKeyFrame)));
		TS_ASSERT(decoder.decodeFrame(kPredictedLuma20, sizeof(kPredictedLuma20)));
		TS_ASSERT_EQUALS(decoder.frameType(), 1);
		expectFlat(decoder, 220, 100, 128);
	}

	void test_a_frame_that_is_not_kept_does_not_become_the_reference() {
		using namespace QuickTimeCodec4Svq1Test;
		QuickTime::Svq1Decoder decoder(16, 16);
		TS_ASSERT(decoder.decodeFrame(kKeyFrame, sizeof(kKeyFrame)));
		TS_ASSERT(decoder.decodeFrame(kPredictedLuma20, sizeof(kPredictedLuma20)));
		TS_ASSERT(decoder.decodeFrame(kDroppableLumaMinus10, sizeof(kDroppableLumaMinus10)));
		TS_ASSERT_EQUALS(decoder.frameType(), 2);
		expectFlat(decoder, 210, 100, 128);

		// the frame that skips every block copies the reference, which is the frame before the one
		// that was dropped
		TS_ASSERT(decoder.decodeFrame(kPredictedSkip, sizeof(kPredictedSkip)));
		TS_ASSERT_EQUALS(decoder.frameType(), 1);
		expectFlat(decoder, 220, 100, 128);
	}

	void test_the_converter_of_4_1_2_makes_the_colours_of_the_planes() {
		using namespace QuickTimeCodec4Svq1Test;
		byte luma[64];
		for (uint y = 0; y < 8; y++) {
			for (uint x = 0; x < 8; x++)
				luma[y * 8 + x] = (byte)((13 * x + 29 * y + 7) & 0xFF);
		}

		static const byte kBlue[4] = {60, 200, 128, 90};
		static const byte kRed[4] = {220, 30, 128, 160};
		Graphics::Surface surface;
		surface.create(8, 8, Graphics::PixelFormat(4, 8, 8, 8, 0, 16, 8, 0, 0));
		QuickTime::Yuv9ToRgb converter;
		converter.convert(luma, 8, kBlue, kRed, 2, 8, 8, surface);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 8; x++) {
				byte red, green, blue;
				surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
				TS_ASSERT_EQUALS((uint)red, (uint)kPlanarPicture[(y * 8 + x) * 3]);
				TS_ASSERT_EQUALS((uint)green, (uint)kPlanarPicture[(y * 8 + x) * 3 + 1]);
				TS_ASSERT_EQUALS((uint)blue, (uint)kPlanarPicture[(y * 8 + x) * 3 + 2]);
			}
		}

		surface.free();
	}

private:
	static void expectFlat(const QuickTime::Svq1Decoder &decoder, byte luma, byte blue, byte red) {
		const QuickTime::Svq1Picture picture = decoder.picture();
		TS_ASSERT_EQUALS(picture.width, 16);
		TS_ASSERT_EQUALS(picture.height, 16);
		TS_ASSERT_EQUALS(picture.chromaWidth, 4);
		TS_ASSERT_EQUALS(picture.chromaHeight, 4);
		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS((uint)picture.y[y * picture.lumaPitch + x], (uint)luma);
		}

		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 4; x++) {
				TS_ASSERT_EQUALS((uint)picture.u[y * picture.chromaPitch + x], (uint)blue);
				TS_ASSERT_EQUALS((uint)picture.v[y * picture.chromaPitch + x], (uint)red);
			}
		}
	}
};

class QuickTimeCodec4Svq1IcmTestSuite : public CxxTest::TestSuite {
public:
	void setUp() { _world.reset(new QuickTimeModernIcmTest::IcmWorld()); }
	void tearDown() { _world.reset(); }

	void test_every_release_has_the_decoder_with_the_speed_of_its_module() {
		using namespace QuickTimeCodec4Svq1Test;
		static const QuickTime::Version kVersions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(kVersions); i++) {
			QuickTimeModernIcmTest::IcmEnv env(kVersions[i]);
			QuickTimeModern::registerModernCodecs(env.components, env.version, env.capabilities);
			QuickTimeModern::CodecCandidate candidate;
			TS_ASSERT_EQUALS(env.icm.selectCodec(kSvq1, 0, candidate), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(candidate.score, 350u);
		}
	}

	void test_the_decoder_writes_32_bit_pixels_or_15_bit_words_for_the_display() {
		using namespace QuickTimeCodec4Svq1Test;
		static const struct {
			uint depth;
			QuickTime::OSType written;
		} kDisplays[5] = {{32, QuickTimeModern::kPixel32BGRA}, {24, QuickTimeModern::kPixel16LE555}, {15, QuickTimeModern::kPixel16LE555},
			{8, QuickTimeModern::kPixel16LE555}, {4, QuickTimeModern::kPixel16LE555}};
		for (uint i = 0; i < ARRAYSIZE(kDisplays); i++) {
			Drawing drawing(QuickTime::kVersion4_12, kDisplays[i].depth, 16, 16, kSvq1);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats.size(), 1u);
			TS_ASSERT_EQUALS(drawing.sequence->wants().pixelFormats[0], kDisplays[i].written);
		}
	}

	void test_3_0_converts_the_picture_like_component_video() {
		using namespace QuickTimeCodec4Svq1Test;
		Drawing drawing(QuickTime::kVersion3_0, 32, 16, 16, kSvq1);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.draw(kKeyFrame, sizeof(kKeyFrame)), QuickTime::kNoErr);
		expectEverywhere(drawing, rgb(200, 209, 151));
		TS_ASSERT_EQUALS(drawing.draw(kPredictedLuma20, sizeof(kPredictedLuma20)), QuickTime::kNoErr);
		expectEverywhere(drawing, rgb(220, 229, 171));
		TS_ASSERT_EQUALS(drawing.draw(kDroppableLumaMinus10, sizeof(kDroppableLumaMinus10)), QuickTime::kNoErr);
		expectEverywhere(drawing, rgb(210, 219, 161));
		TS_ASSERT_EQUALS(drawing.draw(kPredictedSkip, sizeof(kPredictedSkip)), QuickTime::kNoErr);
		expectEverywhere(drawing, rgb(220, 229, 171));
	}

	void test_4_1_2_and_5_02_convert_the_planes_with_the_tables_of_video_range() {
		using namespace QuickTimeCodec4Svq1Test;
		static const QuickTime::Version kVersions[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(kVersions); i++) {
			Drawing drawing(kVersions[i], 32, 16, 16, kSvq1);
			TS_ASSERT(drawing.begin());
			if (!drawing.sequence)
				return;

			TS_ASSERT_EQUALS(drawing.draw(kKeyFrame, sizeof(kKeyFrame)), QuickTime::kNoErr);
			expectEverywhere(drawing, rgb(214, 225, 157));
			TS_ASSERT_EQUALS(drawing.draw(kPredictedLuma20, sizeof(kPredictedLuma20)), QuickTime::kNoErr);
			expectEverywhere(drawing, rgb(238, 248, 180));
			TS_ASSERT_EQUALS(drawing.draw(kDroppableLumaMinus10, sizeof(kDroppableLumaMinus10)), QuickTime::kNoErr);
			expectEverywhere(drawing, rgb(226, 236, 169));
			TS_ASSERT_EQUALS(drawing.draw(kPredictedSkip, sizeof(kPredictedSkip)), QuickTime::kNoErr);
			expectEverywhere(drawing, rgb(238, 248, 180));
		}
	}

	void test_a_frame_that_is_refused_leaves_the_display_as_it_was() {
		using namespace QuickTimeCodec4Svq1Test;
		Drawing drawing(QuickTime::kVersion4_12, 32, 16, 16, kSvq1);
		TS_ASSERT(drawing.begin());
		if (!drawing.sequence)
			return;

		TS_ASSERT_EQUALS(drawing.draw(kKeyFrame, sizeof(kKeyFrame)), QuickTime::kNoErr);
		TS_ASSERT(drawing.draw(kKeyFrameBadChecksum, sizeof(kKeyFrameBadChecksum)) != QuickTime::kNoErr);
		TS_ASSERT(drawing.draw(kKeyFrame, 5) != QuickTime::kNoErr);
		expectEverywhere(drawing, rgb(214, 225, 157));
	}

private:
	static void expectEverywhere(QuickTimeCodec4Svq1Test::Drawing &drawing, const QuickTimeCodec4Svq1Test::Rgb &color) {
		for (int y = 0; y < 16; y++) {
			for (int x = 0; x < 16; x++) {
				const QuickTimeCodec4Svq1Test::Rgb found = drawing.colorAt(x, y);
				TS_ASSERT_EQUALS((uint)found.red, (uint)color.red);
				TS_ASSERT_EQUALS((uint)found.green, (uint)color.green);
				TS_ASSERT_EQUALS((uint)found.blue, (uint)color.blue);
			}
		}
	}

	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
