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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/video/quicktime/vr_player_support.h"

#include "video/quicktime/vr/numerics.h"

// The player of the second file format over fake nodes and views: the order and the answers of a
// change of node, the hot spots under the pointer, the units of the angles and the answers of the
// calls that differ between the releases. The numbers that the original answered are in the
// comments of the tests.

class QuickTimeVrPlayerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrPlayerTest::Rig Rig;
	typedef QuickTimeVr::HotSpot HotSpot;

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	// A panorama that turns a whole circle and holds the tilt and the field of view inside a few
	// limits.
	static QuickTimeVr::NodeData &addPanorama(Rig &rig, uint32 id) {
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

	static HotSpot makeHotSpot(uint32 id, QuickTime::OSType type, const char *name) {
		HotSpot hotSpot;
		hotSpot.id = id;
		hotSpot.type = type;
		hotSpot.name = name;
		return hotSpot;
	}

	static void setup(Rig &rig) {
		addPanorama(rig, 1);
		addPanorama(rig, 2);
		rig.nodes->setDefault(1);
	}

public:
	// The first node is the default one; the host hears of it and the view has the size of the
	// picture.
	void testEntersTheDefaultNode() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.nodes->setDefault(2);

		TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("enter 2;status '';"));
		TS_ASSERT_EQUALS(rig.factory->last->width, 160);
		TS_ASSERT_EQUALS(rig.factory->last->height, 120);
		TS_ASSERT_EQUALS(rig.player->nodeCount(), 2u);
		TS_ASSERT_EQUALS(rig.player->nodeIdAt(1), 2u);
		TS_ASSERT_EQUALS(rig.player->nodeIdAt(2), 0u);
		TS_ASSERT_EQUALS((int)rig.player->nodeType(2), (int)QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS((int)rig.player->nodeType(9), 0);
	}

	void testBadNodeStopsTheStart() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.factory->failNext = true;

		TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrBadNodeData);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 0u);
		TS_ASSERT(rig.player->node() == nullptr);
	}

	// A view that is left is remembered, and the node before the current one is where the view goes
	// back to.
	void testGoBackReturnsToTheViewThatWasLeft() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		TS_ASSERT_EQUALS(rig.player->setPan(30.0f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->setTilt(10.0f), (int32)QuickTimeVr::kErrNone);
		float firstPan = rig.player->pan();
		float firstTilt = rig.player->tilt();

		TS_ASSERT_EQUALS(rig.player->goToNode(2, 0, nullptr), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		TS_ASSERT_EQUALS(rig.player->pan(), 0.0f);

		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
		TS_ASSERT_EQUALS(rig.player->pan(), firstPan);
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.player->tilt(), firstTilt);

		// There is nothing before the first node: nothing happens and it is no error.
		rig.host.log.clear();
		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
		TS_ASSERT_EQUALS(rig.host.log, Common::String());
	}

	void testViewPartsOfAGoTo() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		QuickTimeVr::ViewState view;
		view.pan = 2.0f;
		view.tilt = 0.5f;
		view.fieldOfView = 0.75f;

		TS_ASSERT_EQUALS(rig.player->goToNode(2, 1 | 2 | 4, &view), (int32)QuickTimeVr::kErrNone);
		rig.player->idle();

		// The view of a node is set up when the node is drawn first: the field of view, then the
		// tilt, then the pan.
		const Common::String &calls = rig.factory->last->calls;
		const char *fov = strstr(calls.c_str(), "fov 0.750000;");
		const char *pan = strstr(calls.c_str(), "pan 2.000000;");
		const char *tilt = strstr(calls.c_str(), "tilt 0.500000;");
		TS_ASSERT(fov && pan && tilt);
		TS_ASSERT(fov < tilt && tilt < pan);

		// A part that is not asked for keeps the default of the node.
		TS_ASSERT_EQUALS(rig.player->goToNode(1, 2, &view), (int32)QuickTimeVr::kErrNone);
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.factory->last->state.tilt, 0.5f);
	}

	// A node that does not exist is -30544; nothing is left of the node that was asked for.
	void testUnknownNode() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		TS_ASSERT_EQUALS(rig.player->goToNode(77, 0, nullptr), (int32)QuickTimeVr::kErrNodeNotFound);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
		TS_ASSERT(rig.player->goToNode(0, 0, nullptr) == QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
	}

	// The first releases ask the host before they look for the node, with the number that the call
	// gave; a refusal is -1, and the view that was taken off the stack for a way back is put back.
	void testLeavingIsAskedFirstAtTheFirstRelease() {
		Rig rig(QuickTime::kVersion3_0);
		setup(rig);
		rig.start();
		rig.player->goToNode(2, 0, nullptr);
		rig.host.log.clear();

		rig.host.allowLeaving = false;
		TS_ASSERT_EQUALS(rig.player->goToNode(77, 0, nullptr), (int32)-1);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("leave 2>77;"));

		// The first node stays on the stack of the views: when the host agrees the way back goes
		// there.
		rig.host.log.clear();
		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)-1);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("leave 2>1;"));
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);

		rig.host.allowLeaving = true;
		rig.host.log.clear();
		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);

		// The default node is named by its special number to the host.
		rig.host.log.clear();
		rig.player->goToNode(QuickTimeVr::kNodeIdDefault, 0, nullptr);
		TS_ASSERT(strstr(rig.host.log.c_str(), "leave 1>2147483649;") != nullptr);
	}

	// The later releases look for the node first and ask the host with its number; a refusal is a
	// cancel.
	void testLeavingIsAskedAfterTheLookupLater() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();
		rig.player->goToNode(2, 0, nullptr);
		rig.host.log.clear();

		TS_ASSERT_EQUALS(rig.player->goToNode(77, 0, nullptr), (int32)QuickTimeVr::kErrNodeNotFound);
		TS_ASSERT_EQUALS(rig.host.log, Common::String());

		rig.host.allowLeaving = false;
		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdDefault, 0, nullptr), (int32)QuickTimeVr::kErrUserCanceled);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("leave 2>1;"));
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);

		rig.host.allowLeaving = true;
		TS_ASSERT_EQUALS(rig.player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
	}

	// The angles of the host are degrees that are read back rounded down to 1/65536 of a degree.
	void testAnglesAreDegrees() {
		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			setup(rig);
			rig.start();

			TS_ASSERT_EQUALS(rig.player->setTilt(5.0f), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(rig.player->tilt(), (float)(327679 / 65536.0));
			TS_ASSERT_EQUALS(rig.player->setPan(45.0f), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(rig.player->pan(), 45.0f);
			TS_ASSERT_EQUALS(rig.player->setFieldOfView(35.0f), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(rig.player->fieldOfView(), (float)(2293759 / 65536.0));
		}
	}

	void testAnglesInRadians() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();
		rig.player->setAngularUnits(QuickTimeVr::kUnitsRadians);

		TS_ASSERT_EQUALS((int)rig.player->angularUnits(), (int)QuickTimeVr::kUnitsRadians);
		TS_ASSERT_EQUALS(rig.player->setPan(1.25f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 1.25f);
		TS_ASSERT_EQUALS(rig.player->pan(), 1.25f);

		// A view that is moved past a limit is cut to it and the call says so.
		TS_ASSERT_EQUALS(rig.player->setTilt(2.0f), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(rig.player->tilt(), 1.0f);
		TS_ASSERT_EQUALS(rig.player->constraintStatus(), (uint32)QuickTimeVr::kLimitTiltHigh);
	}

	// The limits and the constraints are in the units of the host; a kind that is not an angle is
	// an error, and the release says which.
	void testLimitsAndKinds() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		float minimum = 0.0f;
		float maximum = 0.0f;
		TS_ASSERT_EQUALS(rig.player->getLimits(QuickTimeVr::kViewTilt, minimum, maximum), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(maximum, radiansFloor(1.0f));
		TS_ASSERT_EQUALS(minimum, -radiansFloor(1.0f));
		TS_ASSERT_EQUALS(rig.player->getConstraints(QuickTimeVr::kViewFieldOfView, minimum, maximum), (int32)QuickTimeVr::kErrNone);

		TS_ASSERT_EQUALS(rig.player->getLimits(QuickTimeVr::kViewCenterH, minimum, maximum), (int32)QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(rig.player->setConstraints(QuickTimeVr::kViewCenterV, 0.0f, 1.0f), (int32)QuickTimeVr::kErrUnimplemented);

		rig.factory->last->calls.clear();
		TS_ASSERT_EQUALS(rig.player->setConstraints(QuickTimeVr::kViewPan, 10.0f, 20.0f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String("constraints 0 0.174533 0.349066;"));

		Rig first(QuickTime::kVersion3_0);
		setup(first);
		first.start();
		TS_ASSERT_EQUALS(first.player->getLimits(QuickTimeVr::kViewCenterH, minimum, maximum), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(first.player->getConstraints((QuickTimeVr::ViewKind)3, minimum, maximum), (int32)QuickTimeVr::kErrParam);
	}

	// A value is brought inside the constraints without the view moving; the answer says whether it
	// had to be changed.
	void testWrapAndConstrain() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		float result = 0.0f;
		TS_ASSERT_EQUALS(rig.player->wrapAndConstrain(QuickTimeVr::kViewTilt, 30.0f, result), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(result, QuickTimeVr::radiansToDegrees(QuickTimeVr::degreesToRadians(30.0f, false), false));
		TS_ASSERT_EQUALS(rig.player->wrapAndConstrain(QuickTimeVr::kViewTilt, 80.0f, result), (int32)QuickTimeVr::kErrConstrained);
		TS_ASSERT_EQUALS(result, radiansFloor(1.0f));
		TS_ASSERT_EQUALS(rig.player->tilt(), 0.0f);
	}

	// The point of the picture that a view shows is a point of the movie: the picture is not always
	// at its corner.
	void testPointsAreInTheCoordinatesOfTheMovie() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.options.viewRect = Common::Rect(10, 20, 170, 140);
		rig.start();

		float pan, tilt;
		TS_ASSERT(rig.player->pointToAngles(Common::Point(10 + 80, 20 + 60), pan, tilt));
		TS_ASSERT_EQUALS(pan, 0.0f);
		TS_ASSERT_EQUALS(tilt, 0.0f);

		Common::Point point;
		TS_ASSERT(rig.player->anglesToPoint(0.0f, 0.0f, point));
		TS_ASSERT_EQUALS(point.x, 90);
		TS_ASSERT_EQUALS(point.y, 80);
	}

	// A node that holds a hot spot answers a point inside its area; its type is read from the node.
	void testHotSpotQueries() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.hotSpots.push_back(makeHotSpot(7, QuickTimeVr::kHotSpotLink, "Door"));
		node.hotSpots.push_back(makeHotSpot(9, QuickTimeVr::kHotSpotUrl, ""));
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);

		TS_ASSERT_EQUALS(rig.player->hotSpotAt(Common::Point(20, 20)), 7u);
		TS_ASSERT_EQUALS(rig.player->hotSpotAt(Common::Point(60, 20)), 0u);
		TS_ASSERT_EQUALS((int)rig.player->hotSpotType(7), (int)QuickTimeVr::kHotSpotLink);
		TS_ASSERT_EQUALS((int)rig.player->hotSpotType(9), (int)QuickTimeVr::kHotSpotUrl);
		TS_ASSERT_EQUALS((int)rig.player->hotSpotType(3), (int)QuickTimeVr::kHotSpotUndefined);
		TS_ASSERT_EQUALS((int)rig.player->hotSpotType(0), 0);

		Common::Array<uint32> ids;
		TS_ASSERT_EQUALS(rig.player->visibleHotSpots(ids), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(ids.size(), 1u);
	}

	// The pointer that comes over a hot spot enters it, moves within it and leaves it: the host
	// hears of each, the bar shows the name and the cursor is the one for a link. Over the picture
	// without a hot spot the cursor is the hand of the panorama.
	void testPointerOverAHotSpot() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.hotSpots.push_back(makeHotSpot(7, QuickTimeVr::kHotSpotLink, "Door"));
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);
		rig.host.log.clear();

		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over enter 7;status 'Door';cursor -32000;"));

		rig.host.log.clear();
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 30, 30));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over within 7;"));

		rig.host.log.clear();
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 100, 100));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over leave 7;status '';cursor -19000;"));

		// A pointer that leaves the picture is not over anything.
		rig.host.log.clear();
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 400, 100));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String());
	}

	// A hot spot that is switched off is not entered; the id beats the type and the type beats the
	// rest.
	void testSwitchedHotSpotsAreNotEntered() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.hotSpots.push_back(makeHotSpot(7, QuickTimeVr::kHotSpotLink, "Door"));
		node.hotSpots.push_back(makeHotSpot(8, QuickTimeVr::kHotSpotLink, "Window"));
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);
		area.area = Common::Rect(60, 10, 90, 50);
		area.id = 8;
		rig.factory->last->areas.push_back(area);

		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		rig.player->idle();
		rig.host.log.clear();

		// Every link is off: the pointer is over the door and the door does not answer.
		TS_ASSERT_EQUALS(rig.player->enableHotSpot(1, QuickTimeVr::kHotSpotLink, false), (int32)QuickTimeVr::kErrNone);
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over leave 7;status '';cursor -19000;"));

		// The window is switched on by its own number, over the type.
		TS_ASSERT_EQUALS(rig.player->enableHotSpot(0, 8, true), (int32)QuickTimeVr::kErrNone);
		rig.host.log.clear();
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 70, 20));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over enter 8;status 'Window';cursor -32000;"));

		// Everything on again; a change of node would do the same.
		TS_ASSERT_EQUALS(rig.player->enableHotSpot(2, 0, true), (int32)QuickTimeVr::kErrNone);
		rig.host.log.clear();
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("over leave 8;status '';over enter 7;status 'Door';"));
	}

	// A link goes to its node with the parts of the view it names; a link without a field of view
	// keeps the one that the view has.
	void testTriggerALink() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		HotSpot link = makeHotSpot(7, QuickTimeVr::kHotSpotLink, "Door");
		link.link.nodeId = 2;
		link.link.validMask = 1;
		link.link.pan = 0.5f;
		node.hotSpots.push_back(link);
		addPanorama(rig, 2);
		rig.start();
		rig.player->setFieldOfView(40.0f);
		float kept = rig.factory->last->state.fieldOfView;
		rig.host.log.clear();

		TS_ASSERT_EQUALS(rig.player->triggerHotSpot(7), (int32)QuickTimeVr::kErrNone);
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("leave 1>2;enter 2;status '';"));
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.5f);
		TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, kept);

		TS_ASSERT_EQUALS(rig.player->triggerHotSpot(99), (int32)QuickTimeVr::kErrBadHotSpot);
	}

	// A hot spot of the type address hands the address to the host.
	void testTriggerAnAddress() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		HotSpot page = makeHotSpot(5, QuickTimeVr::kHotSpotUrl, "");
		page.url = "http://example.com/";
		node.hotSpots.push_back(page);
		rig.start();
		rig.host.log.clear();

		TS_ASSERT_EQUALS(rig.player->triggerHotSpot(5), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("url http://example.com/;"));
	}

	// A cursor does not change while the movie is not the one that the user works with, in the
	// releases that say so.
	void testCursorFollowsTheActiveState() {
		Rig later(QuickTime::kVersion4_12);
		setup(later);
		later.start();
		later.player->setActive(false);
		later.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		later.player->idle();
		TS_ASSERT_EQUALS(later.host.log.find("cursor"), Common::String::npos);

		later.player->setActive(true);
		later.player->idle();
		TS_ASSERT(later.host.log.find("cursor -19000;") != Common::String::npos);

		Rig first(QuickTime::kVersion3_0);
		setup(first);
		first.start();
		first.player->setActive(false);
		first.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
		first.player->idle();
		TS_ASSERT(first.host.log.find("cursor -19000;") != Common::String::npos);
	}

	// The imaging settings of a node go to its view: the picture at rest and the picture in motion,
	// each with its quality.
	void testImagingSettings() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.nodes->still.present = true;
		rig.nodes->still.validFlags = 2;
		rig.nodes->still.quality = 1023;
		rig.start();

		const char *expected = "imaging 1 1 2;imaging 1 2 1023;imaging 1 3 3;imaging 2 1 2;imaging 2 2 256;imaging 2 3 3;";
		TS_ASSERT(rig.factory->last->calls.hasPrefix(expected));

		rig.factory->last->calls.clear();
		TS_ASSERT_EQUALS(rig.player->setImagingProperty(QuickTimeVr::kImagingMotion, QuickTimeVr::kPropertyQuality, 512), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String("imaging 2 1 2;imaging 2 2 512;imaging 2 3 3;"));

		rig.factory->last->calls.clear();
		rig.player->setImagingProperty(QuickTimeVr::kImagingAll, QuickTimeVr::kPropertyDirectDraw, 0);
		TS_ASSERT(rig.factory->last->calls.find("imaging 1 3 1;") != Common::String::npos);
		TS_ASSERT(rig.factory->last->calls.find("imaging 2 3 1;") != Common::String::npos);
	}

	// An update draws with the settings of its mode; a mode that does not exist is a parameter
	// error.
	void testUpdateAndDraw() {
		Rig rig(QuickTime::kVersion4_12);
		setup(rig);
		rig.start();

		Graphics::ManagedSurface surface(160, 120, Graphics::PixelFormat::createFormatCLUT8());
		uint before = rig.host.changes;

		TS_ASSERT_EQUALS(rig.player->update(QuickTimeVr::kImagingMotion), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(rig.host.changes > before);
		TS_ASSERT(rig.player->needsDraw());
		TS_ASSERT(rig.player->draw(surface));
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingMotion);
		TS_ASSERT(!rig.player->needsDraw());

		TS_ASSERT_EQUALS(rig.player->update(QuickTimeVr::kImagingAll), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->update(QuickTimeVr::kImagingStatic), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(rig.player->draw(surface));
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingStatic);
	}

private:
	// What a view that holds a number of radians reads back in degrees.
	static float radiansFloor(float radians) {
		return QuickTimeVr::radiansToDegrees(radians, false);
	}
};

#endif
