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

#include "audio/audiostream.h"
#include "audio/decoders/adpcm.h"
#include "common/memstream.h"
#include "common/str.h"

#include "test/video/quicktime/legacy_sound_vectors.h"
#include "video/quicktime/legacy/sound_ima4.h"

class QuickTimeLegacySoundIma4TestSuite : public CxxTest::TestSuite {
	typedef Common::Array<byte> Bytes;

	static Bytes hex(const char *text) {
		return QuickTimeSoundVectors::fromHex(text);
	}

	/**
	 * A packet of 64 frames: header (high 9 bits of the predictor, 7 bit step
	 * index) and 32 bytes of codes.
	 */
	static Bytes packet(int predictor, int stepIndex, byte codes) {
		Bytes data;
		data.push_back((byte)((predictor >> 8) & 0xFF));
		data.push_back((byte)((predictor & 0x80) | stepIndex));
		for (int i = 0; i < 32; i++)
			data.push_back(codes);
		return data;
	}

	static int16 sample16(const Bytes &bytes, uint index, bool bigEndian) {
		return bigEndian ? (int16)((bytes[index * 2] << 8) | bytes[index * 2 + 1]) : (int16)((bytes[index * 2 + 1] << 8) | bytes[index * 2]);
	}

public:
	void test_the_decoders_equal_the_original_for_both_releases() {
		QuickTimeLegacy::Ima4Decoder *decoder = nullptr;
		int version = 0;
		int channels = 0;
		int sixteen = -1;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeSoundVectors::kIma4); i++) {
			const QuickTimeSoundVectors::Ima4Vector &v = QuickTimeSoundVectors::kIma4[i];
			if (v.call == 0) {
				delete decoder;
				decoder = new QuickTimeLegacy::Ima4Decoder(v.version == 212);
				version = v.version;
				channels = v.channels;
				sixteen = v.sixteenBit;
			}
			TS_ASSERT_EQUALS(version, v.version);
			TS_ASSERT_EQUALS(channels, v.channels);
			TS_ASSERT_EQUALS(sixteen, v.sixteenBit);

			Bytes in = hex(v.in);
			Bytes want = hex(v.out);
			Bytes out;
			out.resize(want.size());
			decoder->decode(in.data(), out.data(), v.packets, v.channels == 2, v.sixteenBit != 0);
			bool same = out.size() == want.size();
			for (uint b = 0; same && b < out.size(); b++)
				same = out[b] == want[b];
			TSM_ASSERT(Common::String::format("vector %u (release %d, %d channels, call %d)", i, v.version, v.channels, v.call).c_str(), same);
		}
		delete decoder;
	}

	void test_a_packet_of_loud_codes_follows_the_step_table() {
		// step 7 adds 11 for code 7 and the step index grows by 8: steps 7, 16, 34, 73
		QuickTimeLegacy::Ima4Decoder decoder(true);
		Bytes in = packet(0, 0, 0x77);
		Bytes out(128);
		decoder.decode(in.data(), out.data(), 1, false, true);
		TS_ASSERT_EQUALS(sample16(out, 0, false), 11);
		TS_ASSERT_EQUALS(sample16(out, 1, false), 11 + 30);
		TS_ASSERT_EQUALS(sample16(out, 2, false), 41 + 63);
		TS_ASSERT_EQUALS(sample16(out, 3, false), 104 + 136);
	}

	void test_a_header_that_agrees_with_the_state_does_not_replace_it() {
		// code 1 at step 7 adds 1 and keeps the step index at 0: after a packet the predictor is
		// 4096 + 64
		QuickTimeLegacy::Ima4Decoder decoder(true);
		Bytes in = packet(4096, 0, 0x11);
		Bytes out(128);
		decoder.decode(in.data(), out.data(), 1, false, true);
		TS_ASSERT_EQUALS(sample16(out, 0, false), 4097);
		TS_ASSERT_EQUALS(sample16(out, 63, false), 4160);

		// a header within 127 of the state and with the same step index goes on from the state
		Bytes near = packet(4096, 0, 0x11);
		decoder.decode(near.data(), out.data(), 1, false, true);
		TS_ASSERT_EQUALS(sample16(out, 0, false), 4161);

		// one that is further away, or has another step index, is taken
		Bytes far = packet(4096 + 256, 0, 0x11);
		decoder.decode(far.data(), out.data(), 1, false, true);
		TS_ASSERT_EQUALS(sample16(out, 0, false), 4353);
	}

	void test_the_headers_inside_a_piece_are_not_looked_at() {
		QuickTimeLegacy::Ima4Decoder together(true);
		QuickTimeLegacy::Ima4Decoder apart(true);
		Bytes first = packet(0, 0, 0x73);
		Bytes second = packet(0, 0, 0x73);
		Bytes both;
		for (uint i = 0; i < first.size(); i++)
			both.push_back(first[i]);
		for (uint i = 0; i < second.size(); i++)
			both.push_back(second[i]);

		Bytes outTogether(256);
		together.decode(both.data(), outTogether.data(), 2, false, true);

		Bytes out1(128), out2(128);
		apart.decode(first.data(), out1.data(), 1, false, true);
		apart.decode(second.data(), out2.data(), 1, false, true);

		bool same = true;
		for (uint i = 0; i < 128; i++)
			same = same && outTogether[i] == out1[i];
		TS_ASSERT(same);

		// in one piece the second packet goes on from the state, in two pieces its header is taken
		TS_ASSERT(sample16(outTogether, 64, false) != sample16(out2, 0, false));
	}

	void test_the_release_2_01_puts_the_stereo_channels_the_other_way_round() {
		Bytes block = packet(0x1000, 20, 0x88);
		Bytes other = packet(-0x1000, 20, 0x88);
		for (uint i = 0; i < other.size(); i++)
			block.push_back(other[i]);

		QuickTimeLegacy::Ima4Decoder old(false);
		QuickTimeLegacy::Ima4Decoder current(true);
		Bytes outOld(64 * 2 * 2);
		Bytes outCurrent(64 * 2 * 2);
		old.decode(block.data(), outOld.data(), 1, true, true);
		current.decode(block.data(), outCurrent.data(), 1, true, true);

		TS_ASSERT(sample16(outOld, 0, true) > 0);      // first packet on the left
		TS_ASSERT(sample16(outOld, 1, true) < 0);
		TS_ASSERT(sample16(outCurrent, 0, false) < 0); // 2.12 reads the second packet for the left channel
		TS_ASSERT(sample16(outCurrent, 1, false) > 0);
	}

	void test_the_release_2_12_decodes_to_8_bit_by_the_high_byte() {
		QuickTimeLegacy::Ima4Decoder wide(true);
		QuickTimeLegacy::Ima4Decoder narrow(true);
		Bytes in = packet(0x4000, 40, 0x5A);
		Bytes sixteen(128);
		Bytes eight(64);
		wide.decode(in.data(), sixteen.data(), 1, false, true);
		narrow.decode(in.data(), eight.data(), 1, false, false);
		for (uint i = 0; i < 64; i++)
			TS_ASSERT_EQUALS((int)(int8)eight[i], sample16(sixteen, i, false) >> 8);
	}

	void test_the_release_2_01_loses_the_low_byte_of_a_negative_sample() {
		QuickTimeLegacy::Ima4Decoder old(false);
		QuickTimeLegacy::Ima4Decoder current(true);
		Bytes in = packet(-0x2000, 30, 0x4C);
		Bytes outOld(128);
		Bytes outCurrent(128);
		old.decode(in.data(), outOld.data(), 1, false, true);
		current.decode(in.data(), outCurrent.data(), 1, false, true);

		uint negative = 0;
		for (uint i = 0; i < 64; i++) {
			int16 wanted = sample16(outCurrent, i, false);
			// the decoder of 2.01 writes big endian words
			if (wanted < 0) {
				negative++;
				TS_ASSERT_EQUALS(outOld[i * 2], (byte)((wanted >> 8) & 0xFF));
				TS_ASSERT_EQUALS(outOld[i * 2 + 1], 0xFF);
			} else {
				TS_ASSERT_EQUALS(sample16(outOld, i, true), wanted);
			}
		}
		TS_ASSERT(negative > 0);
	}

	void test_the_apple_decoder_of_scummvm_is_not_the_one_of_the_original() {
		// ScummVM takes the predictor of every packet from its header and rounds the steps another
		// way
		Bytes in = packet(0x2000, 25, 0x5B);
		QuickTimeLegacy::Ima4Decoder decoder(true);
		Bytes mine(128);
		decoder.decode(in.data(), mine.data(), 1, false, true);

		Common::MemoryReadStream *stream = new Common::MemoryReadStream(in.data(), in.size());
		Audio::SeekableAudioStream *theirs = Audio::makeADPCMStream(stream, DisposeAfterUse::YES, in.size(), Audio::kADPCMApple, 22050, 1, 34);
		TS_ASSERT(theirs != nullptr);
		if (!theirs)
			return;

		int16 samples[64];
		TS_ASSERT_EQUALS(theirs->readBuffer(samples, 64), 64);
		uint different = 0;
		for (uint i = 0; i < 64; i++) {
			if (samples[i] != sample16(mine, i, false))
				different++;
		}
		delete theirs;
		TS_ASSERT(different > 0);
	}
};
