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
#include "video/quicktime/modern/sprite.h"
#include "video/quicktime/modern/wired_internal.h"
#include "video/quicktime/modern/wired_system.h"

// The engine of the wired actions: which handler an action goes to in each release and what the original
// answers for the codes that it does not know, how a list of actions runs, how an event reaches the
// actions of a track, how the movie, the track and the sprite that an action names are found, and what the
// actions of the controller that run lists do. The answers are the numbers that the original gives, worked
// out from the order in which it tests the code and the target.

class QuickTimeModernWiredEngineTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::ActionListBuilder ActionListBuilder;
	typedef QuickTimeModernWiredTest::RecordingHandler RecordingHandler;
	typedef QuickTimeModernWiredTest::WiredRig Rig;
	typedef QuickTimeModern::WiredEngine WiredEngine;
	typedef QuickTimeModern::WiredContext WiredContext;
	typedef QuickTimeModern::WiredTarget WiredTarget;
	typedef QuickTimeModern::WiredEvent WiredEvent;
	typedef QuickTimeModern::WiredActionList WiredActionList;
	typedef QuickTimeModern::WiredAtom WiredAtom;
	typedef QuickTimeModern::ModernTrack ModernTrack;

	enum {
		kUnimplemented = -4,
		kParamErr = -50,
		kInvalidMovie = -2010,
		kTrackNotInMovie = -2030,
		kNotHandled = -12345,
		kDontPass = -2129
	};

	// The result of running one action on a recording handler that is registered for a range of codes
	struct Run {
		QuickTime::ComponentResult result;
		uint calls;
	};

	static Run runOne(Rig &rig, RecordingHandler &handler, int32 code, bool withCustom = false) {
		WiredEngine &engine = *rig.movie->wired();
		engine.registerActions(2048, 2057, &handler);
		engine.registerActions(3072, 3083, &handler);
		engine.registerActions(4096, 4103, &handler);
		engine.registerActions(5120, 5121, &handler);
		engine.registerActions(7168, 7174, &handler);
		engine.registerActions(12288, 12310, &handler);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(code);
		if (withCustom)
			actions.node(action, MKTAG('c', 'u', 's', 't'), 1);

		WiredContext context(engine, nullptr, WiredTarget());
		const uint before = handler.commands.size();
		Run run;
		run.result = engine.runAction(context, actions.list(), action);
		run.calls = handler.commands.size() - before;
		return run;
	}

	static Run runInRelease(QuickTime::Version version, int32 code, bool withCustom = false) {
		Rig rig(version);
		rig.movie->enableWiredActions(true);
		RecordingHandler handler;
		handler.answer = 7;
		return runOne(rig, handler, code, withCustom);
	}

	// A movie with the names of the tracks in the user data of the tracks: the left track and the right track
	static QuickTimeModernMovieTest::Bytes namedMovie() {
		using QuickTimeTestAtoms::atom;
		using QuickTimeTestAtoms::join;
		QuickTimeModernMovieTest::Bytes body = QuickTimeModernMovieTest::Rig::header(1200, 0x10000, 0x100);
		const char *names[2] = {"Left", "Right"};
		for (uint i = 0; i < 2; i++) {
			QuickTimeModernMovieTest::TrackSpec spec = QuickTimeModernMovieTest::fakeTrack(i + 1, 1200);
			QuickTimeModernMovieTest::Bytes trak = QuickTimeModernMovieTest::trak(spec);
			QuickTimeModernMovieTest::Bytes name;
			for (const char *c = names[i]; *c; c++)
				name.push_back((byte)*c);

			QuickTimeModernMovieTest::Bytes udta = atom("udta", atom("name", name));
			trak = join(trak, udta);

			// the size of the track atom takes in the user data
			const uint32 size = trak.size();
			trak[0] = (byte)(size >> 24);
			trak[1] = (byte)(size >> 16);
			trak[2] = (byte)(size >> 8);
			trak[3] = (byte)size;
			body = join(body, trak);
		}

		return join(atom("mdat", QuickTimeModernMovieTest::Writer().zeros(64).data()), atom("moov", body));
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	// Which handler an action goes to

	void test_an_action_of_every_release_goes_to_the_handler_of_its_code() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		const int32 codes[6] = {2048, 3072, 4096, 5120, 7168, 2049};
		for (uint r = 0; r < 3; r++) {
			for (uint c = 0; c < 6; c++) {
				const Run run = runInRelease(releases[r], codes[c]);
				TS_ASSERT_EQUALS(run.result, 7);
				TS_ASSERT_EQUALS(run.calls, 1u);
			}
		}
	}

	void test_a_code_that_a_release_does_not_have_goes_where_that_release_sends_it() {
		// 2054 is a track action from 4.1.2 on; in 3.0 the code is above the last track action and goes to the
		// sprite actions, which do not know it
		Run run = runInRelease(QuickTime::kVersion3_0, 2054);
		TS_ASSERT_EQUALS(run.result, kParamErr);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion4_12, 2054);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);

		// 2056 and 2057 are 5.02 track actions: in 4.1.2 the track actions end at 2055
		run = runInRelease(QuickTime::kVersion4_12, 2056);
		TS_ASSERT_EQUALS(run.result, kParamErr);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion5_02, 2056);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);
	}

	void test_the_actions_of_quicktime_vr_that_5_02_added_reach_the_music_actions_before_it() {
		// 4101 is above the last VR action of 3.0 and 4.1.2 and below the last music action, which has no case for it
		Run run = runInRelease(QuickTime::kVersion3_0, 4101);
		TS_ASSERT_EQUALS(run.result, 0);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion4_12, 4101);
		TS_ASSERT_EQUALS(run.result, 0);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion5_02, 4101);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);
	}

	void test_the_sprite_track_actions_that_4_1_2_added_are_nothing_to_do_in_3_0() {
		// 3.0 has only 7168; what is above it and below 0x2000 is nothing to do
		Run run = runInRelease(QuickTime::kVersion3_0, 7169);
		TS_ASSERT_EQUALS(run.result, 0);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion4_12, 7169);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);
	}

	void test_the_codes_of_the_text_actions_exist_in_5_02_only() {
		Run run = runInRelease(QuickTime::kVersion3_0, 12288);
		TS_ASSERT_EQUALS(run.result, kUnimplemented);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion4_12, 12288);
		TS_ASSERT_EQUALS(run.result, 0);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion5_02, 12288);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);
	}

	void test_an_action_that_the_library_does_not_carry_out_answers_that_it_is_not_implemented() {
		// QuickDraw 3D: nothing is registered for it
		TS_ASSERT_EQUALS(runInRelease(QuickTime::kVersion4_12, 9216).result, kUnimplemented);
		TS_ASSERT_EQUALS(runInRelease(QuickTime::kVersion5_02, 9216).result, kUnimplemented);

		// the system actions that need components, scripts or channels
		TS_ASSERT_EQUALS(runInRelease(QuickTime::kVersion4_12, 6155).result, kUnimplemented);
		TS_ASSERT_EQUALS(runInRelease(QuickTime::kVersion5_02, 6161).result, kUnimplemented);
	}

	void test_the_system_actions_that_are_new_are_nothing_to_do_in_the_releases_without_them() {
		// 6155 is above the last system action of 3.0, in the range of the sprite track action there
		TS_ASSERT_EQUALS(runInRelease(QuickTime::kVersion3_0, 6155).result, 0);
	}

	void test_what_is_up_to_8192_is_nothing_to_do() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			const Run run = runInRelease(releases[r], 8192);
			TS_ASSERT_EQUALS(run.result, 0);
			TS_ASSERT_EQUALS(run.calls, 0u);
		}
	}

	void test_a_code_below_the_movie_actions_is_refused_by_the_movie_actions() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++)
			TS_ASSERT_EQUALS(runInRelease(releases[r], 1000).result, kParamErr);
	}

	void test_the_old_code_of_the_url_action_is_the_code_of_the_url_action() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		RecordingHandler handler;
		rig.movie->wired()->registerActions(6146, 6146, &handler);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(3077);
		WiredContext context(*rig.movie->wired(), nullptr, WiredTarget());
		rig.movie->wired()->runAction(context, actions.list(), action);
		TS_ASSERT_EQUALS(handler.commands.size(), 1u);
		TS_ASSERT_EQUALS(handler.commandAt(0), 6146);
	}

	void test_an_action_of_a_component_has_nothing_to_run_from_4_1_2_on() {
		Run run = runInRelease(QuickTime::kVersion3_0, 2048, true);
		TS_ASSERT_EQUALS(run.result, 7);
		TS_ASSERT_EQUALS(run.calls, 1u);
		run = runInRelease(QuickTime::kVersion4_12, 2048, true);
		TS_ASSERT_EQUALS(run.result, kUnimplemented);
		TS_ASSERT_EQUALS(run.calls, 0u);
		run = runInRelease(QuickTime::kVersion5_02, 2048, true);
		TS_ASSERT_EQUALS(run.result, kUnimplemented);
		TS_ASSERT_EQUALS(run.calls, 0u);
	}

	void test_an_action_without_a_code_is_done_and_one_without_an_atom_is_refused() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();

		ActionListBuilder actions;
		const WiredAtom bare = actions.node(actions.event, MKTAG('a', 'c', 't', 'n'));
		WiredContext context(engine, nullptr, WiredTarget());
		TS_ASSERT_EQUALS(engine.runAction(context, actions.list(), bare), 0);
		TS_ASSERT_EQUALS(engine.runAction(context, actions.list(), 0), kParamErr);

		WiredActionList none;
		TS_ASSERT_EQUALS(engine.runAction(context, none, bare), kParamErr);

		// a code that is not four bytes long is read as a damaged atom
		const WiredAtom damaged = actions.node(actions.event, MKTAG('a', 'c', 't', 'n'));
		actions.leaf(damaged, MKTAG('w', 'h', 'i', 'c'), 1, QuickTimeModernWiredTest::be16(5));
		TS_ASSERT_EQUALS(engine.runAction(context, actions.list(), damaged), -50);
	}

	// Running the actions of an event

	void test_every_action_of_an_event_runs_in_order_whatever_the_ones_before_it_answered() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();

		RecordingHandler handler;
		handler.answers[2048] = -1;
		handler.answers[2049] = -2;
		engine.registerActions(2048, 2057, &handler);

		ActionListBuilder actions;
		actions.action(2048);
		actions.action(2049);
		actions.action(2050);

		WiredTarget target;
		target.track = rig.track(2);
		target.objectId = 11;
		WiredEvent event;
		event.type = MKTAG('i', 'd', 'l', 'e');
		TS_ASSERT_EQUALS(engine.runActions(actions.list(), target, &event), 0);

		TS_ASSERT_EQUALS(handler.commands.size(), 3u);
		TS_ASSERT_EQUALS(handler.commandAt(0), 2048);
		TS_ASSERT_EQUALS(handler.commandAt(1), 2049);
		TS_ASSERT_EQUALS(handler.commandAt(2), 2050);

		// the actions are for the track and the sprite of the event, and see the event
		TS_ASSERT(handler.trackAt(1) == rig.track(2));
		TS_ASSERT_EQUALS(handler.objectAt(1), 11);
		TS_ASSERT_EQUALS(handler.eventTypeAt(1), (uint32)MKTAG('i', 'd', 'l', 'e'));
	}

	void test_a_list_without_actions_or_without_a_container_runs_nothing() {
		Rig rig(QuickTime::kVersion3_0);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();

		ActionListBuilder actions;
		TS_ASSERT_EQUALS(engine.runActions(actions.list(), WiredTarget(), nullptr), 0);

		WiredActionList none;
		TS_ASSERT_EQUALS(engine.runActions(none, WiredTarget(), nullptr), 0);
	}

	// An event of a track

	void test_the_actions_of_an_event_of_a_track_run_for_that_track_and_object_in_3_0() {
		Rig rig(QuickTime::kVersion3_0);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();
		RecordingHandler handler;
		engine.registerActions(2048, 2057, &handler);

		ActionListBuilder actions;
		actions.action(2048);
		QuickTimeModernWiredTest::ActionHandler *media = rig.handler(2);
		media->eventContainer = &actions.container;
		media->eventAtom = actions.event;

		WiredEvent event;
		event.type = QuickTimeModernWiredTest::kClick;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 9, event), 0);

		TS_ASSERT_EQUALS(handler.commands.size(), 1u);
		TS_ASSERT(handler.trackAt(0) == rig.track(2));
		TS_ASSERT_EQUALS(handler.objectAt(0), 9);
		TS_ASSERT_EQUALS(handler.eventTypeAt(0), (uint32)QuickTimeModernWiredTest::kClick);
		TS_ASSERT_EQUALS(media->eventObject, 9);
		TS_ASSERT_EQUALS(media->lastEvent.type, (uint32)QuickTimeModernWiredTest::kClick);

		// an error of the handler is the answer and nothing runs; the flag that says the event was not taken is not looked at
		media->eventResult = -50;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 9, event), -50);
		TS_ASSERT_EQUALS(handler.commands.size(), 1u);

		media->eventResult = 0;
		media->eventNotHandled = true;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 9, event), 0);
		TS_ASSERT_EQUALS(handler.commands.size(), 2u);
	}

	void test_a_track_that_does_not_take_an_event_is_told_apart_in_4_1_2() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();
		RecordingHandler handler;
		engine.registerActions(2048, 2057, &handler);

		ActionListBuilder actions;
		actions.action(2048);
		QuickTimeModernWiredTest::ActionHandler *media = rig.handler(2);
		WiredEvent event;
		event.type = QuickTimeModernWiredTest::kClick;

		// no actions and not taken
		media->eventNotHandled = true;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), kNotHandled);
		TS_ASSERT_EQUALS(handler.commands.size(), 0u);

		// the actions that there are run, and the answer says that the event was not taken
		media->eventContainer = &actions.container;
		media->eventAtom = actions.event;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), kNotHandled);
		TS_ASSERT_EQUALS(handler.commands.size(), 1u);

		media->eventNotHandled = false;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), 0);
		TS_ASSERT_EQUALS(handler.commands.size(), 2u);

		media->eventResult = -50;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), -50);
		TS_ASSERT_EQUALS(handler.commands.size(), 2u);
	}

	void test_an_event_that_is_not_to_be_passed_on_is_answered_in_5_02() {
		Rig rig(QuickTime::kVersion5_02);
		rig.movie->enableWiredActions(true);
		WiredEngine &engine = *rig.movie->wired();
		RecordingHandler handler;
		engine.registerActions(2048, 2057, &handler);

		ActionListBuilder actions;
		actions.action(2048);
		QuickTimeModernWiredTest::ActionHandler *media = rig.handler(2);
		WiredEvent event;
		event.type = MKTAG('k', 'e', 'y', ' ');

		// the handler took the event for itself
		media->eventResult = kDontPass;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), kDontPass);

		// and the actions that it has run too
		media->eventContainer = &actions.container;
		media->eventAtom = actions.event;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), kDontPass);
		TS_ASSERT_EQUALS(handler.commands.size(), 1u);

		// the flag of the actions is not looked at when there are none
		media->eventResult = 0;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), 0);

		// an action that says that the key is not to be passed on does it for the event that it is in
		ActionListBuilder stopping;
		stopping.action(6163);
		media->eventContainer = &stopping.container;
		media->eventAtom = stopping.event;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), kDontPass);

		// and the next event is a new one
		media->eventContainer = &actions.container;
		media->eventAtom = actions.event;
		TS_ASSERT_EQUALS(engine.deliver(*rig.track(2), 1, event), 0);

		// 4.1.2 answers an error of the handler as it is
		Rig older(QuickTime::kVersion4_12);
		older.movie->enableWiredActions(true);
		QuickTimeModernWiredTest::ActionHandler *olderMedia = older.handler(2);
		olderMedia->eventResult = kDontPass;
		TS_ASSERT_EQUALS(older.movie->wired()->deliver(*older.track(2), 1, event), kDontPass);
	}

	void test_a_track_without_a_handler_answers_that_its_media_is_invalid() {
		Rig rig(QuickTime::kVersion3_0);
		rig.movie->enableWiredActions(true);
		rig.track(2)->markUnusable();
		WiredEvent event;
		TS_ASSERT_EQUALS(rig.movie->wired()->deliver(*rig.track(2), 1, event), (int32)QuickTimeModern::kInvalidMedia);
	}

	// The names of the tracks and the numbers that the targets hold

	void test_names_are_the_same_when_they_differ_in_case_and_a_zero_byte_ends_them() {
		const byte upper[5] = {3, 'A', 'B', 'C', 0};
		const byte lower[5] = {3, 'a', 'b', 'c', 0};
		const byte longer[5] = {4, 'a', 'b', 'c', 'd'};
		const byte cut[5] = {3, 'a', 0, 'x', 0};
		const byte cutOther[5] = {3, 'a', 0, 'y', 0};
		const byte single[5] = {1, 'a', 0, 0, 0};
		const byte empty[5] = {0, 0, 0, 0, 0};

		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			TS_ASSERT(QuickTimeModern::wiredNamesMatch(releases[r], upper, lower));
			TS_ASSERT(!QuickTimeModern::wiredNamesMatch(releases[r], upper, longer));
			TS_ASSERT(QuickTimeModern::wiredNamesMatch(releases[r], cut, cutOther));
			TS_ASSERT(QuickTimeModern::wiredNamesMatch(releases[r], empty, empty));
		}

		// before 5.02 the lengths have to be the same; from it only the text before the zero byte counts
		TS_ASSERT(!QuickTimeModern::wiredNamesMatch(QuickTime::kVersion4_12, cut, single));
		TS_ASSERT(QuickTimeModern::wiredNamesMatch(QuickTime::kVersion5_02, cut, single));
		TS_ASSERT(!QuickTimeModern::wiredNamesMatch(QuickTime::kVersion5_02, upper, longer));
	}

	void test_a_float_is_rounded_half_away_from_zero_and_out_of_range_is_the_integer_indefinite() {
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(2.5f), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(2.4f), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-2.5f), -3);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-0.4f), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(0.0f), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(1e30f), INT64_MIN);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredRoundFloat(-1e30f), INT64_MIN);
	}

	void test_four_bytes_of_an_atom_are_a_number() {
		ActionListBuilder actions;
		const WiredAtom four = actions.leaf(actions.event, MKTAG('t', 'e', 's', 't'), 1, QuickTimeModernWiredTest::be32(0xFFFFFFFE));
		const WiredAtom two = actions.leaf(actions.event, MKTAG('t', 'e', 's', 't'), 2, QuickTimeModernWiredTest::be16(5));
		const WiredAtom inner = actions.node(actions.event, MKTAG('t', 'e', 's', 't'), 3);
		actions.node(inner, MKTAG('t', 'e', 's', 't'), 1);

		int32 value = 0;
		TS_ASSERT_EQUALS(QuickTimeModern::wiredReadLong(actions.container, four, value), 0);
		TS_ASSERT_EQUALS(value, -2);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredReadLong(actions.container, two, value), QuickTime::kAtomErrParam);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredReadLong(actions.container, inner, value), QuickTime::kAtomErrNotLeaf);
		TS_ASSERT_EQUALS(QuickTimeModern::wiredReadLong(actions.container, 999, value), QuickTime::kAtomErrInvalidAtom);
	}

	// The movie that a target names

	void test_a_movie_target_without_atoms_is_the_movie_and_the_ones_that_are_not_here_are_invalid() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredContext context(*rig.movie->wired(), nullptr, WiredTarget());

		ActionListBuilder actions;
		const WiredAtom plain = actions.action(1024);
		QuickTimeModern::ModernMovie *found = nullptr;
		TS_ASSERT_EQUALS(context.resolveMovie(actions.list(), plain, found), 0);
		TS_ASSERT(found == rig.movie);

		// a target that holds nothing it knows
		const WiredAtom empty = actions.action(1024);
		actions.target(empty);
		TS_ASSERT_EQUALS(context.resolveMovie(actions.list(), empty, found), 0);
		TS_ASSERT(found == rig.movie);

		// a target inside a target names the same movie
		const WiredAtom nested = actions.action(1024);
		actions.node(actions.target(nested), MKTAG('t', 'a', 'r', 'g'), 1);
		TS_ASSERT_EQUALS(context.resolveMovie(actions.list(), nested, found), 0);
		TS_ASSERT(found == rig.movie);

		// the parent of a movie that has none, a movie of another controller, a movie in a track that is not there
		const QuickTime::OSType invalid[4] = {MKTAG('m', 'o', 'p', 'a'), MKTAG('m', 'o', 'n', 'a'), MKTAG('m', 'o', 'i', 'd'), MKTAG('m', 'o', 'm', 'n')};
		for (uint i = 0; i < 4; i++) {
			const WiredAtom action = actions.action(1024);
			actions.leaf(actions.target(action), invalid[i], 1, QuickTimeModernWiredTest::pascal("x"));
			TS_ASSERT_EQUALS(context.resolveMovie(actions.list(), action, found), kInvalidMovie);
			TS_ASSERT(found == nullptr);
		}
	}

	void test_the_root_movie_of_a_movie_without_a_parent_is_found_from_5_02_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			WiredContext context(*rig.movie->wired(), nullptr, WiredTarget());

			ActionListBuilder actions;
			const WiredAtom action = actions.action(1024);
			actions.node(actions.target(action), MKTAG('m', 'o', 'r', 'o'), 1);
			QuickTimeModern::ModernMovie *found = nullptr;
			TS_ASSERT_EQUALS(context.resolveMovie(actions.list(), action, found), r == 0 ? kInvalidMovie : 0);
			TS_ASSERT((found == rig.movie) == (r == 1));
		}
	}

	// The track that a target names

	void test_without_a_target_an_action_is_for_the_track_of_the_event() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			WiredTarget target;
			target.track = rig.track(3);
			target.objectId = 4;
			WiredContext context(*rig.movie->wired(), nullptr, target);

			ActionListBuilder actions;
			const WiredAtom action = actions.action(2048);
			WiredAtom targetAtom = 99;
			TS_ASSERT(context.resolveTrack(actions.list(), action, &targetAtom) == rig.track(3));

			// the atom that goes to the sprite is the action in 3.0, the target in the other releases (none here)
			TS_ASSERT_EQUALS(targetAtom, r == 0 ? action : 0u);
			TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), targetAtom, rig.track(3)), 4);
		}
	}

	void test_a_track_is_named_by_its_id_its_place_or_the_type_and_place_of_its_media() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			WiredTarget target;
			target.track = rig.track(3);
			WiredContext context(*rig.movie->wired(), nullptr, target);
			ActionListBuilder actions;
			WiredAtom action;

			// the id 2
			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'i', 'd'), 1, QuickTimeModernWiredTest::be32(2));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == rig.track(2));

			// an id that no track has is no track and not the track of the event
			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'i', 'd'), 1, QuickTimeModernWiredTest::be32(99));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == nullptr);

			// the second track
			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'i', 'n'), 1, QuickTimeModernWiredTest::be32(2));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == rig.track(2));

			// the id as an expression
			const WiredAtom byExpression = actions.action(2048);
			const WiredAtom idAtom = actions.node(actions.target(byExpression), MKTAG('t', 'r', 'i', 'd'), 1);
			actions.constant(idAtom, 3.0f);
			TS_ASSERT(context.resolveTrack(actions.list(), byExpression) == rig.track(3));

			// the second track whose media is of the type 'fake', and the only one of the type 'wire'
			action = actions.action(2048);
			const WiredAtom typed = actions.target(action);
			actions.leaf(typed, MKTAG('t', 'r', 't', 'y'), 1, QuickTimeModernWiredTest::be32(MKTAG('f', 'a', 'k', 'e')));
			actions.leaf(typed, MKTAG('t', 'r', 'i', 'n'), 1, QuickTimeModernWiredTest::be32(2));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == rig.track(3));

			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 't', 'y'), 1, QuickTimeModernWiredTest::be32(MKTAG('w', 'i', 'r', 'e')));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == rig.track(2));

			// no third track of that type
			action = actions.action(2048);
			const WiredAtom third = actions.target(action);
			actions.leaf(third, MKTAG('t', 'r', 't', 'y'), 1, QuickTimeModernWiredTest::be32(MKTAG('w', 'i', 'r', 'e')));
			actions.leaf(third, MKTAG('t', 'r', 'i', 'n'), 1, QuickTimeModernWiredTest::be32(2));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == nullptr);
		}
	}

	void test_from_4_1_2_the_atom_of_a_target_can_be_given_as_it_is() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			WiredContext context(*rig.movie->wired(), nullptr, WiredTarget());

			ActionListBuilder actions;
			const WiredAtom action = actions.action(2048);
			const WiredAtom targetAtom = actions.target(action);
			actions.leaf(targetAtom, MKTAG('t', 'r', 'i', 'd'), 1, QuickTimeModernWiredTest::be32(2));

			WiredAtom found = 0;
			TS_ASSERT(context.resolveTrack(actions.list(), targetAtom, &found) == rig.track(2));
			TS_ASSERT_EQUALS(found, targetAtom);
			found = 0;
			TS_ASSERT(context.resolveTrack(actions.list(), action, &found) == rig.track(2));
			TS_ASSERT_EQUALS(found, targetAtom);
		}
	}

	void test_a_target_that_names_a_movie_that_is_not_here_names_no_track() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredTarget target;
		target.track = rig.track(3);
		WiredContext context(*rig.movie->wired(), nullptr, target);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(2048);
		const WiredAtom targetAtom = actions.target(action);
		actions.leaf(targetAtom, MKTAG('m', 'o', 'p', 'a'), 1, QuickTimeModernWiredTest::be32(0));
		WiredAtom found = 0;
		TS_ASSERT(context.resolveTrack(actions.list(), action, &found) == nullptr);
		TS_ASSERT_EQUALS(found, targetAtom);
	}

	void test_a_track_is_named_by_the_name_in_its_user_data_without_regard_to_the_case() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			QuickTimeModernMovieTest::Rig rig(releases[r]);
			QuickTimeModern::ModernMovie *movie = rig.openFile(namedMovie());
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->enableWiredActions(true);
			WiredContext context(*movie->wired(), nullptr, WiredTarget());

			ActionListBuilder actions;
			WiredAtom action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'n', 'a'), 1, QuickTimeModernWiredTest::pascal("rIGHT"));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == movie->trackById(2));

			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'n', 'a'), 1, QuickTimeModernWiredTest::pascal("Left"));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == movie->trackById(1));

			action = actions.action(2048);
			actions.leaf(actions.target(action), MKTAG('t', 'r', 'n', 'a'), 1, QuickTimeModernWiredTest::pascal("Middle"));
			TS_ASSERT(context.resolveTrack(actions.list(), action) == nullptr);
		}
	}

	// The sprite that a target names

	void test_a_sprite_is_named_by_its_id_and_without_a_target_it_is_the_one_of_the_event() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 3; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			WiredTarget target;
			target.track = rig.track(2);
			target.objectId = 4;
			WiredContext context(*rig.movie->wired(), nullptr, target);

			ActionListBuilder actions;
			WiredAtom action = actions.action(3072);
			actions.leaf(actions.target(action), MKTAG('s', 'p', 'i', 'd'), 1, QuickTimeModernWiredTest::be32(77));
			WiredAtom found = 0;
			TS_ASSERT(context.resolveTrack(actions.list(), action, &found) == rig.track(2));
			TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), found, rig.track(2)), 77);

			// the id as an expression, rounded
			action = actions.action(3072);
			const WiredAtom idAtom = actions.node(actions.target(action), MKTAG('s', 'p', 'i', 'd'), 1);
			actions.constant(idAtom, 5.5f);
			found = 0;
			context.resolveTrack(actions.list(), action, &found);
			TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), found, rig.track(2)), 6);

			// the id by its place in a track that has no sprites, and the name of a sprite of such a track
			action = actions.action(3072);
			actions.leaf(actions.target(action), MKTAG('s', 'p', 'i', 'n'), 1, QuickTimeModernWiredTest::be16(1));
			found = 0;
			context.resolveTrack(actions.list(), action, &found);
			TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), found, rig.track(2)), 0);

			action = actions.action(3072);
			actions.leaf(actions.target(action), MKTAG('s', 'p', 'n', 'a'), 1, QuickTimeModernWiredTest::pascal("Left"));
			found = 0;
			context.resolveTrack(actions.list(), action, &found);
			TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), found, rig.track(2)), 0);
		}
	}

	void test_from_4_1_2_the_target_atom_itself_names_the_sprite() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		WiredContext context(*rig.movie->wired(), nullptr, WiredTarget());

		ActionListBuilder actions;
		const WiredAtom action = actions.action(3072);
		const WiredAtom targetAtom = actions.target(action);
		actions.leaf(targetAtom, MKTAG('s', 'p', 'i', 'd'), 1, QuickTimeModernWiredTest::be32(77));
		TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), targetAtom, rig.track(2)), 77);
		TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), action, rig.track(2)), 77);

		// an atom that is not there
		TS_ASSERT_EQUALS(context.resolveObjectId(actions.list(), 9999, rig.track(2)), 0);
	}

	void test_a_sprite_has_the_name_that_its_atom_holds() {
		using namespace QuickTimeModernSpriteTest;
		Common::Array<Bytes> imageAtoms;
		imageAtoms.push_back(ImageSpec(4, 4, 255, 0, 0).atom());
		Common::Array<Bytes> shared;
		shared.push_back(node(MKTAG('i', 'm', 'c', 't'), 1, imageAtoms));

		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('d', 'f', 'l', 't'), 1, shared));
		Common::Array<Bytes> first;
		first.push_back(leaf(100, 1, bytes16(1)));
		first.push_back(leaf(MKTAG('n', 'a', 'm', 'e'), 1, QuickTimeModernWiredTest::pascal("Left")));
		root.push_back(node(MKTAG('s', 'p', 'r', 't'), 1, first));
		Common::Array<Bytes> second;
		second.push_back(leaf(100, 1, bytes16(1)));
		root.push_back(node(MKTAG('s', 'p', 'r', 't'), 2, second));

		Common::Array<Bytes> samples;
		samples.push_back(container(node(MKTAG('s', 'e', 'a', 'n'), 1, root)));
		Common::Array<uint32> keys;
		keys.push_back(0);
		HandlerRig rig(QuickTime::kVersion4_12, samples, keys);
		rig.task(0);

		byte name[256];
		memset(name, 0xAA, sizeof(name));
		TS_ASSERT_EQUALS(rig.handler->spriteName(1, name), 0);
		TS_ASSERT_EQUALS((int)name[0], 4);
		TS_ASSERT_EQUALS((int)name[1], (int)'L');
		TS_ASSERT_EQUALS((int)name[4], (int)'t');

		// a sprite without a name has the empty one
		memset(name, 0xAA, sizeof(name));
		TS_ASSERT_EQUALS(rig.handler->spriteName(2, name), 0);
		TS_ASSERT_EQUALS((int)name[0], 0);

		// a sprite that the track does not have leaves the string as it was, and no sprite is a parameter error
		memset(name, 0xAA, sizeof(name));
		TS_ASSERT_EQUALS(rig.handler->spriteName(3, name), 0);
		TS_ASSERT_EQUALS((int)name[0], 0xAA);
		TS_ASSERT_EQUALS(rig.handler->spriteName(0, name), -50);
	}

	// The engine and the tracks

	void test_the_tracks_that_are_on_and_have_actions_send_their_events_to_the_engine() {
		Rig rig(QuickTime::kVersion4_12, true);
		TS_ASSERT(rig.handler(2)->sink == nullptr);

		rig.movie->enableWiredActions(true);
		TS_ASSERT(rig.handler(2)->sink == rig.movie->wired());

		// the track that is off is left alone
		TS_ASSERT(rig.handler(4)->sink == nullptr);
		TS_ASSERT_EQUALS(rig.handler(4)->sinkChanges, 0u);

		rig.movie->enableWiredActions(false);
		TS_ASSERT(rig.handler(2)->sink == nullptr);
		TS_ASSERT_EQUALS(rig.handler(2)->sinkChanges, 2u);
	}

	void test_the_engine_takes_the_host_that_the_runtime_has() {
		QuickTimeModernWiredTest::RecordingHost host;
		Rig rig(QuickTime::kVersion5_02);
		rig.rig.runtime().setWiredHost(&host);
		rig.movie->enableWiredActions(true);
		TS_ASSERT(rig.movie->wired()->host() == &host);

		// a runtime without one makes engines without one
		Rig other(QuickTime::kVersion5_02);
		other.movie->enableWiredActions(true);
		TS_ASSERT(other.movie->wired()->host() == nullptr);
	}

	// What the controller hands to the engine

	void test_the_controller_that_the_actions_use_is_the_one_that_the_movie_shows_later() {
		Rig rig(QuickTime::kVersion4_12);
		TS_ASSERT(rig.movie->controller() == nullptr);

		QuickTimeModern::StandardController *used = rig.movie->wiredController();
		TS_ASSERT(used != nullptr);
		TS_ASSERT(rig.movie->wiredController() == used);

		// the controller is not shown by being used
		TS_ASSERT(!rig.movie->controllerVisible());
		TS_ASSERT(rig.movie->controller() == nullptr);

		rig.movie->setControllerVisible(true);
		TS_ASSERT(rig.movie->controller() == used);
		TS_ASSERT(rig.movie->wiredController() == used);
		TS_ASSERT(rig.movie->controllerVisible());
	}

	void test_the_action_that_runs_a_list_runs_the_actions_that_the_list_holds_from_4_1_2_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (uint r = 0; r < 2; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);
			RecordingHandler handler;
			rig.movie->wired()->registerActions(2048, 2057, &handler);

			ActionListBuilder actions;
			actions.action(2048);
			actions.action(2049);
			QuickTimeModern::ControllerPerformActionList request;
			request.container = &actions.container;
			request.actionList = actions.event;
			const QuickTime::ComponentResult handled = rig.movie->wiredController()->doAction(QuickTimeModern::kActionPerformActionList, &request);

			TS_ASSERT_EQUALS(handled, r == 0 ? 0 : 1);
			TS_ASSERT_EQUALS(handler.commands.size(), r == 0 ? 0u : 2u);
			if (r == 1) {
				// there is no event, and so no target
				TS_ASSERT(handler.trackAt(0) == nullptr);
				TS_ASSERT_EQUALS(handler.eventTypeAt(0), 0u);
			}
		}
	}

	void test_the_action_that_works_an_expression_out_answers_its_number() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);

		ActionListBuilder actions;
		const WiredAtom expression = actions.constant(0, 2.5f);
		float value = 0;
		QuickTimeModern::ControllerEvaluateExpression request;
		request.container = &actions.container;
		request.expression = expression;
		request.outValue = &value;
		TS_ASSERT_EQUALS(rig.movie->wiredController()->doAction(QuickTimeModern::kActionEvaluateExpression, &request), 1);
		TS_ASSERT_EQUALS(value, 2.5f);
	}

	void test_the_action_that_works_an_expression_out_as_a_type_answers_from_5_02_on() {
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			Rig rig(releases[r]);
			rig.movie->enableWiredActions(true);

			ActionListBuilder actions;
			const WiredAtom expression = actions.constant(0, 2.5f);
			float value = 0;
			QuickTimeModern::ControllerEvaluateTyped request;
			request.container = &actions.container;
			request.expression = expression;
			request.outValue = &value;
			TS_ASSERT_EQUALS(rig.movie->wiredController()->doAction(QuickTimeModern::kActionEvaluateExpressionWithType, &request), r == 0 ? 0 : 1);
			TS_ASSERT_EQUALS(value, r == 0 ? 0.0f : 2.5f);
		}
	}

	void test_the_action_that_reads_a_parameter_answers_the_value_of_the_type() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);

		ActionListBuilder actions;
		const WiredAtom action = actions.action(1024);
		actions.parameter(action, 1, QuickTimeModernWiredTest::be32(70000));
		actions.parameter(action, 2, QuickTimeModernWiredTest::be16(300));

		int32 number = 0;
		QuickTimeModern::ControllerFetchParameter request;
		request.container = &actions.container;
		request.parentAtom = action;
		request.parameterId = 1;
		request.valueType = 3;
		request.outValue = &number;
		TS_ASSERT_EQUALS(rig.movie->wiredController()->doAction(QuickTimeModern::kActionFetchParameterAs, &request), 1);
		TS_ASSERT_EQUALS(number, 70000);

		int16 small = 0;
		request.parameterId = 2;
		request.valueType = 2;
		request.outValue = &small;
		rig.movie->wiredController()->doAction(QuickTimeModern::kActionFetchParameterAs, &request);
		TS_ASSERT_EQUALS(small, 300);
	}

	void test_the_actions_of_an_event_can_be_run_through_the_controller() {
		Rig rig(QuickTime::kVersion3_0);
		rig.movie->enableWiredActions(true);
		RecordingHandler handler;
		rig.movie->wired()->registerActions(2048, 2057, &handler);

		ActionListBuilder actions;
		const WiredAtom second = (actions.action(2048), actions.action(2049));
		QuickTimeModern::ControllerActionEvent request;
		request.container = &actions.container;
		request.atom = actions.event;
		request.track = rig.track(2);
		request.objectId = 6;
		TS_ASSERT_EQUALS(rig.movie->wiredController()->doAction(QuickTimeModern::kActionExecuteAllActionsForQTEvent, &request), 0);
		TS_ASSERT_EQUALS(handler.commands.size(), 2u);
		TS_ASSERT(handler.trackAt(0) == rig.track(2));
		TS_ASSERT_EQUALS(handler.objectAt(1), 6);

		// one action only
		request.atom = second;
		rig.movie->wiredController()->doAction(QuickTimeModern::kActionExecuteOneActionForQTEvent, &request);
		TS_ASSERT_EQUALS(handler.commands.size(), 3u);
		TS_ASSERT_EQUALS(handler.commandAt(2), 2049);
	}

	void test_a_movie_without_an_engine_runs_nothing_for_the_controller() {
		Rig rig(QuickTime::kVersion4_12);
		ActionListBuilder actions;
		actions.action(2048);
		QuickTimeModern::ControllerPerformActionList request;
		request.container = &actions.container;
		request.actionList = actions.event;

		// the action is taken, as it was before there was an engine
		TS_ASSERT_EQUALS(rig.movie->wiredController()->doAction(QuickTimeModern::kActionPerformActionList, &request), 1);
	}

	// The two times that the movie runs the idle actions of its tracks in a task

	void test_the_idle_actions_of_a_track_run_before_the_tracks_are_looked_at_from_4_1_2_on() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		rig.movie->setActive(true);

		QuickTimeModernWiredTest::ActionHandler *media = rig.handler(2);
		media->taskFlags.clear();
		media->pending = true;
		rig.movie->taskMovie(0);

		// the first call asks without drawing (0x20 and 0x800), the track says that it has actions, they run, and
		// the call that draws follows
		TS_ASSERT(media->taskFlags.size() >= 2);
		TS_ASSERT_EQUALS(media->taskFlagAt(0), 0x820u);
		TS_ASSERT_EQUALS(media->idleRuns, 1u);

		// the call that draws is the first one of the movie, which the track is made to draw whatever it has on show
		TS_ASSERT_EQUALS(media->taskFlagAt(1), (uint32)QuickTimeModern::kTaskForce);
	}

	void test_without_an_engine_or_in_3_0_the_movie_does_not_ask_for_idle_actions() {
		Rig noEngine(QuickTime::kVersion4_12);
		noEngine.movie->setActive(true);
		noEngine.handler(2)->pending = true;
		noEngine.movie->taskMovie(0);
		TS_ASSERT_EQUALS(noEngine.handler(2)->idleRuns, 1u);
		TS_ASSERT_EQUALS(noEngine.handler(2)->taskFlagAt(0), (uint32)QuickTimeModern::kTaskForce);

		Rig old(QuickTime::kVersion3_0);
		old.movie->enableWiredActions(true);
		old.movie->setActive(true);
		old.handler(2)->pending = true;
		old.movie->taskMovie(0);
		TS_ASSERT_EQUALS(old.handler(2)->taskFlagAt(0), (uint32)QuickTimeModern::kTaskForce);
		TS_ASSERT_EQUALS(old.handler(2)->idleRuns, 0u);
	}

	void test_idle_actions_that_a_track_raised_while_drawing_run_after_the_drawing() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->setActive(true);
		rig.handler(2)->raiseWhileDrawing = true;
		rig.movie->taskMovie(0);

		// the one call is the call that draws, and the actions run after it
		TS_ASSERT_EQUALS(rig.handler(2)->taskFlags.size(), 1u);
		TS_ASSERT_EQUALS(rig.handler(2)->idleRuns, 1u);

		// and nothing is left to run at the next task
		rig.movie->taskMovie(0);
		TS_ASSERT_EQUALS(rig.handler(2)->idleRuns, 1u);
	}

	void test_a_task_that_skips_the_actions_does_no_more_from_4_1_2_on() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		rig.movie->setActive(true);
		rig.handler(2)->pending = true;
		rig.movie->taskMovie(QuickTimeModern::kMovieTaskSkipActions);
		TS_ASSERT_EQUALS(rig.handler(2)->taskFlags.size(), 0u);
		TS_ASSERT_EQUALS(rig.handler(2)->idleRuns, 0u);

		// 3.0 does not know the flag
		Rig old(QuickTime::kVersion3_0);
		old.movie->setActive(true);
		old.movie->taskMovie(QuickTimeModern::kMovieTaskSkipActions);
		TS_ASSERT_EQUALS(old.handler(2)->taskFlags.size(), 1u);
	}

	void test_a_movie_that_plays_in_a_track_does_not_run_the_idle_actions_first() {
		Rig rig(QuickTime::kVersion4_12);
		rig.movie->enableWiredActions(true);
		rig.movie->setActive(true);
		rig.handler(2)->pending = true;
		rig.movie->taskMovie(QuickTimeModern::kMovieTaskChildMovie);
		TS_ASSERT_EQUALS(rig.handler(2)->taskFlagAt(0), (uint32)(QuickTimeModern::kMovieTaskChildMovie | QuickTimeModern::kTaskForce));
	}
};
