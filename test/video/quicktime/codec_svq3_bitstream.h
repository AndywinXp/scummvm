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

// The first header of a runner decides what common/forbidden.h allows, and codec_svq3_corpus.h
// reads environment variables.
#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"

#include "video/quicktime/codecs/svq3_bitreader.h"

namespace QuickTimeCodecSvq3Bitstream {

/**
 * The bytes of a string of '0' and '1' characters, padded with zero bits to a
 * whole number of bytes.
 */
Common::Array<byte> packBits(const char *bits) {
	Common::Array<byte> bytes;
	uint count = 0;
	for (; bits[count]; count++) {
		if (count % 8 == 0)
			bytes.push_back(0);

		if (bits[count] == '1')
			bytes[count / 8] |= (byte)(0x80 >> (count % 8));
	}

	return bytes;
}

} // End of namespace QuickTimeCodecSvq3Bitstream

/**
 * Tests the reader of the bits of a Sorenson Video 3 stream: bit fields, interleaved Exp-Golomb
 * codes, and what happens at the end of the data.
 */
class QuickTimeCodecSvq3BitstreamTestSuite : public CxxTest::TestSuite {
public:
	void test_bit_fields_cross_the_bytes() {
		static const byte kData[] = {0xA5, 0x3C, 0xF0, 0x0F};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		TS_ASSERT_EQUALS(reader.readBits(4), 0xAu);
		TS_ASSERT_EQUALS(reader.readBits(8), 0x53u);
		TS_ASSERT_EQUALS(reader.readBits(12), 0xCF0u);
		TS_ASSERT_EQUALS(reader.position(), 24u);
		TS_ASSERT_EQUALS(reader.bitsLeft(), 8u);
		TS_ASSERT_EQUALS(reader.readBits(8), 0x0Fu);
		TS_ASSERT(!reader.overrun());
	}

	void test_a_field_of_32_bits() {
		static const byte kData[] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC, 0xDE, 0xF0, 0x11};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		reader.skipBits(4);
		TS_ASSERT_EQUALS(reader.readBits(32), 0x23456789u);
		TS_ASSERT_EQUALS(reader.readBits(0), 0u);
		TS_ASSERT_EQUALS(reader.position(), 36u);
	}

	void test_peeking_does_not_move() {
		static const byte kData[] = {0xF0, 0x0F};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		TS_ASSERT_EQUALS(reader.peekBits(8), 0xF0u);
		TS_ASSERT_EQUALS(reader.peekBits(12), 0xF00u);
		TS_ASSERT_EQUALS(reader.position(), 0u);
		reader.skipBits(4);
		TS_ASSERT_EQUALS(reader.peekBits(8), 0x00u);
		TS_ASSERT_EQUALS(reader.peekBits(12), 0x00Fu);
	}

	void test_the_codes_of_small_numbers() {
		using namespace QuickTimeCodecSvq3Bitstream;

		// "1" is 0, "001" is 1, "011" is 2, "00001" is 3, "00011" is 4, "01001" is 5, "01011" is 6,
		// "0000001" is 7
		const Common::Array<byte> data = packBits("1" "001" "011" "00001" "00011" "01001" "01011" "0000001");
		QuickTime::Svq3BitReader reader;
		reader.reset(data.data(), data.size());
		for (uint32 expected = 0; expected < 8; expected++)
			TS_ASSERT_EQUALS(reader.readCode(), expected);

		TS_ASSERT_EQUALS(reader.position(), 1u + 3 + 3 + 5 + 5 + 5 + 5 + 7);
		TS_ASSERT(!reader.overrun());
	}

	void test_a_long_code() {
		using namespace QuickTimeCodecSvq3Bitstream;

		// The code of 1000 is made of the bits of 1001, 1111101001 in binary, without the leading
		// 1: every one of the nine data bits comes after a 0, and the code ends with a 1.
		const Common::Array<byte> data = packBits("01" "01" "01" "01" "00" "01" "00" "00" "01" "1");
		QuickTime::Svq3BitReader reader;
		reader.reset(data.data(), data.size());
		TS_ASSERT_EQUALS(reader.readCode(), 1000u);
		TS_ASSERT_EQUALS(reader.position(), 19u);
	}

	void test_signed_numbers() {
		using namespace QuickTimeCodecSvq3Bitstream;

		// the codes 0, 1, 2, 3, 4, 5 stand for 0, 1, -1, 2, -2, 3
		const Common::Array<byte> data = packBits("1" "001" "011" "00001" "00011" "01001");
		QuickTime::Svq3BitReader reader;
		reader.reset(data.data(), data.size());
		const int32 expected[] = {0, 1, -1, 2, -2, 3};
		for (uint i = 0; i < ARRAYSIZE(expected); i++)
			TS_ASSERT_EQUALS(reader.readSignedCode(), expected[i]);
	}

	void test_aligning_to_a_byte() {
		static const byte kData[] = {0xFF, 0x00, 0x80};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		reader.alignToByte();
		TS_ASSERT_EQUALS(reader.position(), 0u);
		reader.skipBits(3);
		reader.alignToByte();
		TS_ASSERT_EQUALS(reader.position(), 8u);
		reader.alignToByte();
		TS_ASSERT_EQUALS(reader.position(), 8u);
	}

	void test_reading_past_the_end_gives_zeros() {
		static const byte kData[] = {0xFF};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		TS_ASSERT_EQUALS(reader.readBits(8), 0xFFu);
		TS_ASSERT(!reader.overrun());
		TS_ASSERT_EQUALS(reader.bitsLeft(), 0u);
		TS_ASSERT_EQUALS(reader.readBits(5), 0u);
		TS_ASSERT(reader.overrun());
		TS_ASSERT_EQUALS(reader.bitsLeft(), 0u);
		TS_ASSERT_EQUALS(reader.peekBits(32), 0u);
	}

	void test_a_short_buffer_reads_zeros_after_its_last_byte() {
		static const byte kData[] = {0xAB, 0xCD, 0xEF};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		TS_ASSERT_EQUALS(reader.peekBits(32), 0xABCDEF00u);
		reader.skipBits(20);
		TS_ASSERT_EQUALS(reader.peekBits(8), 0xF0u);
	}

	void test_a_code_without_end_is_damage() {
		static const byte kZeros[16] = {0};
		QuickTime::Svq3BitReader reader;
		reader.reset(kZeros, sizeof(kZeros));
		TS_ASSERT_EQUALS(reader.readCode(), 0u);
		TS_ASSERT(reader.overrun());
		TS_ASSERT_EQUALS(reader.bitsLeft(), 0u);

		reader.reset(nullptr, 0);
		TS_ASSERT_EQUALS(reader.readCode(), 0u);
		TS_ASSERT(reader.overrun());
	}

	void test_reset_clears_the_overrun() {
		static const byte kData[] = {0x80};
		QuickTime::Svq3BitReader reader;
		reader.reset(kData, sizeof(kData));
		reader.skipBits(9);
		TS_ASSERT(reader.overrun());
		reader.reset(kData, sizeof(kData));
		TS_ASSERT(!reader.overrun());
		TS_ASSERT_EQUALS(reader.readBit(), 1u);
	}
};
