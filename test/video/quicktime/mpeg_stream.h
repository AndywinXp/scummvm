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

#include "video/quicktime/common/mpeg.h"

#include "test/video/quicktime/mpeg_support.h"

// The reading of MPEG-1 streams: the headers, the detection of what a file holds and the scan that
// lists its pictures and frames of sound with the times that the streams give them. The streams are
// put together here, with the times worked out by hand from the rules of the format: the time of a
// picture is its place in its group of pictures, counted from the time that the file gives the
// first picture of the group.
class QuickTimeMpegStreamTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeMpegTest::Bytes Bytes;

	static bool scan(const Bytes &bytes, QuickTime::MpegStreamInfo &info) {
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		const QuickTime::MpegDetection detection = QuickTime::detectMpegStream(&stream);
		return detection.kind != QuickTime::kMpegNoStream && QuickTime::scanMpegStream(&stream, detection.start, detection.kind, info);
	}

	static QuickTime::MpegStreamKind kindOf(const Bytes &bytes) {
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		return QuickTime::detectMpegStream(&stream).kind;
	}

	// 25 pictures a second: the rate code 3
	static Bytes videoStream(bool withEnd) {
		using namespace QuickTimeMpegTest;
		Bytes out = sequenceHeader(160, 120, 1, 3);
		append(out, groupHeader());
		append(out, picture(0, QuickTime::kMpegIntraPicture, 40));
		append(out, picture(3, QuickTime::kMpegPredictedPicture, 40));
		append(out, picture(1, QuickTime::kMpegBidirectionalPicture, 40));
		append(out, picture(2, QuickTime::kMpegBidirectionalPicture, 40));
		append(out, groupHeader());
		append(out, picture(0, QuickTime::kMpegIntraPicture, 40));
		if (withEnd)
			append(out, sequenceEnd());

		return out;
	}

public:
	void test_a_sequence_header_gives_the_size_the_shape_of_the_pixels_and_the_rate() {
		const Bytes header = QuickTimeMpegTest::sequenceHeader(352, 240, 12, 3, 0x1234);
		QuickTime::MpegSequenceHeader parsed;
		TS_ASSERT(QuickTime::parseMpegSequenceHeader(header.data(), header.size(), parsed));
		TS_ASSERT_EQUALS(parsed.width, 352);
		TS_ASSERT_EQUALS(parsed.height, 240);
		TS_ASSERT_EQUALS(parsed.aspectCode, 12);
		TS_ASSERT_EQUALS(parsed.frameRateCode, 3);
		TS_ASSERT_EQUALS(parsed.bitRate, 0x1234u);
	}

	void test_a_sequence_header_needs_its_start_code_and_twelve_bytes() {
		Bytes header = QuickTimeMpegTest::sequenceHeader(320, 240, 1, 3);
		QuickTime::MpegSequenceHeader parsed;
		TS_ASSERT(!QuickTime::parseMpegSequenceHeader(header.data(), 11, parsed));

		header[3] = 0xB8;
		TS_ASSERT(!QuickTime::parseMpegSequenceHeader(header.data(), header.size(), parsed));
	}

	void test_the_frame_rate_codes_give_the_rates_and_the_time_of_a_picture() {
		static const struct {
			byte code;
			QuickTime::Fixed rate;
			uint32 ticks;
		} rates[] = {
			{1, 1571291, 3753}, {2, 1572864, 3750}, {3, 1638400, 3600}, {4, 1964114, 3003},
			{5, 1966080, 3000}, {6, 3276800, 1800}, {7, 3928228, 1501}, {8, 3932160, 1500}
		};

		for (uint i = 0; i < ARRAYSIZE(rates); i++) {
			TS_ASSERT_EQUALS(QuickTime::mpegFrameRate(rates[i].code), rates[i].rate);
			TS_ASSERT_EQUALS(QuickTime::mpegFrameTicks(rates[i].code), rates[i].ticks);
		}
	}

	void test_the_codes_that_are_no_rate_are_read_as_the_first_rate() {
		const byte codes[] = {0, 9, 12, 15};
		for (uint i = 0; i < ARRAYSIZE(codes); i++)
			TS_ASSERT_EQUALS(QuickTime::mpegFrameTicks(codes[i]), 3753u);
	}

	void test_the_pixel_aspect_of_the_square_pixel_is_one() {
		QuickTime::MpegSequenceHeader header;
		header.width = 320;
		header.height = 240;
		header.aspectCode = 1;
		TS_ASSERT_EQUALS(QuickTime::mpegPixelAspect(header), 0x10000);

		header.aspectCode = 3;
		TS_ASSERT_EQUALS(QuickTime::mpegPixelAspect(header), 0x16C1A);
	}

	void test_an_audio_header_of_layer_two_gives_the_size_and_the_time_of_a_frame() {
		const Bytes frame = QuickTimeMpegTest::audioFrame(8, 0, true, false, 417);
		QuickTime::MpegAudioHeader header;
		TS_ASSERT(QuickTime::parseMpegAudioHeader(frame.data(), header));
		TS_ASSERT_EQUALS(header.layer, 2);
		TS_ASSERT_EQUALS(header.sampleRate, 44100u);
		TS_ASSERT_EQUALS(header.bitRate, 128000u);
		TS_ASSERT_EQUALS(header.frameBytes, 417u);
		TS_ASSERT_EQUALS(header.samplesPerFrame, 1152u);
		TS_ASSERT_EQUALS(header.frameTicks, 2351u);
		TS_ASSERT_EQUALS(header.channels(), 1u);
	}

	void test_the_frames_at_other_rates_last_as_long_as_their_samples_say() {
		const Bytes at48 = QuickTimeMpegTest::audioFrame(8, 1, false, false, 384);
		const Bytes at32 = QuickTimeMpegTest::audioFrame(8, 2, false, false, 576);
		QuickTime::MpegAudioHeader header;
		TS_ASSERT(QuickTime::parseMpegAudioHeader(at48.data(), header));
		TS_ASSERT_EQUALS(header.sampleRate, 48000u);
		TS_ASSERT_EQUALS(header.frameTicks, 2160u);
		TS_ASSERT_EQUALS(header.channels(), 2u);

		TS_ASSERT(QuickTime::parseMpegAudioHeader(at32.data(), header));
		TS_ASSERT_EQUALS(header.sampleRate, 32000u);
		TS_ASSERT_EQUALS(header.frameTicks, 3240u);
	}

	void test_a_header_that_is_no_frame_is_refused() {
		Bytes frame = QuickTimeMpegTest::audioFrame(8, 0, true, false, 417);
		QuickTime::MpegAudioHeader header;

		// a bit rate index that is not one
		frame[2] = (byte)((15 << 4) | (frame[2] & 0x0F));
		TS_ASSERT(!QuickTime::parseMpegAudioHeader(frame.data(), header));

		// no synchronisation
		frame = QuickTimeMpegTest::audioFrame(8, 0, true, false, 417);
		frame[1] = 0x1D;
		TS_ASSERT(!QuickTime::parseMpegAudioHeader(frame.data(), header));
	}

	void test_the_kind_of_a_file_comes_from_its_first_start_code() {
		using namespace QuickTimeMpegTest;
		TS_ASSERT_EQUALS(kindOf(Bytes()), QuickTime::kMpegNoStream);
		TS_ASSERT_EQUALS(kindOf(videoStream(false)), QuickTime::kMpegVideoStream);

		SystemBuilder system;
		system.pack();
		system.packet(0xE0, videoStream(false));
		TS_ASSERT_EQUALS(kindOf(system.bytes()), QuickTime::kMpegSystemStream);

		Bytes audio = audioFrame(8, 0, true, false, 417);
		append(audio, audioFrame(8, 0, true, false, 417));
		append(audio, audioFrame(8, 0, true, false, 417));
		TS_ASSERT_EQUALS(kindOf(audio), QuickTime::kMpegAudioStream);
	}

	void test_a_stream_that_has_the_headers_of_mpeg_two_is_said_to_be_one() {
		using namespace QuickTimeMpegTest;
		Bytes video = sequenceHeader(720, 576, 2, 3);
		put(video, 0x1B5, 4);
		put(video, 0x14820001, 4);
		put(video, 0x1B8, 4);
		put(video, 0x00080040, 4);
		append(video, picture(0, QuickTime::kMpegIntraPicture, 200));
		TS_ASSERT_EQUALS(kindOf(video), QuickTime::kMpegVideoStream2);

		Bytes system;
		put(system, 0x1BA, 4);
		put(system, 0x44000400, 4);
		put(system, 0x04010189, 4);
		put(system, 0xC3F800, 3);
		fill(system, 64, 0xFF);
		TS_ASSERT_EQUALS(kindOf(system), QuickTime::kMpegSystemStream2);
	}

	void test_zeros_and_a_tag_of_id3_before_the_stream_are_skipped() {
		using namespace QuickTimeMpegTest;
		Bytes out;
		fill(out, 64, 0);
		append(out, videoStream(false));
		fill(out, 10000, 0xAA);

		Common::MemoryReadStream stream(out.data(), out.size());
		const QuickTime::MpegDetection detection = QuickTime::detectMpegStream(&stream);
		TS_ASSERT_EQUALS(detection.kind, QuickTime::kMpegVideoStream);
		TS_ASSERT_EQUALS(detection.start, 64u);

		// a tag of 12 bytes: the header of 10 bytes and 2 of data
		Bytes tagged;
		tagged.push_back('I');
		tagged.push_back('D');
		tagged.push_back('3');
		put(tagged, 0x03000000, 4);
		put(tagged, 0x000002, 3);
		fill(tagged, 2, 0x55);
		for (int i = 0; i < 30; i++)
			append(tagged, audioFrame(8, 0, true, false, 417));

		Common::MemoryReadStream tagStream(tagged.data(), tagged.size());
		const QuickTime::MpegDetection tag = QuickTime::detectMpegStream(&tagStream);
		TS_ASSERT_EQUALS(tag.kind, QuickTime::kMpegAudioStream);
		TS_ASSERT_EQUALS(tag.start, 12u);
	}

	void test_random_bytes_are_no_stream() {
		Bytes noise;
		uint32 seed = 12345;
		for (int i = 0; i < 4000; i++) {
			seed = seed * 1103515245 + 12345;
			noise.push_back((byte)(seed >> 16));
		}

		TS_ASSERT_EQUALS(kindOf(noise), QuickTime::kMpegNoStream);
	}

	void test_the_pictures_of_a_video_stream_are_shown_in_the_order_of_their_temporal_references() {
		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(videoStream(false), info));
		TS_ASSERT(info.hasVideo);
		TS_ASSERT(!info.hasAudio);
		TS_ASSERT_EQUALS(info.pictures.size(), 5u);
		TS_ASSERT_EQUALS(info.sequence.width, 160);
		TS_ASSERT_EQUALS(info.pictureTicks, 3600u);

		// decoded: I, P, B, B and the I of the next group; the second group starts after the four
		// pictures of the first
		const int64 decoded[] = {0, 10800, 3600, 7200, 14400};
		for (uint i = 0; i < 5; i++)
			TS_ASSERT_EQUALS(info.pictures[i].time, decoded[i]);

		const uint32 shown[] = {0, 2, 3, 1, 4};
		for (uint i = 0; i < 5; i++)
			TS_ASSERT_EQUALS(info.displayOrder[i], shown[i]);
	}

	void test_a_video_stream_lasts_to_the_start_of_its_last_picture() {
		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(videoStream(false), info));
		TS_ASSERT_EQUALS(info.firstTime, 0);
		TS_ASSERT_EQUALS(info.lastTime, 14400);
		TS_ASSERT(!info.endsWithSequenceEnd);
	}

	void test_the_end_of_a_sequence_gives_the_last_picture_its_time() {
		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(videoStream(true), info));
		TS_ASSERT(info.endsWithSequenceEnd);
		TS_ASSERT_EQUALS(info.lastTime, 18000);
	}

	void test_the_frames_of_an_audio_stream_follow_each_other() {
		using namespace QuickTimeMpegTest;
		Bytes audio;
		for (int i = 0; i < 4; i++)
			append(audio, audioFrame(8, 0, true, false, 417));

		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(audio, info));
		TS_ASSERT(info.hasAudio);
		TS_ASSERT_EQUALS(info.frames.size(), 4u);
		for (uint i = 0; i < 4; i++) {
			TS_ASSERT_EQUALS(info.frames[i].streamOffset, i * 417u);
			TS_ASSERT_EQUALS(info.frames[i].time, (int64)i * 2351);
		}

		TS_ASSERT_EQUALS(info.firstTime, 0);
		TS_ASSERT_EQUALS(info.lastTime, 3 * 2351);
	}

	void test_the_time_stamps_of_a_system_stream_give_the_times_of_its_streams() {
		using namespace QuickTimeMpegTest;
		SystemBuilder system;
		system.pack();
		Bytes video = sequenceHeader(160, 120, 1, 3);
		append(video, groupHeader());
		append(video, picture(0, QuickTime::kMpegIntraPicture));
		system.packet(0xE0, video, 90000);
		system.packet(0xE0, picture(1, QuickTime::kMpegPredictedPicture));

		Bytes audio = audioFrame(8, 0, true, false, 417);
		append(audio, audioFrame(8, 0, true, false, 417));
		system.packet(0xC0, audio, 90000);
		system.end();

		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(system.bytes(), info));
		TS_ASSERT(info.isSystem);
		TS_ASSERT(info.hasVideo);
		TS_ASSERT(info.hasAudio);
		TS_ASSERT_EQUALS(info.pictures.size(), 2u);
		TS_ASSERT_EQUALS(info.pictures[0].time, 90000);
		TS_ASSERT_EQUALS(info.pictures[1].time, 93600);
		TS_ASSERT_EQUALS(info.frames.size(), 2u);
		TS_ASSERT_EQUALS(info.frames[0].time, 90000);
		TS_ASSERT_EQUALS(info.frames[1].time, 92351);

		// the stream starts with its earliest time and ends with its latest
		TS_ASSERT_EQUALS(info.firstTime, 90000);
		TS_ASSERT_EQUALS(info.lastTime, 93600);
	}

	void test_the_video_of_a_system_stream_is_the_packets_one_after_the_other() {
		using namespace QuickTimeMpegTest;
		SystemBuilder system;
		system.pack();
		const Bytes videoStreamBytes = videoStream(false);
		Bytes first;
		Bytes second;
		for (uint i = 0; i < videoStreamBytes.size(); i++)
			(i < 40 ? first : second).push_back(videoStreamBytes[i]);

		system.packet(0xE0, first);
		system.pack();
		system.packet(0xE0, second);

		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(system.bytes(), info));
		TS_ASSERT_EQUALS(info.videoSegments.size(), 2u);
		TS_ASSERT_EQUALS(info.videoSize, (uint64)videoStreamBytes.size());
		TS_ASSERT_EQUALS(info.pictures.size(), 5u);

		Common::MemoryReadStream file(system.bytes().data(), system.bytes().size());
		QuickTime::MpegSegmentStream view(&file, info.videoSegments);
		TS_ASSERT_EQUALS(view.size(), (int64)videoStreamBytes.size());

		Bytes read(videoStreamBytes.size());
		TS_ASSERT_EQUALS(view.read(read.data(), read.size()), (uint32)read.size());
		for (uint i = 0; i < read.size(); i++)
			TS_ASSERT_EQUALS(read[i], videoStreamBytes[i]);

		// the view can be set anywhere, also across the end of a segment
		TS_ASSERT(view.seek(38));
		byte four[4];
		TS_ASSERT_EQUALS(view.read(four, 4), 4u);
		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(four[i], videoStreamBytes[38 + i]);
	}

	void test_a_sequence_header_without_a_picture_is_no_video() {
		const Bytes header = QuickTimeMpegTest::sequenceHeader(160, 120, 1, 3);
		Bytes stream = header;
		QuickTimeMpegTest::append(stream, QuickTimeMpegTest::groupHeader());
		QuickTime::MpegStreamInfo info;
		TS_ASSERT(!scan(stream, info));
	}

	void test_a_sequence_header_without_a_size_takes_the_size_of_the_next() {
		using namespace QuickTimeMpegTest;
		Bytes out = sequenceHeader(0, 0, 1, 3);
		append(out, picture(0, QuickTime::kMpegIntraPicture, 100));
		append(out, sequenceHeader(176, 144, 1, 3));
		append(out, picture(1, QuickTime::kMpegPredictedPicture, 100));

		QuickTime::MpegStreamInfo info;
		TS_ASSERT(scan(out, info));
		TS_ASSERT_EQUALS(info.sequence.width, 176);
		TS_ASSERT_EQUALS(info.sequence.height, 144);
		TS_ASSERT_EQUALS(info.pictures.size(), 2u);
	}
};
