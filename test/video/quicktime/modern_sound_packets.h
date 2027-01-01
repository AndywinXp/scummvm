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

#include "video/quicktime/modern/sound_convert.h"
#include "video/quicktime/modern/sound_mp3.h"
#include "video/quicktime/modern/sound_mp3_stream.h"

// The packets of MPEG audio and of QDesign Music 2 when the description gives their size (the sound handler
// then hands over whole packets of the same size, whatever the frames of the stream are), and the blocks of
// MPEG audio that stand for empty frames.

class QuickTimeModernSoundPacketsTestSuite : public CxxTest::TestSuite {
	typedef Common::Array<byte> Bytes;

	static void put32(Bytes &b, uint32 v) {
		b.push_back((byte)(v >> 24));
		b.push_back((byte)(v >> 16));
		b.push_back((byte)(v >> 8));
		b.push_back((byte)v);
	}

	static void putLE16(Bytes &b, uint32 v) {
		b.push_back((byte)v);
		b.push_back((byte)(v >> 8));
	}

	static void putLE32(Bytes &b, uint32 v) {
		putLE16(b, v & 0xFFFF);
		putLE16(b, v >> 16);
	}

	// The 'wave' extension of a description of MPEG audio
	static Bytes mp3Extension(uint32 tag, uint channels, uint32 rate, uint32 bytesPerSecond, uint32 flags, uint blockSize, uint framesPerBlock) {
		Bytes b;
		put32(b, 12);
		put32(b, MKTAG('f', 'r', 'm', 'a'));
		put32(b, tag);
		put32(b, 8 + 30);
		put32(b, tag);
		putLE16(b, 0x55);
		putLE16(b, channels);
		putLE32(b, rate);
		putLE32(b, bytesPerSecond);
		putLE16(b, 1);
		putLE16(b, 0);
		putLE16(b, 12);
		putLE16(b, 1);
		putLE32(b, flags);
		putLE16(b, blockSize);
		putLE16(b, framesPerBlock);
		putLE16(b, 0);
		put32(b, 8);
		put32(b, 0);
		return b;
	}

	static Bytes qdm2Extension(uint channels, uint32 rate, uint32 bitRate, uint32 packetBytes) {
		Bytes b;
		put32(b, 12);
		put32(b, MKTAG('f', 'r', 'm', 'a'));
		put32(b, MKTAG('Q', 'D', 'M', '2'));
		put32(b, 36);
		put32(b, MKTAG('Q', 'D', 'C', 'A'));
		put32(b, 1);
		put32(b, channels);
		put32(b, rate);
		put32(b, bitRate);
		put32(b, 4096);
		put32(b, 256);
		put32(b, packetBytes);
		put32(b, 8);
		put32(b, 0);
		return b;
	}

	static QuickTime::SampleDescription description(uint32 format, int channels, int rate, int compressionId, const Bytes &extension, uint32 samplesPerPacket,
			uint32 bytesPerFrame) {
		QuickTime::SampleDescription d;
		d.kind = QuickTime::kMediaSound;
		d.format = format;
		d.sound.version = samplesPerPacket ? 1 : 0;
		d.sound.channels = (uint16)channels;
		d.sound.sampleSize = 16;
		d.sound.compressionId = (int16)compressionId;
		d.sound.sampleRate = (uint32)rate << 16;
		d.sound.samplesPerPacket = samplesPerPacket;
		d.sound.bytesPerFrame = bytesPerFrame;
		QuickTime::DescExtension wave;
		wave.type = MKTAG('w', 'a', 'v', 'e');
		wave.data = extension;
		d.extensions.push_back(wave);
		return d;
	}

public:
	void test_the_packets_of_a_stream_of_blocks_are_worked_out_from_its_format() {
		QuickTimeModern::Mp3WaveFormat wave;
		wave.channels = 2;
		wave.sampleRate = 44100;
		wave.avgBytesPerSecond = 16000;
		wave.blockSize = 417;
		wave.framesPerBlock = 1;
		wave.flags = 0;
		QuickTimeModern::Mp3PacketInfo info;
		TS_ASSERT(QuickTimeModern::mp3PacketInfo(wave, info));
		TS_ASSERT(!info.variable);
		TS_ASSERT_EQUALS(info.samplesPerPacket, 2304u);
		TS_ASSERT_EQUALS(info.bytesPerPacket, 417u);
		TS_ASSERT_EQUALS(info.bytesPerFrame, 834u);

		// A block that stands for two frames, and a size that has to be worked out from the bit rate
		wave.blockSize = 1;
		wave.framesPerBlock = 2;
		TS_ASSERT(QuickTimeModern::mp3PacketInfo(wave, info));
		TS_ASSERT_EQUALS(info.samplesPerPacket, 4608u);
		TS_ASSERT_EQUALS(info.bytesPerPacket, 834u);
		TS_ASSERT_EQUALS(info.bytesPerFrame, 1668u);

		// The sound of one channel at a low rate has frames of 576
		wave.channels = 1;
		wave.sampleRate = 22050;
		wave.avgBytesPerSecond = 4000;
		wave.blockSize = 104;
		wave.framesPerBlock = 1;
		TS_ASSERT(QuickTimeModern::mp3PacketInfo(wave, info));
		TS_ASSERT_EQUALS(info.samplesPerPacket, 576u);
		TS_ASSERT_EQUALS(info.bytesPerFrame, 104u);

		// A stream of variable bit rate has packets of one frame of any size
		wave.flags = 0x100;
		TS_ASSERT(QuickTimeModern::mp3PacketInfo(wave, info));
		TS_ASSERT(info.variable);
		TS_ASSERT_EQUALS(info.samplesPerPacket, 576u);

		wave.sampleRate = 0;
		TS_ASSERT(!QuickTimeModern::mp3PacketInfo(wave, info));
	}

	void test_a_description_that_says_the_size_of_the_packets_of_mpeg_audio_gives_them_to_the_layout() {
		const Bytes extension = mp3Extension(MKTAG('m', 's', 0, 0x55), 2, 44100, 16000, 0, 417, 1);
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, -1, extension, 2304, 834)));
		TS_ASSERT(!layout.variablePackets);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 2304u);
		TS_ASSERT_EQUALS(layout.packetBytes, 834u);
		TS_ASSERT_EQUALS(layout.framesToBytes(2304 * 3 + 100), 834u * 3);

		// Another number in the place of the compression is the same, and the first one of a stream of any size is not
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, 0, extension, 2304, 834)));
		TS_ASSERT(!layout.variablePackets);
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, -2, extension, 1152, 0)));
		TS_ASSERT(layout.variablePackets);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 1152u);

		// Without the numbers there is nothing to cut the data into packets with
		TS_ASSERT(!layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, -1, extension, 0, 0)));
		TS_ASSERT(!layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, -1, extension, 2304, 0)));

		// A stream with no sample rate is not played
		const Bytes noRate = mp3Extension(MKTAG('m', 's', 0, 0x55), 2, 0, 16000, 0, 417, 1);
		TS_ASSERT(!layout.setFromDescription(description(QuickTimeModern::kSoundFormatMp3, 2, 44100, -1, noRate, 2304, 834)));
	}

	void test_a_description_that_says_the_size_of_the_packets_of_qdesign_music_2_gives_them_to_the_layout() {
		const Bytes extension = qdm2Extension(2, 44100, 96000, 1114);
		QuickTimeModern::SoundLayout layout;
		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatQdm2, 2, 44100, -1, extension, 4096, 1114)));
		TS_ASSERT(!layout.variablePackets);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 4096u);
		TS_ASSERT_EQUALS(layout.packetBytes, 1114u);

		TS_ASSERT(layout.setFromDescription(description(QuickTimeModern::kSoundFormatQdm2, 2, 44100, -2, extension, 0, 0)));
		TS_ASSERT(layout.variablePackets);
		TS_ASSERT_EQUALS(layout.framesPerPacket, 4096u);

		TS_ASSERT(!layout.setFromDescription(description(QuickTimeModern::kSoundFormatQdm2, 2, 44100, -1, extension, 0, 0)));
	}

	// A block that starts with the marker 'ACM\0crc\0' is not data: the decoder gets the frames that it
	// stands for, one for every frame of a block
	void test_a_block_of_the_marker_is_decoded_as_the_empty_frames_of_the_block() {
		QuickTimeModern::Mp3Decoder::PacketFormat format;
		format.blockBytes = 417;
		format.framesPerBlock = 2;
		format.samplesPerPacket = 2304;
		format.sampleRate = 44100;
		format.channels = 2;

		Bytes packet;
		for (uint block = 0; block < 2; block++) {
			put32(packet, MKTAG('A', 'C', 'M', 0));
			put32(packet, MKTAG('c', 'r', 'c', 0));
			for (uint i = 8; i < 417; i++)
				packet.push_back(0);
		}

		QuickTimeModern::Mp3Decoder decoder;
		Common::Array<int16> out;
		decoder.decodePacket(packet.data(), packet.size(), format, out);
		decoder.decodePacket(packet.data(), packet.size(), format, out);

		// The frames of 1152 samples of two channels come out as they are completed
		TS_ASSERT(out.size() >= 2u * 1152 * 2 * 2);
		TS_ASSERT_EQUALS(out.size() % (2 * 1152), 0u);
		for (uint i = 0; i < out.size(); i++) {
			if (out[i] != 0) {
				TS_FAIL("a sample of an empty frame is not silent");
				break;
			}
		}
	}
};
