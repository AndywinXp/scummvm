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

#include "test/video/quicktime/modern_sprite_support.h"
#include "test/video/quicktime/modern_wired_support.h"
#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/wired_system.h"

// The actions of the movie (volume, rate, looping, time, selection, language, the stack of times) and the
// system actions (Case, While, the URL, the lines of text, an event sent to a sprite, a compressed list,
// the keys). Every action is run by the engine, with the values that its parameters hold, in the three
// releases; the answers are the ones that the controller and the host get in the original.

class QuickTimeModernWiredMovieTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::ActionListBuilder ActionListBuilder;
	typedef QuickTimeModernWiredTest::RecordingHandler RecordingHandler;
	typedef QuickTimeModernWiredTest::RecordingHost RecordingHost;
	typedef QuickTimeModernWiredTest::WiredRig Rig;
	typedef QuickTimeModern::WiredContext WiredContext;
	typedef QuickTimeModern::WiredTarget WiredTarget;
	typedef QuickTimeModern::WiredAtom WiredAtom;

	enum {
		kInvalidMedia = -2008,
		kParamErr = -50,
		kTrackNotInMovie = -2030
	};

	static QuickTime::ComponentResult run(Rig &rig, ActionListBuilder &actions, WiredAtom action, const WiredTarget &target = WiredTarget()) {
		WiredContext context(*rig.movie->wired(), nullptr, target);
		return rig.movie->wired()->runAction(context, actions.list(), action);
	}

	static QuickTime::ComponentResult runCode(Rig &rig, int32 code) {
		ActionListBuilder actions;
		return run(rig, actions, actions.action(code));
	}

	static QuickTime::ComponentResult runWith(Rig &rig, int32 code, const QuickTimeModernWiredTest::Bytes &first) {
		ActionListBuilder actions;
		const WiredAtom action = actions.action(code);
		actions.parameter(action, 1, first);
		return run(rig, actions, action);
	}

	static QuickTime::ComponentResult runWith(Rig &rig, int32 code, const QuickTimeModernWiredTest::Bytes &first, const QuickTimeModernWiredTest::Bytes &second) {
		ActionListBuilder actions;
		const WiredAtom action = actions.action(code);
		actions.parameter(action, 1, first);
		actions.parameter(action, 2, second);
		return run(rig, actions, action);
	}

	static Rig *start(QuickTime::Version version) {
		Rig *rig = new Rig(version);
		rig->movie->enableWiredActions(true);
		rig->movie->setActive(true);
		return rig;
	}

	typedef QuickTimeModernWiredTest::Bytes Bytes;

	static Bytes be32(uint32 value) { return QuickTimeModernWiredTest::be32(value); }

	static void at(Rig &rig, QuickTime::TimeValue time) { rig.movie->setCurrentTime(time); }

	static byte flag(Rig &rig, int16 action) {
		byte value = 0xEE;
		rig.movie->wiredController()->doAction(action, &value);
		return value;
	}

	static QuickTimeModern::ControllerTime selection(Rig &rig, bool begin) {
		QuickTimeModern::ControllerTime value;
		rig.movie->wiredController()->doAction(begin ? QuickTimeModern::kActionGetSelectionBegin : QuickTimeModern::kActionGetSelectionDuration, &value);
		return value;
	}

	static QuickTimeModernWiredTest::Bytes eventRecord(uint32 type, int vertical, int horizontal) {
		QuickTimeModernWiredTest::Bytes bytes = be32(0);
		const QuickTimeModernWiredTest::Bytes kind = be32(type);
		for (uint i = 0; i < 4; i++)
			bytes.push_back(kind[i]);

		const QuickTimeModernWiredTest::Bytes v = QuickTimeModernWiredTest::be16(vertical);
		const QuickTimeModernWiredTest::Bytes h = QuickTimeModernWiredTest::be16(horizontal);
		bytes.push_back(v[0]);
		bytes.push_back(v[1]);
		bytes.push_back(h[0]);
		bytes.push_back(h[1]);
		const QuickTimeModernWiredTest::Bytes flags = be32(0);
		for (uint i = 0; i < 4; i++)
			bytes.push_back(flags[i]);

		return bytes;
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// The movie

	void test_the_volume_of_the_movie_is_set_in_every_release() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1024, QuickTimeModernWiredTest::be16(128)), 0);
			TS_ASSERT_EQUALS(rig->movie->volume(), 128);
		}
	}

	void test_the_rate_starts_a_movie_that_stands_and_stops_one_that_plays() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1025, be32(0x10000)), 0);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0x10000);

			// a rate of 0 for a movie that plays is a stop
			TS_ASSERT_EQUALS(runWith(*rig, 1025, be32(0)), 0);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0);
		}
	}

	void test_the_looping_flags_set_the_loop_and_the_palindrome_that_are_not_what_they_say() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1026, be32(1)), 0);
			TS_ASSERT_EQUALS((int)rig->movie->loopPolicy().mode(), (int)QuickTime::kLoopNormal);

			TS_ASSERT_EQUALS(runWith(*rig, 1026, be32(3)), 0);
			TS_ASSERT_EQUALS((int)rig->movie->loopPolicy().mode(), (int)QuickTime::kLoopPalindrome);

			TS_ASSERT_EQUALS(runWith(*rig, 1026, be32(0)), 0);
			TS_ASSERT_EQUALS((int)rig->movie->loopPolicy().mode(), (int)QuickTime::kLoopNone);

			// the palindrome flag alone: it is on, the loop is not, and a movie that does not loop does not play back and forth
			TS_ASSERT_EQUALS(runWith(*rig, 1026, be32(2)), 0);
			TS_ASSERT_EQUALS((int)rig->movie->loopPolicy().mode(), (int)QuickTime::kLoopNone);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetLoopIsPalindrome), 1);
		}
	}

	void test_the_movie_goes_to_a_time_and_from_5_02_a_movie_that_plays_starts_there_again() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1027, be32(300)), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 300);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0);

			rig->movie->setRate(0x10000);
			TS_ASSERT_EQUALS(runWith(*rig, 1027, be32(500)), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 500);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0x10000);
		}
	}

	void test_the_movie_goes_to_the_beginning_and_to_the_end_and_stops() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			rig->movie->setRate(0x10000);
			TS_ASSERT_EQUALS(runCode(*rig, 1030), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 1200);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0);

			TS_ASSERT_EQUALS(runCode(*rig, 1029), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 0);
		}
	}

	void test_the_steps_of_the_movie_are_the_steps_of_the_controller() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> action(start(releases[r]));
			Common::ScopedPtr<Rig> direct(start(releases[r]));
			action->rig.env.knobs[1].frameStep = 100;
			direct->rig.env.knobs[1].frameStep = 100;

			TS_ASSERT_EQUALS(runCode(*action, 1031), 0);
			direct->movie->wiredController()->doAction(QuickTimeModern::kActionStep, (intptr)1);
			TS_ASSERT_EQUALS(action->movie->getCurrentTime(), direct->movie->getCurrentTime());
			TS_ASSERT(action->movie->getCurrentTime() > 0);

			TS_ASSERT_EQUALS(runCode(*action, 1032), 0);
			direct->movie->wiredController()->doAction(QuickTimeModern::kActionStep, (intptr)-1);
			TS_ASSERT_EQUALS(action->movie->getCurrentTime(), direct->movie->getCurrentTime());
		}
	}

	void test_the_selection_runs_from_the_first_time_for_as_long_as_the_two_times_are_apart() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1033, be32(100), be32(300)), 0);
			TS_ASSERT_EQUALS(selection(*rig, true).value, 100);
			TS_ASSERT_EQUALS(selection(*rig, false).value, 200);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetPlaySelection), 1);

			// the times the other way round: the duration is below zero and the selection ends where it starts
			TS_ASSERT_EQUALS(runWith(*rig, 1033, be32(300), be32(100)), 0);
			TS_ASSERT_EQUALS(selection(*rig, true).value, 100);
			TS_ASSERT_EQUALS(selection(*rig, false).value, 200);

			// a missing second time is the error of the parameter
			TS_ASSERT_EQUALS(runWith(*rig, 1033, be32(100)), kParamErr);
		}
	}

	void test_the_selection_is_played_or_not_as_the_parameter_says_or_the_other_way_round() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1035, QuickTimeModernWiredTest::Bytes(1, 1)), 0);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetPlaySelection), 1);
			TS_ASSERT_EQUALS(runWith(*rig, 1035, QuickTimeModernWiredTest::Bytes(1, 0)), 0);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetPlaySelection), 0);

			// the toggle flag turns what it is over, with no value to read
			ActionListBuilder actions;
			WiredAtom action = actions.action(1035);
			actions.flags(action, 1, 8);
			TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetPlaySelection), 1);
			TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
			TS_ASSERT_EQUALS((int)flag(*rig, QuickTimeModern::kActionGetPlaySelection), 0);
		}
	}

	void test_the_language_of_the_movie_is_set() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1036, be32(7)), 0);
			TS_ASSERT_EQUALS(rig->movie->language(), 7);
		}
	}

	void test_a_movie_that_changed_is_told_to_its_controller() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runCode(*rig, 1037), 0);
		}
	}

	void test_the_movie_is_started_again_at_a_time_with_a_rate_from_4_1_2_on() {
		Common::ScopedPtr<Rig> old(start(QuickTime::kVersion3_0));
		// 3.0 has no such action: its code goes to the track actions, which do not know it
		TS_ASSERT_EQUALS(runWith(*old, 1038, be32(400), be32(0x10000)), kParamErr);

		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			TS_ASSERT_EQUALS(runWith(*rig, 1038, be32(400), be32(0x10000)), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 400);
			TS_ASSERT_EQUALS(rig->movie->rate(), 0x10000);

			// a rate that is not there is the error of the parameter, and the movie stays
			TS_ASSERT_EQUALS(runWith(*rig, 1038, be32(900)), kParamErr);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 400);
		}
	}

	void test_a_chapter_that_the_movie_does_not_have_goes_nowhere() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			at(*rig, 250);
			TS_ASSERT_EQUALS(runWith(*rig, 1028, QuickTimeModernWiredTest::pascal("Intro")), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 250);

			TS_ASSERT_EQUALS(runWith(*rig, 1034, QuickTimeModernWiredTest::pascal("Intro"), QuickTimeModernWiredTest::pascal("End")), 0);
			TS_ASSERT_EQUALS(selection(*rig, false).value, 0);

			// a name that is not there is the error of the parameter
			TS_ASSERT_EQUALS(runCode(*rig, 1028), kParamErr);
		}
	}

	void test_an_action_for_a_movie_that_is_not_here_answers_an_invalid_movie_from_4_1_2_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			ActionListBuilder actions;
			const WiredAtom action = actions.action(1024);
			actions.parameter(action, 1, QuickTimeModernWiredTest::be16(10));
			actions.node(actions.target(action), MKTAG('m', 'o', 'p', 'a'), 1);
			TS_ASSERT_EQUALS(run(*rig, actions, action), -2010);
			TS_ASSERT(rig->movie->volume() != 10);
		}

		// 3.0 has no targets of a movie
		Common::ScopedPtr<Rig> old(start(QuickTime::kVersion3_0));
		ActionListBuilder actions;
		const WiredAtom action = actions.action(1024);
		actions.parameter(action, 1, QuickTimeModernWiredTest::be16(10));
		actions.node(actions.target(action), MKTAG('m', 'o', 'p', 'a'), 1);
		TS_ASSERT_EQUALS(run(*old, actions, action), 0);
		TS_ASSERT_EQUALS(old->movie->volume(), 10);
	}

	// The stack of times

	void test_a_time_that_was_put_away_is_the_time_that_comes_back() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			at(*rig, 100);
			TS_ASSERT_EQUALS(runCode(*rig, 6149), 0);
			at(*rig, 400);
			TS_ASSERT_EQUALS(runCode(*rig, 6151), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 100);

			// the stack is empty now
			at(*rig, 700);
			TS_ASSERT_EQUALS(runCode(*rig, 6151), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 700);
		}
	}

	void test_the_times_with_labels_come_back_by_their_label_and_the_ones_put_away_after_them_go() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			at(*rig, 200);
			TS_ASSERT_EQUALS(runWith(*rig, 6150, QuickTimeModernWiredTest::pascal("a")), 0);
			at(*rig, 300);
			TS_ASSERT_EQUALS(runWith(*rig, 6150, QuickTimeModernWiredTest::pascal("b")), 0);
			at(*rig, 450);
			TS_ASSERT_EQUALS(runWith(*rig, 6150, QuickTimeModernWiredTest::pascal("c")), 0);
			at(*rig, 500);

			// a label that is not on the stack goes nowhere and takes nothing from it
			TS_ASSERT_EQUALS(runWith(*rig, 6152, QuickTimeModernWiredTest::pascal("zzz")), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 500);

			// the case of the label does not count; "b" and "c" are gone with it
			TS_ASSERT_EQUALS(runWith(*rig, 6152, QuickTimeModernWiredTest::pascal("B")), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 300);
			TS_ASSERT_EQUALS(runWith(*rig, 6152, QuickTimeModernWiredTest::pascal("c")), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 300);

			// "a" is the one that is left
			TS_ASSERT_EQUALS(runCode(*rig, 6151), 0);
			TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 200);
		}
	}

	void test_a_time_without_a_label_is_not_found_by_a_label_and_a_label_that_is_not_read_puts_nothing_away() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion4_12));
		at(*rig, 100);
		runCode(*rig, 6149);
		at(*rig, 600);
		TS_ASSERT_EQUALS(runWith(*rig, 6152, QuickTimeModernWiredTest::pascal("")), 0);
		TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 600);

		// no label to read: the error of the parameter, and the stack is as it was
		TS_ASSERT_EQUALS(runCode(*rig, 6150), kParamErr);
		TS_ASSERT_EQUALS(runCode(*rig, 6151), 0);
		TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 100);
		TS_ASSERT_EQUALS(runCode(*rig, 6151), 0);
		TS_ASSERT_EQUALS(rig->movie->getCurrentTime(), 100);
	}

	void test_a_movie_with_no_track_of_actions_keeps_no_stack() {
		QuickTimeModernMovieTest::Rig plain(QuickTime::kVersion4_12);
		QuickTimeModern::ModernMovie *movie = plain.openOne();
		movie->enableWiredActions(true);
		movie->setActive(true);

		ActionListBuilder actions;
		WiredContext context(*movie->wired(), nullptr, WiredTarget());
		movie->setCurrentTime(100);
		TS_ASSERT_EQUALS(movie->wired()->runAction(context, actions.list(), actions.action(6149)), 0);
		movie->setCurrentTime(400);
		TS_ASSERT_EQUALS(movie->wired()->runAction(context, actions.list(), actions.action(6151)), 0);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 400);
	}

	// Lists of actions

	void test_the_first_test_that_is_true_has_its_actions_run_and_no_other() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			RecordingHandler handler;
			rig->movie->wired()->registerActions(2048, 2057, &handler);

			ActionListBuilder actions;
			const WiredAtom action = actions.action(6144);
			const WiredAtom tests = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
			const float values[3] = {0.0f, 1.0f, 5.0f};
			const int32 codes[3] = {2048, 2049, 2050};
			for (uint i = 0; i < 3; i++) {
				const WiredAtom test = actions.node(tests, MKTAG('t', 'e', 's', 't'), 0);
				actions.constant(test, values[i]);
				const WiredAtom list = actions.node(test, MKTAG('l', 'i', 's', 't'), 1);
				actions.action(list, codes[i]);
			}

			TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
			TS_ASSERT_EQUALS(handler.commands.size(), 1u);
			TS_ASSERT_EQUALS(handler.commandAt(0), 2049);
		}
	}

	void test_a_case_without_tests_is_an_invalid_media() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(runCode(*rig, 6144), kInvalidMedia);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6144);
		actions.node(action, QuickTimeModernWiredTest::kParm, 1);
		TS_ASSERT_EQUALS(run(*rig, actions, action), kInvalidMedia);
		TS_ASSERT_EQUALS(runCode(*rig, 6145), kInvalidMedia);
	}

	void test_a_loop_whose_test_is_false_the_first_time_runs_nothing() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			RecordingHandler handler;
			rig->movie->wired()->registerActions(2048, 2057, &handler);

			// a test that is false the first time
			ActionListBuilder never;
			WiredAtom action = never.action(6145);
			WiredAtom tests = never.node(action, QuickTimeModernWiredTest::kParm, 1);
			WiredAtom test = never.node(tests, MKTAG('t', 'e', 's', 't'), 1);
			never.constant(test, 0.0f);
			never.action(never.node(test, MKTAG('l', 'i', 's', 't'), 1), 2048);
			TS_ASSERT_EQUALS(run(*rig, never, action), 0);
			TS_ASSERT_EQUALS(handler.commands.size(), 0u);
		}
	}

	void test_the_actions_of_a_list_that_was_kept_compressed_run_from_5_02_on() {
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(r == 0 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02));
			RecordingHandler handler;
			rig->movie->wired()->registerActions(2048, 2057, &handler);

			ActionListBuilder inner;
			inner.container.removeAtom(inner.event);
			inner.action(0, 2048);
			inner.action(0, 2049);
			Common::Array<byte> image;
			inner.container.write(image);

			QuickTimeModernWiredTest::Bytes data = be32(MKTAG('z', 'l', 'i', 'b'));
			const QuickTimeModernWiredTest::Bytes size = be32(image.size());
			for (uint i = 0; i < 4; i++)
				data.push_back(size[i]);

			const QuickTimeModernWiredTest::Bytes packed = QuickTimeModernSpriteTest::zlibStored(QuickTimeModernWiredTest::Bytes(image));
			for (uint i = 0; i < packed.size(); i++)
				data.push_back(packed[i]);

			ActionListBuilder actions;
			const WiredAtom action = actions.action(6159);
			actions.parameter(action, 1, data);
			run(*rig, actions, action);
			TS_ASSERT_EQUALS(handler.commands.size(), r == 0 ? 0u : 2u);
		}
	}

	void test_a_list_that_is_compressed_in_a_way_that_is_not_known_has_no_actions() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion5_02));
		RecordingHandler handler;
		rig->movie->wired()->registerActions(2048, 2057, &handler);

		QuickTimeModernWiredTest::Bytes data = be32(MKTAG('m', 'l', 'z', ' '));
		const QuickTimeModernWiredTest::Bytes size = be32(8);
		for (uint i = 0; i < 4; i++)
			data.push_back(size[i]);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6159);
		actions.parameter(action, 1, data);
		run(*rig, actions, action);
		TS_ASSERT_EQUALS(handler.commands.size(), 0u);

		// no parameter at all
		TS_ASSERT_EQUALS(runCode(*rig, 6159), kParamErr);
	}

	// What goes to the host

	void test_the_address_goes_to_the_host_in_every_release() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			RecordingHost host;
			Rig rig(releases[r]);
			rig.rig.runtime().setWiredHost(&host);
			rig.movie->enableWiredActions(true);

			TS_ASSERT_EQUALS(runWith(rig, 6146, QuickTimeModernWiredTest::cstring("http://a.example/b")), 0);
			TS_ASSERT_EQUALS(host.urls.size(), 1u);
			TS_ASSERT_EQUALS(RecordingHost::at(host.urls, 0), Common::String("http://a.example/b"));

			// the old code of the action
			TS_ASSERT_EQUALS(runWith(rig, 3077, QuickTimeModernWiredTest::cstring("http://c.example")), 0);
			TS_ASSERT_EQUALS(host.urls.size(), 2u);

			// no address is the error of the parameter
			TS_ASSERT_EQUALS(runCode(rig, 6146), kParamErr);
		}
	}

	void test_a_movie_that_another_controller_owns_gets_the_address_in_5_02_and_nothing_is_opened_here() {
		RecordingHost host;
		Rig rig(QuickTime::kVersion5_02);
		rig.rig.runtime().setWiredHost(&host);
		rig.movie->enableWiredActions(true);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6146);
		actions.parameter(action, 1, QuickTimeModernWiredTest::cstring("http://d.example"));
		actions.leaf(actions.target(action), MKTAG('m', 'o', 'n', 'a'), 1, QuickTimeModernWiredTest::pascal("other"));
		TS_ASSERT_EQUALS(run(rig, actions, action), 0);
		TS_ASSERT_EQUALS(host.urls.size(), 0u);
	}

	void test_without_a_host_the_actions_that_speak_to_it_do_nothing() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(runWith(*rig, 6146, QuickTimeModernWiredTest::cstring("http://a.example")), 0);
		TS_ASSERT_EQUALS(runWith(*rig, 6148, QuickTimeModernWiredTest::pascal("hello")), 0);
		TS_ASSERT_EQUALS(runWith(*rig, 6153, QuickTimeModernWiredTest::cstring("hello"), be32(1)), 0);
	}

	void test_the_line_of_text_goes_to_the_host_and_a_number_is_written_as_the_original_writes_it() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			RecordingHost host;
			Rig rig(releases[r]);
			rig.rig.runtime().setWiredHost(&host);
			rig.movie->enableWiredActions(true);

			TS_ASSERT_EQUALS(runWith(rig, 6148, QuickTimeModernWiredTest::pascal("Hi")), 0);
			TS_ASSERT_EQUALS(host.debugLines.size(), 1u);
			TS_ASSERT_EQUALS(RecordingHost::at(host.debugLines, 0), Common::String("Hi"));

			if (r == 2)
				continue;

			// before 5.02 a parameter that is an expression is written as the number: whole ones as integers
			ActionListBuilder actions;
			WiredAtom action = actions.action(6148);
			actions.constantParameter(action, 1, 3.0f);
			TS_ASSERT_EQUALS(run(rig, actions, action), 0);
			action = actions.action(6148);
			actions.constantParameter(action, 1, 2.5f);
			TS_ASSERT_EQUALS(run(rig, actions, action), 0);
			TS_ASSERT_EQUALS(host.debugLines.size(), 3u);
			TS_ASSERT_EQUALS(RecordingHost::at(host.debugLines, 1), Common::String("3"));
			TS_ASSERT_EQUALS(RecordingHost::at(host.debugLines, 2), Common::String("2.500"));
		}
	}

	void test_the_status_line_goes_to_the_host_with_its_flags_from_4_1_2_on() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			RecordingHost host;
			Rig rig(releases[r]);
			rig.rig.runtime().setWiredHost(&host);
			rig.movie->enableWiredActions(true);

			TS_ASSERT_EQUALS(runWith(rig, 6153, QuickTimeModernWiredTest::cstring("Ready"), be32(7)), 0);
			TS_ASSERT_EQUALS(host.statuses.size(), r == 0 ? 0u : 1u);
			if (r != 0) {
				TS_ASSERT_EQUALS(RecordingHost::at(host.statuses, 0), Common::String("Ready"));
				TS_ASSERT_EQUALS(host.statusFlags, 7u);
			}
		}
	}

	// Events sent to a track

	void test_an_event_is_sent_to_the_sprite_that_a_target_names() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			ActionListBuilder actions;
			const WiredAtom action = actions.action(6147);
			const WiredAtom holder = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
			const WiredAtom target = actions.node(holder, QuickTimeModernWiredTest::kTarget, 1);
			actions.leaf(target, MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
			actions.leaf(target, MKTAG('s', 'p', 'i', 'd'), 1, be32(5));
			actions.parameter(action, 2, eventRecord(MKTAG('c', 'l', 'i', 'k'), 20, 10));

			TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
			QuickTimeModernWiredTest::ActionHandler *media = rig->handler(2);
			TS_ASSERT_EQUALS(media->eventCalls, 1u);
			TS_ASSERT_EQUALS(media->eventObject, 5);
			TS_ASSERT_EQUALS(media->lastEvent.type, (uint32)MKTAG('c', 'l', 'i', 'k'));
			TS_ASSERT_EQUALS((int)media->lastEvent.where.x, 10);
			TS_ASSERT_EQUALS((int)media->lastEvent.where.y, 20);

			// a track that is not there, a sprite that is not named, and no event
			ActionListBuilder nothing;
			WiredAtom bad = nothing.action(6147);
			WiredAtom badHolder = nothing.node(bad, QuickTimeModernWiredTest::kParm, 1);
			nothing.leaf(nothing.node(badHolder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(99));
			TS_ASSERT_EQUALS(run(*rig, nothing, bad), kTrackNotInMovie);

			bad = nothing.action(6147);
			badHolder = nothing.node(bad, QuickTimeModernWiredTest::kParm, 1);
			nothing.leaf(nothing.node(badHolder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
			TS_ASSERT_EQUALS(run(*rig, nothing, bad), kParamErr);

			bad = nothing.action(6147);
			badHolder = nothing.node(bad, QuickTimeModernWiredTest::kParm, 1);
			const WiredAtom badTarget = nothing.node(badHolder, QuickTimeModernWiredTest::kTarget, 1);
			nothing.leaf(badTarget, MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
			nothing.leaf(badTarget, MKTAG('s', 'p', 'i', 'd'), 1, be32(5));
			TS_ASSERT_EQUALS(run(*rig, nothing, bad), kParamErr);
			TS_ASSERT_EQUALS(media->eventCalls, 1u);
		}
	}

	void test_an_event_for_a_track_object_is_sent_to_the_track_itself_from_4_1_2_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			ActionListBuilder actions;
			const WiredAtom action = actions.action(6154);
			const WiredAtom holder = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
			actions.leaf(actions.node(holder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
			actions.parameter(action, 2, eventRecord(MKTAG('i', 'd', 'l', 'e'), 0, 0));

			TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
			TS_ASSERT_EQUALS(rig->handler(2)->eventCalls, 1u);
			TS_ASSERT_EQUALS(rig->handler(2)->eventObject, 0);
			TS_ASSERT_EQUALS(rig->handler(2)->lastEvent.type, (uint32)MKTAG('i', 'd', 'l', 'e'));
		}
	}

	void test_the_event_record_of_5_02_has_a_payload_and_three_numbers() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion5_02));
		QuickTimeModernWiredTest::Bytes record = eventRecord(MKTAG('k', 'e', 'y', ' '), 1, 2);
		// the version of the record is 2, and what follows the flags is kept as the bytes are
		record[3] = 2;
		const byte tail[16] = {1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0, 4, 0, 0, 0};
		for (uint i = 0; i < 16; i++)
			record.push_back(tail[i]);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6154);
		const WiredAtom holder = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
		actions.leaf(actions.node(holder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
		actions.parameter(action, 2, record);
		TS_ASSERT_EQUALS(run(*rig, actions, action), 0);

		const QuickTimeModern::WiredEvent &event = rig->handler(2)->lastEvent;
		TS_ASSERT_EQUALS(event.version, 2);
		TS_ASSERT_EQUALS(event.payload, 1u);
		TS_ASSERT_EQUALS(event.param[0], 2u);
		TS_ASSERT_EQUALS(event.param[1], 3u);
		TS_ASSERT_EQUALS(event.param[2], 4u);
	}

	void test_events_that_send_events_are_not_cut_at_a_depth() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion4_12));
		ActionListBuilder loop;
		const WiredAtom action = loop.action(6147);
		const WiredAtom holder = loop.node(action, QuickTimeModernWiredTest::kParm, 1);
		const WiredAtom target = loop.node(holder, QuickTimeModernWiredTest::kTarget, 1);
		loop.leaf(target, MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
		loop.leaf(target, MKTAG('s', 'p', 'i', 'd'), 1, be32(1));
		loop.parameter(action, 2, eventRecord(MKTAG('c', 'l', 'i', 'k'), 0, 0));

		// The sprite sends the event to itself as often as it has lists to give: 100 times here
		QuickTimeModernWiredTest::ActionHandler *media = rig->handler(2);
		media->eventContainer = &loop.container;
		media->eventAtom = loop.event;
		media->eventCallsWithList = 100;

		QuickTimeModern::WiredEvent event;
		event.type = MKTAG('c', 'l', 'i', 'k');
		TS_ASSERT_EQUALS(rig->movie->wired()->deliver(*rig->track(2), 1, event), 0);

		// the event that was delivered and the 100 that each one sent, none of them refused
		TS_ASSERT_EQUALS(media->eventCalls, 101u);
	}

	// The keys

	void test_the_action_that_stops_a_key_says_so_in_5_02_only() {
		// 4.1.2 sends the code to the sprite track actions, which have no such action
		Common::ScopedPtr<Rig> old(start(QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(runCode(*old, 6163), kParamErr);
		TS_ASSERT(!QuickTimeModern::wiredSystemActions(*old->movie->wired())->dontPassKeyEvent());

		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion5_02));
		TS_ASSERT(!QuickTimeModern::wiredSystemActions(*rig->movie->wired())->dontPassKeyEvent());
		TS_ASSERT_EQUALS(runCode(*rig, 6163), 0);
		TS_ASSERT(QuickTimeModern::wiredSystemActions(*rig->movie->wired())->dontPassKeyEvent());
	}

	void test_the_focus_of_the_keys_needs_a_track_that_is_there() {
		Common::ScopedPtr<Rig> rig(start(QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(runCode(*rig, 6162), kParamErr);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6162);
		const WiredAtom holder = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
		actions.leaf(actions.node(holder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(99));
		TS_ASSERT_EQUALS(run(*rig, actions, action), kTrackNotInMovie);

		// a track that takes keys and has no object is no focus: nobody gets the keys
		ActionListBuilder plain;
		const WiredAtom second = plain.action(6162);
		const WiredAtom secondHolder = plain.node(second, QuickTimeModernWiredTest::kParm, 1);
		plain.leaf(plain.node(secondHolder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
		TS_ASSERT_EQUALS(run(*rig, plain, second), 0);
		TS_ASSERT(QuickTimeModern::wiredSystemActions(*rig->movie->wired())->focusTrack() == nullptr);
	}

	// The focus of the keyboard (5.02)

	static QuickTimeModern::WiredSystemActions &keys(Rig &rig) { return *QuickTimeModern::wiredSystemActions(*rig.movie->wired()); }

	static bool tab(Rig &rig, uint16 modifiers = 0) {
		QuickTimeModern::ControllerEvent event;
		event.key = QuickTimeModern::kKeyTab;
		event.modifiers = modifiers;
		return rig.movie->wiredController()->doAction(QuickTimeModern::kActionKey, &event) != 0;
	}

	static Rig *startWithObjects(QuickTime::Version version) {
		Rig *rig = start(version);
		rig->movie->wiredController()->doAction(QuickTimeModern::kActionSetKeysEnabled, (intptr)1);
		QuickTimeModernWiredTest::ActionHandler *media = rig->handler(2);
		media->focusObjects.push_back(10);
		media->focusObjects.push_back(20);
		media->focusObjects.push_back(30);
		rig->movie->taskMovie(0);
		return rig;
	}

	void test_the_action_that_sets_the_focus_gives_it_to_the_first_object_of_a_track_that_takes_keys() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion5_02));

		ActionListBuilder actions;
		const WiredAtom action = actions.action(6162);
		const WiredAtom holder = actions.node(action, QuickTimeModernWiredTest::kParm, 1);
		actions.leaf(actions.node(holder, QuickTimeModernWiredTest::kTarget, 1), MKTAG('t', 'r', 'i', 'd'), 1, be32(2));
		TS_ASSERT_EQUALS(run(*rig, actions, action), 0);

		TS_ASSERT(keys(*rig).focusTrack() == rig->track(2));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 10);
		TS_ASSERT_EQUALS(rig->handler(2)->focusLog.size(), 1u);
		TS_ASSERT_EQUALS(rig->handler(2)->focusLog[0], 10);

		// the focus that it has is not taken again
		TS_ASSERT_EQUALS(run(*rig, actions, action), 0);
		TS_ASSERT_EQUALS(rig->handler(2)->focusLog.size(), 1u);
	}

	void test_the_tab_key_moves_the_focus_from_object_to_object_and_the_shift_key_goes_back() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion5_02));
		QuickTimeModernWiredTest::ActionHandler *media = rig->handler(2);

		TS_ASSERT(tab(*rig));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 10);
		TS_ASSERT(tab(*rig));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 20);

		// the object that had the focus was told that it has not any more, and the next was given it
		TS_ASSERT_EQUALS(media->focusLog.size(), 3u);
		TS_ASSERT_EQUALS(media->focusLog[1], -10);
		TS_ASSERT_EQUALS(media->focusLog[2], 20);

		TS_ASSERT(tab(*rig, QuickTimeModern::kModifierShift));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 10);

		// after the last object the focus goes away, and the next tab starts again from the first
		TS_ASSERT(tab(*rig));
		TS_ASSERT(tab(*rig));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 30);
		TS_ASSERT(!tab(*rig));
		TS_ASSERT(keys(*rig).focusTrack() == nullptr);
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 0);
		TS_ASSERT(tab(*rig));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 10);
	}

	void test_the_tab_key_does_nothing_before_5_02() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion4_12));
		TS_ASSERT(!tab(*rig));
		TS_ASSERT(keys(*rig).focusTrack() == nullptr);
	}

	void test_a_click_on_an_object_that_takes_keys_gives_it_the_focus() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion5_02));
		rig->handler(2)->hitObject = 20;

		QuickTimeModern::WiredEvent click;
		click.type = QuickTimeModern::kWiredEventClick;
		click.where = Common::Point(10, 10);
		rig->movie->wired()->sendPointEvent(click);

		TS_ASSERT(keys(*rig).focusTrack() == rig->track(2));
		TS_ASSERT_EQUALS(keys(*rig).focusObject(), 20);

		// before 5.02 the click does not move the focus
		Common::ScopedPtr<Rig> old(startWithObjects(QuickTime::kVersion4_12));
		old->handler(2)->hitObject = 20;
		old->movie->wired()->sendPointEvent(click);
		TS_ASSERT(keys(*old).focusTrack() == nullptr);
	}

	void test_the_key_goes_to_the_object_that_has_the_focus_and_to_no_other_track_from_5_02_on() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion5_02));
		QuickTimeModernWiredTest::ActionHandler *media = rig->handler(2);

		QuickTimeModern::WiredEvent key;
		key.type = QuickTimeModern::kWiredEventKey;
		key.param[0] = 'a';

		// with no focus every track that has actions is offered the key, for no object
		rig->movie->wired()->sendKeyEvent(key);
		TS_ASSERT_EQUALS(media->eventCalls, 1u);
		TS_ASSERT_EQUALS(media->eventObject, 0);

		tab(*rig);
		tab(*rig);
		media->eventResult = -2129;
		TS_ASSERT(rig->movie->wired()->sendKeyEvent(key));
		TS_ASSERT_EQUALS(media->eventCalls, 2u);
		TS_ASSERT_EQUALS(media->eventObject, 20);

		// a track that does not answer that the key is not to be passed on does not take it
		media->eventResult = 0;
		TS_ASSERT(!rig->movie->wired()->sendKeyEvent(key));
		TS_ASSERT_EQUALS(media->eventCalls, 3u);
	}

	void test_the_operands_of_the_focus_say_what_the_track_can_have_and_has() {
		Common::ScopedPtr<Rig> rig(startWithObjects(QuickTime::kVersion5_02));

		float canHave = -1;
		float has = -1;
		for (int round = 0; round < 2; round++) {
			ActionListBuilder can;
			const WiredAtom canExpression = can.node(can.event, QuickTimeModernWiredTest::kExpression, 1);
			can.leaf(can.node(canExpression, QuickTimeModernWiredTest::kOperand, 1), 5124, 1, Bytes());
			ActionListBuilder have;
			const WiredAtom haveExpression = have.node(have.event, QuickTimeModernWiredTest::kExpression, 1);
			have.leaf(have.node(haveExpression, QuickTimeModernWiredTest::kOperand, 1), 5125, 1, Bytes());

			QuickTimeModern::WiredTarget target;
			target.track = rig->track(2);
			QuickTimeModern::WiredContext context(*rig->movie->wired(), nullptr, target);
			TS_ASSERT_EQUALS(context.evaluate(can.list(), canExpression, canHave), 0);
			TS_ASSERT_EQUALS(context.evaluate(have.list(), haveExpression, has), 0);

			// A track that takes keys and has objects can have the focus; it has it after the tab key gave it
			TS_ASSERT_EQUALS(canHave, 1.0f);
			TS_ASSERT_EQUALS(has, round ? 1.0f : 0.0f);
			if (!round)
				tab(*rig);
		}
	}

	void test_the_keys_of_the_volume_step_by_the_amount_that_a_host_sets_from_5_02_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Common::ScopedPtr<Rig> rig(start(releases[r]));
			QuickTimeModern::StandardController &controller = *rig->movie->wiredController();
			controller.doAction(QuickTimeModern::kActionSetKeysEnabled, (intptr)1);
			controller.doAction(QuickTimeModern::kActionSetVolume, (intptr)100);

			QuickTimeModern::ControllerEvent up;
			up.key = QuickTimeModern::kKeyUp;
			controller.doAction(QuickTimeModern::kActionKey, &up);
			TS_ASSERT_EQUALS(rig->movie->volume(), 164);

			controller.doAction(QuickTimeModern::kActionSetVolumeStep, (intptr)20);
			controller.doAction(QuickTimeModern::kActionKey, &up);
			TS_ASSERT_EQUALS(rig->movie->volume(), releases[r] == QuickTime::kVersion5_02 ? 184 : 228);

			// a step of a quarter of the range is the greatest there is
			controller.doAction(QuickTimeModern::kActionSetVolumeStep, (intptr)1000);
			QuickTimeModern::ControllerEvent down;
			down.key = QuickTimeModern::kKeyDown;
			controller.doAction(QuickTimeModern::kActionKey, &down);
			TS_ASSERT_EQUALS(rig->movie->volume(), releases[r] == QuickTime::kVersion5_02 ? 0 : 164);
		}
	}
};
