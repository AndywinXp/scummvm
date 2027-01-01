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

#include "test/video/quicktime/modern_sound_support.h"

// The layout of the samples of a sound description and the decoders of the formats that the sound handler plays. The vectors of the
// companded formats come from the Python audioop module (the standard tables of G.711); the ones of IMA4 from a model of the decoder
// of the original that was written apart from this one (the packets are decoded in calls of eleven, and the header of the first packet of a
// call is taken when it differs from what the decoder has). The blocks of the ADPCM of Windows were computed with a model of the standard
// algorithms; the movies of the corpus that carry them give the same samples as the original.

class QuickTimeModernSoundConvertTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SoundLayout SoundLayout;
	typedef QuickTimeModern::SoundDecoder SoundDecoder;
	typedef QuickTimeTestAtoms::Bytes Bytes;

	static QuickTime::SampleDescription description(const char *format, uint channels, uint bits, uint rate, uint version = 0) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = MKTAG(format[0], format[1], format[2], format[3]);
		d.sound.version = (uint16)version;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = (uint16)bits;
		d.sound.sampleRate = rate << 16;
		if (version == 1) {
			d.sound.samplesPerPacket = 64;
			d.sound.bytesPerPacket = 34;
			d.sound.bytesPerFrame = 34 * channels;
			d.sound.bytesPerSample = 2;
		}

		return d;
	}

	static SoundLayout layoutOf(const char *format, uint channels, uint bits, uint rate = 22050, uint version = 0) {
		SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(format, channels, bits, rate, version)));
		return layout;
	}

	static Common::Array<int16> decode(const char *format, uint channels, uint bits, const byte *data, uint frames) {
		SoundDecoder decoder(layoutOf(format, channels, bits));
		Common::Array<int16> out;
		decoder.decode(data, frames, out);
		return out;
	}

public:
	void test_the_plain_formats_have_a_packet_of_one_frame() {
		SoundLayout layout = layoutOf("twos", 2, 16, 44100);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 1u);
		TS_ASSERT_EQUALS(layout.packetBytes, 4u);
		TS_ASSERT_EQUALS(layout.rate16, 44100u << 16);
		TS_ASSERT_EQUALS(layout.decodedBits(), 16);
		TS_ASSERT_EQUALS(layout.framesToBytes(10), 40u);
		TS_ASSERT_EQUALS(layout.bytesToFrames(40), 10u);
		TS_ASSERT(layout.isPlain());

		layout = layoutOf("sowt", 1, 16);
		TS_ASSERT_EQUALS(layout.packetBytes, 2u);

		layout = layoutOf("raw ", 2, 8);
		TS_ASSERT_EQUALS(layout.packetBytes, 2u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 8);

		layout = layoutOf("twos", 1, 8);
		TS_ASSERT_EQUALS(layout.packetBytes, 1u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 8);
	}

	void test_the_other_integer_and_float_formats_have_the_size_of_their_samples() {
		TS_ASSERT_EQUALS(layoutOf("in24", 1, 24).packetBytes, 3u);
		TS_ASSERT_EQUALS(layoutOf("in24", 2, 24).packetBytes, 6u);
		TS_ASSERT_EQUALS(layoutOf("in32", 1, 32).packetBytes, 4u);
		TS_ASSERT_EQUALS(layoutOf("fl32", 2, 32).packetBytes, 8u);
		TS_ASSERT_EQUALS(layoutOf("fl64", 1, 64).packetBytes, 8u);
		TS_ASSERT_EQUALS(layoutOf("ulaw", 1, 16).packetBytes, 1u);
		TS_ASSERT_EQUALS(layoutOf("alaw", 2, 16).packetBytes, 2u);
		TS_ASSERT_EQUALS(layoutOf("ulaw", 1, 16).decodedBits(), 16);
	}

	void test_ima4_has_packets_of_64_frames_of_34_bytes_for_every_channel() {
		SoundLayout layout = layoutOf("ima4", 1, 16);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 64u);
		TS_ASSERT_EQUALS(layout.packetBytes, 34u);
		TS_ASSERT_EQUALS(layout.framesToBytes(64), 34u);
		TS_ASSERT_EQUALS(layout.framesToBytes(65), 34u);
		TS_ASSERT_EQUALS(layout.framesToBytes(128), 68u);
		TS_ASSERT_EQUALS(layout.bytesToFrames(68), 128u);
		TS_ASSERT_EQUALS(layout.bytesToFrames(67), 64u);

		layout = layoutOf("ima4", 2, 16, 44100, 1);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 64u);
		TS_ASSERT_EQUALS(layout.packetBytes, 68u);
	}

	void test_a_description_that_states_no_compression_is_the_plain_format_of_its_sample_size() {
		SoundLayout layout = layoutOf("NONE", 2, 16);
		TS_ASSERT_EQUALS(layout.format, (QuickTime::OSType)QuickTimeModern::kSoundFormatTwos);
		TS_ASSERT_EQUALS(layout.packetBytes, 4u);

		layout = layoutOf("NONE", 1, 8);
		TS_ASSERT_EQUALS(layout.format, (QuickTime::OSType)QuickTimeModern::kSoundFormatRaw);
	}

	void test_a_description_that_cannot_be_played_is_refused() {
		SoundLayout layout;
		TS_ASSERT(!layout.setFromDescription(description("MAC6", 1, 8, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("MAC3", 1, 8, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("xxxx", 1, 16, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("twos", 0, 16, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("twos", 3, 16, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("twos", 1, 16, 0)));
		TS_ASSERT(!layout.setFromDescription(description("twos", 1, 24, 22050)));
		TS_ASSERT(!layout.setFromDescription(description("raw ", 1, 16, 22050)));
	}

	void test_the_16_bit_formats_are_read_in_their_byte_order() {
		const byte data[8] = {0x00, 0x01, 0xFF, 0xFF, 0x80, 0x00, 0x7F, 0xFF};
		Common::Array<int16> out = decode("twos", 1, 16, data, 4);
		const int16 big[4] = {1, -1, -32768, 32767};
		TS_ASSERT_EQUALS(out.size(), 4u);
		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(out[i], big[i]);

		out = decode("sowt", 1, 16, data, 4);
		const int16 little[4] = {256, -1, 128, -129};
		TS_ASSERT_EQUALS(out.size(), 4u);
		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(out[i], little[i]);
	}

	void test_the_samples_of_two_channels_stay_interleaved() {
		const byte data[8] = {0x00, 0x01, 0x00, 0x02, 0xFF, 0xFE, 0x00, 0x03};
		const Common::Array<int16> out = decode("twos", 2, 16, data, 2);
		TS_ASSERT_EQUALS(out.size(), 4u);
		TS_ASSERT_EQUALS(out[0], 1);
		TS_ASSERT_EQUALS(out[1], 2);
		TS_ASSERT_EQUALS(out[2], -2);
		TS_ASSERT_EQUALS(out[3], 3);
	}

	void test_the_8_bit_formats_come_out_as_unsigned_bytes() {
		const byte data[4] = {0x00, 0x7F, 0x80, 0xFF};

		// 'raw ' is unsigned already; 'twos' of 8 bits is signed and has its sign bit turned
		Common::Array<int16> out = decode("raw ", 1, 8, data, 4);
		const int16 raw[4] = {0, 127, 128, 255};
		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(out[i], raw[i]);

		out = decode("twos", 1, 8, data, 4);
		const int16 twos[4] = {128, 255, 0, 127};
		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(out[i], twos[i]);
	}

	void test_24_bit_and_32_bit_integers_keep_their_upper_16_bits() {
		const byte in24[9] = {0x12, 0x34, 0x56, 0xFF, 0x00, 0x00, 0x80, 0x00, 0x00};
		Common::Array<int16> out = decode("in24", 1, 24, in24, 3);
		TS_ASSERT_EQUALS(out[0], 0x1234);
		TS_ASSERT_EQUALS(out[1], -256);
		TS_ASSERT_EQUALS(out[2], -32768);

		const byte in32[8] = {0x12, 0x34, 0x56, 0x78, 0xFF, 0xFF, 0x00, 0x01};
		out = decode("in32", 1, 32, in32, 2);
		TS_ASSERT_EQUALS(out[0], 0x1234);
		TS_ASSERT_EQUALS(out[1], -1);
	}

	void test_floats_are_scaled_by_32767_and_cut_toward_zero() {
		// 1.0, 0.5, -0.25, 0.0
		const byte fl32[16] = {0x3F, 0x80, 0x00, 0x00, 0x3F, 0x00, 0x00, 0x00, 0xBE, 0x80, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
		Common::Array<int16> out = decode("fl32", 1, 32, fl32, 4);
		TS_ASSERT_EQUALS(out[0], 32767);
		TS_ASSERT_EQUALS(out[1], 16383);
		TS_ASSERT_EQUALS(out[2], -8191);
		TS_ASSERT_EQUALS(out[3], 0);

		// 1.0 and -0.5
		const byte fl64[16] = {0x3F, 0xF0, 0, 0, 0, 0, 0, 0, 0xBF, 0xE0, 0, 0, 0, 0, 0, 0};
		out = decode("fl64", 1, 64, fl64, 2);
		TS_ASSERT_EQUALS(out[0], 32767);
		TS_ASSERT_EQUALS(out[1], -16383);
	}

	void test_a_float_that_is_not_a_number_is_silence() {
		const byte nan[4] = {0x7F, 0xC0, 0x00, 0x00};
		const Common::Array<int16> out = decode("fl32", 1, 32, nan, 1);
		TS_ASSERT_EQUALS(out[0], 0);
	}

	void test_the_laws_expand_to_the_levels_of_the_standard_tables() {
		const byte ulaw[8] = {0xFF, 0x00, 0x80, 0x7F, 0x55, 0xAA, 0xC8, 0x30};
		const int16 ulawExpected[8] = {0, -32124, 32124, 0, -716, 5372, 1372, -3900};
		Common::Array<int16> out = decode("ulaw", 1, 16, ulaw, 8);
		TS_ASSERT_EQUALS(out.size(), 8u);
		for (uint i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(out[i], ulawExpected[i]);

		const byte alaw[8] = {0xD5, 0x55, 0x2A, 0xAA, 0x00, 0x80, 0xFF, 0x7F};
		const int16 alawExpected[8] = {8, -8, -32256, 32256, -5504, 5504, 848, -848};
		out = decode("alaw", 1, 16, alaw, 8);
		TS_ASSERT_EQUALS(out.size(), 8u);
		for (uint i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(out[i], alawExpected[i]);
	}

	void test_an_ima4_packet_with_a_zero_header_starts_from_silence() {
		Bytes data;
		data.push_back(0);
		data.push_back(0);
		for (int i = 0; i < 16; i++)
			data.push_back(0x00);

		for (int i = 0; i < 16; i++)
			data.push_back(0x77);

		SoundDecoder decoder(layoutOf("ima4", 1, 16));
		Common::Array<int16> out;
		decoder.decode(data.data(), 64, out);
		TS_ASSERT_EQUALS(out.size(), 64u);
		for (uint i = 0; i < 32; i++)
			TS_ASSERT_EQUALS(out[i], 0);

		const int16 start[8] = {11, 41, 104, 240, 533, 1164, 2521, 5431};
		for (uint i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(out[32 + i], start[i]);

		TS_ASSERT_EQUALS(QuickTimeModernSoundTest::md5OfSamples(out.data(), out.size()), "eb25d9f1758f97bcb7dbf4e8a46d6442");
	}

	void test_ima4_of_many_packets_is_decoded_in_calls_that_reload_the_header_of_their_first_packet() {
		const Bytes data = QuickTimeModernSoundTest::lcgBytes(13 * 34, 12345);
		TS_ASSERT_EQUALS(QuickTimeModernSoundTest::md5OfBytes(data), "07ebfe02862475261a8f9ccdca86fbe9");

		SoundDecoder decoder(layoutOf("ima4", 1, 16));
		Common::Array<int16> out;
		decoder.decode(data.data(), 13 * 64, out);
		TS_ASSERT_EQUALS(out.size(), 832u);
		TS_ASSERT_EQUALS(out[0], -9202);
		TS_ASSERT_EQUALS(out[7], -9333);
		TS_ASSERT_EQUALS(out[828], 8189);
		TS_ASSERT_EQUALS(out[829], 32767);
		TS_ASSERT_EQUALS(out[831], -24572);
		TS_ASSERT_EQUALS(QuickTimeModernSoundTest::md5OfSamples(out.data(), out.size()), "6d54b76069ce360b5cc8bf60ad271960");
	}

	void test_ima4_of_two_channels_is_two_streams_of_packets_one_after_the_other() {
		const Bytes left = QuickTimeModernSoundTest::lcgBytes(13 * 34, 111);
		const Bytes right = QuickTimeModernSoundTest::lcgBytes(13 * 34, 222);
		Bytes both;
		for (uint p = 0; p < 13; p++) {
			for (uint i = 0; i < 34; i++)
				both.push_back(left[p * 34 + i]);

			for (uint i = 0; i < 34; i++)
				both.push_back(right[p * 34 + i]);
		}

		TS_ASSERT_EQUALS(QuickTimeModernSoundTest::md5OfBytes(both), "8c75f0ee45660bced631c66f8f10e8d1");

		SoundDecoder decoder(layoutOf("ima4", 2, 16));
		Common::Array<int16> out;
		decoder.decode(both.data(), 13 * 64, out);
		TS_ASSERT_EQUALS(out.size(), 1664u);
		TS_ASSERT_EQUALS(QuickTimeModernSoundTest::md5OfSamples(out.data(), out.size()), "b9c9b94d80d10f36e82b10242037f989");
	}

	void test_the_state_of_ima4_goes_on_in_the_next_call_and_restart_drops_it() {
		// the second call starts with a header that is close to what the first call ended with, so it does not take it
		const Bytes data = QuickTimeModernSoundTest::lcgBytes(2 * 34, 99);
		SoundDecoder first(layoutOf("ima4", 1, 16));
		Common::Array<int16> whole;
		first.decode(data.data(), 128, whole);

		SoundDecoder second(layoutOf("ima4", 1, 16));
		Common::Array<int16> parts;
		second.decode(data.data(), 64, parts);
		second.decode(data.data() + 34, 64, parts);
		TS_ASSERT_EQUALS(parts.size(), whole.size());

		// two calls with no state to start with can differ from one call in the second packet only
		for (uint i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(parts[i], whole[i]);

		second.restart();
		Common::Array<int16> again;
		second.decode(data.data(), 64, again);
		for (uint i = 0; i < 64; i++)
			TS_ASSERT_EQUALS(again[i], whole[i]);
	}

	// A description of a Windows format: the format of the packet is stated by the description
	static SoundLayout windowsLayout(uint32 format, uint channels, uint rate, uint samplesPerBlock, uint blockBytes) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = format;
		d.sound.version = 1;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = 16;
		d.sound.sampleRate = rate << 16;
		d.sound.samplesPerPacket = samplesPerBlock;
		d.sound.bytesPerFrame = blockBytes;
		d.sound.bytesPerPacket = blockBytes / channels;
		d.sound.bytesPerSample = 2;
		SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(d));
		return layout;
	}

	void test_the_adpcm_of_windows_has_the_blocks_that_the_description_states() {
		SoundLayout layout = windowsLayout(QuickTimeModern::kSoundFormatImaWav, 2, 22050, 2041, 2048);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 2041u);
		TS_ASSERT_EQUALS(layout.packetBytes, 2048u);
		TS_ASSERT_EQUALS(layout.framesToBytes(2041 * 3), 3u * 2048);
		TS_ASSERT_EQUALS(layout.decodedBits(), 16);

		// without the numbers of a description of version 1 the format has none of its own
		QuickTime::SampleDescription d = description("ms\0\x11", 1, 16, 22050);
		d.format = QuickTimeModern::kSoundFormatImaWav;
		SoundLayout none;
		TS_ASSERT(!none.setFromDescription(d));
	}

	void test_ima_blocks_of_windows_start_at_the_predictor_and_take_the_nibbles_low_first() {
		static const byte block[12] = {0x2E, 0xFB, 0x14, 0x00, 0x29, 0x48, 0x47, 0x99, 0xE8, 0xF0, 0xF9, 0xE1};
		static const int16 expected[17] = {-1234, -1252, -1225, -1230, -1189, -1106, -997, -1040, -1079, -1091, -1234, -1215, -1481, -1595, -2116,
			-1893, -2777};
		SoundDecoder decoder(windowsLayout(QuickTimeModern::kSoundFormatImaWav, 1, 22050, 17, 12));
		Common::Array<int16> out;
		decoder.decode(block, 17, out);
		TS_ASSERT_EQUALS(out.size(), 17u);
		for (uint i = 0; i < 17 && i < out.size(); i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);

		// the next block does not need the one before
		Bytes two;
		for (uint i = 0; i < 24; i++)
			two.push_back(block[i % 12]);

		Common::Array<int16> both;
		SoundDecoder again(windowsLayout(QuickTimeModern::kSoundFormatImaWav, 1, 22050, 17, 12));
		again.decode(two.data(), 34, both);
		TS_ASSERT_EQUALS(both.size(), 34u);
		for (uint i = 0; i < 34 && i < both.size(); i++)
			TS_ASSERT_EQUALS(both[i], expected[i % 17]);
	}

	void test_ima_blocks_of_windows_with_two_channels_take_turns_in_groups_of_four_bytes() {
		static const byte block[24] = {0xF4, 0x01, 0x05, 0x00, 0x30, 0xF8, 0x3C, 0x00, 0x52, 0xF5, 0x78, 0x0A, 0xD8, 0xC9, 0x1D, 0xB2, 0x57, 0x87, 0xD4, 0x95,
			0x7D, 0x61, 0x9F, 0x47};
		static const int16 left[17] = {500, 507, 521, 543, 502, 496, 579, 519, 530, 680, 917, 1390, 1322, 1877, 1056, 2260, 1780};
		static const int16 right[17] = {-2000, -2284, -5124, -6258, -9350, -13923, -12098, -9331, -12853, -17885, -7840, -3534, 13434, -21253, -32768,
			23095, 32767};
		SoundDecoder decoder(windowsLayout(QuickTimeModern::kSoundFormatImaWav, 2, 22050, 17, 24));
		Common::Array<int16> out;
		decoder.decode(block, 17, out);
		TS_ASSERT_EQUALS(out.size(), 34u);
		for (uint i = 0; i < 17 && 2 * i + 1 < out.size(); i++) {
			TS_ASSERT_EQUALS(out[2 * i], left[i]);
			TS_ASSERT_EQUALS(out[2 * i + 1], right[i]);
		}
	}

	void test_a_block_of_ms_adpcm_starts_with_its_two_samples_and_adapts_its_step() {
		static const byte block[12] = {0x03, 0x2C, 0x01, 0xE8, 0x03, 0xE0, 0xFC, 0xEB, 0x0E, 0xD3, 0x6C, 0x78};
		static const int16 expected[12] = {-800, 1000, -50, -1133, -862, -1699, -2524, -1390, -11, -2571, 2717, -11341};
		SoundDecoder decoder(windowsLayout(QuickTimeModern::kSoundFormatMsAdpcm, 1, 22050, 12, 12));
		Common::Array<int16> out;
		decoder.decode(block, 12, out);
		TS_ASSERT_EQUALS(out.size(), 12u);
		for (uint i = 0; i < 12 && i < out.size(); i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}
};
