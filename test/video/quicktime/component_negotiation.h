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

#include "video/quicktime/component/legacy_manager.h"
#include "video/quicktime/component/modern_manager.h"
#include "video/quicktime/component/negotiation.h"

#include "test/video/quicktime/component_helpers.h"


namespace QuickTimeTestComponent {

using namespace QuickTime;

inline ComponentID addCodec(ComponentManager &manager, FakeDecompressor &codec, const char *format, const char *manufacturer) {
	return manager.registerComponent(ComponentDescription(tag("dcmp"), tag(format), tag(manufacturer)), ComponentInfo(), &codec);
}

inline ComponentID addTyped(ComponentManager &manager, DecompressorComponent &codec, const char *format, const char *manufacturer) {
	return manager.registerComponent(ComponentDescription(tag("dcmp"), tag(format), tag(manufacturer)), ComponentInfo(), &codec);
}

inline DecompressRequest bitmapRequest() {
	DecompressRequest request;
	request.outputType = kOutputBitmap;
	request.sourceRect = Common::Rect(0, 0, 160, 120);
	request.width = 160;
	request.height = 120;
	request.depth = 24;
	return request;
}

// a decompressor written against the typed base of the codecs: the negotiation reaches it through
// its dispatch
class TypedDecoder : public DecompressorComponent {
public:
	TypedDecoder(OutputType output, uint16 speed) : outputType(output), decompressionSpeed(speed), busyCount(0), infoCalls(0), preCalls(0), lastBitmapType(0) {}

	ComponentResult getCodecInfo(CodecInfo &info) override {
		++infoCalls;
		info.decompressionSpeed = decompressionSpeed;
		return kNoErr;
	}

	ComponentResult preDecompress(const DecompressRequest &request, CodecCapabilities &capabilities) override {
		++preCalls;
		lastBitmapType = request.bitmapType;
		capabilities.outputType = outputType;
		capabilities.wantedPixelSize = 16;
		return kNoErr;
	}

	ComponentResult decompressBand(const DecompressRequest &request) override { return kNoErr; }
	ComponentResult busy() override { return busyCount-- > 0 ? 1 : kNoErr; }

	OutputType outputType;
	uint16 decompressionSpeed;
	int busyCount;
	int infoCalls;
	int preCalls;
	uint8 lastBitmapType;
};

class ScriptedProbe : public DecompressorProbe {
public:
	ScriptedProbe() : infoCalls(0), preCalls(0), busyCalls(0), busyAnswers(0) {}

	ComponentResult getCodecInfo(ComponentInstance *instance, CodecInfo &info) override {
		++infoCalls;
		info.decompressionSpeed = 77;
		return kNoErr;
	}

	ComponentResult preDecompress(ComponentInstance *instance, const DecompressRequest &request, CodecCapabilities &capabilities) override {
		++preCalls;
		capabilities.outputType = kOutputRaw;
		capabilities.wantedPixelSize = 24;
		return kNoErr;
	}

	ComponentResult busy(ComponentInstance *instance) override {
		++busyCalls;
		return busyAnswers-- > 0 ? 1 : kNoErr;
	}

	int infoCalls;
	int preCalls;
	int busyCalls;
	int busyAnswers;
};

} // End of namespace QuickTimeTestComponent

class QuickTimeComponentNegotiationTestSuite : public CxxTest::TestSuite {
public:
	void test_a_single_candidate_wins_and_stays_open() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor codec(kOutputBitmap, 186);
		codec.capabilities.wantedPixelSize = 16;
		codec.capabilities.bandMinimum = 8;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID id = addCodec(m, codec, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, id);
		TS_ASSERT(choice.instance != nullptr);
		TS_ASSERT_EQUALS(Component::componentOf(choice.instance), id);
		TS_ASSERT_EQUALS(choice.info.decompressionSpeed, 186);
		TS_ASSERT_EQUALS(choice.capabilities.wantedPixelSize, 16);
		TS_ASSERT_EQUALS(choice.capabilities.bandMinimum, 8);
		TS_ASSERT_EQUALS(choice.outputType, kOutputBitmap);
		TS_ASSERT_EQUALS(choice.stickyError, kNoErr);
		TS_ASSERT_EQUALS(codec.opens, 1);
		TS_ASSERT_EQUALS(codec.closes, 0);
		TS_ASSERT_EQUALS(m.countInstances(id), 1u);
		TS_ASSERT_EQUALS(codec.infoCalls, 1);
		TS_ASSERT_EQUALS(codec.preCalls, 1);
	}

	void test_no_candidate_answers_cant_open_handler() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor other(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, other, "rpza", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kCantOpenHandler);
		TS_ASSERT_EQUALS(choice.component, 0u);
		TS_ASSERT(choice.instance == nullptr);
		TS_ASSERT_EQUALS(other.opens, 0); // only the format of the description competes
	}

	void test_output_type_beats_speed() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor rawFast(kOutputRaw, 10);
		FakeDecompressor bitmapSlow(kOutputBitmap, 500);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, rawFast, "cvid", "BROD");
		ComponentID slow = addCodec(m, bitmapSlow, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, slow);
		TS_ASSERT_EQUALS(rawFast.closes, 1);
		TS_ASSERT_EQUALS(bitmapSlow.closes, 0);
	}

	void test_the_faster_codec_wins_among_equal_output_types() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor slow(kOutputBitmap, 200);
		FakeDecompressor fast(kOutputBitmap, 50);
		FakeDecompressor medium(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, slow, "cvid", "BROD");
		addCodec(m, medium, "cvid", "appl");
		ComponentID fastId = addCodec(m, fast, "cvid", "zzzz");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, fastId);
		TS_ASSERT_EQUALS(slow.liveInstances, 0);
		TS_ASSERT_EQUALS(medium.liveInstances, 0);
		TS_ASSERT_EQUALS(fast.liveInstances, 1);
	}

	void test_speed_zero_is_the_slowest_class() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor unspecified(kOutputBitmap, 0);
		FakeDecompressor slowest(kOutputBitmap, 65535);
		FakeDecompressor a(kOutputBitmap, 0);
		FakeDecompressor b(kOutputBitmap, 0);

		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, unspecified, "cvid", "BROD"); // sorts first, so it would win a tie
		ComponentID id = addCodec(m, slowest, "cvid", "appl");
		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, id); // 65535 is faster than 0x10000
		TS_ASSERT_EQUALS(unspecified.liveInstances, 0);

		// two of them tie, the first of the registry stays
		QuickTimeLegacy::ComponentManager n(kVersion2_12);
		ComponentID first = addCodec(n, a, "cvid", "BROD");
		addCodec(n, b, "cvid", "appl");
		DecompressorChoice other;
		TS_ASSERT_EQUALS(findBestDecompressor(n, kVersion2_12, tag("cvid"), 7, bitmapRequest(), other), kNoErr);
		TS_ASSERT_EQUALS(other.component, first);
	}

	void test_a_tie_keeps_the_first_component_of_the_registry() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor late(kOutputBitmap, 100);
		FakeDecompressor early(kOutputBitmap, 100);
		FakeDecompressor last(kOutputBitmap, 100);
		// registered in the opposite order of the registry: 'BROD' < 'appl' < 'zzzz'
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, last, "cvid", "zzzz");
		addCodec(m, late, "cvid", "appl");
		ComponentID firstId = addCodec(m, early, "cvid", "BROD");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, firstId);
		TS_ASSERT_EQUALS(early.liveInstances, 1);
		TS_ASSERT_EQUALS(late.liveInstances, 0);
		TS_ASSERT_EQUALS(late.closes, 1);
		TS_ASSERT_EQUALS(last.liveInstances, 0);
	}

	void test_the_signed_order_decides_the_ties_of_the_legacy_registry() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor legacyHigh(kOutputBitmap, 100);
		FakeDecompressor legacyPlain(kOutputBitmap, 100);
		FakeDecompressor modernHigh(kOutputBitmap, 100);
		FakeDecompressor modernPlain(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager legacy(kVersion2_12);
		QuickTimeModern::ComponentManager modern(kVersion4_12);

		addCodec(legacy, legacyPlain, "cvid", "appl");
		ComponentID legacyHighId = legacy.registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), 0xA9000000u), ComponentInfo(), &legacyHigh);
		ComponentID modernPlainId = addCodec(modern, modernPlain, "cvid", "appl");
		modern.registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), 0xA9000000u), ComponentInfo(), &modernHigh);

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(legacy, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, legacyHighId); // negative as a signed number: first
		DecompressorChoice other;
		TS_ASSERT_EQUALS(findBestDecompressor(modern, kVersion4_12, tag("cvid"), 7, bitmapRequest(), other), kNoErr);
		TS_ASSERT_EQUALS(other.component, modernPlainId);
	}

	void test_a_twin_of_a_registered_codec_wins_the_tie_only_in_1_1() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// 1.1 links the later registration in front of the equal one, 2.01 and 2.12 behind it
		const Version versions[3] = {kVersion1_1, kVersion2_01, kVersion2_12};
		for (uint v = 0; v < 3; ++v) {
			FakeDecompressor builtIn(kOutputBitmap, 100);
			FakeDecompressor twin(kOutputBitmap, 100);
			QuickTimeLegacy::ComponentManager m(versions[v]);
			ComponentID builtInId = addCodec(m, builtIn, "cvid", "appl");
			ComponentID twinId = addCodec(m, twin, "cvid", "appl");

			DecompressorChoice choice;
			TS_ASSERT_EQUALS(findBestDecompressor(m, versions[v], tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
			TS_ASSERT_EQUALS(choice.component, versions[v] == kVersion1_1 ? twinId : builtInId);
		}
	}

	void test_the_explorer_scenario() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// built-in A (BITMAP 100) and B (RAW 400), then a game component (BITMAP 50) that outruns
		// both
		FakeDecompressor a(kOutputBitmap, 100);
		FakeDecompressor b(kOutputRaw, 400);
		FakeDecompressor game(kOutputBitmap, 50);
		FakeDecompressor slowGame(kOutputBitmap, 150);
		FakeDecompressor rawGame(kOutputRaw, 1);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID aId = addCodec(m, a, "cvid", "appl");
		addCodec(m, b, "cvid", "zzzz");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, aId);
		m.close(choice.instance);

		ComponentID gameId = addCodec(m, game, "cvid", "BB  ");
		DecompressorChoice second;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), second), kNoErr);
		TS_ASSERT_EQUALS(second.component, gameId);

		// a game component that is slower or only writes raw pixels does not win
		addCodec(m, slowGame, "cvid", "AAAA");
		addCodec(m, rawGame, "cvid", "AAAB");
		m.close(second.instance);
		DecompressorChoice third;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), third), kNoErr);
		TS_ASSERT_EQUALS(third.component, gameId);
		TS_ASSERT_EQUALS(slowGame.liveInstances, 0);
		TS_ASSERT_EQUALS(rawGame.liveInstances, 0);
	}

	void test_candidates_that_fail_are_closed_and_skipped() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor noInfo(kOutputBitmap, 1);
		noInfo.infoResult = -1;
		FakeDecompressor noCapabilities(kOutputBitmap, 1);
		noCapabilities.preResult = -2;
		FakeDecompressor good(kOutputRaw, 500);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, noInfo, "cvid", "AAAA");
		addCodec(m, noCapabilities, "cvid", "BBBB");
		ComponentID goodId = addCodec(m, good, "cvid", "CCCC");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, goodId);
		TS_ASSERT_EQUALS(noInfo.closes, 1);
		TS_ASSERT_EQUALS(noInfo.preCalls, 0);
		TS_ASSERT_EQUALS(noCapabilities.closes, 1);
		TS_ASSERT_EQUALS(noCapabilities.preCalls, 1);
	}

	void test_the_codec_condition_error_does_not_disqualify() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor conditional(kOutputBitmap, 100);
		conditional.preResult = kCodecConditionErr;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID id = addCodec(m, conditional, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, id);
	}

	void test_only_failing_candidates_answer_cant_open_handler() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor refusing(kOutputBitmap, 1);
		refusing.infoResult = -1;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, refusing, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kCantOpenHandler);
		TS_ASSERT_EQUALS(refusing.liveInstances, 0);
	}

	void test_a_component_that_does_not_open_is_skipped() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		QuickTimeTestComponent::RecordingComponent refusing;
		refusing.openResult = -108;
		FakeDecompressor good(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		m.registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("AAAA")), ComponentInfo(), &refusing);
		ComponentID goodId = addCodec(m, good, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, goodId);
		TS_ASSERT_EQUALS(refusing.opens, 1);
		TS_ASSERT_EQUALS(refusing.closes, 1);
	}

	void test_hardware_output_is_never_chosen() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor hardware(kOutputHardware, 50);
		FakeDecompressor bitmap(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID hardwareId = addCodec(m, hardware, "cvid", "BROD");
		addCodec(m, bitmap, "cvid", "appl");

		// the codec that claims hardware competes as a bitmap writer, so the faster one wins, and
		// the frames are not written to hardware
		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, hardwareId);
		TS_ASSERT_EQUALS(choice.capabilities.outputType, kOutputHardware);
		TS_ASSERT_EQUALS(choice.outputType, kOutputBitmap);
		TS_ASSERT_EQUALS(bitmap.liveInstances, 0);
	}

	void test_the_request_tells_the_codec_what_the_display_wants() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor codec(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addCodec(m, codec, "cvid", "appl");

		DecompressorChoice choice;
		DecompressRequest request = bitmapRequest();
		request.frameNumber = 5;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, request, choice), kNoErr);
		TS_ASSERT_EQUALS(codec.lastRequest.bitmapType, 7);
		TS_ASSERT_EQUALS(codec.lastRequest.outputType, kOutputBitmap);
		TS_ASSERT_EQUALS(codec.lastRequest.frameNumber, 5);
		TS_ASSERT_EQUALS(codec.lastRequest.sourceRect.width(), 160);
		m.close(choice.instance);

		// a display without a bitmap type is written by the engine
		DecompressorChoice raw;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 0, request, raw), kNoErr);
		TS_ASSERT_EQUALS(codec.lastRequest.bitmapType, 0);
		TS_ASSERT_EQUALS(codec.lastRequest.outputType, kOutputRaw);
		m.close(raw.instance);

		// hardware is not offered even when the caller asks for it
		DecompressorChoice noHardware;
		request.outputType = kOutputHardware;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, request, noHardware), kNoErr);
		TS_ASSERT_EQUALS(codec.lastRequest.outputType, kOutputBitmap);
	}

	void test_busy_is_polled_on_the_codec_that_the_description_holds() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// 2.01 and later wait for the codec of the description; 1.1 waits for each candidate
		const Version versions[] = {kVersion1_1, kVersion2_01, kVersion2_12};
		for (uint v = 0; v < 3; ++v) {
			FakeDecompressor held(kOutputRaw, 100);
			FakeDecompressor rival(kOutputBitmap, 100);
			QuickTimeLegacy::ComponentManager m(versions[v]);
			held.busyCount = 3;
			rival.busyCount = 2;
			ComponentID heldId = addCodec(m, held, "cvid", "BROD");
			addCodec(m, rival, "cvid", "appl");

			DecompressorChoice choice;
			choice.component = heldId;
			choice.instance = m.open(heldId);
			TS_ASSERT_EQUALS(findBestDecompressor(m, versions[v], tag("cvid"), 7, bitmapRequest(), choice), kNoErr);

			if (versions[v] == kVersion1_1) {
				TS_ASSERT_EQUALS(held.busyPolls, 4);  // the candidate itself: three busy answers and the idle one
				TS_ASSERT_EQUALS(rival.busyPolls, 3);
			} else {
				TS_ASSERT_EQUALS(held.busyPolls, 5);  // once for each candidate, the held codec every time
				TS_ASSERT_EQUALS(rival.busyPolls, 0);
			}

			// the rival writes bitmaps, so the held raw codec lost and was closed
			TS_ASSERT_EQUALS(held.closes, 1);
			TS_ASSERT_EQUALS(held.opens, 1); // reused, not opened again
			TS_ASSERT_EQUALS(Component::componentOf(choice.instance) == heldId, false);
		}
	}

	void test_the_held_codec_is_kept_when_it_wins() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor held(kOutputBitmap, 50);
		FakeDecompressor rival(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID heldId = addCodec(m, held, "cvid", "appl");
		addCodec(m, rival, "cvid", "zzzz");

		DecompressorChoice choice;
		choice.component = heldId;
		choice.instance = m.open(heldId);
		ComponentInstance *before = choice.instance;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, heldId);
		TS_ASSERT(choice.instance == before);
		TS_ASSERT_EQUALS(held.opens, 1);
		TS_ASSERT_EQUALS(held.closes, 0);
		TS_ASSERT_EQUALS(rival.liveInstances, 0);
		TS_ASSERT_EQUALS(m.countInstances(heldId), 1u);
	}

	void test_the_held_codec_that_does_not_compete_is_released() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor other(kOutputBitmap, 100);
		FakeDecompressor candidate(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID otherId = addCodec(m, other, "rpza", "appl");
		ComponentID candidateId = addCodec(m, candidate, "cvid", "appl");

		DecompressorChoice choice;
		choice.component = otherId;
		choice.instance = m.open(otherId);
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, candidateId);
		TS_ASSERT_EQUALS(other.liveInstances, 0);
	}

	void test_a_failing_negotiation_lets_go_of_nothing_it_did_not_open() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor held(kOutputBitmap, 100);
		held.preResult = -1;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID heldId = addCodec(m, held, "cvid", "appl");

		DecompressorChoice choice;
		choice.component = heldId;
		choice.instance = m.open(heldId);
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kCantOpenHandler);
		// the held codec failed the negotiation: it is closed and the description holds nothing
		TS_ASSERT_EQUALS(held.liveInstances, 0);
		TS_ASSERT_EQUALS(choice.component, 0u);
		TS_ASSERT(choice.instance == nullptr);
	}

	void test_an_invalid_output_type_raises_the_movie_error() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor valid(kOutputBitmap, 100);
		FakeDecompressor broken(kOutputBitmap, 1);
		broken.capabilities.outputType = (OutputType)0; // not RAW, BITMAP or HARDWARE
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID validId = addCodec(m, valid, "cvid", "BROD");
		addCodec(m, broken, "cvid", "appl");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, validId); // the current codec stays
		TS_ASSERT_EQUALS(choice.stickyError, kCodecInternalError);
		TS_ASSERT_EQUALS(broken.liveInstances, 0);
	}

	void test_the_ranking_of_two_decompressors() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		// the same output type goes by speed, the candidate has to be faster
		TS_ASSERT_EQUALS(compareDecompressors(kOutputRaw, 100, kOutputRaw, 99), kTakeCandidateCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputRaw, 100, kOutputRaw, 100), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputRaw, 100, kOutputRaw, 101), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 0, kOutputBitmap, 1), kTakeCandidateCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 1, kOutputBitmap, 0), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 0, kOutputBitmap, 0), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputHardware, 7, kOutputHardware, 6), kTakeCandidateCodec);

		// a higher output type wins whatever the speeds are
		TS_ASSERT_EQUALS(compareDecompressors(kOutputRaw, 1, kOutputBitmap, 65535), kTakeCandidateCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputRaw, 1, kOutputHardware, 0), kTakeCandidateCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 1, kOutputHardware, 0), kTakeCandidateCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 65535, kOutputRaw, 1), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputHardware, 65535, kOutputRaw, 1), kKeepCurrentCodec);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputHardware, 65535, kOutputBitmap, 1), kKeepCurrentCodec);

		// anything else is an internal error and keeps the current codec
		TS_ASSERT_EQUALS(compareDecompressors(0, 1, kOutputBitmap, 1), kInvalidOutputType);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 1, 4, 1), kInvalidOutputType);
		TS_ASSERT_EQUALS(compareDecompressors(kOutputBitmap, 1, 0, 1), kInvalidOutputType);
	}

	void test_typed_decompressors_of_the_codecs_take_part() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		TypedDecoder raw(kOutputRaw, 10);
		TypedDecoder bitmap(kOutputBitmap, 300);
		TypedDecoder faster(kOutputBitmap, 200);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		addTyped(m, raw, "cvid", "BROD");
		addTyped(m, bitmap, "cvid", "appl");
		ComponentID winner = addTyped(m, faster, "cvid", "zzzz");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 9, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, winner);
		TS_ASSERT_EQUALS(choice.info.decompressionSpeed, 200);
		TS_ASSERT_EQUALS(choice.capabilities.wantedPixelSize, 16);
		TS_ASSERT_EQUALS(faster.lastBitmapType, 9);
		TS_ASSERT_EQUALS(raw.infoCalls, 1);
		TS_ASSERT_EQUALS(m.countInstances(winner), 1u);

		// the busy answer of a typed decompressor is polled too
		faster.busyCount = 4;
		DecompressorChoice second;
		second.component = choice.component;
		second.instance = choice.instance;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 9, bitmapRequest(), second), kNoErr);
		TS_ASSERT_EQUALS(faster.busyCount, -1 - 1 - 1); // four busy answers, then one idle poll for each of the other two candidates
		TS_ASSERT_EQUALS(second.component, winner);
	}

	void test_the_probe_can_be_replaced() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		QuickTimeTestComponent::RecordingComponent plain; // does not speak the selectors: only the probe does
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID id = m.registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl")), ComponentInfo(), &plain);

		ScriptedProbe probe;
		probe.busyAnswers = 2;
		DecompressorChoice choice;
		choice.component = id;
		choice.instance = m.open(id);
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice, &probe), kNoErr);
		TS_ASSERT_EQUALS(probe.infoCalls, 1);
		TS_ASSERT_EQUALS(probe.preCalls, 1);
		TS_ASSERT_EQUALS(probe.busyCalls, 3);
		TS_ASSERT_EQUALS(choice.component, id);
		TS_ASSERT_EQUALS(choice.info.decompressionSpeed, 77);
		TS_ASSERT_EQUALS(choice.capabilities.wantedPixelSize, 24);
		TS_ASSERT_EQUALS(choice.outputType, kOutputRaw);
		TS_ASSERT_EQUALS(plain.dispatches, 0);
	}

	void test_a_component_without_the_busy_selector_is_never_busy() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		QuickTimeTestComponent::RecordingComponent plain;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID id = m.registerComponent(ComponentDescription(tag("dcmp"), tag("cvid"), tag("appl")), ComponentInfo(), &plain);
		ComponentInstance *instance = m.open(id);

		SelectorProbe probe(m);
		TS_ASSERT_EQUALS(probe.busy(instance), kNoErr); // the component answers a bad selector for 7
		m.close(instance);
		TS_ASSERT_EQUALS(probe.busy(instance), kBadComponentInstance);
	}

	void test_a_codec_that_never_goes_idle_does_not_hang_the_host() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor held(kOutputBitmap, 100);
		held.busyCount = 0x7FFFFFFF;
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID id = addCodec(m, held, "cvid", "appl");

		DecompressorChoice choice;
		choice.component = id;
		choice.instance = m.open(id);
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT(held.busyPolls > 1000);
	}

	void test_the_negotiation_works_with_both_managers() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor a(kOutputRaw, 10);
		FakeDecompressor b(kOutputBitmap, 10);
		QuickTimeModern::ComponentManager m(kVersion4_12);
		addCodec(m, a, "cvid", "appl");
		ComponentID bId = addCodec(m, b, "cvid", "zzzz");

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion4_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, bId);
	}

	void test_a_captured_decompressor_does_not_compete() {
		QUICKTIME_COMPONENT_TEST_SCOPE;
		FakeDecompressor fast(kOutputBitmap, 10);
		FakeDecompressor slow(kOutputBitmap, 100);
		QuickTimeLegacy::ComponentManager m(kVersion2_12);
		ComponentID fastId = addCodec(m, fast, "cvid", "BROD");
		ComponentID slowId = addCodec(m, slow, "cvid", "appl");
		m.capture(fastId, slowId);

		DecompressorChoice choice;
		TS_ASSERT_EQUALS(findBestDecompressor(m, kVersion2_12, tag("cvid"), 7, bitmapRequest(), choice), kNoErr);
		TS_ASSERT_EQUALS(choice.component, slowId);
		TS_ASSERT_EQUALS(fast.opens, 0);
	}
};
