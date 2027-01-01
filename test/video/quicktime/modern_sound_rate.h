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

#include "video/quicktime/modern/sound_rate.h"

// The rate conversion of QuickTime 3.0: a position that moves by a step for every output frame and
// takes the frame there, or the value between the one before and that one when the step has a
// fraction. The vectors were made by a model of the converter of the original (in 32 bit
// arithmetic, the fraction of 16 bits times the difference cut by 16 bits) that was checked against
// the sound that the original gave for sounds of 5512, 16000, 32000 and 48000 Hz.

class QuickTimeModernSoundRateTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::LinearRateConverter LinearRateConverter;

	// Parameters that make a step: a sound of `step` frames per second on an output of one frame
	// per second
	static QuickTimeModern::RateParameters stepOf(uint32 step16) {
		return QuickTimeModern::RateParameters(step16, 0x10000, 0x10000);
	}

	static Common::Array<int16> convert(LinearRateConverter &converter, uint frames, uint channels = 1) {
		Common::Array<int16> out;
		out.resize(frames * channels);
		const uint made = converter.generate(out.data(), frames);
		out.resize(made * channels);
		return out;
	}

public:
	void test_a_step_that_is_a_whole_number_takes_the_frames_it_lands_on() {
		const int16 input[12] = {100, -300, 5000, 4000, -32768, 32767, 12, 0, -1, 77, 2500, -2500};
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 12, stepOf(0x20000));
		const Common::Array<int16> out = convert(converter, 100);
		const int16 expected[6] = {100, 5000, -32768, 12, -1, 2500};
		TS_ASSERT_EQUALS(out.size(), 6u);
		for (uint i = 0; i < 6; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);

		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);
	}

	void test_a_step_of_one_copies_the_frames() {
		const int16 input[5] = {1, 2, 3, -4, 5};
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 5, stepOf(0x10000));
		const Common::Array<int16> out = convert(converter, 10);
		TS_ASSERT_EQUALS(out.size(), 5u);
		for (uint i = 0; i < 5; i++)
			TS_ASSERT_EQUALS(out[i], input[i]);
	}

	void test_a_step_of_a_half_adds_the_frames_between_and_starts_flat() {
		const int16 input[10] = {0, 1000, -2000, 3000, 500, -500, 7000, -7000, 100, 200};
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 10, stepOf(0x8000));
		const Common::Array<int16> out = convert(converter, 100);
		const int16 expected[20] = {0, 0, 0, 500, 1000, -500, -2000, 500, 3000, 1750, 500, 0, -500, 3250, 7000, 0, -7000, -3450, 100, 150};
		TS_ASSERT_EQUALS(out.size(), 20u);
		for (uint i = 0; i < 20; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_a_step_of_one_and_a_half_is_cut_with_the_arithmetic_of_32_bits() {
		const int16 input[12] = {100, -300, 5000, 4000, -32768, 32767, 12, 0, -1, 77, 2500, -2500};
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 12, stepOf(0x18000));
		const Common::Array<int16> out = convert(converter, 100);

		// the 32767 that follows -32768 gives a value that wrapped: the difference does not fit 16
		// bits
		const int16 expected[8] = {100, -100, 5000, -14384, 32767, 6, -1, 1288};
		TS_ASSERT_EQUALS(out.size(), 8u);
		for (uint i = 0; i < 8; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_the_frames_of_two_channels_are_converted_each_by_itself() {
		const int16 input[12] = {100, -100, 2000, -2000, -500, 500, 30000, -30000, 7, 8, -9, -10};
		LinearRateConverter converter;
		converter.setFormat(16, 2);
		converter.append(input, 6, stepOf(0x8000));
		const Common::Array<int16> out = convert(converter, 100, 2);
		const int16 expected[24] = {100, -100, 100, -100, 100, -100, 1050, -1050, 2000, -2000, 750, -750, -500, 500, 14750, -14750, 30000, -30000, 15003,
			-14996, 7, 8, -1, -1};
		TS_ASSERT_EQUALS(out.size(), 24u);
		for (uint i = 0; i < 24; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_the_bytes_of_an_8_bit_sound_are_converted_as_bytes() {
		const int16 input[8] = {0, 255, 128, 10, 200, 50, 255, 0};
		LinearRateConverter converter;
		converter.setFormat(8, 1);
		converter.append(input, 8, stepOf(0x8000));
		const Common::Array<int16> out = convert(converter, 100);
		const int16 expected[16] = {0, 0, 0, 127, 255, 191, 128, 69, 10, 105, 200, 125, 50, 152, 255, 127};
		TS_ASSERT_EQUALS(out.size(), 16u);
		for (uint i = 0; i < 16; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_a_stretch_added_later_goes_on_from_the_position_with_its_own_step() {
		const int16 input[12] = {100, -300, 5000, 4000, -32768, 32767, 12, 0, -1, 77, 2500, -2500};

		// six frames at the step of one, then six at a half: the step is the one of the stretch
		// that the position is in
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 6, stepOf(0x10000));
		Common::Array<int16> out = convert(converter, 3);
		converter.append(input + 6, 6, stepOf(0x8000));
		const Common::Array<int16> rest = convert(converter, 100);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		const int16 expected[18] = {100, -300, 5000, 4000, -32768, 32767, 12, 12, 12, 6, 0, -1, -1, 38, 77, 1288, 2500, 0};
		TS_ASSERT_EQUALS(out.size(), 18u);
		for (uint i = 0; i < 18; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_nothing_comes_out_while_there_is_nothing_to_read_and_a_reset_forgets_it_all() {
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);
		TS_ASSERT_EQUALS(convert(converter, 10).size(), 0u);

		const int16 input[3] = {1, 2, 3};
		converter.append(input, 3, stepOf(0x10000));
		TS_ASSERT_EQUALS(converter.pendingFrames(), 3u);
		converter.reset();
		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);

		// after a reset the start is flat again
		converter.append(input, 3, stepOf(0x8000));
		const Common::Array<int16> out = convert(converter, 4);
		TS_ASSERT_EQUALS(out[0], 1);
		TS_ASSERT_EQUALS(out[1], 1);
		TS_ASSERT_EQUALS(out[2], 1);
		TS_ASSERT_EQUALS(out[3], 1);
	}

	// A step of three and a half frames puts the position up to three frames past the last one
	// (here two): the frames that were played are dropped on the way (more than 4096 of them) and
	// the ones that are left are the last frame at most
	void test_a_position_past_the_last_frame_leaves_the_held_frames_alone() {
		Common::Array<int16> input;
		for (uint i = 0; i < 39999; i++)
			input.push_back((int16)(i & 0x3FFF));

		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input.data(), 39999, stepOf(0x38000));
		const Common::Array<int16> out = convert(converter, 100000);
		TS_ASSERT_EQUALS(out.size(), 11429u);
		TS_ASSERT_EQUALS(out[11428], 7229);
		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);

		// what comes next is played from where the position is
		converter.append(input.data(), 20, stepOf(0x10000));
		const Common::Array<int16> next = convert(converter, 100);
		TS_ASSERT(next.size() > 0 && next.size() <= 20);
	}

	// The frame before the position comes from the piece when the position is inside it, which is
	// so when the last step of the piece before went past its end (the frames that it went past
	// count in the next one); only a position at the first frame of a piece goes on with the frame
	// that was kept
	void test_the_frame_before_the_position_is_the_one_of_the_piece_inside_it_and_the_kept_one_at_its_start() {
		const int16 first[2] = {0, 1000};
		const int16 second[4] = {5000, 6000, 7000, 8000};

		// two frames at a step of one and a half: the position ends one frame into the next piece
		LinearRateConverter inside;
		inside.setFormat(16, 1);
		inside.append(first, 2, stepOf(0x18000));
		Common::Array<int16> out = convert(inside, 10);
		inside.append(second, 4, stepOf(0x18000));
		const Common::Array<int16> rest = convert(inside, 10);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		const int16 expectedInside[4] = {0, 500, 5000, 6500};
		TS_ASSERT_EQUALS(out.size(), 4u);
		for (uint i = 0; i < out.size() && i < 4; i++)
			TS_ASSERT_EQUALS(out[i], expectedInside[i]);

		// three frames: the position ends at the first frame of the next piece, with the frame of
		// the last advance kept
		const int16 third[3] = {0, 1000, 2000};
		const int16 fourth[2] = {5000, 6000};
		LinearRateConverter start;
		start.setFormat(16, 1);
		start.append(third, 3, stepOf(0x18000));
		out = convert(start, 10);
		start.append(fourth, 2, stepOf(0x18000));
		const Common::Array<int16> more = convert(start, 10);
		for (uint i = 0; i < more.size(); i++)
			out.push_back(more[i]);

		const int16 expectedStart[4] = {0, 500, 2000, 5500};
		TS_ASSERT_EQUALS(out.size(), 4u);
		for (uint i = 0; i < out.size() && i < 4; i++)
			TS_ASSERT_EQUALS(out[i], expectedStart[i]);
	}

	void test_a_change_of_format_drops_what_was_held() {
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		const int16 input[3] = {1, 2, 3};
		converter.append(input, 3, stepOf(0x10000));
		converter.setFormat(16, 1);
		TS_ASSERT_EQUALS(converter.pendingFrames(), 3u);
		converter.setFormat(16, 2);
		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);
	}

	void test_long_input_is_read_in_pieces_and_gives_the_same_frames() {
		Common::Array<int16> input;
		for (int i = 0; i < 20000; i++)
			input.push_back((int16)((i * 37) % 20000 - 10000));

		LinearRateConverter whole;
		whole.setFormat(16, 1);
		whole.append(input.data(), 20000, stepOf(0x6A3D));
		const Common::Array<int16> expected = convert(whole, 100000);

		LinearRateConverter pieces;
		pieces.setFormat(16, 1);
		pieces.append(input.data(), 20000, stepOf(0x6A3D));
		Common::Array<int16> out;
		for (;;) {
			const Common::Array<int16> part = convert(pieces, 777);
			for (uint i = 0; i < part.size(); i++)
				out.push_back(part[i]);

			if (part.size() < 777)
				break;
		}

		TS_ASSERT_EQUALS(out.size(), expected.size());
		for (uint i = 0; i < out.size() && i < expected.size(); i++) {
			if (out[i] != expected[i]) {
				TS_FAIL("the frames of the pieces differ from the whole");
				break;
			}
		}
	}

	void test_the_step_is_the_rate_of_the_sound_times_the_multiplier_over_the_rate_of_the_output() {
		const uint32 hz22050 = 22050u << 16;
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(hz22050, 0x10000, hz22050), 0x10000u);
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(44100u << 16, 0x10000, hz22050), 0x20000u);
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(11025u << 16, 0x10000, hz22050), 0x8000u);

		// 8000 Hz on 22050: 8000 * 65536 / 22050 cut
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(8000u << 16, 0x10000, hz22050), 23777u);

		// the multiplier of an octave
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(hz22050, 0x20000, hz22050), 0x20000u);
	}

	void test_a_stretch_plays_at_the_rate_of_the_description_times_the_rate_of_the_edit_and_of_play() {
		QuickTimeModern::EntryRates rates;
		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x10000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 22050u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x10000);

		// an edit that plays twice as fast, at half the rate of play
		TS_ASSERT(QuickTimeModern::entryRates(0x20000, 0x8000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 22050u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x10000);

		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x18000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 33075u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x10000);
	}

	void test_a_rate_that_does_not_fit_16_16_as_a_signed_number_is_halved_and_the_rate_doubled() {
		QuickTimeModern::EntryRates rates;
		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x10000, 44100u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 44100u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x10000);

		// 2.0 doubled is 4.0: halved once the rate is 2.0 and the channel brings the octave back
		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x20000, 44100u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 44100u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x20000);
	}

	void test_a_rate_above_two_is_halved_as_often_as_it_takes_and_the_pitch_comes_back_by_octaves() {
		QuickTimeModern::EntryRates rates;
		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x30000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.rate16, 33075u << 16);
		TS_ASSERT_EQUALS(rates.multiplier, 0x20000);

		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x50000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.multiplier, 0x40000);
		TS_ASSERT(QuickTimeModern::entryRates(0x10000, 0x90000, 22050u << 16, rates));
		TS_ASSERT_EQUALS(rates.multiplier, 0x80000);
		TS_ASSERT(!QuickTimeModern::entryRates(0x10000, 0, 22050u << 16, rates));
	}

	void test_a_retuned_stretch_takes_the_rate_that_it_comes_to_over_the_rate_it_was_handed_over_with() {
		// the rate command of the sound channel counts in 22254.54 Hz: the numbers are what its
		// arithmetic makes of the rates
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x10000, 0x20000, 22050u << 16, 22050u << 16), 0x1FFFE);
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x10000, 0x8000, 22050u << 16, 22050u << 16), 0x7FFF);
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x10000, 0x20000, 44100u << 16, 44100u << 16), 0x1FFFF);
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x20000, 0x18000, 22050u << 16, 44100u << 16), 0x17FFF);

		// a stretch that was handed over halved: the new rate is over the rate of its header
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x10000, 0x40000, 22050u << 16, 33075u << 16), 0x2AAA8);
		TS_ASSERT_EQUALS(QuickTimeModern::retunedMultiplier(0x10000, 0x10000, 22050u << 16, 0), 0x10000);
	}

	void test_a_retuned_stretch_goes_on_from_the_position_with_the_new_step() {
		int16 input[20];
		for (int i = 0; i < 20; i++)
			input[i] = (int16)(100 * i);

		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 20, stepOf(0x10000));
		Common::Array<int16> out = convert(converter, 5);
		converter.retune(stepOf(0x20000));
		const Common::Array<int16> rest = convert(converter, 100);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		// frames 0 to 4 at the step of one, then every second frame from the 5th
		const int16 expected[13] = {0, 100, 200, 300, 400, 500, 700, 900, 1100, 1300, 1500, 1700, 1900};
		TS_ASSERT_EQUALS(out.size(), 5u + 8u);
		for (uint i = 0; i < 13; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_a_retune_keeps_the_fraction_of_the_position() {
		const int16 input[10] = {0, 1000, 2000, 3000, 4000, 5000, 6000, 7000, 8000, 9000};
		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 10, stepOf(0x8000));
		Common::Array<int16> out = convert(converter, 3);

		// the position is half a frame past the second one, and the new step takes it on from there
		converter.retune(stepOf(0x18000));
		const Common::Array<int16> rest = convert(converter, 4);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		const int16 expected[7] = {0, 0, 0, 500, 2000, 3500, 5000};
		TS_ASSERT_EQUALS(out.size(), 7u);
		for (uint i = 0; i < 7; i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_the_frames_that_were_not_used_up_can_be_taken_over() {
		int16 input[10];
		for (int i = 0; i < 10; i++)
			input[i] = (int16)(i + 1);

		LinearRateConverter converter;
		converter.setFormat(16, 1);
		converter.append(input, 10, stepOf(0x10000));
		convert(converter, 4);

		Common::Array<int16> unused;
		converter.takeUnused(unused);
		TS_ASSERT_EQUALS(unused.size(), 6u);
		for (uint i = 0; i < unused.size(); i++)
			TS_ASSERT_EQUALS(unused[i], (int16)(i + 5));

		TS_ASSERT_EQUALS(converter.pendingFrames(), 0u);
	}

	void test_a_step_that_is_too_large_is_held_to_the_largest() {
		const uint32 hz22050 = 22050u << 16;
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(48000u << 16, 0x10000 << 5, 1u << 16), QuickTimeModern::kLargestRateStep);
		TS_ASSERT_EQUALS(QuickTimeModern::rateStepFor(hz22050, 0x10000, 0), QuickTimeModern::kLargestRateStep);
	}
};
