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

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_sound_support.h"

// The sound handler as a movie drives it: movies of sound that are built from samples in memory,
// played by a runtime on a manual clock, and the frames that the mix of the movie gives, at the
// rate of the sound hardware of each release (22050 Hz for 3.0, 44100 Hz for 4.1.2 and 5.02). The
// counting sound of the helper has the number of the frame as its value, so that a frame of the
// output tells where it came from.

class QuickTimeModernSoundHandlerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernSoundTest::Player Player;
	typedef QuickTimeModernSoundTest::SoundSpec SoundSpec;
	typedef QuickTimeTestAtoms::EditSpec EditSpec;
	typedef QuickTimeModern::SoundMediaHandler SoundMediaHandler;

	static const QuickTime::Version k30 = QuickTime::kVersion3_0;
	static const QuickTime::Version k412 = QuickTime::kVersion4_12;
	static const QuickTime::Version k502 = QuickTime::kVersion5_02;

	static int16 left(uint32 frame) {
		return (int16)((frame * 2) % 30000);
	}

	static int16 right(uint32 frame) {
		return (int16)((frame * 2 + 1) % 30000);
	}

	static SoundMediaHandler *handlerOf(Player &player) {
		return static_cast<SoundMediaHandler *>(player.movie->trackAt(0)->handler());
	}

	static uint silentFrames(const Common::Array<int16> &out, uint from, uint count) {
		uint silent = 0;
		for (uint i = from; i < from + count && 2 * i + 1 < out.size(); i++) {
			if (out[2 * i] == 0 && out[2 * i + 1] == 0)
				silent++;
		}

		return silent;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_stereo_track_at_the_rate_of_the_device_plays_unchanged_across_its_chunks() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		TS_ASSERT_EQUALS(player.deviceRate(), 22050);

		player.start();
		const Common::Array<int16> out = player.run(500);
		TS_ASSERT_EQUALS(out.size(), 22050u / 50 * 25 * 2);

		// 12000 frames cross the chunks of 5512 frames
		for (uint i = 0; i < 12000 && 2 * i + 1 < out.size(); i++) {
			if (out[2 * i] != left(i) || out[2 * i + 1] != right(i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_the_device_of_4_1_2_and_5_02_is_at_44100_hz_and_a_sound_of_that_rate_plays_unchanged() {
		const QuickTime::Version versions[2] = {k412, k502};
		for (int v = 0; v < 2; v++) {
			SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 44100, 11025);
			Player player(versions[v]);
			TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
			TS_ASSERT_EQUALS(player.deviceRate(), 44100);

			player.start();
			const Common::Array<int16> out = player.run(300);
			for (uint i = 0; i < 12000 && 2 * i + 1 < out.size(); i++) {
				if (out[2 * i] != left(i) || out[2 * i + 1] != right(i)) {
					TS_FAIL(Common::String::format("release %d, frame %u differs", v, i).c_str());
					break;
				}
			}
		}
	}

	void test_a_first_task_a_tick_late_cuts_the_samples_of_the_time_that_went_by() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();

		// 2 milliseconds are a tick of 1/600 s: the first chunk is 150 ticks and 5512 frames, so
		// 149 ticks are 5476 frames
		const Common::Array<int16> out = player.run(300, 2);
		for (uint i = 0; i < 6000; i++) {
			if (out[2 * i] != left(36 + i) || out[2 * i + 1] != right(36 + i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_a_sound_of_half_the_rate_of_the_device_is_converted_by_steps_of_a_half() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(11025, 1, 11025, 1103);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		const Common::Array<int16> out = player.run(300);

		// the value of the source frame n is 2n: the first two frames are flat, then the line goes
		// up by one a frame
		TS_ASSERT_EQUALS(out[0], 0);
		TS_ASSERT_EQUALS(out[2], 0);
		for (uint n = 2; n < 6000; n++) {
			if (out[2 * n] != (int16)(n - 2) || out[2 * n + 1] != out[2 * n]) {
				TS_FAIL(Common::String::format("frame %u differs", n).c_str());
				break;
			}
		}
	}

	void test_the_volume_of_the_track_scales_the_samples() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.movie->trackAt(0)->setVolume(128);
		player.start();
		const Common::Array<int16> out = player.run(100);
		for (uint i = 1; i < 2000; i++) {
			if (out[2 * i] != (int16)((left(i) * 128) >> 8) || out[2 * i + 1] != (int16)((right(i) * 128) >> 8)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_the_volume_of_the_movie_scales_the_samples_too() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 44100, 11025);
		Player player(k412);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.movie->setVolume(128);
		TS_ASSERT_EQUALS(player.movie->trackAt(0)->effectiveVolume(), 128);
		player.start();
		const Common::Array<int16> out = player.run(100);
		for (uint i = 0; i < 4000; i++) {
			if (out[2 * i] != (int16)((left(i) * 128) >> 8) || out[2 * i + 1] != (int16)((right(i) * 128) >> 8)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}

		// the volume that is 255 of both is the unity
		player.movie->setVolume(255);
		TS_ASSERT_EQUALS(player.movie->trackAt(0)->effectiveVolume(), 255);
	}

	void test_a_track_without_volume_makes_no_sound_and_queues_nothing() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		spec.trackVolume = 0;
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		const Common::Array<int16> out = player.run(300);
		TS_ASSERT_EQUALS(silentFrames(out, 0, out.size() / 2), out.size() / 2);
		TS_ASSERT_EQUALS(handlerOf(player)->output().queuedFrames(), 0u);
		TS_ASSERT(!handlerOf(player)->isScheduling());
	}

	void test_the_balance_of_the_track_takes_one_side_down() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.movie->trackAt(0)->setBalance(128);
		player.start();
		const Common::Array<int16> out = player.run(100);
		for (uint i = 1; i < 1000; i++) {
			if (out[2 * i] != 0 || out[2 * i + 1] != (int16)((right(i) * 256) >> 8)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_a_balance_out_of_range_is_refused() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.movie->trackAt(0)->setBalance(128);
		player.movie->trackAt(0)->setBalance(129);
		player.movie->trackAt(0)->setBalance(-129);
		player.start();
		const Common::Array<int16> out = player.run(100);
		for (uint i = 1; i < 1000; i++) {
			if (out[2 * i] != 0 || out[2 * i + 1] != right(i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_a_rate_of_zero_stops_the_sound_and_drops_what_was_queued() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		player.run(100);
		TS_ASSERT(handlerOf(player)->output().queuedFrames() > 0);

		player.movie->setRate(0);
		TS_ASSERT_EQUALS(handlerOf(player)->output().queuedFrames(), 0u);
		const Common::Array<int16> out = player.run(100);
		TS_ASSERT_EQUALS(silentFrames(out, 0, out.size() / 2), out.size() / 2);
	}

	void test_a_seek_makes_the_sound_start_again_at_the_new_time() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		player.run(60);

		// 600 ticks are a second: the frame 22050
		player.movie->setCurrentTime(600);
		const Common::Array<int16> out = player.run(100);
		for (uint i = 0; i < 1500; i++) {
			if (out[2 * i] != left(22050 + i) || out[2 * i + 1] != right(22050 + i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_an_empty_edit_at_the_start_is_silence_and_the_media_follows() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050);
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(300, -1, 0x10000));
		edits.push_back(EditSpec(600, 0, 0x10000));
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
		player.start();
		const Common::Array<int16> out = player.run(700);

		// 300 ticks are half a second: 11025 frames
		TS_ASSERT_EQUALS(silentFrames(out, 0, 11025), 11025u);
		for (uint i = 1; i < 4000; i++) {
			if (out[2 * (11025 + i)] != left(i) || out[2 * (11025 + i) + 1] != right(i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_an_edit_at_twice_the_rate_plays_every_other_frame() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050);
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(300, 0, 0x20000));
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
		player.start();
		const Common::Array<int16> out = player.run(300);
		for (uint i = 0; i < 5000; i++) {
			if (out[2 * i] != left(2 * i) || out[2 * i + 1] != right(2 * i)) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_edits_of_other_rates_play_one_after_the_other_to_the_end_at_every_release() {
		// a half second at the rate 1.0, a second of media at 2.0 (two seconds of it) and a quarter
		// of a second at 0.5: the movie lasts 2 s
		const QuickTime::Version versions[3] = {k30, k412, k502};
		for (int v = 0; v < 3; v++) {
			const uint32 rate = v == 0 ? 22050 : 44100;
			SoundSpec spec = QuickTimeModernSoundTest::countingSound(rate * 3, 2, rate, rate / 4);
			Common::Array<EditSpec> edits;
			edits.push_back(EditSpec(300, 0, 0x10000));
			edits.push_back(EditSpec(600, (int32)(rate / 2), 0x20000));
			edits.push_back(EditSpec(300, (int32)(rate * 2), 0x8000));
			Player player(versions[v]);
			TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
			player.start();
			const Common::Array<int16> out = player.run(2400, 2);

			// the first half second is the media itself, and the sound goes on to the end of the
			// last edit: no stretch of the sound is lost when the rate changes
			uint last = 0;
			for (uint i = 0; i < out.size() / 2; i++) {
				if (out[2 * i] != 0 || out[2 * i + 1] != 0)
					last = i;
			}

			TS_ASSERT(last > rate * 2 - rate / 20);
			TS_ASSERT(last < rate * 2 + rate / 20);

			// the late first task cuts a few frames of the start: the first frame of the output is
			// one of the media
			const uint skipped = (uint)(out[0] / 2);
			TS_ASSERT(skipped < 100);
			for (uint i = 0; i < rate / 2 - 100; i++) {
				if (out[2 * i] != left(i + skipped) || out[2 * i + 1] != right(i + skipped)) {
					TS_FAIL(Common::String::format("release %d, frame %u differs", v, i).c_str());
					break;
				}
			}
		}
	}

	void test_a_track_played_backward_gives_the_frames_from_a_tick_before_the_end_going_down() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 1, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.movie->setCurrentTime(600);
		player.start(-0x10000);
		const Common::Array<int16> out = player.run(400);

		// the original starts a tick before the end: 37 frames, and the first frame that is played
		// is the one before them
		for (uint i = 0; i < 6000; i++) {
			const int16 expected = left(22050 - 1 - 37 - i);
			if (out[2 * i] != expected || out[2 * i + 1] != expected) {
				TS_FAIL(Common::String::format("frame %u differs: %d, %d", i, out[2 * i], expected).c_str());
				break;
			}
		}
	}

	// A reverse play that starts in an empty edit, 200 ticks before the edit that plays
	static void playBackwardFromAnEmptyEdit(Player &player) {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 1, 22050);
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(300, 0, 0x10000));
		edits.push_back(EditSpec(300, -1, 0x10000));
		edits.push_back(EditSpec(300, 11025, 0x10000));
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));
		player.movie->setCurrentTime(500);
		player.start(-0x10000);
		player.run(100);
	}

	void test_3_0_prepares_nothing_while_a_reverse_play_is_in_the_empty_edit_before_the_edit_that_plays() {
		Player player(k30);
		playBackwardFromAnEmptyEdit(player);
		TS_ASSERT_EQUALS(handlerOf(player)->output().queuedFrames(), 0u);

		// the edit that plays is 200 ticks away, a third of a second
		const Common::Array<int16> out = player.run(500);
		TS_ASSERT(silentFrames(out, 0, 11025) < 11025u);
	}

	void test_4_1_2_prepares_the_edit_that_plays_while_a_reverse_play_is_still_in_the_empty_edit_before_it() {
		Player player(k412);
		playBackwardFromAnEmptyEdit(player);
		TS_ASSERT(handlerOf(player)->output().queuedFrames() > 0);
	}

	void test_an_edit_that_changes_drops_what_was_queued_and_the_sound_goes_on_from_the_time_of_the_movie() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		player.run(100);
		TS_ASSERT(handlerOf(player)->output().queuedFrames() > 0);

		handlerOf(player)->trackEdited();
		TS_ASSERT_EQUALS(handlerOf(player)->output().queuedFrames(), 0u);
		const Common::Array<int16> out = player.run(100);
		TS_ASSERT(silentFrames(out, 0, out.size() / 2) < out.size() / 4);
	}

	void test_4_1_2_drops_what_the_first_preparation_made_and_prepares_again_at_the_first_task() {
		const QuickTime::Version versions[2] = {k412, k502};
		for (int v = 0; v < 2; v++) {
			// a sound at the rate of the device: a tick late is 73.5 frames. The sound that was
			// prepared before is cut at 73; the sound that is prepared again at the first task
			// starts at the frame that the time is, 74.
			SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 44100, 11025);
			Player once(versions[v]);
			TS_ASSERT(once.open(QuickTimeModernSoundTest::soundMovie(spec)));
			once.start(0x10000, 1);
			const Common::Array<int16> first = once.run(100, 2);
			TS_ASSERT_EQUALS(first[0], left(74));

			Player twice(versions[v]);
			TS_ASSERT(twice.open(QuickTimeModernSoundTest::soundMovie(spec)));
			twice.start(0x10000, 2);
			const Common::Array<int16> second = twice.run(100, 2);
			TS_ASSERT_EQUALS(second[0], left(73));
		}
	}

	void test_a_late_start_is_cut_by_what_is_left_of_the_chunk_and_not_by_the_time_that_went_by() {
		// A chunk of 2048 frames at 22050 Hz is 55.7 ticks long, which the movie counts as 56. A
		// sound that starts a tick late keeps the 55 ticks that are left: 2021.25 frames, taken as
		// 2022 (the new scale is the larger one), so 26 frames are cut and not the 36 of the tick
		// itself.
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050, 2048);
		Player player(k412);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start(0x10000, 2);
		const Common::Array<int16> out = player.run(60, 2);
		TS_ASSERT_EQUALS(out[0], left(26));
		TS_ASSERT_EQUALS(out[1], right(26));
	}

	void test_3_0_keeps_what_the_first_preparation_made() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(44100, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start(0x10000, 1);
		const Common::Array<int16> out = player.run(100, 2);
		TS_ASSERT_EQUALS(out[0], left(36));
	}

	void test_a_sound_of_bytes_is_played_as_16_bit_numbers_of_the_byte_twice() {
		SoundSpec spec;
		spec.format = "raw ";
		spec.channels = 1;
		spec.bits = 8;
		spec.rate = 22050;
		spec.frames = 22050;
		spec.framesPerChunk = 5512;
		spec.chunkBytes = 5512;
		for (uint32 i = 0; i < spec.frames; i++)
			spec.data.push_back((byte)(i * 7));

		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		const Common::Array<int16> out = player.run(100);
		for (uint i = 0; i < 1500; i++) {
			const uint8 flipped = (uint8)((i * 7) ^ 0x80);
			const int16 expected = (int16)(uint16)((flipped << 8) | flipped);
			if (out[2 * i] != expected || out[2 * i + 1] != expected) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_a_track_of_ima4_plays_the_packets_in_order_and_the_first_one_from_its_start() {
		SoundSpec spec;
		spec.format = "ima4";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 22050;
		spec.version = 1;
		spec.frames = 64 * 40;
		spec.framesPerChunk = 64 * 20;
		spec.chunkBytes = 34 * 20;
		spec.data = QuickTimeModernSoundTest::lcgBytes(34 * 40, 777);

		QuickTimeModern::SoundLayout layout;
		QuickTime::SampleDescription description;
		description.format = MKTAG('i', 'm', 'a', '4');
		description.sound.channels = 1;
		description.sound.sampleSize = 16;
		description.sound.sampleRate = 22050u << 16;
		TS_ASSERT(layout.setFromDescription(description));
		QuickTimeModern::SoundDecoder decoder(layout, 704);
		Common::Array<int16> decoded;
		decoder.decode(spec.data.data(), 64 * 40, decoded);

		// the track is as long as its media (69 ticks are 2535 frames of the 2560): the edit plays
		// it at the rate 1.0
		Common::Array<EditSpec> edits;
		edits.push_back(EditSpec(69, 0, 0x10000));
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec, edits)));

		player.start();
		const Common::Array<int16> out = player.run(60, 2);
		for (uint i = 0; i < 64; i++) {
			if (out[2 * i] != decoded[i]) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_ima4_of_two_channels_played_backward_keeps_its_packets_whole_and_takes_the_chunks_from_the_last() {
		// every packet is a level (the predictor of its header, with codes that do not move it),
		// far from the one of its neighbours
		const uint32 packets = 40;
		int16 levels[40];
		SoundSpec spec;
		spec.format = "ima4";
		spec.channels = 2;
		spec.bits = 16;
		spec.rate = 44100;
		spec.version = 1;
		spec.frames = 64 * packets;
		spec.framesPerChunk = 64;
		spec.chunkBytes = 68;
		spec.data.resize(68 * packets);
		for (uint32 p = 0; p < packets; p++) {
			const uint32 level = (((p * 7) % 16) + 1) * 1920;
			levels[p] = (int16)(level & 0xFF80);
			for (uint32 c = 0; c < 2; c++) {
				spec.data[68 * p + 34 * c] = (byte)((level >> 8) & 0xFF);
				spec.data[68 * p + 34 * c + 1] = (byte)(level & 0x80);
			}
		}

		const QuickTime::Version versions[2] = {k412, k502};
		for (int v = 0; v < 2; v++) {
			Player player(versions[v]);
			TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
			player.movie->setCurrentTime(player.movie->duration());
			player.start(-0x10000);
			const Common::Array<int16> out = player.run(40);

			// a level is held for most of the 64 frames of its packet (the frame after a header is
			// in between); the levels that are heard go from a packet near the end to the first,
			// whatever they are made of
			Common::Array<int16> heard;
			int16 level = 0;
			uint held = 0;
			for (uint i = 0; 2 * i + 1 < out.size(); i++) {
				const int16 value = out[2 * i];
				if (value == level) {
					held++;
					continue;
				}

				if (held >= 8 && level != 0)
					heard.push_back(level);

				level = value;
				held = 1;
			}

			TS_ASSERT(heard.size() >= 8);
			uint start = packets;
			for (uint p = 0; p < packets; p++) {
				if (!heard.empty() && levels[p] == heard[0])
					start = p;
			}

			TS_ASSERT(start < packets);
			for (uint i = 1; i < heard.size() && i <= start; i++)
				TS_ASSERT_EQUALS(heard[i], levels[start - i]);
		}
	}

	void test_the_adpcm_blocks_of_windows_are_played_from_4_1_2_on() {
		// forty blocks of 1024 bytes, 2041 frames each: headers that the decoder takes, codes at
		// random
		const uint32 blocks = 40;
		SoundSpec spec;
		spec.format = "twos";
		spec.channels = 1;
		spec.bits = 16;
		spec.rate = 44100;
		spec.version = 1;
		spec.frames = blocks * 2041;
		spec.framesPerChunk = 2041 * 4;
		spec.chunkBytes = 1024 * 4;
		spec.data = QuickTimeModernSoundTest::lcgBytes(blocks * 1024, 31);
		for (uint32 b = 0; b < blocks; b++) {
			spec.data[b * 1024 + 2] = (byte)(spec.data[b * 1024 + 2] % 60);
			spec.data[b * 1024 + 3] = 0;
		}

		spec.description = QuickTimeModernSoundTest::packetDescription(QuickTimeModern::kSoundFormatImaWav, 1, 44100, 2041, 1024);

		// 40 blocks are 81640 frames: 1.85 s
		const QuickTime::Version versions[3] = {k30, k412, k502};
		for (int v = 0; v < 3; v++) {
			Player player(versions[v]);
			TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
			player.start();
			const Common::Array<int16> out = player.run(1000, 2);
			uint loud = 0;
			for (uint i = 0; i < out.size(); i++) {
				if (out[i] != 0)
					loud++;
			}

			// 3.0 has no decompressor for the format of Windows and plays nothing
			if (v == 0) {
				TS_ASSERT_EQUALS(loud, 0u);
			} else {
				TS_ASSERT(loud > out.size() / 2);
			}
		}
	}

	void test_the_handler_offers_the_sound_clock_and_has_the_audio_characteristic() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		TS_ASSERT(handlerOf(player)->offeredClock() != 0);
		TS_ASSERT(handlerOf(player)->hasCharacteristic(QuickTimeModern::kAudioCharacteristic));
		TS_ASSERT(!handlerOf(player)->hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
		TS_ASSERT(handlerOf(player)->soundClock() == &player.rig.runtime().soundClock());
	}

	void test_the_sound_clock_follows_the_frames_that_the_movie_gives() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(88200, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		player.start();
		player.run(1000);

		// the frames were pulled at the pace of the host clock: the sound clock says what the host
		// says, to a few milliseconds
		QuickTime::ClockTime time;
		player.rig.runtime().soundClock().getTime(nullptr, time);
		TS_ASSERT(time.value > 940000 && time.value < 1060000);
		TS_ASSERT(player.movie->getCurrentTime() > 570 && player.movie->getCurrentTime() < 630);
	}

	void test_a_track_that_is_switched_off_leaves_the_mix_and_no_frames_are_asked_for() {
		SoundSpec spec = QuickTimeModernSoundTest::countingSound(22050, 2, 22050);
		Player player(k30);
		TS_ASSERT(player.open(QuickTimeModernSoundTest::soundMovie(spec)));
		TS_ASSERT(player.movie->audioStream() != nullptr);
		player.movie->trackAt(0)->setEnabled(false);
		TS_ASSERT(player.movie->audioStream() == nullptr);
	}
};
