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

#ifndef TEST_VIDEO_QUICKTIME_API_VR_PLAYER_H
#define TEST_VIDEO_QUICKTIME_API_VR_PLAYER_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_glue_support.h"
#include "test/video/quicktime/vr_player_support.h"
#include "video/quicktime/api.h"
#include "video/quicktime/common/region.h"

// The calls of QuickTimeVR.h on the player of a movie with panoramas and on the one of an object,
// for the three modern releases. The nodes and the views are the fakes of the tests of the player.
namespace QuickTimeApiVrTest {

typedef QuickTimeVrPlayerTest::Rig Rig;
typedef QuickTimeVr::HotSpot HotSpot;

static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

// The SDK answers of the calls that do not have a name in the library
static const QuickTime::OSErr kInvalidInstance = -2202;
static const QuickTime::OSErr kParamErr = -50;
static const QuickTime::OSErr kConstrained = -30541;
static const QuickTime::OSErr kUnimplemented = -30542;

inline QuickTimeVr::NodeData &addPanorama(Rig &rig, uint32 id) {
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

inline Common::Event mouseEvent(Common::EventType type, int x, int y) {
	Common::Event event;
	event.type = type;
	event.mouse = Common::Point(x, y);
	return event;
}

inline HotSpot makeHotSpot(uint32 id, QuickTime::OSType type, const char *name) {
	HotSpot hotSpot;
	hotSpot.id = id;
	hotSpot.type = type;
	hotSpot.name = name;
	return hotSpot;
}

// Two panoramas; the first has a door to the second and a window that does nothing.
inline void addNodes(Rig &rig) {
	QuickTimeVr::NodeData &first = addPanorama(rig, 1);
	HotSpot door = makeHotSpot(7, QuickTimeVr::kHotSpotLink, "Door");
	door.link.nodeId = 2;
	first.hotSpots.push_back(door);
	first.hotSpots.push_back(makeHotSpot(8, QuickTimeVr::kHotSpotUndefined, "Window"));
	addPanorama(rig, 2);
	rig.nodes->setDefault(1);
	rig.start();

	QuickTimeVrPlayerTest::HotSpotArea area;
	area.area = Common::Rect(10, 10, 50, 50);
	area.id = 7;
	rig.factory->last->areas.push_back(area);
	area.area = Common::Rect(60, 10, 90, 50);
	area.id = 8;
	rig.factory->last->areas.push_back(area);
}

// An object with the real view of an object and a panorama next to it
class ObjectFactory : public QuickTimeVrPlayerTest::FakeFactory {
public:
	explicit ObjectFactory(QuickTime::Version release) : _release(release) {}

	QuickTimeVr::NodeView *createView(const QuickTimeVr::NodeData &node) override {
		if (node.entry.type != QuickTimeVr::kNodeObject)
			return FakeFactory::createView(node);

		return new QuickTimeVr::ObjectView(_release, node, node.entry.startTime);
	}

	QuickTimeVr::ObjectView *objectView(QuickTimeVr::NodeView &view) override {
		return view.type() == QuickTimeVr::kNodeObject ? static_cast<QuickTimeVr::ObjectView *>(&view) : nullptr;
	}

private:
	QuickTime::Version _release;
};

struct ObjectRig {
	explicit ObjectRig(QuickTime::Version version) : rig(version) {
		delete rig.factory;
		rig.factory = new ObjectFactory(version);

		QuickTimeVr::NodeData &node = rig.nodes->add(3, QuickTimeVr::kNodeObject);
		node.entry.startTime = 0;

		QuickTimeVr::ObjectSample &object = node.object;
		object.columns = 4;
		object.rows = 3;
		object.viewDuration = 10;
		object.viewStateCount = 3;
		object.defaultViewState = 1;
		object.mouseDownViewState = 2;
		object.minPan = 0.0f;
		object.maxPan = 6.2831853f;
		object.minTilt = -0.6f;
		object.maxTilt = 0.6f;
		object.minFieldOfView = 0.1f;
		object.fieldOfView = 2.0f;
		object.defaultFieldOfView = 1.0f;
		object.animationSettings = QuickTimeVr::kAnimateViewFrames;
		object.frameRate = 12.0f;
		object.viewRate = 2.0f;
		rig.nodes->setDefault(3);
		rig.start();
	}

	Rig rig;
};

} // End of namespace QuickTimeApiVrTest

class QuickTimeApiVrPlayerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeApiVrTest::Rig Rig;

	QuickTimeVrGlueTest::GlueWorld *_world;
	QuickTime::Runtime *_runtime;

	// The calls do not depend on the release of the runtime: the player of the movie answers as its own release does
	QuickTime::Api &api() { return _runtime->api(); }

public:
	void setUp() {
		_world = new QuickTimeVrGlueTest::GlueWorld();
		QuickTime::Options options;
		options.display = QuickTime::DisplayModel::forDepth(32);
		_runtime = QuickTime::Runtime::create(QuickTime::kVersion5_02, options);
	}

	void tearDown() {
		delete _runtime;
		delete _world;
	}

	void test_the_view_of_a_panorama_in_degrees_and_in_radians() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;

			TS_ASSERT_EQUALS(api.qtvrGetAngularUnits(qtvr), 0u);
			TS_ASSERT_EQUALS(api.qtvrSetPanAngle(qtvr, 90.0f), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetPanAngle(qtvr), 90.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrSetTiltAngle(qtvr, 30.0f), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetTiltAngle(qtvr), 30.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrSetFieldOfView(qtvr, 40.0f), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetFieldOfView(qtvr), 40.0f, 0.01f);

			// A tilt beyond the limit is cut to it and the call says so
			TS_ASSERT_EQUALS(api.qtvrSetTiltAngle(qtvr, 80.0f), kConstrained);
			TS_ASSERT_DELTA(api.qtvrGetTiltAngle(qtvr), 57.2958f, 0.01f);

			TS_ASSERT_EQUALS(api.qtvrSetAngularUnits(qtvr, 1), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetAngularUnits(qtvr), 1u);
			TS_ASSERT_EQUALS(api.qtvrSetPanAngle(qtvr, 1.0f), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetPanAngle(qtvr), 1.0f, 0.0001f);
			TS_ASSERT_EQUALS(api.qtvrSetAngularUnits(qtvr, 0), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetPanAngle(qtvr), 57.2958f, 0.01f);

			TS_ASSERT_EQUALS(api.qtvrShowDefaultView(qtvr), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetPanAngle(qtvr), 0.0f, 0.01f);
			TS_ASSERT_DELTA(api.qtvrGetFieldOfView(qtvr), 57.2958f, 0.01f);

			TS_ASSERT_EQUALS(api.qtvrNudge(qtvr, 0), QuickTime::kNoErr);

			// A panorama has no centre of the view
			QuickTime::Api::QTVRFloatPoint center = {1.0f, 2.0f};
			TS_ASSERT_EQUALS(api.qtvrGetViewCenter(qtvr, &center), kUnimplemented);
			TS_ASSERT_EQUALS(api.qtvrSetViewCenter(qtvr, nullptr), kParamErr);
		}
	}

	void test_the_angles_of_a_point_and_the_limits() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;
			float pan = 0.0f;
			float tilt = 0.0f;

			// The fake view turns a hundredth of a radian for a pixel
			TS_ASSERT_EQUALS(api.qtvrPtToAngles(qtvr, Common::Point(90, 60), &pan, &tilt), QuickTime::kNoErr);
			TS_ASSERT_DELTA(pan, 5.7296f, 0.01f);
			TS_ASSERT_DELTA(tilt, 0.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrPtToAngles(qtvr, Common::Point(90, 60), nullptr, nullptr), QuickTime::kNoErr);

			float low = -1.0f;
			float high = -1.0f;
			TS_ASSERT_EQUALS(api.qtvrGetViewingLimits(qtvr, 0, &low, &high), QuickTime::kNoErr);
			TS_ASSERT_DELTA(low, 0.0f, 0.01f);
			TS_ASSERT_DELTA(high, 360.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrGetViewingLimits(qtvr, 1, &low, &high), QuickTime::kNoErr);
			TS_ASSERT_DELTA(high, 57.2958f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrGetConstraints(qtvr, 2, &low, &high), QuickTime::kNoErr);
			TS_ASSERT_DELTA(low, 5.7296f, 0.01f);
			TS_ASSERT_DELTA(high, 114.5916f, 0.01f);

			// A kind that the SDK does not number is refused, in the way of the release
			TS_ASSERT_EQUALS(api.qtvrGetViewingLimits(qtvr, 3, &low, &high), kReleases[i] == QuickTime::kVersion3_0 ? kParamErr : kUnimplemented);
			TS_ASSERT_EQUALS(api.qtvrGetConstraints(qtvr, 99, &low, &high), kReleases[i] == QuickTime::kVersion3_0 ? kParamErr : kUnimplemented);

			TS_ASSERT_EQUALS(api.qtvrSetConstraints(qtvr, 0, 10.0f, 20.0f), QuickTime::kNoErr);
			TS_ASSERT(rig.factory->last->calls.contains("constraints 0 0.17"));
			TS_ASSERT_EQUALS(api.qtvrSetConstraints(qtvr, 7, 10.0f, 20.0f), kReleases[i] == QuickTime::kVersion3_0 ? kParamErr : kUnimplemented);

			float wrapped = 0.0f;
			TS_ASSERT_EQUALS(api.qtvrWrapAndConstrain(qtvr, 0, 400.0f, &wrapped), kConstrained);
			TS_ASSERT_DELTA(wrapped, 360.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrWrapAndConstrain(qtvr, 0, 100.0f, &wrapped), QuickTime::kNoErr);
			TS_ASSERT_DELTA(wrapped, 100.0f, 0.01f);
			TS_ASSERT_EQUALS(api.qtvrWrapAndConstrain(qtvr, 1, 100.0f, nullptr), kParamErr);

			TS_ASSERT_EQUALS(api.qtvrSetPanAngle(qtvr, 0.0f), QuickTime::kNoErr);
			TS_ASSERT((api.qtvrGetConstraintStatus(qtvr) & QuickTimeVr::kLimitPanLow) != 0);
			TS_ASSERT_EQUALS(api.qtvrSetPanAngle(qtvr, 90.0f), QuickTime::kNoErr);
			TS_ASSERT((api.qtvrGetConstraintStatus(qtvr) & QuickTimeVr::kLimitPanLow) == 0);
		}
	}

	void test_the_nodes() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;

			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 1u);
			TS_ASSERT_EQUALS(api.qtvrGetNodeType(qtvr, 0), (uint32)QuickTimeVr::kNodePanorama);
			TS_ASSERT_EQUALS(api.qtvrGetNodeType(qtvr, 2), (uint32)QuickTimeVr::kNodePanorama);
			TS_ASSERT_EQUALS(api.qtvrGetNodeType(qtvr, 99), (uint32)MKTAG('?', '?', '?', '?'));

			TS_ASSERT_EQUALS(api.qtvrGoToNodeID(qtvr, 2), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 2u);
			TS_ASSERT_EQUALS(api.qtvrGoToNodeID(qtvr, 99), (QuickTime::OSErr)QuickTimeVr::kErrNodeNotFound);
			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 2u);

			// The host that does not let the view leave cancels the move
			rig.host.allowLeaving = false;
			TS_ASSERT_EQUALS(api.qtvrGoToNodeID(qtvr, 1), kReleases[i] == QuickTime::kVersion3_0 ? (QuickTime::OSErr)-1 : (QuickTime::OSErr)QuickTimeVr::kErrUserCanceled);
			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 2u);
		}
	}

	void test_the_hot_spots() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;
			uint32 id = 99;

			TS_ASSERT_EQUALS(api.qtvrPtToHotSpotID(qtvr, Common::Point(20, 20), &id), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(id, 7u);
			TS_ASSERT_EQUALS(api.qtvrPtToHotSpotID(qtvr, Common::Point(100, 100), &id), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(id, 0u);
			TS_ASSERT_EQUALS(api.qtvrPtToHotSpotID(qtvr, Common::Point(20, 20), nullptr), QuickTime::kNoErr);

			QuickTime::OSType type = 0;
			TS_ASSERT_EQUALS(api.qtvrGetHotSpotType(qtvr, 7, &type), QuickTime::kNoErr);
			TS_ASSERT_EQUALS((uint32)type, (uint32)QuickTimeVr::kHotSpotLink);
			TS_ASSERT_EQUALS(api.qtvrGetHotSpotType(qtvr, 8, &type), QuickTime::kNoErr);
			TS_ASSERT_EQUALS((uint32)type, (uint32)QuickTimeVr::kHotSpotUndefined);
			TS_ASSERT_EQUALS(api.qtvrGetHotSpotType(qtvr, 55, &type), QuickTime::kNoErr);
			TS_ASSERT_EQUALS((uint32)type, (uint32)QuickTimeVr::kHotSpotUndefined);
			TS_ASSERT_EQUALS(api.qtvrGetHotSpotType(qtvr, 0, &type), (QuickTime::OSErr)QuickTimeVr::kErrBadHotSpot);

			Common::Array<uint32> ids;
			TS_ASSERT_EQUALS(api.qtvrGetVisibleHotSpots(qtvr, ids), 2u);
			TS_ASSERT_EQUALS(ids.size(), 2u);
			TS_ASSERT_EQUALS(ids[0], 7u);
			TS_ASSERT_EQUALS(ids[1], 8u);

			QuickTime::Region region;
			TS_ASSERT_EQUALS(api.qtvrGetHotSpotRegion(qtvr, 7, region), (QuickTime::OSErr)QuickTimeVr::kErrBadHotSpot);

			// A hot spot that is switched off is not entered by the pointer
			TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(qtvr, 0, 7, false), QuickTime::kNoErr);
			rig.host.log.clear();
			rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
			rig.player->idle();
			TS_ASSERT(!rig.host.log.contains("over enter 7;"));

			TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(qtvr, 1, QuickTimeVr::kHotSpotLink, true), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(qtvr, 0, 7, true), QuickTime::kNoErr);
			rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 100, 100));
			rig.player->idle();
			rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 20, 20));
			rig.player->idle();
			TS_ASSERT(rig.host.log.contains("over enter 7;"));

			// The call does not look at the switches: what the pointer cannot enter can still be triggered
			TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(qtvr, 0, 7, false), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrTriggerHotSpot(qtvr, 7), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 2u);
			TS_ASSERT_EQUALS(api.qtvrTriggerHotSpot(qtvr, 99), (QuickTime::OSErr)QuickTimeVr::kErrBadHotSpot);

			TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(qtvr, 2, 0, false), QuickTime::kNoErr);
		}
	}

	void test_the_imaging_and_the_transitions() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;

			TS_ASSERT_EQUALS(api.qtvrSetImagingProperty(qtvr, QuickTimeVr::kImagingStatic, QuickTimeVr::kPropertyQuality, 4), QuickTime::kNoErr);
			TS_ASSERT(rig.factory->last->calls.contains("imaging 1 2 4;"));
			TS_ASSERT_EQUALS(api.qtvrSetImagingProperty(qtvr, QuickTimeVr::kImagingAll, QuickTimeVr::kPropertyQuality, 2), QuickTime::kNoErr);
			TS_ASSERT(rig.factory->last->calls.contains("imaging 2 2 2;"));

			const uint changes = rig.host.changes;
			TS_ASSERT_EQUALS(api.qtvrUpdate(qtvr, QuickTimeVr::kImagingStatic), QuickTime::kNoErr);
			TS_ASSERT(rig.host.changes > changes);
			TS_ASSERT_EQUALS(api.qtvrUpdate(qtvr, 7), kParamErr);

			TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(qtvr, 1, QuickTimeVr::kTransitionSpeed, 5), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(qtvr, 1, QuickTimeVr::kTransitionSpeed, 50), kParamErr);
			TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(qtvr, 1, QuickTimeVr::kTransitionDirection, 90), kParamErr);
			TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(qtvr, 1, QuickTimeVr::kTransitionDirection, 180), QuickTime::kNoErr);

			// There is no other kind of transition
			TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(qtvr, 2, QuickTimeVr::kTransitionSpeed, 50), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrEnableTransition(qtvr, 1, true), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrEnableTransition(qtvr, 2, true), QuickTime::kNoErr);
		}
	}

	void test_the_interaction_properties_of_a_panorama() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;

			// The value of a property goes in as a number cast to a pointer and comes out in the size that the property has
			int16 hysteresis = 0;
			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionHysteresis, (void *)(intptr)7), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionHysteresis, &hysteresis), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(hysteresis, 7);

			uint32 timeout = 0;
			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionClickTimeout, (void *)(uintptr)90), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionClickTimeout, &timeout), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(timeout, 90u);

			int32 speed = 0;
			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed, (void *)(intptr)10), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed, &speed), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(speed, 10);
			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed, (void *)(intptr)11), kParamErr);

			// The default of a property is asked for by adding a flag to its number
			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed | QuickTimeVr::kInteractionRestoreDefault, nullptr), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed, &speed), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(speed, 5);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionPanTiltSpeed | QuickTimeVr::kInteractionRestoreDefault, &speed), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(speed, 5);

			TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, 55, nullptr), (QuickTime::OSErr)QuickTimeVr::kErrBadProperty);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, 55, &speed), (QuickTime::OSErr)QuickTimeVr::kErrBadProperty);
			TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionHysteresis, nullptr), kParamErr);
		}
	}

	void test_the_view_parameters_are_those_of_quicktime_5() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(kReleases[i]);
			QuickTime::Api &api = this->api();
			addNodes(rig);
			QuickTimeVr::Player *qtvr = rig.player;
			float radians = 1.0f;
			uint32 answered = 99;

			if (kReleases[i] != QuickTime::kVersion5_02) {
				TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, 0), kUnimplemented);
				TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, 0, &answered), kUnimplemented);
				TS_ASSERT_EQUALS(answered, 0u);
					continue;
			}

			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, 0), QuickTime::kNoErr);
			TS_ASSERT_DELTA(api.qtvrGetPanAngle(qtvr), 57.2958f, 0.01f);

			// A relative value is added to the one that the view has
			radians = 0.5f;
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, QuickTimeVr::kParameterRelative), QuickTime::kNoErr);
			radians = 0.0f;
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, 0, &answered), QuickTime::kNoErr);
			TS_ASSERT_DELTA(radians, 1.5f, 0.001f);
			TS_ASSERT_EQUALS(answered, 0u);

			radians = 0.5f;
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterTilt, &radians, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterFieldOfView, &radians, 0), QuickTime::kNoErr);

			// The hot spots are shown by a flag, given as the value and not through a pointer
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterHotSpotsVisible, (void *)(uintptr)1, 0), QuickTime::kNoErr);
			byte visible = 0;
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterHotSpotsVisible, &visible, 0, nullptr), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(visible, 1);
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterHotSpotsVisible, nullptr, 0), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterHotSpotsVisible, &visible, 0, nullptr), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(visible, 0);

			QuickTime::Api::QTVRFloatPoint center = {0.0f, 0.0f};
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterCenter, &center, 0, nullptr), kUnimplemented);

			// A missing value, a flag that does not go with the parameter, and a number that is not one
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterPan, nullptr, 0), kInvalidInstance);
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, QuickTimeVr::kParameterRate), (QuickTime::OSErr)-2053);
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, QuickTimeVr::kParameterPan, &radians, QuickTimeVr::kParameterRelative, nullptr), kInvalidInstance);
			TS_ASSERT_EQUALS(api.qtvrGetViewParameter(qtvr, 0x999, &radians, 0, nullptr), kInvalidInstance);
			TS_ASSERT_EQUALS(api.qtvrSetViewParameter(qtvr, 0x999, nullptr, 0), kInvalidInstance);
		}
	}

	void test_the_calls_of_an_object() {
		using namespace QuickTimeApiVrTest;

		for (uint i = 0; i < 3; i++) {
			ObjectRig made(kReleases[i]);
			QuickTime::Api &api = this->api();
			QuickTimeVr::Player *qtvr = made.rig.player;

			TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(qtvr), 3u);
			TS_ASSERT_EQUALS(api.qtvrGetNodeType(qtvr, 0), (uint32)QuickTimeVr::kNodeObject);

			TS_ASSERT_EQUALS(api.qtvrGetCurrentViewDuration(qtvr), 10);
			TS_ASSERT_EQUALS(api.qtvrSetViewCurrentTime(qtvr, 50), (QuickTime::OSErr)QuickTimeVr::kErrOutOfRange);
			TS_ASSERT_EQUALS(api.qtvrSetViewCurrentTime(qtvr, 4), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetViewCurrentTime(qtvr), 4);

			TS_ASSERT_EQUALS(api.qtvrGetViewStateCount(qtvr), 3);
			uint16 state = 0;
			TS_ASSERT_EQUALS(api.qtvrGetViewState(qtvr, QuickTimeVr::kViewStateCurrent, &state), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(state, 1);
			TS_ASSERT_EQUALS(api.qtvrGetViewState(qtvr, QuickTimeVr::kViewStateMouseDown, &state), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(state, 2);
			TS_ASSERT_EQUALS(api.qtvrGetViewState(qtvr, 7, &state), kParamErr);
			TS_ASSERT_EQUALS(state, 2);
			TS_ASSERT_EQUALS(api.qtvrSetViewState(qtvr, QuickTimeVr::kViewStateCurrent, 3), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetViewState(qtvr, QuickTimeVr::kViewStateCurrent, &state), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(state, 3);
			TS_ASSERT_EQUALS(api.qtvrSetViewState(qtvr, 7, 1), kParamErr);

			TS_ASSERT(api.qtvrGetFrameAnimation(qtvr));
			TS_ASSERT_EQUALS(api.qtvrEnableFrameAnimation(qtvr, false), QuickTime::kNoErr);
			TS_ASSERT(!api.qtvrGetFrameAnimation(qtvr));
			TS_ASSERT_EQUALS(api.qtvrEnableViewAnimation(qtvr, true), QuickTime::kNoErr);
			TS_ASSERT(!api.qtvrGetViewAnimation(qtvr));

			bool enabled = false;
			TS_ASSERT_EQUALS(api.qtvrSetAnimationSetting(qtvr, QuickTimeVr::kAnimationPalindromeViews, true), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetAnimationSetting(qtvr, QuickTimeVr::kAnimationPalindromeViews, &enabled), QuickTime::kNoErr);
			TS_ASSERT(enabled);
			TS_ASSERT_EQUALS(api.qtvrGetAnimationSetting(qtvr, 99, &enabled), (QuickTime::OSErr)QuickTimeVr::kErrSetting);

			TS_ASSERT_EQUALS(api.qtvrGetFrameRate(qtvr), 12.0f);
			TS_ASSERT_EQUALS(api.qtvrGetViewRate(qtvr), 2.0f);
			TS_ASSERT_EQUALS(api.qtvrSetFrameRate(qtvr, 30.0f), QuickTime::kNoErr);
			TS_ASSERT_EQUALS(api.qtvrGetFrameRate(qtvr), 30.0f);
			TS_ASSERT_EQUALS(api.qtvrSetViewRate(qtvr, 1000.0f), (QuickTime::OSErr)QuickTimeVr::kErrOutOfRange);
			TS_ASSERT_EQUALS(api.qtvrGetViewRate(qtvr), 100.0f);

			// An object has a centre of the view
			QuickTime::Api::QTVRFloatPoint center = {-1.0f, -1.0f};
			TS_ASSERT_EQUALS(api.qtvrGetViewCenter(qtvr, &center), QuickTime::kNoErr);
			const QuickTime::OSErr set = api.qtvrSetViewCenter(qtvr, &center);
			TS_ASSERT(set == QuickTime::kNoErr || set == kConstrained);

			// The scale of the mouse is a float that is given by its address
			if (kReleases[i] == QuickTime::kVersion5_02) {
				float scale = 3.0f;
				TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionMouseMotionScale, &scale), QuickTime::kNoErr);
				scale = 0.0f;
				TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(qtvr, QuickTimeVr::kInteractionMouseMotionScale, &scale), QuickTime::kNoErr);
				TS_ASSERT_DELTA(scale, 3.0f, 0.01f);
				TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionMouseMotionScale, nullptr), kParamErr);
				TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(qtvr, QuickTimeVr::kInteractionMouseMotionScale | QuickTimeVr::kInteractionRestoreDefault, nullptr), QuickTime::kNoErr);
			}

		}
	}

	void test_a_panorama_has_none_of_the_object_calls() {
		using namespace QuickTimeApiVrTest;

		Rig rig(QuickTime::kVersion5_02);
		QuickTime::Api &api = this->api();
		addNodes(rig);
		QuickTimeVr::Player *qtvr = rig.player;
		uint16 state = 5;
		bool enabled = true;

		TS_ASSERT_EQUALS(api.qtvrGetViewStateCount(qtvr), 0);
		TS_ASSERT_EQUALS(api.qtvrGetViewState(qtvr, QuickTimeVr::kViewStateCurrent, &state), kUnimplemented);
		TS_ASSERT_EQUALS(state, 5);
		TS_ASSERT_EQUALS(api.qtvrSetViewState(qtvr, QuickTimeVr::kViewStateCurrent, 1), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrEnableFrameAnimation(qtvr, true), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrEnableViewAnimation(qtvr, true), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrGetAnimationSetting(qtvr, QuickTimeVr::kAnimationPalindromeViews, &enabled), kUnimplemented);
		TS_ASSERT(enabled);
		TS_ASSERT_EQUALS(api.qtvrSetAnimationSetting(qtvr, QuickTimeVr::kAnimationPalindromeViews, true), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrSetFrameRate(qtvr, 3.0f), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrSetViewRate(qtvr, 3.0f), kUnimplemented);
		TS_ASSERT_EQUALS(api.qtvrGetFrameRate(qtvr), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrGetViewRate(qtvr), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrGetCurrentViewDuration(qtvr), 0);
		TS_ASSERT_EQUALS(api.qtvrGetViewCurrentTime(qtvr), 0);
		TS_ASSERT_EQUALS(api.qtvrSetViewCurrentTime(qtvr, 1), kUnimplemented);
		TS_ASSERT(!api.qtvrGetFrameAnimation(qtvr));
		TS_ASSERT(!api.qtvrGetViewAnimation(qtvr));
	}

	// Without an instance the calls answer as the SDK does for one that is not valid
	void test_every_call_refuses_a_missing_instance() {
		using namespace QuickTimeApiVrTest;

		QuickTime::Api &api = this->api();
		QuickTimeVr::Player *none = nullptr;
		float value = 0.0f;
		uint32 id = 0;
		uint16 state = 0;
		bool enabled = false;
		QuickTime::OSType type = 0;
		Common::Array<uint32> ids;
		QuickTime::Region region;
		QuickTime::Api::QTVRFloatPoint center = {0.0f, 0.0f};

		TS_ASSERT_EQUALS(api.qtvrSetViewParameter(none, QuickTimeVr::kParameterPan, &value, 0), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewParameter(none, QuickTimeVr::kParameterPan, &value, 0, nullptr), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetPanAngle(none, 1.0f), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetPanAngle(none), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrSetTiltAngle(none, 1.0f), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetTiltAngle(none), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrSetFieldOfView(none, 1.0f), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetFieldOfView(none), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrShowDefaultView(none), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetViewCenter(none, &center), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewCenter(none, &center), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrNudge(none, 0), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGoToNodeID(none, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetCurrentNodeID(none), 0u);
		TS_ASSERT_EQUALS(api.qtvrGetNodeType(none, 1), (uint32)MKTAG('?', '?', '?', '?'));
		TS_ASSERT_EQUALS(api.qtvrPtToHotSpotID(none, Common::Point(1, 1), &id), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetHotSpotType(none, 1, &type), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrTriggerHotSpot(none, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrEnableHotSpot(none, 2, 0, true), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetVisibleHotSpots(none, ids), 0u);
		TS_ASSERT_EQUALS(api.qtvrGetHotSpotRegion(none, 1, region), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetFrameRate(none, 1.0f), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetFrameRate(none), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrSetViewRate(none, 1.0f), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewRate(none), 0.0f);
		TS_ASSERT_EQUALS(api.qtvrSetViewCurrentTime(none, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewCurrentTime(none), 0);
		TS_ASSERT_EQUALS(api.qtvrGetCurrentViewDuration(none), 0);
		TS_ASSERT_EQUALS(api.qtvrSetViewState(none, 0, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewState(none, 0, &state), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewStateCount(none), 0);
		TS_ASSERT_EQUALS(api.qtvrSetAnimationSetting(none, 1, true), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetAnimationSetting(none, 1, &enabled), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrEnableFrameAnimation(none, true), kInvalidInstance);
		TS_ASSERT(!api.qtvrGetFrameAnimation(none));
		TS_ASSERT_EQUALS(api.qtvrEnableViewAnimation(none, true), kInvalidInstance);
		TS_ASSERT(!api.qtvrGetViewAnimation(none));
		TS_ASSERT_EQUALS(api.qtvrSetImagingProperty(none, 1, 1, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrUpdate(none, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetTransitionProperty(none, 1, 1, 1), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrEnableTransition(none, 1, true), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetAngularUnits(none, 1), kParamErr);
		TS_ASSERT_EQUALS(api.qtvrGetAngularUnits(none), (uint32)-1);
		TS_ASSERT_EQUALS(api.qtvrPtToAngles(none, Common::Point(1, 1), &value, &value), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrWrapAndConstrain(none, 0, 1.0f, &value), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetInteractionProperty(none, 1, nullptr), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetInteractionProperty(none, 1, &value), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetViewingLimits(none, 0, &value, &value), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrGetConstraintStatus(none), 0u);
		TS_ASSERT_EQUALS(api.qtvrGetConstraints(none, 0, &value, &value), kInvalidInstance);
		TS_ASSERT_EQUALS(api.qtvrSetConstraints(none, 0, 1.0f, 2.0f), kInvalidInstance);
	}
};

#endif
