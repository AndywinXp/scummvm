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

namespace QuickTimeModernIcmSequenceTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

struct SequenceFixture {
	IcmEnv env;
	IcmFakeCodec *codec;
	SampleDescription description;
	Common::ScopedPtr<DecompressionSequence> sequence;
	ComponentResult error;

	SequenceFixture(Version version, uint depth = 32) : env(version, depth), codec(new IcmFakeCodec(100)), error(kInvalidComponentID) {
		description = fakeDescription(8, 4);
	}

	void list(OSType format) {
		codec->wants().pixelFormats.push_back(format);
	}

	DecompressionSequence *begin() {
		if (!env.components.count(ComponentDescription(kImageCodecComponentType, kFakeFormat, 0)))
			env.add(codec);

		sequence.reset(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		return sequence.get();
	}
};

Matrix translation(int x, int y) {
	Matrix matrix;
	matrixIdentity(matrix);
	matrixTranslate(matrix, x << 16, y << 16);
	return matrix;
}

Matrix scaling(int numerator, int denominator) {
	Matrix matrix;
	matrixIdentity(matrix);
	matrixScale(matrix, (numerator << 16) / denominator, (numerator << 16) / denominator, 0, 0);
	return matrix;
}

} // End of namespace QuickTimeModernIcmSequenceTest

class QuickTimeModernIcmSequenceTestSuite : public CxxTest::TestSuite {
public:
	void test_a_codec_that_writes_the_format_of_the_destination_draws_into_it() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		fixture.codec->setFill(7);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathDirect);
		TS_ASSERT_EQUALS(sequence->decodeFormat(), (OSType)kPixel32BGRA);
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 1u);
		TS_ASSERT_EQUALS(fixture.codec->preCalls()[0].destinationFormat, (uint32)kPixel32BGRA);

		TS_ASSERT_EQUALS(sequence->setMatrix(translation(3, 2)), kNoErr);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
		TS_ASSERT(!outcome.usedImageBuffer);
		TS_ASSERT(outcome.changed == Common::Rect(3, 2, 11, 6));
		TS_ASSERT_EQUALS(sequence->frameNumber(), 1);

		// the image went where the matrix puts it and nowhere else
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 3, 2), 0xFF070000u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 10, 5), 0xFF070000u | (3u << 8) | 7u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 2, 2), 0u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 11, 5), 0u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 3, 6), 0u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
		const IcmCall &call = fixture.codec->bandCalls()[0];
		TS_ASSERT(call.hasSurface);
		TS_ASSERT(call.destination == Common::Rect(3, 2, 11, 6));
		TS_ASSERT_EQUALS(call.startLine, 0);
		TS_ASSERT_EQUALS(call.stopLine, 4);
	}

	void test_the_conditions_of_a_call_tell_what_changed_since_the_last_one() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);

		// the codec is asked when the sequence is begun and again before its first frame
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 2u);
		const Common::Array<IcmCall> &bands = fixture.codec->bandCalls();
		TS_ASSERT_EQUALS(bands.size(), 2u);
		// the first frame is new in every way, the second one new in none
		TS_ASSERT((bands[0].conditions & kConditionFirstFrame) != 0);
		TS_ASSERT((bands[0].conditions & (kConditionFirstBand | kConditionLastBand)) == (kConditionFirstBand | kConditionLastBand));
		TS_ASSERT((bands[0].conditions & kConditionNewTransform) != 0);
		TS_ASSERT_EQUALS(bands[1].conditions, (uint32)(kConditionFirstBand | kConditionLastBand));
		TS_ASSERT_EQUALS(bands[0].frameNumber, 0);
		TS_ASSERT_EQUALS(bands[1].frameNumber, 1);

		// a new matrix is told to the codec, which is asked again what it wants
		TS_ASSERT_EQUALS(sequence->setMatrix(translation(1, 1)), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->preCalls().size(), 3u);
		TS_ASSERT((fixture.codec->preCalls()[2].conditions & kConditionNewTransform) != 0);
		TS_ASSERT((fixture.codec->bandCalls()[2].conditions & kConditionNewTransform) != 0);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[3].conditions, (uint32)(kConditionFirstBand | kConditionLastBand));

		// the mask, the matte, the mode and the source rectangle are told the same way
		Region mask(Common::Rect(0, 0, 4, 4));
		TS_ASSERT_EQUALS(sequence->setMask(&mask), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT((fixture.codec->bandCalls().back().conditions & kConditionNewMask) != 0);
		GraphicsMode mode;
		mode.mode = kModeBlend;
		TS_ASSERT_EQUALS(sequence->setTransferMode(mode), kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT((fixture.codec->bandCalls().back().conditions & kConditionNewTransferMode) != 0);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().back().mode, (uint16)kModeBlend);
	}

	void test_a_destination_that_the_codec_does_not_list_goes_through_a_picture_of_the_codec() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(9);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT_EQUALS(sequence->decodeFormat(), (OSType)kPixel24RGB);

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT(outcome.usedImageBuffer);
		TS_ASSERT(outcome.drew);

		// the codec wrote red, green and blue bytes into a picture of the size of the image; the
		// ICM turned them to the destination
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[0].destinationFormat, (uint32)kPixel24RGB);
		TS_ASSERT(fixture.codec->bandCalls()[0].destination == Common::Rect(8, 4));
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 0, 0), 0xFF000009u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 5, 2), 0xFF000000u | (5u << 16) | (2u << 8) | 9u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 8, 0), 0u);
	}

	void test_what_forces_a_codec_through_its_own_picture() {
		using namespace QuickTimeModernIcmSequenceTest;
		const uint32 kExtend = 1, kScale = 2, kMask = 3, kMode = 4, kMatte = 5, kOutside = 6, kCrop = 7, kOffscreen = 8, kSpecial = 9, kRotate = 10;
		for (uint32 reason = 0; reason <= kRotate; reason++) {
			SequenceFixture fixture(kVersion3_0);
			fixture.list(kPixel32BGRA);
			Region mask(Common::Rect(0, 0, 4, 4));
			Matte matte;
			GraphicsMode mode;
			mode.mode = kModeBlend;
			switch (reason) {
			case kExtend:
				fixture.codec->wants().extendWidth = 2;
				break;
			case kOffscreen:
				fixture.codec->wants().flags |= kIcmRequiresOffscreen;
				break;
			case kSpecial:
				fixture.codec->wants().flags |= kIcmWantsSpecialScaling;
				break;
			default:
				break;
			}

			DecompressionSequence *sequence = fixture.begin();
			TS_ASSERT(sequence);
			if (!sequence)
				continue;

			// the three reasons that the codec names decide when the sequence begins, the others
			// when the state changes
			const bool answered = reason == kExtend || reason == kOffscreen || reason == kSpecial;
			TS_ASSERT_EQUALS(sequence->path(), answered ? DecompressionSequence::kPathIntermediate : DecompressionSequence::kPathDirect);

			Matrix matrix;
			switch (reason) {
			case kScale:
				sequence->setMatrix(scaling(2, 1));
				break;
			case kMask:
				sequence->setMask(&mask);
				break;
			case kMode:
				sequence->setTransferMode(mode);
				break;
			case kMatte:
				matte.bounds = Common::Rect(8, 4);
				matte.alpha.resize(32);
				sequence->setMatte(&matte);
				break;
			case kOutside:
				sequence->setMatrix(translation(12, 6));
				break;
			case kCrop:
				sequence->setSourceRect(Common::Rect(2, 1, 6, 3));
				break;
			case kRotate:
				matrixIdentity(matrix);
				matrix.m[0][0] = 0;
				matrix.m[1][1] = 0;
				matrix.m[0][1] = 0x10000;
				matrix.m[1][0] = -0x10000;
				sequence->setMatrix(matrix);
				break;
			default:
				break;
			}

			FrameOutcome outcome;
			const byte data[1] = {0};
			const ComponentResult result = sequence->decompressFrame(data, 1, 0, outcome);
			TSM_ASSERT_EQUALS(reason, result, (ComponentResult)kNoErr);
			TSM_ASSERT_EQUALS(reason, sequence->path(), reason == 0 ? DecompressionSequence::kPathDirect : DecompressionSequence::kPathIntermediate);
		}
	}

	void test_a_codec_that_can_do_it_is_given_the_matrix_the_mask_the_matte_and_the_mode() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion4_12);
		fixture.list(kPixel32BGRA);
		fixture.codec->wants().flags = kIcmCanScale | kIcmCanMask | kIcmCanMatte | kIcmCanTransferMode | kIcmCanSrcExtract;
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		Region mask(Common::Rect(0, 0, 4, 4));
		Matte matte;
		matte.bounds = Common::Rect(8, 4);
		matte.alpha.resize(32);
		GraphicsMode mode;
		mode.mode = kModeBlend;
		sequence->setMatrix(scaling(2, 1));
		sequence->setMask(&mask);
		sequence->setMatte(&matte);
		sequence->setTransferMode(mode);
		sequence->setSourceRect(Common::Rect(0, 0, 4, 4));

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathDirect);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
		const IcmCall &call = fixture.codec->bandCalls()[0];
		TS_ASSERT(call.source == Common::Rect(0, 0, 4, 4));
		TS_ASSERT(call.destination == Common::Rect(0, 0, 8, 8));
		TS_ASSERT_EQUALS(call.mode, (uint16)kModeBlend);
		TS_ASSERT(call.hasMask);
	}

	void test_a_frame_that_is_not_to_be_drawn_decodes_into_the_picture_and_leaves_the_destination() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(5);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathDirect);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameNoScreenUpdate, outcome), kNoErr);
		TS_ASSERT(!outcome.drew);
		TS_ASSERT(outcome.usedImageBuffer);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 0, 0), 0u);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[0].destinationFormat, (uint32)kPixel32BGRA);

		// the path of the sequence is the one of the destination all the same
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathDirect);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 0, 0), 0xFF050000u);
	}

	void test_the_picture_of_the_last_frame_is_drawn_again_on_request() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(3);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameNoScreenUpdate, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 1, 1), 0u);
		TS_ASSERT_EQUALS(sequence->decompressFrame(nullptr, 0, kFrameOnlyScreenUpdate, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 1, 1), 0xFF000000u | (1u << 16) | (1u << 8) | 3u);
		// nothing was decoded for it
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 1u);
	}

	void test_a_frame_that_must_not_go_offscreen_cannot_use_the_picture_of_the_codec() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, kFrameDontOffscreen, outcome), kCodecWouldOffscreenErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 0u);
	}

	void test_a_damaged_frame_leaves_the_destination_as_it_was() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		fixture.codec->setBandResult(kCodecBadDataErr);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kCodecBadDataErr);
		TS_ASSERT(!outcome.drew);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 0, 0), 0u);

		fixture.codec->setBandResult(kNoErr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
	}

	void test_a_matrix_that_scales_to_nothing_has_nothing_to_blit() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		Matrix matrix;
		matrixIdentity(matrix);
		matrix.m[0][0] = 0;
		sequence->setMatrix(matrix);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kCodecNothingToBlitErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls().size(), 0u);
	}

	void test_the_completion_and_the_progress_of_a_frame_reach_the_observer() {
		using namespace QuickTimeModernIcmSequenceTest;

		class Recorder : public FrameObserver {
		public:
			Recorder() : completions(0), lastResult(kNoErr), lastBits(0), progress(0), refuse(false) {}
			void frameCompleted(ComponentResult result, uint16 completion) override {
				completions++;
				lastResult = result;
				lastBits = completion;
			}
			bool frameProgress(uint32 done, uint32 total) override {
				progress++;
				return !refuse;
			}
			int completions;
			ComponentResult lastResult;
			uint16 lastBits;
			int progress;
			bool refuse;
		};

		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		Recorder recorder;
		sequence->setObserver(&recorder);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(recorder.completions, 1);
		TS_ASSERT_EQUALS(recorder.lastResult, kNoErr);
		// a codec that is not asynchronous is done with the source and the destination when the
		// call returns
		TS_ASSERT_EQUALS(recorder.lastBits, (uint16)3);
		TS_ASSERT_EQUALS(recorder.progress, 2);

		recorder.refuse = true;
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kCodecAbortErr);
		TS_ASSERT_EQUALS(recorder.completions, 2);
		TS_ASSERT_EQUALS(recorder.lastResult, kCodecAbortErr);
	}

	void test_a_frame_is_scheduled_only_on_a_codec_that_shows_frames_at_a_time() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture plain(kVersion4_12);
		plain.list(kPixel32BGRA);
		DecompressionSequence *first = plain.begin();
		TS_ASSERT(first);
		if (!first)
			return;

		FrameTime when;
		when.value = 600;
		when.scale = 600;
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(first->decompressFrame(data, 1, 0, when, outcome), kCodecCantWhenErr);
		TS_ASSERT_EQUALS(plain.codec->bandCalls().size(), 0u);

		SequenceFixture timed(kVersion4_12);
		timed.list(kPixel32BGRA);
		timed.codec->wants().flags = kIcmCanAsync | kIcmCanAsyncWhen;
		DecompressionSequence *second = timed.begin();
		TS_ASSERT(second);
		if (!second)
			return;

		TS_ASSERT_EQUALS(second->decompressFrame(data, 1, 0, when, outcome), kNoErr);
		TS_ASSERT(outcome.drew);
	}

	void test_flush_tells_the_codec_and_makes_the_next_frame_a_first_one() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->flush(), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->flushes(), 1);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT((fixture.codec->bandCalls()[1].conditions & kConditionFirstFrame) != 0);
	}

	void test_a_sequence_starts_with_normal_accuracy_and_tells_the_codec_of_a_change() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel32BGRA);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[0].accuracy, 512u);

		sequence->setAccuracy(768);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(fixture.codec->bandCalls()[1].accuracy, 768u);
		TS_ASSERT_EQUALS(fixture.codec->preCalls().back().accuracy, 768u);
	}

	void test_a_matrix_that_scales_is_applied_to_the_picture_of_the_codec() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(5);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		TS_ASSERT_EQUALS(sequence->setMatrix(scaling(2, 1)), kNoErr);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT(outcome.changed == Common::Rect(0, 0, 16, 8));

		// the codec decoded the image at its own size; every pixel became a square of four
		TS_ASSERT(fixture.codec->bandCalls()[0].destination == Common::Rect(8, 4));
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 16; x++)
				TS_ASSERT_EQUALS(pixelAt(fixture.env, x, y), 0xFF000000u | ((uint32)(x / 2) << 16) | ((uint32)(y / 2) << 8) | 5u);
		}
	}

	void test_a_mask_keeps_the_destination_outside_of_it_as_it_was() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(9);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// the destination is the port of a movie whose box starts at 10, 20: the image and the mask
		// are in those coordinates
		IcmDestination destination = fixture.env.destination();
		destination.rect = Common::Rect(10, 20, 26, 28);
		sequence->setDestination(destination);
		sequence->setMatrix(translation(12, 21));
		Region mask(Common::Rect(14, 22, 17, 24));
		sequence->setMask(&mask);

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 16; x++) {
				// the image starts at x 2, y 1 of the surface; the mask is x 4 to 6 and y 2 to 3
				// there
				const bool inside = x >= 4 && x < 7 && y >= 2 && y < 4;
				const uint32 expected = inside ? 0xFF000000u | ((uint32)(x - 2) << 16) | ((uint32)(y - 1) << 8) | 9u : 0u;
				TS_ASSERT_EQUALS(pixelAt(fixture.env, x, y), expected);
			}
		}
	}

	void test_a_matte_lets_the_picture_through_only_where_it_is_opaque() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(7);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// the picture is 8 by 4: the matte hides the left half of it, in the coordinates of the
		// picture
		Matte matte;
		matte.bounds = Common::Rect(8, 4);
		matte.alpha.resize(8 * 4);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++)
				matte.alpha[y * 8 + x] = x < 4 ? 0 : 255;
		}

		sequence->setMatte(&matte);
		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 8; x++) {
				const uint32 expected = x < 4 ? 0u : (0xFF000000u | ((uint32)x << 16) | ((uint32)y << 8) | 7u);
				TS_ASSERT_EQUALS(pixelAt(fixture.env, x, y), expected);
			}
		}

		// without the matte the whole picture is drawn
		sequence->setMatte(nullptr);
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 1, 1), 0xFF000000u | (1u << 16) | (1u << 8) | 7u);
	}

	void test_a_matrix_that_turns_the_picture_goes_through_the_inverse_mapping() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixel24RGB);
		fixture.codec->setFill(1);
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// a quarter turn: the picture of 8 by 4 becomes 4 by 8, moved to the right so that it
		// starts at x 2
		Matrix matrix;
		matrixIdentity(matrix);
		matrix.m[0][0] = 0;
		matrix.m[1][1] = 0;
		matrix.m[0][1] = 0x10000;
		matrix.m[1][0] = -0x10000;
		matrixTranslate(matrix, 6 << 16, 0);
		TS_ASSERT_EQUALS(sequence->setMatrix(matrix), kNoErr);

		FrameOutcome outcome;
		const byte data[1] = {0};
		TS_ASSERT_EQUALS(sequence->decompressFrame(data, 1, 0, outcome), kNoErr);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT(outcome.drew);
		TS_ASSERT(outcome.changed == Common::Rect(2, 0, 6, 8));
		// the top left corner of the picture went to the top right corner of the turned one
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 5, 0), 0xFF000000u | 1u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 5, 7), 0xFF000000u | (7u << 16) | 1u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 2, 0), 0xFF000000u | (3u << 8) | 1u);
		TS_ASSERT_EQUALS(pixelAt(fixture.env, 0, 0), 0u);
	}

	void test_the_formats_of_a_codec_are_ordered_by_what_the_icm_converts() {
		using namespace QuickTimeModernIcmSequenceTest;
		SequenceFixture fixture(kVersion3_0);
		fixture.list(kPixelYuvs);
		fixture.list(kPixel2vuy);
		fixture.list(kPixel24RGB);
		fixture.codec->wants().wantedPixelSize = 16;
		DecompressionSequence *sequence = fixture.begin();
		TS_ASSERT(sequence);
		if (!sequence)
			return;

		// the destination is none of them; the first that can be converted is what the codec
		// writes, the rest keep their order behind it
		const Common::Array<OSType> &formats = sequence->wants().pixelFormats;
		TS_ASSERT_EQUALS(formats.size(), 3u);
		TS_ASSERT_EQUALS(sequence->path(), DecompressionSequence::kPathIntermediate);
		TS_ASSERT_EQUALS(sequence->decodeFormat(), (OSType)kPixel24RGB);
	}

	void test_the_pixel_format_registry_of_a_release_is_its_own_table() {
		using namespace QuickTime;
		const Version old = kVersion3_0;
		const Version current = kVersion4_12;
		const Version last = kVersion5_02;
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel32Cmyk, old), 32u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel32Cmyk, current), 0u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel2vuy, old), 0u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel2vuy, current), 16u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel16BE5551, old), 0u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel16BE5551, last), 16u);
		// the others are the same everywhere
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel32BGRA, old), 32u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel24BGR, last), 24u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixel8Gray, last), 8u);
		TS_ASSERT_EQUALS(QuickTimeModern::pixelFormatDepth(QuickTimeModern::kPixelYvu9, last), 0u);
	}
};
