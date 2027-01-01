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

#include "common/str.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_sound_support.h"
#include "video/quicktime/modern/sound_convert.h"
#include "video/quicktime/modern/sound_mace.h"

// The expanders of MACE 3:1 and 6:1. The packets are random bytes (every byte string is a stream),
// and the numbers that come from them are what the expanders of the original gave for them: the
// hash is FNV-1a over the unsigned 8 bit samples of the whole stream.

class QuickTimeModernSoundMaceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::MaceDecoder MaceDecoder;

	static const byte *threeToOneMono() {
		static const byte packets[64] = {
		136, 250, 96, 128, 27, 36, 190, 183, 41, 127, 193, 60,
		227, 74, 66, 224, 165, 252, 241, 158, 111, 247, 202, 110,
		95, 111, 11, 28, 91, 39, 54, 114, 183, 73, 102, 218,
		244, 42, 31, 97, 150, 27, 86, 119, 69, 157, 61, 243,
		54, 132, 57, 86, 54, 254, 148, 126, 136, 18, 97, 90,
		202, 135, 176, 232};
		return packets;
	}

	static const byte *threeToOneStereo() {
		static const byte packets[96] = {
		181, 94, 141, 96, 183, 128, 43, 205, 247, 22, 102, 139,
		187, 48, 111, 230, 63, 103, 136, 205, 29, 22, 254, 48,
		232, 188, 45, 107, 65, 8, 129, 161, 181, 45, 64, 140,
		181, 7, 178, 139, 178, 219, 252, 122, 62, 59, 13, 130,
		118, 87, 148, 105, 104, 249, 221, 244, 22, 191, 123, 87,
		58, 3, 67, 120, 170, 11, 175, 212, 90, 69, 176, 230,
		51, 65, 239, 217, 252, 224, 246, 83, 51, 137, 244, 156,
		170, 230, 106, 160, 203, 214, 237, 6, 199, 28, 31, 111};
		return packets;
	}

	static const byte *sixToOneMono() {
		static const byte packets[49] = {
		12, 141, 144, 216, 187, 74, 215, 23, 10, 121, 139, 211,
		146, 157, 95, 192, 224, 51, 229, 163, 116, 251, 47, 20,
		248, 14, 5, 180, 190, 60, 68, 170, 115, 199, 118, 58,
		4, 217, 215, 25, 146, 220, 249, 118, 6, 87, 209, 13,
		52};
		return packets;
	}

	static const byte *sixToOneStereo() {
		static const byte packets[64] = {
		155, 69, 152, 96, 26, 77, 146, 7, 155, 50, 162, 23,
		96, 40, 157, 24, 10, 66, 49, 136, 153, 211, 30, 162,
		246, 241, 192, 91, 253, 59, 3, 96, 153, 207, 211, 10,
		231, 247, 43, 105, 59, 101, 116, 83, 166, 225, 8, 95,
		25, 135, 143, 105, 37, 252, 236, 148, 7, 25, 23, 154,
		194, 18, 22, 186};
		return packets;
	}

	static uint32 hashOf(const Common::Array<int16> &samples) {
		uint32 hash = 2166136261u;
		for (uint i = 0; i < samples.size(); i++)
			hash = (hash ^ (uint32)(samples[i] & 0xFF)) * 16777619u;

		return hash;
	}

	static Common::Array<int16> expand(MaceDecoder &decoder, const byte *packets, uint count, uint channels) {
		Common::Array<int16> out;
		out.resize(count * 6 * channels);
		decoder.decode(packets, count, out.data());
		return out;
	}

	static Common::Array<int16> expandAll(bool sixToOne, uint channels, const byte *packets, uint count) {
		MaceDecoder decoder;
		decoder.configure(sixToOne, channels);
		return expand(decoder, packets, count, channels);
	}

	static QuickTime::SampleDescription description(uint32 format, int channels, int rate) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = format;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = 8;
		d.sound.sampleRate = (uint32)rate << 16;
		return d;
	}

	// The movie holds the packets of vector 3 at the rate of the sound hardware of the release, so
	// that the frames of the movie are the frames of the expansion; the track of variable
	// compression has samples that are groups of packets, which 3.0 does not play
	static Common::Array<int16> playMovie(QuickTime::Version version, uint32 rate, int16 compressionId) {
		QuickTimeModernSoundTest::SoundSpec spec;
		spec.format = "MAC6";
		spec.channels = 1;
		spec.bits = 8;
		spec.rate = rate;
		spec.frames = 294;
		spec.framesPerChunk = 294;
		spec.chunkBytes = 49;
		for (uint i = 0; i < 49; i++)
			spec.data.push_back(sixToOneMono()[i]);

		Common::Array<QuickTimeTestAtoms::EditSpec> edits;
		edits.push_back(QuickTimeTestAtoms::EditSpec((uint32)((uint64)294 * 600 / rate), 0, 0x10000));
		if (compressionId != 0) {
			// the compression id is in the sound description after the head of the entry (16
			// bytes), the version, the revision, the vendor, the channels and the sample size
			spec.description = QuickTimeTestAtoms::soundDescription(spec.format, spec.channels, spec.bits, spec.rate, spec.version);
			spec.description[28] = (byte)(compressionId >> 8);
			spec.description[29] = (byte)(compressionId & 0xFF);
		}

		QuickTimeModernSoundTest::Player player(version);
		if (!player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)))
			return Common::Array<int16>();

		player.start();
		return player.run(100);
	}

	static bool playsTheExpansion(const Common::Array<int16> &out) {
		const Common::Array<int16> expansion = expandAll(true, 1, sixToOneMono(), 49);
		for (uint offset = 0; offset < 400 && 2 * (offset + 294) < out.size(); offset++) {
			bool same = true;
			for (uint i = 0; i < 294 && same; i++) {
				const uint8 flipped = (uint8)(expansion[i] ^ 0x80);
				const int16 wide = (int16)(uint16)((flipped << 8) | flipped);
				same = out[2 * (offset + i)] == wide && out[2 * (offset + i) + 1] == wide;
			}

			if (same)
				return true;
		}

		return false;
	}

public:
	void test_the_expanders_give_the_samples_of_the_original() {
		const Common::Array<int16> threeMono = expandAll(false, 1, threeToOneMono(), 32);
		TS_ASSERT_EQUALS(threeMono.size(), 192u);
		TS_ASSERT_EQUALS(hashOf(threeMono), 0x5a02a5ecu);
		TS_ASSERT_EQUALS(threeMono[2], 127);

		const Common::Array<int16> threeStereo = expandAll(false, 2, threeToOneStereo(), 24);
		TS_ASSERT_EQUALS(threeStereo.size(), 288u);
		TS_ASSERT_EQUALS(hashOf(threeStereo), 0xbe9ab485u);

		const Common::Array<int16> sixMono = expandAll(true, 1, sixToOneMono(), 49);
		TS_ASSERT_EQUALS(sixMono.size(), 294u);
		TS_ASSERT_EQUALS(hashOf(sixMono), 0x3259b3bcu);

		const Common::Array<int16> sixStereo = expandAll(true, 2, sixToOneStereo(), 32);
		TS_ASSERT_EQUALS(sixStereo.size(), 384u);
		TS_ASSERT_EQUALS(hashOf(sixStereo), 0xc6e7f0a0u);
	}

	void test_the_channels_are_interleaved_and_every_one_has_its_own_state() {
		// the second channel of the stereo stream expands as a mono stream of the bytes that are
		// its own
		MaceDecoder stereo;
		stereo.configure(true, 2);
		const Common::Array<int16> both = expand(stereo, sixToOneStereo(), 32, 2);

		byte second[32];
		for (uint i = 0; i < 32; i++)
			second[i] = sixToOneStereo()[2 * i + 1];

		const Common::Array<int16> alone = expandAll(true, 1, second, 32);
		for (uint i = 0; i < alone.size(); i++) {
			if (both[2 * i + 1] != alone[i]) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_a_stream_in_two_calls_is_the_stream_in_one() {
		MaceDecoder decoder;
		decoder.configure(false, 1);
		Common::Array<int16> out;
		out.resize(32 * 6);
		decoder.decode(threeToOneMono(), 13, out.data());
		decoder.decode(threeToOneMono() + 13 * 2, 19, out.data() + 13 * 6);
		TS_ASSERT_EQUALS(hashOf(out), 0x5a02a5ecu);
	}

	void test_the_decoder_starts_over_when_it_is_told_to() {
		MaceDecoder decoder;
		decoder.configure(true, 1);
		const Common::Array<int16> first = expand(decoder, sixToOneMono(), 49, 1);
		const Common::Array<int16> second = expand(decoder, sixToOneMono(), 49, 1);
		TS_ASSERT_DIFFERS(hashOf(first), hashOf(second));

		decoder.restart();
		const Common::Array<int16> third = expand(decoder, sixToOneMono(), 49, 1);
		TS_ASSERT_EQUALS(hashOf(third), hashOf(first));
	}

	void test_the_layout_of_the_packets_comes_from_the_format() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMace3, 2, 22050)));
		TS_ASSERT_EQUALS(layout.framesPerPacket, 6u);
		TS_ASSERT_EQUALS(layout.packetBytes, 4u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 8);
		TS_ASSERT_EQUALS(layout.framesToBytes(60), 40u);

		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMace6, 1, 22050)));
		TS_ASSERT_EQUALS(layout.framesPerPacket, 6u);
		TS_ASSERT_EQUALS(layout.packetBytes, 1u);
		TS_ASSERT_EQUALS(layout.decodedBits(), 8);

		// a description of version 1 that says other numbers is not a MACE stream
		QuickTime::SampleDescription other = description(QuickTimeModern::kSoundFormatMace6, 1, 22050);
		other.sound.version = 1;
		other.sound.samplesPerPacket = 6;
		other.sound.bytesPerFrame = 2;
		TS_ASSERT(!layout.setFromDescription(other));
	}

	void test_the_sound_decoder_gives_unsigned_bytes_and_keeps_the_state_between_calls() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMace3, 1, 22050)));
		QuickTimeModern::SoundDecoder decoder(layout);
		Common::Array<int16> out;
		decoder.decode(threeToOneMono(), 12 * 6, out);
		decoder.decode(threeToOneMono() + 12 * 2, 20 * 6, out);
		TS_ASSERT_EQUALS(out.size(), 192u);
		TS_ASSERT_EQUALS(hashOf(out), 0x5a02a5ecu);
		for (uint i = 0; i < out.size(); i++) {
			if (out[i] < 0 || out[i] > 255) {
				TS_FAIL("a sample is not a byte");
				break;
			}
		}

		decoder.restart();
		Common::Array<int16> again;
		decoder.decode(threeToOneMono(), 32 * 6, again);
		TS_ASSERT_EQUALS(hashOf(again), 0x5a02a5ecu);
	}

	// The vectors are what the sound handler of the original does to the data of a chunk that plays
	// backward
	void test_the_bytes_of_a_chunk_that_plays_backward_are_turned_around_and_changed() {
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMace6, 1, 22050)));

		const byte odd[11] = {99, 206, 239, 189, 230, 118, 144, 73, 8, 228, 231};
		const byte oddTurned[11] = {199, 167, 40, 10, 52, 118, 231, 157, 207, 238, 67};
		Common::Array<byte> bytes(odd, 11);
		QuickTimeModern::reverseChunk(bytes, layout);
		for (uint i = 0; i < 11; i++)
			TS_ASSERT_EQUALS(bytes[i], oddTurned[i]);

		const byte even[12] = {190, 155, 112, 158, 208, 7, 204, 143, 113, 181, 231, 80};
		const byte evenTurned[12] = {50, 199, 149, 19, 204, 174, 192, 54, 252, 51, 92, 253};
		bytes = Common::Array<byte>(even, 12);
		QuickTimeModern::reverseChunk(bytes, layout);
		for (uint i = 0; i < 12; i++)
			TS_ASSERT_EQUALS(bytes[i], evenTurned[i]);
	}

	void test_a_movie_with_mace_sound_plays_the_expansion_in_every_release() {
		TS_ASSERT(playsTheExpansion(playMovie(QuickTime::kVersion3_0, 22050, 0)));
		TS_ASSERT(playsTheExpansion(playMovie(QuickTime::kVersion4_12, 44100, 0)));
		TS_ASSERT(playsTheExpansion(playMovie(QuickTime::kVersion5_02, 44100, 0)));
	}

	void test_a_track_of_variable_compression_is_played_from_4_1_2_only() {
		const Common::Array<int16> before = playMovie(QuickTime::kVersion3_0, 22050, -2);
		for (uint i = 0; i < before.size(); i++) {
			if (before[i] != 0) {
				TS_FAIL("a sample is not silent");
				break;
			}
		}

		TS_ASSERT(playsTheExpansion(playMovie(QuickTime::kVersion4_12, 44100, -2)));
		TS_ASSERT(playsTheExpansion(playMovie(QuickTime::kVersion5_02, 44100, -2)));
	}
};
