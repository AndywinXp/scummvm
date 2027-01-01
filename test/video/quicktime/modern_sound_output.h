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

#include "test/video/quicktime/modern_clock_support.h"
#include "test/video/quicktime/modern_sound_support.h"

// The stream that a sound track gives the mixer: pieces on a timeline of the frames that were
// pulled, the volume and the balance of the channel, the mix of the tracks of a movie and the
// report of the frames to the sound clock. The numbers of the volumes are those that the original
// sound channel makes of them (the channel volume packs both sides in one word, a negative one
// fills the upper half with ones).

class QuickTimeModernSoundOutputTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::SoundOutput SoundOutput;
	typedef QuickTimeModern::SoundPiece SoundPiece;
	typedef QuickTimeModern::MovieAudio MovieAudio;

	static SoundPiece piece(const int16 *samples, uint frames, uint channels, uint rate, bool contiguous = false, int64 startMicros = 0, uint8 bits = 16) {
		SoundPiece p;
		for (uint i = 0; i < frames * channels; i++)
			p.pcm.push_back(samples[i]);

		p.channels = (uint16)channels;
		p.rate = rate;
		p.rate16 = rate << 16;
		p.contiguous = contiguous;
		p.startMicros = startMicros;
		p.sampleBits = bits;
		return p;
	}

	static SoundPiece constant(int16 value, uint frames, uint channels, uint rate) {
		Common::Array<int16> samples;
		samples.resize(frames * channels);
		for (uint i = 0; i < samples.size(); i++)
			samples[i] = value;

		return piece(samples.data(), frames, channels, rate);
	}

	static SoundPiece follow(SoundPiece p) {
		p.contiguous = true;
		return p;
	}

	static Common::Array<int16> pullFrames(SoundOutput &output, uint frames) {
		Common::Array<int16> out;
		out.resize(frames * 2);
		const int got = output.readBuffer(out.data(), (int)(frames * 2));
		out.resize((uint)got);
		return out;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_an_empty_output_gives_silence_and_counts_the_frames() {
		SoundOutput output(nullptr);
		const Common::Array<int16> out = pullFrames(output, 100);
		TS_ASSERT_EQUALS(out.size(), 200u);
		for (uint i = 0; i < out.size(); i++)
			TS_ASSERT_EQUALS(out[i], 0);

		TS_ASSERT_EQUALS(output.framesOut(), 100u);
		TS_ASSERT_EQUALS(output.queuedFrames(), 0u);
		TS_ASSERT(output.endOfData());
		TS_ASSERT(!output.endOfStream());
		TS_ASSERT(output.isStereo());
		TS_ASSERT_EQUALS(output.getRate(), 22050);
	}

	void test_a_mono_piece_at_the_rate_of_the_output_plays_on_both_sides() {
		SoundOutput output(nullptr);
		const int16 samples[4] = {10, -20, 30, 32767};
		output.queue(piece(samples, 4, 1, 22050));
		TS_ASSERT_EQUALS(output.queuedFrames(), 4u);
		TS_ASSERT(!output.endOfData());

		const Common::Array<int16> out = pullFrames(output, 6);
		const int16 expected[12] = {10, 10, -20, -20, 30, 30, 32767, 32767, 0, 0, 0, 0};
		for (uint i = 0; i < 12; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);

		TS_ASSERT(output.endOfData());
	}

	void test_a_stereo_piece_keeps_its_sides() {
		SoundOutput output(nullptr);
		const int16 samples[6] = {1, -1, 2, -2, 3, -3};
		output.queue(piece(samples, 3, 2, 22050));
		const Common::Array<int16> out = pullFrames(output, 3);
		for (uint i = 0; i < 6; i++)
			TS_ASSERT_EQUALS(out[i], samples[i]);
	}

	void test_the_rate_of_the_output_is_the_one_that_is_set() {
		SoundOutput output(nullptr);
		output.setOutputRate(44100);
		TS_ASSERT_EQUALS(output.getRate(), 44100);

		// a piece at half the rate of the output: the frames between are halfway, and the start is
		// flat for as long as the position stays in the first frame
		const int16 samples[3] = {100, 300, 500};
		output.queue(piece(samples, 3, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 7);
		const int16 expected[7] = {100, 100, 100, 200, 300, 400, 0};
		for (uint i = 0; i < 7; i++)
			TS_ASSERT_EQUALS(out[2 * i], expected[i]);
	}

	void test_a_piece_that_starts_later_is_preceded_by_silence() {
		SoundOutput output(nullptr);
		const int16 samples[3] = {5, 6, 7};

		// 20 milliseconds are 441 frames at 22050
		output.queue(piece(samples, 3, 1, 22050, false, 20000));
		const Common::Array<int16> out = pullFrames(output, 450);
		for (uint i = 0; i < 441; i++)
			TS_ASSERT_EQUALS(out[2 * i], 0);

		TS_ASSERT_EQUALS(out[2 * 441], 5);
		TS_ASSERT_EQUALS(out[2 * 442], 6);
		TS_ASSERT_EQUALS(out[2 * 443], 7);
		TS_ASSERT_EQUALS(out[2 * 444], 0);
	}

	void test_the_first_piece_starts_when_it_is_queued_whatever_was_pulled_before() {
		SoundOutput output(nullptr);
		pullFrames(output, 1000);

		const int16 samples[2] = {9, 8};
		output.queue(piece(samples, 2, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 3);
		TS_ASSERT_EQUALS(out[0], 9);
		TS_ASSERT_EQUALS(out[2], 8);
		TS_ASSERT_EQUALS(out[4], 0);
	}

	void test_a_piece_that_follows_on_plays_without_a_gap() {
		SoundOutput output(nullptr);
		const int16 first[3] = {1, 2, 3};
		const int16 second[3] = {4, 5, 6};
		output.queue(piece(first, 3, 1, 22050));
		output.queue(piece(second, 3, 1, 22050, true));
		const Common::Array<int16> out = pullFrames(output, 7);
		for (uint i = 0; i < 6; i++)
			TS_ASSERT_EQUALS(out[2 * i], (int16)(i + 1));

		TS_ASSERT_EQUALS(out[12], 0);
	}

	void test_the_conversion_goes_on_across_the_end_of_a_piece() {
		const int16 all[6] = {100, 500, -300, 900, 20, -20};

		SoundOutput whole(nullptr);
		whole.setOutputRate(44100);
		whole.queue(piece(all, 6, 1, 22050));
		const Common::Array<int16> expected = pullFrames(whole, 14);

		SoundOutput split(nullptr);
		split.setOutputRate(44100);
		split.queue(piece(all, 3, 1, 22050));
		Common::Array<int16> out = pullFrames(split, 4);
		split.queue(piece(all + 3, 3, 1, 22050, true));
		const Common::Array<int16> rest = pullFrames(split, 10);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		TS_ASSERT_EQUALS(out.size(), expected.size());
		for (uint i = 0; i < out.size(); i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_a_piece_whose_time_has_passed_loses_the_frames_of_the_time_that_went_by() {
		SoundOutput output(nullptr);
		Common::Array<int16> ramp;
		for (int i = 0; i < 2000; i++)
			ramp.push_back((int16)(i + 1));

		// the first piece starts the timeline, the second is due at 10 ms (221 frames) and is
		// queued when 1000 frames were pulled
		const int16 one[1] = {7};
		output.queue(piece(one, 1, 1, 22050));
		pullFrames(output, 1000);
		output.queue(piece(ramp.data(), 2000, 1, 22050, false, 10000));
		const Common::Array<int16> out = pullFrames(output, 4);

		// 1000 - 221 frames were gone when it was heard first
		TS_ASSERT_EQUALS(out[0], (int16)(1000 - 221 + 1));
		TS_ASSERT_EQUALS(out[2], (int16)(1000 - 221 + 2));
	}

	void test_a_flush_drops_what_waits_and_starts_the_timeline_again() {
		SoundOutput output(nullptr);
		const int16 samples[3] = {1, 2, 3};
		output.queue(piece(samples, 3, 1, 22050, false, 40000));
		pullFrames(output, 100);
		TS_ASSERT_EQUALS(output.framesOut(), 100u);

		output.flush();
		TS_ASSERT_EQUALS(output.framesOut(), 0u);
		TS_ASSERT_EQUALS(output.queuedFrames(), 0u);

		output.queue(piece(samples, 3, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 3);
		TS_ASSERT_EQUALS(out[0], 1);
		TS_ASSERT_EQUALS(out[4], 3);
	}

	void test_the_volume_is_applied_as_a_shift_of_eight_bits() {
		SoundOutput output(nullptr);
		output.setVolume(0x80, 0);
		TS_ASSERT_EQUALS(output.leftVolume(), 0x80);
		TS_ASSERT_EQUALS(output.rightVolume(), 0x80);
		output.queue(constant(10001, 4, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 2);
		TS_ASSERT_EQUALS(out[0], (int16)((10001 * 128) >> 8));
		TS_ASSERT_EQUALS(out[1], (int16)((10001 * 128) >> 8));
	}

	void test_a_volume_of_255_is_the_unity() {
		SoundOutput output(nullptr);
		output.setVolume(255, 0);
		TS_ASSERT_EQUALS(output.leftVolume(), 256);
		TS_ASSERT_EQUALS(output.rightVolume(), 256);
		output.queue(constant(-12345, 2, 2, 22050));
		const Common::Array<int16> out = pullFrames(output, 2);
		TS_ASSERT_EQUALS(out[0], -12345);
		TS_ASSERT_EQUALS(out[3], -12345);
	}

	void test_a_volume_of_257_is_a_little_louder() {
		SoundOutput output(nullptr);
		output.setVolume(257, 0);
		output.queue(constant(10000, 2, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 1);
		TS_ASSERT_EQUALS(out[0], (int16)((10000 * 257) >> 8));
	}

	void test_the_balance_takes_one_side_down_and_the_channel_swaps_the_words() {
		// a balance to the right of 128 leaves the right side as it is and silences the left one
		SoundOutput output(nullptr);
		output.setVolume(257, 128);
		TS_ASSERT_EQUALS(output.leftVolume(), 0);
		TS_ASSERT_EQUALS(output.rightVolume(), 257);

		// a balance to the left of 128: the other way round
		output.setVolume(257, -128);
		TS_ASSERT_EQUALS(output.leftVolume(), 257);
		TS_ASSERT_EQUALS(output.rightVolume(), 0);
	}

	void test_a_balance_of_a_whole_unit_makes_the_volume_of_a_side_negative_and_the_channel_wraps_it() {
		// measured on the channel of the original: volume 255 with a balance of +256 gives 3 for
		// the left side and 257 for the right one
		SoundOutput output(nullptr);
		output.setVolume(255, 256);
		TS_ASSERT_EQUALS(output.leftVolume(), 3);
		TS_ASSERT_EQUALS(output.rightVolume(), 257);
		output.queue(constant(10000, 2, 1, 22050));
		const Common::Array<int16> out = pullFrames(output, 1);
		TS_ASSERT_EQUALS(out[0], (int16)((10000 * 3) >> 8));
		TS_ASSERT_EQUALS(out[1], (int16)((10000 * 257) >> 8));

		// and -256: the left side is full, the right side 3
		output.setVolume(255, -256);
		TS_ASSERT_EQUALS(output.leftVolume(), 256);
		TS_ASSERT_EQUALS(output.rightVolume(), 3);

		// at 257: 1 for one side, 257 for the other
		output.setVolume(257, 256);
		TS_ASSERT_EQUALS(output.leftVolume(), 1);
		TS_ASSERT_EQUALS(output.rightVolume(), 257);
	}

	void test_the_samples_of_eight_bits_widen_to_sixteen_by_repeating_the_byte() {
		SoundOutput output(nullptr);
		const int16 bytes[3] = {0x00, 0x80, 0xFF};
		output.queue(piece(bytes, 3, 1, 22050, false, 0, 8));
		const Common::Array<int16> out = pullFrames(output, 3);
		TS_ASSERT_EQUALS(out[0], (int16)0x8080);
		TS_ASSERT_EQUALS(out[1], (int16)0x8080);
		TS_ASSERT_EQUALS(out[2], 0);
		TS_ASSERT_EQUALS(out[4], 0x7F7F);
	}

	void test_the_tracks_of_a_movie_are_summed_and_the_sum_is_clamped_once() {
		SoundOutput first(nullptr);
		SoundOutput second(nullptr);
		MovieAudio audio;
		audio.addSource(&first);
		audio.addSource(&second);
		TS_ASSERT_EQUALS(audio.sourceCount(), 2u);
		TS_ASSERT_EQUALS(audio.getRate(), 22050);

		first.queue(constant(20000, 3, 1, 22050));
		second.queue(constant(20000, 3, 1, 22050));
		Common::Array<int16> out;
		out.resize(8);
		TS_ASSERT_EQUALS(audio.readBuffer(out.data(), 8), 8);
		TS_ASSERT_EQUALS(out[0], 32767);
		TS_ASSERT_EQUALS(out[5], 32767);
		TS_ASSERT_EQUALS(out[6], 0);

		first.queue(follow(constant(-20000, 2, 1, 22050)));
		second.queue(follow(constant(-20000, 2, 1, 22050)));
		TS_ASSERT_EQUALS(audio.readBuffer(out.data(), 4), 4);
		TS_ASSERT_EQUALS(out[0], -32768);

		// a source that leaves the mix is not pulled
		audio.removeSource(&second);
		TS_ASSERT_EQUALS(audio.sourceCount(), 1u);
		first.queue(follow(constant(1000, 1, 1, 22050)));
		second.queue(follow(constant(1000, 1, 1, 22050)));
		audio.readBuffer(out.data(), 2);
		TS_ASSERT_EQUALS(out[0], 1000);
		TS_ASSERT_EQUALS(second.queuedFrames(), 1u);
	}

	void test_the_frames_of_the_output_are_reported_to_the_sound_clock_after_every_pull() {
		QuickTimeModernClockTest::Clocks pulled;
		QuickTimeModernClockTest::Clocks reported;
		pulled.start();
		reported.start();

		SoundOutput output(&pulled.soundClock());
		output.setOutputRate(44100);
		TS_ASSERT_EQUALS(output.soundClock(), &pulled.soundClock());

		const QuickTime::Fixed rate = (QuickTime::Fixed)(44100u << 16);
		for (int i = 0; i < 40; i++) {
			pullFrames(output, 441);
			pulled.host().advance(9000 + (i % 3) * 1000);
			reported.soundClock().recordOutputProgress(441, rate);
			reported.host().advance(9000 + (i % 3) * 1000);
		}

		TS_ASSERT_EQUALS(pulled.read(), reported.read());
		TS_ASSERT(pulled.read() > 0);
	}

	void test_an_output_without_a_clock_pulls_without_reporting() {
		SoundOutput output(nullptr);
		TS_ASSERT(output.soundClock() == nullptr);
		TS_ASSERT_EQUALS(pullFrames(output, 10).size(), 20u);
	}

	void test_the_mix_of_a_movie_reports_once_for_all_its_tracks() {
		QuickTimeModernClockTest::Clocks pulled;
		QuickTimeModernClockTest::Clocks reported;
		pulled.start();
		reported.start();

		SoundOutput first(&pulled.soundClock());
		SoundOutput second(&pulled.soundClock());
		first.setOutputRate(44100);
		second.setOutputRate(44100);
		MovieAudio audio;
		audio.addSource(&first);
		audio.addSource(&second);

		Common::Array<int16> out;
		out.resize(882);
		const QuickTime::Fixed rate = (QuickTime::Fixed)(44100u << 16);
		for (int i = 0; i < 30; i++) {
			audio.readBuffer(out.data(), 882);
			pulled.host().advance(10000);
			reported.soundClock().recordOutputProgress(441, rate);
			reported.host().advance(10000);
		}

		TS_ASSERT_EQUALS(pulled.read(), reported.read());
	}

	void test_a_change_of_rate_changes_the_pitch_of_what_plays_and_works_out_what_waits_for_the_new_rate() {
		SoundOutput output(nullptr);

		// three pieces made for the rate of 1: two that follow each other, and one that waits half
		// a second
		SoundPiece first = constant(1000, 2205, 1, 22050);
		SoundPiece second = follow(constant(2000, 2205, 1, 22050));
		SoundPiece third = constant(3000, 441, 1, 22050);
		third.startMicros = 500000;
		first.sourceRate16 = second.sourceRate16 = third.sourceRate16 = 22050u << 16;
		output.queue(first);
		output.queue(second);
		output.queue(third);
		pullFrames(output, 441);

		// twice the rate, with 441 frames played: the rest of the first piece is played at the step
		// of two, the second one is made for it when it comes, and the third one comes at half the
		// time that it was waiting for
		output.retune(0x10000, 0x20000);
		const Common::Array<int16> out = pullFrames(output, 6500);
		uint firstEnd = 0;
		uint secondEnd = 0;
		uint thirdStart = 0;
		uint thirdFrames = 0;
		for (uint i = 0; i < 6500; i++) {
			const int16 value = out[2 * i];
			if (value == 1000)
				firstEnd = i + 1;
			else if (value == 2000)
				secondEnd = i + 1;
			else if (value == 3000) {
				if (!thirdStart)
					thirdStart = i;

				thirdFrames++;
			}
		}

		TS_ASSERT(firstEnd >= 881 && firstEnd <= 885);
		TS_ASSERT(secondEnd >= 1100 + firstEnd && secondEnd <= 1106 + firstEnd);
		TS_ASSERT(thirdStart >= 5289 && thirdStart <= 5295);
		TS_ASSERT(thirdFrames >= 219 && thirdFrames <= 223);
	}

	void test_a_piece_that_follows_is_taken_when_the_one_before_it_has_given_all_it_had() {
		SoundOutput output(nullptr);
		const int16 samples[3] = {100, 200, 300};
		const int16 more[2] = {400, 500};
		output.queue(piece(samples, 3, 1, 22050));
		output.queue(follow(piece(more, 2, 1, 22050)));
		TS_ASSERT_EQUALS(output.queuedFrames(), 5u);

		const Common::Array<int16> out = pullFrames(output, 6);
		const int16 expected[6] = {100, 200, 300, 400, 500, 0};
		for (uint i = 0; i < 6; i++)
			TS_ASSERT_EQUALS(out[2 * i], expected[i]);
	}

	void test_the_frames_that_wait_are_counted_in_frames_of_the_output() {
		SoundOutput output(nullptr);
		Common::Array<int16> samples;
		samples.resize(4410);
		output.queue(piece(samples.data(), 4410, 1, 11025));
		TS_ASSERT_EQUALS(output.queuedFrames(), 8820u);
	}
};
