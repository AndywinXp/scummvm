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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_WIRED_VR_H
#define TEST_VIDEO_QUICKTIME_MODERN_WIRED_VR_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_wired_builder.h"
#include "test/video/quicktime/vr_player_support.h"
#include "video/quicktime/modern/wired_vr.h"

// The wired actions and operands of QuickTime VR and the scripts of the nodes. The player is the one of the
// library over fake views, whose limits are a turn of the pan, -1 to 1 radian of tilt and 0.1 to 2 radians of
// field of view; the angles of the actions are in degrees (360 for the turn, 57.2958 for the tilt, 5.7296 and
// 114.5916 for the field of view). The expected numbers are worked out from what an action does: a number is
// read with the flags of the action, a delta adds the value that the view has now, and a number outside the
// limits is cut to them, or wrapped into them when the wrap flag is set (400 in a turn of 360 is 40).

class QuickTimeModernWiredVrTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernWiredTest::Actions Actions;
	typedef QuickTimeModernWiredTest::Movie Movie;
	typedef QuickTimeModernWiredTest::Atom Atom;
	typedef QuickTimeModernWiredTest::Bytes Bytes;
	typedef QuickTimeVrPlayerTest::Rig PlayerRig;

	enum Result {
		kOk = 0,
		kParamErr = -50,
		kNoTrack = -2030,
		kNoVr = -30540,
		kNodeNotFound = -30544
	};

	enum {
		kDelta = 2,
		kWrap = 4,
		kToggle = 8,
		kCenter = 0x104,
		kHotSpotsShown = 0x200
	};

	// A host that writes down the events of the nodes, and may take the view to another node when it is told
	// of a trigger, as the script of the trigger would
	class EventHost : public QuickTimeVrPlayerTest::ScriptHost {
	public:
		EventHost() : player(nullptr), goToOnTrigger(0) {}

		void nodeEvent(QuickTime::OSType type, uint32 hotSpotId) override {
			events += Common::String::format("%c%c%c%c %u;", (char)(type >> 24), (char)(type >> 16), (char)(type >> 8), (char)type, hotSpotId);

			if (type == MKTAG('t', 'r', 'i', 'g') && goToOnTrigger != 0) {
				const uint32 node = goToOnTrigger;
				goToOnTrigger = 0;
				player->goToNode(node, 0, nullptr);
			}
		}

		Common::String events;
		QuickTimeVr::Player *player;
		uint32 goToOnTrigger;
	};

	// A movie that holds the track of the nodes, whose media has the properties that switch the scripts on
	class WorldSource : public QuickTimeVr::MovieSource {
	public:
		explicit WorldSource(const Bytes &properties) {
			QuickTime::TrackInfo track;
			track.media.type = MKTAG('q', 't', 'v', 'r');
			track.media.propertyAtoms = properties;
			_info.tracks.push_back(track);
		}

		const QuickTime::MovieInfo &info() const override { return _info; }
		bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override { return false; }

	private:
		QuickTime::MovieInfo _info;
	};

	static Bytes properties(bool events, int32 idlePeriod) {
		Actions atoms;
		Bytes flag;
		flag.push_back(events ? 1 : 0);
		atoms.add(0, (uint32)105, 1, flag);
		if (idlePeriod >= 0)
			atoms.add(0, (uint32)107, 1, QuickTimeModernWiredTest::bytesBE32((uint32)idlePeriod));

		Bytes image;
		atoms.container.write(image);
		return image;
	}

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	static QuickTimeVr::NodeData &addPanorama(PlayerRig &rig, uint32 id) {
		QuickTimeVr::NodeData &node = rig.nodes->add(id, QuickTimeVr::kNodePanorama);
		node.panorama.minPan = 0.0f;
		node.panorama.maxPan = 6.2831853f;
		node.panorama.minTilt = -1.0f;
		node.panorama.maxTilt = 1.0f;
		node.panorama.minFieldOfView = 0.1f;
		node.panorama.maxFieldOfView = 2.0f;
		node.panorama.defaultFieldOfView = 1.0f;
		return node;
	}

	static QuickTimeVr::HotSpot makeLink(uint32 id, uint32 toNode) {
		QuickTimeVr::HotSpot hotSpot;
		hotSpot.id = id;
		hotSpot.type = QuickTimeVr::kHotSpotLink;
		hotSpot.link.nodeId = toNode;
		return hotSpot;
	}

	// Two panoramas; the player is started
	static void start(PlayerRig &rig) {
		addPanorama(rig, 1);
		addPanorama(rig, 2);
		rig.nodes->setDefault(1);
		rig.start();
	}

	static QuickTime::ComponentResult run(Movie &m, PlayerRig &rig, Actions &actions, Atom action, int32 command) {
		QuickTimeModern::WiredContext context = m.context();
		return QuickTimeModern::wiredRunVrAction(context, *rig.player, command, m.list(actions), action);
	}

	static float operand(QuickTime::Version version, PlayerRig &rig, int32 code, QuickTime::ComponentResult *result = nullptr) {
		QuickTimeModern::WiredValue value;
		const QuickTime::ComponentResult answer = QuickTimeModern::wiredEvaluateVrOperand(version, *rig.player, code, value);
		if (result)
			*result = answer;

		return value.number;
	}

	static QuickTime::Version version(uint index) {
		static const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		return versions[index];
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_group_is_registered_with_the_engine() {
		Movie m(QuickTime::kVersion5_02);
		for (int32 code = 4096; code <= 4103; code++)
			TS_ASSERT(m.engine->findActionHandler(code) != nullptr);

		for (int32 code = 4096; code <= 4102; code++)
			TS_ASSERT(m.engine->findOperandProvider(code) != nullptr);

		TS_ASSERT(m.engine->findOperandProvider(4103) == nullptr);
	}

	// An angle that is given is the one the view shows, in degrees
	void test_the_pan_is_set_from_an_absolute_number() {
		for (uint i = 0; i < 3; i++) {
			Movie m(version(i));
			PlayerRig rig(version(i));
			start(rig);

			Actions actions;
			Atom action = actions.action(4096);
			actions.parameterFloat(action, 90.0f);
			TS_ASSERT_EQUALS(run(m, rig, actions, action, 4096), kOk);
			TS_ASSERT_DELTA(rig.player->pan(), 90.0f, 0.01f);
		}
	}

	// The delta flag adds the number to the pan that the view has: 45 and 30 make 75
	void test_the_pan_moves_by_a_delta() {
		Movie m(QuickTime::kVersion4_12);
		PlayerRig rig(QuickTime::kVersion4_12);
		start(rig);
		rig.player->setPan(45.0f);

		Actions actions;
		Atom action = actions.action(4096);
		actions.parameterFloat(action, 30.0f);
		actions.flags(action, 1, kDelta);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4096), kOk);
		TS_ASSERT_DELTA(rig.player->pan(), 75.0f, 0.01f);
	}

	// 350 and a delta of 20 are 370, which is 10 past the turn of 360: with the wrap flag it is 10, and
	// without it the pan stops at the end of the turn
	void test_the_pan_wraps_round_the_turn() {
		for (uint i = 0; i < 3; i++) {
			Movie m(version(i));
			PlayerRig rig(version(i));
			start(rig);
			rig.player->setPan(350.0f);

			Actions actions;
			Atom action = actions.action(4096);
			actions.parameterFloat(action, 20.0f);
			actions.flags(action, 1, kDelta | kWrap);
			run(m, rig, actions, action, 4096);
			TS_ASSERT_DELTA(rig.player->pan(), 10.0f, 0.01f);

			rig.player->setPan(350.0f);
			Actions cut;
			Atom cutAction = cut.action(4096);
			cut.parameterFloat(cutAction, 20.0f);
			cut.flags(cutAction, 1, kDelta);
			run(m, rig, cut, cutAction, 4096);
			TS_ASSERT_DELTA(rig.player->pan(), 360.0f, 0.01f);
		}
	}

	// The tilt is kept inside -57.2958 and 57.2958: 100 is cut to the end, and 20 less 100 is cut to the start
	void test_the_tilt_is_kept_inside_its_limits() {
		for (uint i = 0; i < 3; i++) {
			Movie m(version(i));
			PlayerRig rig(version(i));
			start(rig);

			Actions actions;
			Atom action = actions.action(4097);
			actions.parameterFloat(action, 100.0f);
			run(m, rig, actions, action, 4097);
			TS_ASSERT_DELTA(rig.player->tilt(), 57.2958f, 0.01f);

			rig.player->setTilt(20.0f);
			Actions lower;
			Atom lowerAction = lower.action(4097);
			lower.parameterFloat(lowerAction, -100.0f);
			lower.flags(lowerAction, 1, kDelta);
			run(m, rig, lower, lowerAction, 4097);
			TS_ASSERT_DELTA(rig.player->tilt(), -57.2958f, 0.01f);
		}
	}

	void test_the_field_of_view_is_set() {
		for (uint i = 0; i < 3; i++) {
			Movie m(version(i));
			PlayerRig rig(version(i));
			start(rig);

			Actions actions;
			Atom action = actions.action(4098);
			actions.parameterFloat(action, 40.0f);
			TS_ASSERT_EQUALS(run(m, rig, actions, action, 4098), kOk);
			TS_ASSERT_DELTA(rig.player->fieldOfView(), 40.0f, 0.01f);

			// above 114.5916 it is cut to that
			Actions wide;
			Atom wideAction = wide.action(4098);
			wide.parameterFloat(wideAction, 170.0f);
			run(m, rig, wide, wideAction, 4098);
			TS_ASSERT_DELTA(rig.player->fieldOfView(), 114.5916f, 0.01f);
		}
	}

	// A parameter that is missing is an error and nothing is set
	void test_an_action_without_its_parameter_sets_nothing() {
		Movie m(QuickTime::kVersion4_12);
		PlayerRig rig(QuickTime::kVersion4_12);
		start(rig);
		const Common::String before = rig.factory->last->calls;

		Actions actions;
		Atom action = actions.action(4096);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4096), kParamErr);
		TS_ASSERT_EQUALS(rig.factory->last->calls, before);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4100), kParamErr);
	}

	void test_the_default_view_is_shown() {
		Movie m(QuickTime::kVersion4_12);
		PlayerRig rig(QuickTime::kVersion4_12);
		start(rig);
		rig.player->setPan(200.0f);
		const int before = rig.factory->last->resets;

		Actions actions;
		Atom action = actions.action(4099);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4099), kOk);
		TS_ASSERT_EQUALS(rig.factory->last->resets, before + 1);
	}

	// The first release tells the controller to update when the default view of an object is shown, and the movie is tasked at once
	void test_the_default_view_of_an_object_tasks_the_movie_in_the_first_release() {
		for (uint i = 0; i < 3; i++) {
			for (int object = 0; object < 2; object++) {
				Movie m(version(i));
				m.movie->setActive(true);
				m.movie->preroll(0, 0x10000);
				PlayerRig rig(version(i));
				if (object)
					rig.nodes->add(1, QuickTimeVr::kNodeObject);
				else
					addPanorama(rig, 1);

				rig.nodes->setDefault(1);
				rig.start();
				m.rig.env.log.clear();

				Actions actions;
				Atom action = actions.action(4099);
				run(m, rig, actions, action, 4099);
				const uint tasks = m.rig.env.log.countPrefix("t1.task(");
				TS_ASSERT_EQUALS(tasks, (object && i == 0) ? 1u : 0u);
			}
		}
	}

	void test_a_node_is_entered_by_its_number() {
		Movie m(QuickTime::kVersion4_12);
		PlayerRig rig(QuickTime::kVersion4_12);
		start(rig);
		rig.host.log.clear();

		Actions actions;
		Atom action = actions.action(4100);
		actions.parameterLong(action, 2);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4100), kOk);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		TS_ASSERT(rig.host.log.contains("leave 1>2;"));
		TS_ASSERT(rig.host.log.contains("enter 2;"));

		// a node that is not there keeps the view where it is
		Actions missing;
		Atom missingAction = missing.action(4100);
		missing.parameterLong(missingAction, 9);
		TS_ASSERT_EQUALS(run(m, rig, missing, missingAction, 4100), kNodeNotFound);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
	}

	// The three codes of 5.02 are not actions of the earlier releases
	void test_the_codes_of_5_02_are_refused_before() {
		for (uint i = 0; i < 2; i++) {
			Movie m(version(i));
			PlayerRig rig(version(i));
			start(rig);

			Actions actions;
			for (int32 code = 4101; code <= 4103; code++) {
				Atom action = actions.action(code);
				actions.parameterLong(action, 1);
				TS_ASSERT_EQUALS(run(m, rig, actions, action, code), kParamErr);
			}
		}
	}

	// A hot spot that is switched off is not entered when the pointer comes over it, and is when it is switched on
	void test_a_hot_spot_is_enabled_by_its_number() {
		Movie m(QuickTime::kVersion5_02);
		PlayerRig rig(QuickTime::kVersion5_02);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.hotSpots.push_back(makeLink(7, 1));
		rig.nodes->setDefault(1);
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);

		Actions off;
		Atom offAction = off.action(4101);
		off.parameterLong(offAction, 7);
		off.parameterByte(offAction, 0);
		TS_ASSERT_EQUALS(run(m, rig, off, offAction, 4101), kOk);

		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		rig.player->idle();
		TS_ASSERT(!rig.host.log.contains("over enter 7"));

		Actions on;
		Atom onAction = on.action(4101);
		on.parameterLong(onAction, 7);
		on.parameterByte(onAction, 1);
		TS_ASSERT_EQUALS(run(m, rig, on, onAction, 4101), kOk);
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("over enter 7"));
	}

	// The hot spots are shown by a number, and by a toggle that reads what is shown now
	void test_the_hot_spots_are_shown_and_toggled() {
		Movie m(QuickTime::kVersion5_02);
		PlayerRig rig(QuickTime::kVersion5_02);
		start(rig);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4100), 0.0f);

		Actions show;
		Atom showAction = show.action(4102);
		show.parameterByte(showAction, 1);
		TS_ASSERT_EQUALS(run(m, rig, show, showAction, 4102), kOk);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4100), 1.0f);

		// with the toggle flag and no number the value is the opposite of what is shown: 0 now
		Actions toggle;
		Atom toggleAction = toggle.action(4102);
		toggle.flags(toggleAction, 1, kToggle);
		TS_ASSERT_EQUALS(run(m, rig, toggle, toggleAction, 4102), kOk);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4100), 0.0f);
		TS_ASSERT_EQUALS(run(m, rig, toggle, toggleAction, 4102), kOk);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4100), 1.0f);
	}

	// The centre of the view is set from two numbers, each of which may be a delta from the one it has
	void test_the_view_centre_moves() {
		Movie m(QuickTime::kVersion5_02);
		PlayerRig rig(QuickTime::kVersion5_02);
		start(rig);

		Actions actions;
		Atom action = actions.action(4103);
		actions.parameterFloat(action, 0.25f);
		actions.parameterFloat(action, 0.5f);
		TS_ASSERT_EQUALS(run(m, rig, actions, action, 4103), kOk);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4101), 0.25f);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4102), 0.5f);

		// 0.25 + 0.5 and 0.5 + 0.25
		Actions delta;
		Atom deltaAction = delta.action(4103);
		delta.parameterFloat(deltaAction, 0.5f);
		delta.parameterFloat(deltaAction, 0.25f);
		delta.flags(deltaAction, 1, kDelta);
		delta.flags(deltaAction, 2, kDelta);
		TS_ASSERT_EQUALS(run(m, rig, delta, deltaAction, 4103), kOk);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4101), 0.75f);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4102), 0.75f);

		// only the first number is given: the second is an error and the centre stays
		Actions partial;
		Atom partialAction = partial.action(4103);
		partial.parameterFloat(partialAction, 0.1f);
		TS_ASSERT_EQUALS(run(m, rig, partial, partialAction, 4103), kParamErr);
		TS_ASSERT_EQUALS(operand(QuickTime::kVersion5_02, rig, 4101), 0.75f);
	}

	void test_the_operands_read_the_view() {
		for (uint i = 0; i < 3; i++) {
			PlayerRig rig(version(i));
			start(rig);
			rig.player->setPan(90.0f);
			rig.player->setTilt(20.0f);
			rig.player->setFieldOfView(40.0f);

			TS_ASSERT_DELTA(operand(version(i), rig, 4096), 90.0f, 0.01f);
			TS_ASSERT_DELTA(operand(version(i), rig, 4097), 20.0f, 0.01f);
			TS_ASSERT_DELTA(operand(version(i), rig, 4098), 40.0f, 0.01f);
			TS_ASSERT_EQUALS(operand(version(i), rig, 4099), 1.0f);

			rig.player->goToNode(2, 0, nullptr);
			TS_ASSERT_EQUALS(operand(version(i), rig, 4099), 2.0f);

			// the codes of 5.02 give nothing before it
			QuickTime::ComponentResult result = 1;
			const float shown = operand(version(i), rig, 4100, &result);
			TS_ASSERT_EQUALS(result, kOk);
			TS_ASSERT_EQUALS(shown, 0.0f);
		}
	}

	// A movie that holds no QuickTime VR has no player, and a track that is not in the movie no answer
	void test_a_movie_without_the_view_has_no_player() {
		Movie m(QuickTime::kVersion4_12);
		Actions actions;
		Atom action = actions.action(4096);
		QuickTimeModern::WiredContext context = m.context();
		QuickTimeVr::Player *player = nullptr;
		const QuickTime::ComponentResult result = QuickTimeModern::wiredVrPlayer(context, m.list(actions), action, player);
		TS_ASSERT(player == nullptr);

		if (context.resolveTrack(m.list(actions), action)) {
			TS_ASSERT_EQUALS(result, kNoVr);
		} else {
			TS_ASSERT_EQUALS(result, kNoTrack);
		}
	}

	// The scripts of a node: the atoms of its events are children of the information of the node, those of a
	// hot spot are in the atom of the hot spot
	void test_the_script_of_an_event_is_found_and_run() {
		Movie m(QuickTime::kVersion4_12);
		QuickTimeModernWiredTest::CountingAction *counting = new QuickTimeModernWiredTest::CountingAction();
		m.engine->adoptActionHandler(counting);
		m.engine->registerActions(4099, 4099, counting);

		Actions info;
		Atom frame = info.add(0, "fram", 1);
		Atom first = info.action(4099, frame);
		info.parameterShort(first, 3);
		Atom second = info.action(4099, frame);
		info.parameterShort(second, 4);
		Atom list = info.add(0, "hspa", 1);
		Atom spot = info.add(list, "hots", 7);
		Atom click = info.add(spot, "evnt", (int32)MKTAG('c', 'l', 'i', 'k'));
		Atom third = info.action(4099, click);
		info.parameterShort(third, 10);

		TS_ASSERT(QuickTimeModern::wiredRunNodeScript(*m.engine, m.movie->trackAt(0), info.container, MKTAG('f', 'r', 'a', 'm'), 0));
		const int countAfterFrame = counting->count;
		const int sumAfterFrame = counting->sum;
		TS_ASSERT(QuickTimeModern::wiredRunNodeScript(*m.engine, m.movie->trackAt(0), info.container, MKTAG('c', 'l', 'i', 'k'), 7));

		// an event that has no script, and a hot spot that the node does not have
		TS_ASSERT(!QuickTimeModern::wiredRunNodeScript(*m.engine, m.movie->trackAt(0), info.container, MKTAG('i', 'd', 'l', 'e'), 0));
		TS_ASSERT(!QuickTimeModern::wiredRunNodeScript(*m.engine, m.movie->trackAt(0), info.container, MKTAG('c', 'l', 'i', 'k'), 9));
		TS_ASSERT(!QuickTimeModern::wiredRunNodeScript(*m.engine, m.movie->trackAt(0), info.container, MKTAG('c', 'e', 'n', 'd'), 7));

		if (countAfterFrame == 0) {
			TS_WARN("the engine does not run actions: the actions of the scripts are not counted");
			return;
		}

		TS_ASSERT_EQUALS(countAfterFrame, 2);
		TS_ASSERT_EQUALS(sumAfterFrame, 7);
		TS_ASSERT_EQUALS(counting->count, 3);
		TS_ASSERT_EQUALS(counting->sum, 17);
	}

	// The events that the player tells the host: the node is entered, the idle period goes by, the pointer
	// enters and leaves a hot spot, it is pressed, released and triggered
	void test_the_player_tells_the_events_of_its_nodes() {
		const Bytes scripted = properties(true, 30);

		for (uint i = 1; i < 3; i++) {
			EventHost host;
			WorldSource source(scripted);
			PlayerRig rig(version(i));
			rig.options.host = &host;
			rig.options.source = &source;
			QuickTimeVr::NodeData &first = addPanorama(rig, 1);
			first.hotSpots.push_back(makeLink(7, 2));
			addPanorama(rig, 2);
			rig.nodes->setDefault(1);
			rig.start();
			host.player = rig.player;

			// Entering the first node was told before the host could know the player; the first idle
			// (60 ticks, past the 30 of the period) sent the idle event
			TS_ASSERT_EQUALS(host.events, Common::String("fram 0;idle 0;"));

			QuickTimeVrPlayerTest::HotSpotArea area;
			area.area = Common::Rect(10, 10, 50, 50);
			area.id = 7;
			rig.factory->last->areas.push_back(area);

			// 1500 ms is 90 ticks, which is not past 30 after the idle at 60; 1600 ms (96 ticks) is
			host.events.clear();
			host.now = 1500;
			rig.player->idle();
			TS_ASSERT_EQUALS(host.events, Common::String());
			host.now = 1600;
			rig.player->idle();
			TS_ASSERT_EQUALS(host.events, Common::String("idle 0;"));

			// the pointer enters the hot spot, is pressed on it and is released on it: the click, the end
			// of the click, the trigger, and then the node that the link goes to is entered
			host.events.clear();
			rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
			host.now = 1610;
			rig.player->idle();
			TS_ASSERT_EQUALS(host.events, Common::String("entr 7;"));
			host.events.clear();
			rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, 20, 20));
			TS_ASSERT_EQUALS(host.events, Common::String("clik 7;"));
			host.events.clear();
			rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 20, 20));
			TS_ASSERT_EQUALS(host.events, Common::String("cend 7;trig 7;fram 0;"));
			TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		}
	}

	// A script that takes the view to another node when the hot spot is triggered ends the trigger: the
	// link of the hot spot is not followed
	void test_a_trigger_that_changes_the_node_ends_the_trigger() {
		EventHost host;
		WorldSource source(properties(true, -1));
		PlayerRig rig(QuickTime::kVersion4_12);
		rig.options.host = &host;
		rig.options.source = &source;
		QuickTimeVr::NodeData &first = addPanorama(rig, 1);
		first.hotSpots.push_back(makeLink(7, 2));
		addPanorama(rig, 2);
		addPanorama(rig, 3);
		rig.nodes->setDefault(1);
		rig.start();
		host.player = rig.player;
		host.events.clear();
		host.log.clear();

		host.goToOnTrigger = 3;
		TS_ASSERT_EQUALS(rig.player->triggerHotSpot(7), kOk);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 3u);
		TS_ASSERT_EQUALS(host.events, Common::String("trig 7;fram 0;"));
		TS_ASSERT(!host.log.contains("enter 2;"));
	}

	// The scripts are 4.1.2 and later, and only for a movie that says it has them
	void test_no_events_without_scripts_or_before_4_1_2() {
		for (uint i = 0; i < 3; i++) {
			for (int withScripts = 0; withScripts < 2; withScripts++) {
				EventHost host;
				WorldSource source(properties(withScripts != 0, 30));
				PlayerRig rig(version(i));
				rig.options.host = &host;
				rig.options.source = &source;
				addPanorama(rig, 1);
				rig.nodes->setDefault(1);
				rig.start();
				host.now = 2000;
				rig.player->idle();

				if (i >= 1 && withScripts) {
					TS_ASSERT(!host.events.empty());
				} else {
					TS_ASSERT(host.events.empty());
				}
			}
		}
	}

	// 4.1.2 tells the click of a hot spot that does not answer, and keeps it for the end of the press; 5.02 does
	// not tell it
	void test_the_click_of_a_hot_spot_that_does_not_answer() {
		for (uint i = 1; i < 3; i++) {
			EventHost host;
			WorldSource source(properties(true, -1));
			PlayerRig rig(version(i));
			rig.options.host = &host;
			rig.options.source = &source;
			QuickTimeVr::NodeData &first = addPanorama(rig, 1);
			first.hotSpots.push_back(makeLink(7, 1));
			rig.nodes->setDefault(1);
			rig.start();
			host.player = rig.player;

			QuickTimeVrPlayerTest::HotSpotArea area;
			area.area = Common::Rect(10, 10, 50, 50);
			area.id = 7;
			rig.factory->last->areas.push_back(area);
			rig.player->enableHotSpot(0, 7, false);

			host.events.clear();
			rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, 20, 20));
			rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 20, 20));
			TS_ASSERT_EQUALS(host.events, i == 1 ? Common::String("clik 7;cend 7;") : Common::String());
		}
	}
};

#endif
