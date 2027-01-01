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

#include "test/video/quicktime/legacy_sound_vectors.h"
#include "video/quicktime/legacy/sound_convert.h"

class QuickTimeLegacySoundConvertTestSuite : public CxxTest::TestSuite {
	typedef Common::Array<byte> Bytes;

	static Bytes hex(const char *text) {
		return QuickTimeSoundVectors::fromHex(text);
	}

	static void assertBytes(const Bytes &actual, const char *expected, const char *what, int index) {
		Bytes want = hex(expected);
		TSM_ASSERT_EQUALS(Common::String::format("%s #%d: size", what, index).c_str(), actual.size(), want.size());
		if (actual.size() != want.size())
			return;
		for (uint i = 0; i < actual.size(); i++) {
			if (actual[i] != want[i]) {
				TSM_ASSERT_EQUALS(Common::String::format("%s #%d: byte %u", what, index, i).c_str(), (uint)actual[i], (uint)want[i]);
				return;
			}
		}
	}

public:
	void test_layouts_follow_the_numbering_of_the_original() {
		TS_ASSERT_EQUALS(QuickTimeLegacy::layoutOf(8, 1), QuickTimeLegacy::kLayoutMono8);
		TS_ASSERT_EQUALS(QuickTimeLegacy::layoutOf(16, 1), QuickTimeLegacy::kLayoutMono16);
		TS_ASSERT_EQUALS(QuickTimeLegacy::layoutOf(8, 2), QuickTimeLegacy::kLayoutStereo8);
		TS_ASSERT_EQUALS(QuickTimeLegacy::layoutOf(16, 2), QuickTimeLegacy::kLayoutStereo16);
		TS_ASSERT_EQUALS(QuickTimeLegacy::frameBytesOf(QuickTimeLegacy::kLayoutMono8), 1u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::frameBytesOf(QuickTimeLegacy::kLayoutStereo8), 2u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::frameBytesOf(QuickTimeLegacy::kLayoutMono16), 2u);
		TS_ASSERT_EQUALS(QuickTimeLegacy::frameBytesOf(QuickTimeLegacy::kLayoutStereo16), 4u);
	}

	void test_reversal_equals_the_original() {
		for (uint i = 0; i < ARRAYSIZE(QuickTimeSoundVectors::kReverse); i++) {
			const QuickTimeSoundVectors::ReverseVector &v = QuickTimeSoundVectors::kReverse[i];
			Bytes data;
			for (int b = 1; b <= v.size; b++)
				data.push_back((byte)b);
			QuickTimeLegacy::reverseFrames(data.data(), data.size(), v.frameBytes);
			assertBytes(data, v.out, "reverse", (int)i);
		}
	}

	void test_reversal_of_8_bit_mono_keeps_the_middle_pair_of_a_piece_of_6_bytes() {
		byte data[6] = {1, 2, 3, 4, 5, 6};
		QuickTimeLegacy::reverseFrames(data, 6, 1);
		const byte expected[6] = {6, 5, 3, 4, 2, 1};
		for (int i = 0; i < 6; i++)
			TS_ASSERT_EQUALS(data[i], expected[i]);
	}

	void test_silence_is_the_middle_of_the_range() {
		byte eight[4] = {1, 2, 3, 4};
		byte sixteen[4] = {1, 2, 3, 4};
		QuickTimeLegacy::fillSilence(eight, 4, QuickTimeLegacy::kLayoutStereo8);
		QuickTimeLegacy::fillSilence(sixteen, 4, QuickTimeLegacy::kLayoutMono16);
		for (int i = 0; i < 4; i++) {
			TS_ASSERT_EQUALS(eight[i], 0x80);
			TS_ASSERT_EQUALS(sixteen[i], 0);
		}
	}

	void test_conversion_equals_the_original_for_every_release() {
		for (uint i = 0; i < ARRAYSIZE(QuickTimeSoundVectors::kConvert); i++) {
			const QuickTimeSoundVectors::ConvertVector &v = QuickTimeSoundVectors::kConvert[i];
			QuickTimeLegacy::ConvertFlags flags;
			flags.signedToUnsigned = (v.flags & 1) != 0;
			// 2.12 swaps by flag, the other releases always
			flags.swapBytes = v.version == 212 ? (v.flags & 4) != 0 : true;
			Bytes data = hex(v.in);
			const QuickTimeLegacy::SampleLayout layout = (QuickTimeLegacy::SampleLayout)v.layout;
			uint32 size = QuickTimeLegacy::convertLayout(data.data(), data.size(), layout, layout, flags);
			TS_ASSERT_EQUALS(size, (uint32)data.size());
			assertBytes(data, v.out, "convert", (int)i);
		}
	}

	void test_conversion_between_other_layouts_leaves_the_data() {
		byte data[4] = {1, 2, 3, 4};
		QuickTimeLegacy::ConvertFlags flags;
		flags.signedToUnsigned = true;
		flags.swapBytes = true;
		uint32 size = QuickTimeLegacy::convertLayout(data, 4, QuickTimeLegacy::kLayoutMono16, QuickTimeLegacy::kLayoutMono8, flags);
		TS_ASSERT_EQUALS(size, 4u);
		for (int i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(data[i], i + 1);
	}

	void test_dropping_frames_equals_the_original_and_keeps_the_state_between_pieces() {
		QuickTimeLegacy::ResampleState state;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeSoundVectors::kDropFrames); i++) {
			const QuickTimeSoundVectors::DropFramesVector &v = QuickTimeSoundVectors::kDropFrames[i];
			if (v.piece == 0) {
				state = QuickTimeLegacy::ResampleState();
				state.accumulator = 0;
			}
			Bytes data = hex(v.in);
			int32 frames = 0;
			uint32 size = QuickTimeLegacy::dropFrames(state, data.data(), data.size(), QuickTimeLegacy::layoutOf(v.bits, v.channels), v.ratio, frames);
			TS_ASSERT_EQUALS((int)size, v.outBytes);
			TS_ASSERT_EQUALS(frames, v.outFrames);
			TS_ASSERT_EQUALS(state.accumulator, v.accumulator);
			data.resize(size);
			assertBytes(data, v.out, "drop", (int)i);
		}
	}

	void test_adding_frames_equals_the_original_and_keeps_the_state_between_pieces() {
		QuickTimeLegacy::ResampleState state;
		for (uint i = 0; i < ARRAYSIZE(QuickTimeSoundVectors::kAddFrames); i++) {
			const QuickTimeSoundVectors::AddFramesVector &v = QuickTimeSoundVectors::kAddFrames[i];
			if (v.piece == 0) {
				state = QuickTimeLegacy::ResampleState();
				state.accumulator = 0;
				state.interpolate = v.interpolate != 0;
			}
			Bytes in = hex(v.in);
			Bytes out;
			int32 frames = QuickTimeLegacy::addFrames(state, in.data(), v.frames, QuickTimeLegacy::layoutOf(v.bits, v.channels), v.ratio, out);
			TS_ASSERT_EQUALS(frames, v.outFrames);
			TS_ASSERT_EQUALS((int)out.size(), v.outBytes);
			TS_ASSERT_EQUALS(state.accumulator, v.accumulator);
			assertBytes(out, v.out, v.bits == 16 && v.channels == 2 ? "add (16 bit stereo)" : "add", (int)i);
		}
	}

	void test_a_drop_that_leaves_nothing_keeps_the_first_frame_only_when_the_state_allows() {
		// the original drops again over the empty piece when it writes it: one pass of the loop of
		// the drop, which copies a frame while the accumulator is below the ratio and skips one
		// when it is not
		QuickTimeLegacy::ResampleState state;
		const int32 half = 0x800000;
		state.accumulator = 0;
		TS_ASSERT(QuickTimeLegacy::keepFirstFrameAfterEmptyDrop(state, half));
		TS_ASSERT_EQUALS(state.accumulator, 0x800000);

		TS_ASSERT(!QuickTimeLegacy::keepFirstFrameAfterEmptyDrop(state, half));
		TS_ASSERT_EQUALS(state.accumulator, 0);

		state.accumulator = -1;
		TS_ASSERT(QuickTimeLegacy::keepFirstFrameAfterEmptyDrop(state, half));
		TS_ASSERT_EQUALS(state.accumulator, 0x7FFFFF);
	}
};
