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
#include "common/util.h"

#include "video/quicktime/modern/sound_filter.h"

// The polyphase filter of 4.1.2 and 5.02. The expected numbers are the first frames that the original gave on its device (44100 Hz)
// for a sound of 22050 Hz, from the frame 36 of the sound on: the filter starts with nothing before that frame.

class QuickTimeModernSoundFilterTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::FilteredRateConverter FilteredRateConverter;
	typedef QuickTimeModern::RateParameters RateParameters;

	static const uint32 k22050 = 22050u << 16;
	static const uint32 k44100 = 44100u << 16;

	static Common::Array<int16> convert(FilteredRateConverter &converter, uint frames, uint channels = 1) {
		Common::Array<int16> out;
		out.resize(frames * channels);
		out.resize(converter.generate(out.data(), frames) * channels);
		return out;
	}

public:
	void test_a_sound_of_half_the_rate_of_the_output_comes_out_as_the_original_made_it() {
		const int16 source[60] = {
			766, 830, 1108, 1180, 1166, 1064, 1024, 1111, 819, 401, -224, -247,
			-253, -488, -762, -862, -810, -779, -714, -481, -7, 234, -97, -240,
			-620, -405, 79, 565, 1329, 1664, 1850, 1984, 2038, 1752, 1220, 1182,
			449, -744, -1407, -1844, -1462, -1014, -785, -1165, -1524, -1846, -1733, -2021,
			-1960, -1915, -1610, -1280, -966, 124, 1006, 1492, 1132, 1025, 1435, 1041};
		const int16 expected[80] = {
			766, 870, 830, 913, 1108, 1213, 1180, 1145, 1166, 1155, 1064, 989,
			1024, 1111, 1111, 986, 819, 648, 401, 63, -224, -311, -247, -200,
			-253, -363, -488, -628, -762, -845, -862, -840, -810, -788, -779, -764,
			-714, -619, -481, -275, -7, 213, 234, 72, -97, -166, -240, -424,
			-620, -623, -405, -128, 79, 271, 565, 962, 1329, 1556, 1664, 1747,
			1850, 1938, 1984, 2016, 2038, 1973, 1752, 1441, 1220, 1179, 1182, 972,
			449, -210, -744, -1099, -1407, -1708, -1844, -1721};

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source, 60, RateParameters(k22050, 0x10000, k44100));
		TS_ASSERT_EQUALS(converter.phaseCount(), 2);
		const Common::Array<int16> out = convert(converter, 80);
		TS_ASSERT_EQUALS(out.size(), 80u);
		for (uint i = 0; i < 80 && i < out.size(); i++) {
			if (out[i] != expected[i]) {
				TS_FAIL(Common::String::format("frame %u: %d, %d expected", i, out[i], expected[i]).c_str());
				break;
			}
		}
	}

	void test_a_constant_sound_stays_constant_after_the_filter_filled() {
		Common::Array<int16> source;
		for (int i = 0; i < 400; i++)
			source.push_back(10000);

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 400, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 2000);
		TS_ASSERT(out.size() > 600u);
		for (uint i = 100; i < 600; i++) {
			// the frames between two frames of the source have a gain of 1.002, which is 20 here
			if (ABS(out[i] - 10000) > 40) {
				TS_FAIL(Common::String::format("frame %u is %d", i, out[i]).c_str());
				break;
			}
		}
	}

	void test_the_even_frames_of_a_sound_made_twice_as_long_are_the_frames_of_the_source() {
		Common::Array<int16> source;
		for (int i = 0; i < 300; i++)
			source.push_back((int16)(((i * 7919) % 20000) - 10000));

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 300, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 500);
		for (uint i = 0; i < 200; i++) {
			if (out[2 * i] != source[i]) {
				TS_FAIL(Common::String::format("frame %u differs", 2 * i).c_str());
				break;
			}
		}
	}

	void test_two_channels_are_filtered_each_by_itself() {
		Common::Array<int16> left;
		Common::Array<int16> stereo;
		for (int i = 0; i < 300; i++) {
			const int16 a = (int16)(((i * 7919) % 20000) - 10000);
			const int16 b = (int16)(((i * 104729) % 30000) - 15000);
			left.push_back(a);
			stereo.push_back(a);
			stereo.push_back(b);
		}

		FilteredRateConverter mono(60);
		mono.setFormat(16, 1);
		mono.append(left.data(), 300, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> expected = convert(mono, 500, 1);

		FilteredRateConverter both(60);
		both.setFormat(16, 2);
		both.append(stereo.data(), 300, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(both, 500, 2);
		TS_ASSERT_EQUALS(out.size(), 2 * expected.size());
		for (uint i = 0; i < expected.size(); i++) {
			if (out[2 * i] != expected[i]) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_the_frames_come_out_the_same_whatever_the_size_of_the_pulls() {
		Common::Array<int16> source;
		for (int i = 0; i < 6000; i++)
			source.push_back((int16)(((i * 7919) % 20000) - 10000));

		FilteredRateConverter whole(60);
		whole.setFormat(16, 1);
		whole.append(source.data(), 6000, RateParameters(11025u << 16, 0x10000, k44100));
		const Common::Array<int16> expected = convert(whole, 40000);

		FilteredRateConverter pieces(60);
		pieces.setFormat(16, 1);
		for (int part = 0; part < 6; part++)
			pieces.append(source.data() + part * 1000, 1000, RateParameters(11025u << 16, 0x10000, k44100));

		Common::Array<int16> out;
		for (;;) {
			const Common::Array<int16> piece = convert(pieces, 333);
			for (uint i = 0; i < piece.size(); i++)
				out.push_back(piece[i]);

			if (piece.size() < 333)
				break;
		}

		TS_ASSERT_EQUALS(out.size(), expected.size());
		for (uint i = 0; i < out.size() && i < expected.size(); i++) {
			if (out[i] != expected[i]) {
				TS_FAIL(Common::String::format("frame %u differs", i).c_str());
				break;
			}
		}
	}

	void test_the_rate_of_the_output_is_copied_not_filtered() {
		const int16 source[5] = {1, -2, 3, -4, 5};
		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source, 5, RateParameters(k44100, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 10);
		TS_ASSERT_EQUALS(out.size(), 5u);
		for (uint i = 0; i < 5; i++)
			TS_ASSERT_EQUALS(out[i], source[i]);
	}

	void test_a_sound_played_faster_than_it_was_made_is_not_filtered() {
		Common::Array<int16> source;
		for (int i = 0; i < 100; i++)
			source.push_back((int16)(i * 100));

		// the factor of 2.0 on a sound of 11025 Hz on 22050 Hz: a step of one, but the factor is above 1.0
		const RateParameters faster(11025u << 16, 0x20000, 22050u << 16);
		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 100, faster);
		const Common::Array<int16> out = convert(converter, 200);

		QuickTimeModern::LinearRateConverter plain(true);
		plain.setFormat(16, 1);
		plain.append(source.data(), 100, faster);
		Common::Array<int16> expected;
		expected.resize(200);
		expected.resize(plain.generate(expected.data(), 200));
		TS_ASSERT_EQUALS(out.size(), expected.size());
		for (uint i = 0; i < out.size() && i < expected.size(); i++)
			TS_ASSERT_EQUALS(out[i], expected[i]);
	}

	void test_a_stretch_with_other_rates_waits_for_the_one_before_it_and_then_starts_a_filter_of_its_own() {
		Common::Array<int16> source;
		for (int i = 0; i < 200; i++)
			source.push_back(1000);

		FilteredRateConverter first(60);
		first.setFormat(16, 1);
		first.append(source.data(), 100, RateParameters(11025u << 16, 0x10000, k44100));
		const Common::Array<int16> firstOut = convert(first, 1000);

		FilteredRateConverter second(60);
		second.setFormat(16, 1);
		second.append(source.data(), 200, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> secondOut = convert(second, 1000);

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 100, RateParameters(11025u << 16, 0x10000, k44100));
		const Common::Array<int16> head = convert(converter, 50);
		converter.append(source.data(), 200, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 2000);

		// what the first stretch still had is heard, then the second one from a filter of its own: the sound that came before it is in its
		// history, so the constant goes on at the change (the frames between the ones of the sound are a little above it)
		TS_ASSERT_EQUALS(head.size(), 50u);
		TS_ASSERT_EQUALS(out.size() + head.size(), firstOut.size() + secondOut.size());
		for (uint i = 0; i < out.size(); i++) {
			if (out[i] < 975 || out[i] > 1025) {
				TS_FAIL(Common::String::format("frame %u is %d", i, out[i]).c_str());
				break;
			}
		}
	}

	void test_a_stretch_that_starts_with_no_sound_before_it_starts_from_silence() {
		Common::Array<int16> source;
		for (int i = 0; i < 200; i++)
			source.push_back(1000);

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 200, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 300);

		// the filter fills: the first frames are not the constant
		int largest = 0;
		for (uint i = 0; i < 20 && i < out.size(); i++)
			largest = MAX<int>(largest, ABS((int)out[i] - 1000));

		TS_ASSERT(largest > 50);
	}

	// A sine of 441 Hz at 22050 Hz
	static Common::Array<int16> sineSource(uint frames) {
		Common::Array<int16> source;
		for (uint i = 0; i < frames; i++)
			source.push_back((int16)(10000.0 * sin(2.0 * 3.14159265358979 * (double)i / 50.0)));

		return source;
	}

	static int maxStep(const Common::Array<int16> &frames, uint from, uint to) {
		int largest = 0;
		for (uint i = from + 1; i < to && i < frames.size(); i++)
			largest = MAX<int>(largest, ABS((int)frames[i] - (int)frames[i - 1]));

		return largest;
	}

	void test_a_filtered_stretch_that_is_retuned_goes_on_as_one_sound_with_another_pitch() {
		const Common::Array<int16> source = sineSource(6000);
		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 6000, RateParameters(k22050, 0x10000, k44100));
		Common::Array<int16> out = convert(converter, 3000);
		TS_ASSERT_EQUALS(out.size(), 3000u);

		// from half to three quarters of the rate: still a filter, made again for the ratio
		converter.retune(RateParameters(k22050, 0xC000, k44100));
		const Common::Array<int16> rest = convert(converter, 20000);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		// the sine is not broken at the change: a step of the sine at either pitch is at most about 630 for its amplitude
		TS_ASSERT(maxStep(out, 200, out.size()) < 700);

		// and the pitch is lower after it: about 100 frames to a period before, about 133 after
		int firstCrossing = -1;
		int lastCrossing = -1;
		int crossings = 0;
		for (uint i = 6000; i + 1 < out.size() && i < 14000; i++) {
			if (out[i] < 0 && out[i + 1] >= 0) {
				if (firstCrossing < 0)
					firstCrossing = (int)i;

				lastCrossing = (int)i;
				crossings++;
			}
		}

		TS_ASSERT(crossings > 20);
		const int period = (lastCrossing - firstCrossing) / (crossings - 1);
		TS_ASSERT(period >= 130 && period <= 136);
	}

	void test_a_filtered_stretch_that_comes_to_play_faster_than_it_was_made_goes_on_without_the_filter() {
		Common::Array<int16> source;
		for (int i = 0; i < 4000; i++)
			source.push_back((int16)(i * 3));

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 4000, RateParameters(k22050, 0x10000, k44100));
		convert(converter, 1024);

		// twice the rate, from the next block: the sound is at the rate of the output, and what the filter did not take goes through as it is
		converter.retune(RateParameters(k22050, 0x20000, k44100));
		const Common::Array<int16> out = convert(converter, 5000);
		TS_ASSERT(out.size() > 1000u);
		for (uint i = 1; i < out.size(); i++) {
			if (out[i] != out[i - 1] + 3) {
				TS_FAIL(Common::String::format("frame %u is not the one after the one before it", i).c_str());
				break;
			}
		}

		TS_ASSERT_EQUALS(out[out.size() - 1], (int16)(3 * 3999));
	}

	void test_a_stretch_that_is_not_filtered_and_comes_to_play_slower_hands_the_frames_that_are_left_to_the_filter() {
		Common::Array<int16> source;
		for (int i = 0; i < 4000; i++)
			source.push_back(10000);

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 4000, RateParameters(k44100, 0x10000, k44100));
		Common::Array<int16> out = convert(converter, 1000);
		TS_ASSERT_EQUALS(out.size(), 1000u);

		converter.retune(RateParameters(k44100, 0x8000, k44100));
		const Common::Array<int16> rest = convert(converter, 20000);
		for (uint i = 0; i < rest.size(); i++)
			out.push_back(rest[i]);

		// 3000 frames are left at half the speed: about 6000 come out, and a constant stays constant once the filter filled (the frames
		// between the ones of the sound are a little above it)
		TS_ASSERT(out.size() > 6900u && out.size() < 7100u);
		for (uint i = 1200; i < 6800; i++) {
			if (out[i] < 9975 || out[i] > 10025) {
				TS_FAIL(Common::String::format("frame %u is %d", i, out[i]).c_str());
				break;
			}
		}
	}

	void test_a_sound_of_bytes_is_filtered_as_bytes() {
		Common::Array<int16> source;
		for (int i = 0; i < 200; i++)
			source.push_back(100);

		FilteredRateConverter converter(60);
		converter.setFormat(8, 1);
		converter.append(source.data(), 200, RateParameters(k22050, 0x10000, k44100));
		const Common::Array<int16> out = convert(converter, 300);
		TS_ASSERT(out.size() > 200u);
		for (uint i = 50; i < 200; i++) {
			if (out[i] < 98 || out[i] > 102) {
				TS_FAIL(Common::String::format("frame %u is %d", i, out[i]).c_str());
				break;
			}
		}
	}

	void test_a_downsampled_sound_is_filtered_with_the_longer_design_of_a_ratio_below_one() {
		// 48000 Hz on 44100 Hz: 147 phases cannot be made, the filter has 24 of them
		Common::Array<int16> source;
		for (int i = 0; i < 4000; i++)
			source.push_back((int16)(4000 * ((i % 40) < 20 ? 1 : -1)));

		FilteredRateConverter converter(60);
		converter.setFormat(16, 1);
		converter.append(source.data(), 4000, RateParameters(48000u << 16, 0x10000, k44100));
		TS_ASSERT_EQUALS(converter.phaseCount(), 24);
		TS_ASSERT(converter.filterHalfLength() > 0);
		const Common::Array<int16> out = convert(converter, 5000);
		TS_ASSERT(out.size() > 3000u);
	}
};
