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


class QuickTimeModernIcmTestSuite : public CxxTest::TestSuite {
public:
	void test_the_decoders_of_every_release_are_registered_as_image_codecs() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		TS_ASSERT_EQUALS(registerModernCodecs(env.components, env.version), 18u);
		TS_ASSERT_EQUALS(env.components.count(ComponentDescription(kImageCodecComponentType, 0, 0)), 18u);
		TS_ASSERT_EQUALS(env.components.count(ComponentDescription(MKTAG('d', 'c', 'm', 'p'), 0, 0)), 0u);

		const OSType formats[15] = {MKTAG('c', 'v', 'i', 'd'), MKTAG('r', 'p', 'z', 'a'), MKTAG('r', 'l', 'e', ' '), MKTAG('s', 'm', 'c', ' '),
			MKTAG('r', 'a', 'w', ' '), MKTAG('m', 's', 'v', 'c'), MKTAG('f', 'l', 'i', 'c'), MKTAG('y', 'u', 'v', '2'), MKTAG('j', 'p', 'e', 'g'),
			MKTAG('S', 'V', 'Q', '1'), MKTAG('I', 'V', '4', '1'), MKTAG('h', '2', '6', '3'), MKTAG('m', 'j', 'p', 'a'), MKTAG('m', 'j', 'p', 'b'),
			MKTAG('W', 'R', 'L', 'E')};
		const uint16 speeds[15] = {186, 117, 269, 72, 392, 199, 200, 200, 400, 350, 100, 50, 400, 400, 200};
		for (uint i = 0; i < 15; i++) {
			CodecCandidate candidate;
			TS_ASSERT_EQUALS(env.icm.selectCodec(formats[i], 0, candidate), kNoErr);
			TS_ASSERT_EQUALS(candidate.score, (uint32)speeds[i]);
		}
	}

	void test_the_lowest_speed_wins_and_the_first_of_equal_speeds() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		const ComponentID slow = env.add(new IcmFakeCodec(300));
		const ComponentID fast = env.add(new IcmFakeCodec(100));
		const ComponentID same = env.add(new IcmFakeCodec(100));
		const ComponentID middle = env.add(new IcmFakeCodec(200));
		TS_ASSERT(slow && fast && same && middle);

		CodecCandidate candidate;
		TS_ASSERT_EQUALS(env.icm.selectCodec(kFakeFormat, 0, candidate), kNoErr);
		TS_ASSERT_EQUALS(candidate.component, fast);
		TS_ASSERT_EQUALS(candidate.score, 100u);
	}

	void test_the_candidates_are_the_components_of_the_format_that_answer_the_codec_info() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		IcmFakeCodec *silent = new IcmFakeCodec(10);
		silent->setInfoResult(kBadComponentSelector);
		env.add(silent);
		env.add(new IcmFakeCodec(50), 0, MKTAG('o', 't', 'h', 'r'));
		const ComponentID good = env.add(new IcmFakeCodec(400));

		Common::Array<CodecCandidate> list;
		TS_ASSERT_EQUALS(env.icm.buildCandidates(kFakeFormat, list), kNoErr);
		TS_ASSERT_EQUALS(list.size(), 1u);
		TS_ASSERT_EQUALS(list[0].component, good);

		CodecCandidate candidate;
		TS_ASSERT_EQUALS(env.icm.selectCodec(MKTAG('n', 'o', 'n', 'e'), 0, candidate), kNoCodecErr);
	}

	void test_the_component_flags_must_share_a_bit_with_the_mask() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		const ComponentID plain = env.add(new IcmFakeCodec(100), 0x1);
		const ComponentID special = env.add(new IcmFakeCodec(500), 0x6);

		CodecCandidate candidate;
		TS_ASSERT_EQUALS(env.icm.selectCodec(kFakeFormat, 0, candidate), kNoErr);
		TS_ASSERT_EQUALS(candidate.component, plain);
		// one bit in common is enough, and a mask that no component meets leaves none
		TS_ASSERT_EQUALS(env.icm.selectCodec(kFakeFormat, 0x2, candidate), kNoErr);
		TS_ASSERT_EQUALS(candidate.component, special);
		TS_ASSERT_EQUALS(env.icm.selectCodec(kFakeFormat, 0x7, candidate), kNoErr);
		TS_ASSERT_EQUALS(candidate.component, plain);
		TS_ASSERT_EQUALS(env.icm.selectCodec(kFakeFormat, 0x8, candidate), kNoCodecErr);
	}

	void test_a_rejected_candidate_is_passed_over_until_the_list_is_reset() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		const ComponentID fast = env.add(new IcmFakeCodec(100));
		const ComponentID slow = env.add(new IcmFakeCodec(200));

		Common::Array<CodecCandidate> list;
		TS_ASSERT_EQUALS(env.icm.buildCandidates(kFakeFormat, list), kNoErr);
		const Common::Array<ComponentID> noPreference;
		uint winner = 9;
		TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, noPreference, winner), kNoErr);
		TS_ASSERT_EQUALS(list[winner].component, fast);

		list[winner].rejected = true;
		TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, noPreference, winner), kNoErr);
		TS_ASSERT_EQUALS(list[winner].component, slow);

		list[winner].rejected = true;
		TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, noPreference, winner), kNoCodecErr);

		TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, kSelectResetRejected, noPreference, winner), kNoErr);
		TS_ASSERT_EQUALS(list[winner].component, fast);
		TS_ASSERT(!list[0].rejected && !list[1].rejected);
	}

	void test_the_codecs_that_the_user_prefers_win_only_in_the_release_that_has_them() {
		using namespace QuickTimeModernIcmTest;
		const Version versions[3] = {kVersion3_0, kVersion4_12, kVersion5_02};
		for (uint v = 0; v < 3; v++) {
			IcmEnv env(versions[v]);
			const ComponentID fast = env.add(new IcmFakeCodec(100));
			const ComponentID middle = env.add(new IcmFakeCodec(200));
			const ComponentID slow = env.add(new IcmFakeCodec(300));

			Common::Array<CodecCandidate> list;
			TS_ASSERT_EQUALS(env.icm.buildCandidates(kFakeFormat, list), kNoErr);
			Common::Array<ComponentID> preferred;
			preferred.push_back(slow);
			preferred.push_back(middle);

			uint winner = 0;
			TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, preferred, winner), kNoErr);
			TS_ASSERT_EQUALS(list[winner].component, versions[v] == kVersion5_02 ? slow : fast);

			// the preferred codec that is the fastest of all leaves the choice alone
			preferred.clear();
			preferred.push_back(fast);
			preferred.push_back(slow);
			TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, preferred, winner), kNoErr);
			TS_ASSERT_EQUALS(list[winner].component, fast);

			// one that is rejected or not a candidate is skipped for the next one
			list[2].rejected = true;
			preferred.clear();
			preferred.push_back(slow);
			preferred.push_back(middle);
			TS_ASSERT_EQUALS(env.icm.selectFromList(list, 0, 0, preferred, winner), kNoErr);
			TS_ASSERT_EQUALS(list[winner].component, versions[v] == kVersion5_02 ? middle : fast);
		}
	}

	void test_a_sequence_uses_the_codec_that_the_caller_names() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		IcmFakeCodec *fastCodec = new IcmFakeCodec(100);
		IcmFakeCodec *slowCodec = new IcmFakeCodec(900);
		fastCodec->wants().pixelFormats.push_back(kPixel32BGRA);
		slowCodec->wants().pixelFormats.push_back(kPixel32BGRA);
		const ComponentID fast = env.add(fastCodec);
		const ComponentID slow = env.add(slowCodec);
		const SampleDescription description = fakeDescription(8, 4);

		ComponentResult error = kInvalidComponentID;
		Common::ScopedPtr<DecompressionSequence> chosen(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		TS_ASSERT_EQUALS(error, kNoErr);
		TS_ASSERT(chosen);
		if (chosen)
			TS_ASSERT_EQUALS(chosen->codec(), fast);

		Common::ScopedPtr<DecompressionSequence> named(env.icm.beginSequence(description, env.destination(), env.compositor, slow, error));
		TS_ASSERT_EQUALS(error, kNoErr);
		TS_ASSERT(named);
		if (named)
			TS_ASSERT_EQUALS(named->codec(), slow);

		// a component of another format is no codec of the description
		const ComponentID other = env.add(new IcmFakeCodec(1), 0, MKTAG('o', 't', 'h', 'r'));
		Common::ScopedPtr<DecompressionSequence> wrong(env.icm.beginSequence(description, env.destination(), env.compositor, other, error));
		TS_ASSERT_EQUALS(error, kNoCodecErr);
		TS_ASSERT(!wrong);
	}

	void test_a_description_that_no_codec_decodes_is_an_error() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion4_12);
		ComponentResult error = kNoErr;
		const SampleDescription description = fakeDescription(8, 4, 32, MKTAG('n', 'o', 'n', 'e'));
		TS_ASSERT(!env.icm.beginSequence(description, env.destination(), env.compositor, error));
		TS_ASSERT_EQUALS(error, kNoCodecErr);
	}

	void test_a_codec_that_refuses_to_negotiate_gives_way_to_the_next_one() {
		using namespace QuickTimeModernIcmTest;
		IcmEnv env(kVersion3_0);
		IcmFakeCodec *fastCodec = new IcmFakeCodec(100);
		IcmFakeCodec *slowCodec = new IcmFakeCodec(200);
		fastCodec->setPreResult(kCodecUnimpErr);
		fastCodec->wants().pixelFormats.push_back(kPixel32BGRA);
		slowCodec->wants().pixelFormats.push_back(kPixel32BGRA);
		env.add(fastCodec);
		const ComponentID slow = env.add(slowCodec);
		const SampleDescription description = fakeDescription(8, 4);

		ComponentResult error = kNoErr;
		Common::ScopedPtr<DecompressionSequence> sequence(env.icm.beginSequence(description, env.destination(), env.compositor, error));
		TS_ASSERT_EQUALS(error, kNoErr);
		TS_ASSERT(sequence);
		if (sequence)
			TS_ASSERT_EQUALS(sequence->codec(), slow);

		// the only codec has no one to give way to: its error is the answer
		IcmEnv alone(kVersion3_0);
		IcmFakeCodec *only = new IcmFakeCodec(100);
		only->setPreResult(kCodecUnimpErr);
		alone.add(only);
		TS_ASSERT(!alone.icm.beginSequence(description, alone.destination(), alone.compositor, error));
		TS_ASSERT_EQUALS(error, kCodecUnimpErr);
	}
};
