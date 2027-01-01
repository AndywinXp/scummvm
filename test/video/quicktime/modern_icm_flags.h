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

#include "test/video/quicktime/modern_icm_support.h"

#include "video/quicktime/common/matrix.h"
#include "video/quicktime/common/region.h"

namespace QuickTimeModernIcmFlagsTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

/**
 * An environment with one fake codec that writes the format of the display, and
 * the sequence that is begun with what the test says.
 */
struct FlagsFixture {
	IcmEnv env;
	IcmFakeCodec *codec;
	SampleDescription description;
	SequenceSetup setup;
	Common::ScopedPtr<DecompressionSequence> sequence;
	ComponentResult error;

	explicit FlagsFixture(Version version) : env(version, 32), codec(new IcmFakeCodec(100)), error(kInvalidComponentID) {
		description = fakeDescription(8, 4);
		codec->wants().pixelFormats.push_back(kPixel32BGRA);
		env.add(codec);
	}

	DecompressionSequence *begin() {
		sequence.reset(env.icm.beginSequence(description, env.destination(), env.compositor, setup, error));
		return sequence.get();
	}
};

} // End of namespace QuickTimeModernIcmFlagsTest

class QuickTimeModernIcmFlagsTestSuite : public CxxTest::TestSuite {
public:
	void test_a_sequence_begun_with_its_setup_asks_the_codec_for_all_of_it() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion4_12);
		matrixIdentity(fixture.setup.matrix);
		matrixTranslate(fixture.setup.matrix, 3 << 16, 2 << 16);
		fixture.setup.mode.mode = kModeDitherCopy;
		Region mask(Common::Rect(4, 3, 9, 6));
		fixture.setup.mask = &mask;

		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// the codec was asked once, and told the matrix, the mask and the mode that the frames are
		// drawn with
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 1u);
		const IcmCall &call = fixture.codec->preCalls()[0];
		TS_ASSERT(call.destination == Common::Rect(3, 2, 11, 6));
		TS_ASSERT_EQUALS(call.mode, (uint16)kModeDitherCopy);
		TS_ASSERT(call.hasMask);
	}

	void test_the_first_frame_asks_the_codec_again_with_the_frame_in_hand() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion4_12);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameDontOffscreen | kFrameSupportDisable, 16, outcome), kNoErr);

		// one question when the sequence is begun and one before the first band
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 2u);
		TS_ASSERT_EQUALS(fixture.codec->preCalls()[0].frameNumber, 0);
		TS_ASSERT_EQUALS(fixture.codec->preCalls()[1].frameNumber, 16);
		TS_ASSERT_EQUALS(fixture.codec->preCalls()[1].callerFlags, (uint32)(kFrameDontOffscreen | kFrameSupportDisable));
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);

		// the next frame is not asked about again
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameDontOffscreen, 17, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 2u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 2u);
	}

	void test_the_codec_is_given_the_flags_and_the_number_of_the_frame() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion4_12);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		const uint32 flags = kFrameCatchUp | kFrameNoScreenUpdate | kFrameUseImageBuffer | kFrameNotKey | kFrameSupportDisable;
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, flags, 23, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);

		const IcmCall &call = fixture.codec->bandCalls()[0];
		TS_ASSERT_EQUALS(call.callerFlags, flags);
		TS_ASSERT_EQUALS(call.frameNumber, 23);
		TS_ASSERT(call.conditions & kConditionCatchUp);
		TS_ASSERT(call.conditions & kConditionFirstBand);
		TS_ASSERT(call.conditions & kConditionLastBand);
		TS_ASSERT(!outcome.drew);

		// a frame that is the target is not a catch up
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameDontOffscreen, 24, outcome), kNoErr);
		const IcmCall &target = fixture.codec->bandCalls()[1];
		TS_ASSERT_EQUALS(target.callerFlags, (uint32)kFrameDontOffscreen);
		TS_ASSERT_EQUALS(target.frameNumber, 24);
		TS_ASSERT(!(target.conditions & kConditionCatchUp));
		TS_ASSERT(outcome.drew);
	}

	void test_a_frame_without_a_number_goes_on_counting_from_the_last() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion3_0);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, 5, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 3u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[0].frameNumber, 5);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[1].frameNumber, 6);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[2].frameNumber, 7);
	}

	void test_a_frame_drawn_from_the_screen_buffer_is_decoded_into_the_image_buffer_too() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion3_0);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameUseScreenBuffer, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[0].callerFlags, (uint32)(kFrameUseScreenBuffer | kFrameUseImageBuffer));
		TS_ASSERT(outcome.usedImageBuffer);
	}

	void test_a_frame_that_must_not_go_offscreen_is_refused_when_the_codec_cannot_draw_it_directly() {
		using namespace QuickTimeModernIcmFlagsTest;
		FlagsFixture fixture(kVersion4_12);

		// the codec has only formats that the display is not in: it decodes into a picture of its
		// own
		fixture.codec->wants().pixelFormats.clear();
		fixture.codec->wants().pixelFormats.push_back(kPixel16LE555);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameDontOffscreen, 1, outcome), kCodecWouldOffscreenErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 0u);

		// the chain is decoded again through the picture of the codec
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameUseImageBuffer, 1, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
		TS_ASSERT(outcome.usedImageBuffer);
		TS_ASSERT(outcome.drew);
	}
};
