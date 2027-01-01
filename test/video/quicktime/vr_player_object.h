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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_OBJECT_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_OBJECT_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "common/keyboard.h"

#include "test/video/quicktime/vr_player_support.h"

// What a host can do with an object movie: the keys that start and stop the animation, the volume
// keys, and the calls for the view states, the animation, the rates and the time of the view.

namespace QuickTimeVrPlayerObjectTest {

static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

// The host with a volume that the test can read
class VolumeHost : public QuickTimeVrPlayerTest::ScriptHost {
public:
	VolumeHost() : volumeValue(256) {}

	bool hasSound() const override { return true; }
	int volume() const override { return volumeValue; }
	void setVolume(int value) override { volumeValue = value; }

	int volumeValue;
};

// Makes the real view of an object, and fake ones for the panoramas
class ObjectFactory : public QuickTimeVrPlayerTest::FakeFactory {
public:
	explicit ObjectFactory(QuickTime::Version release) : object(nullptr), _release(release) {}

	QuickTimeVr::NodeView *createView(const QuickTimeVr::NodeData &node) override {
		if (node.entry.type != QuickTimeVr::kNodeObject)
			return FakeFactory::createView(node);

		object = new QuickTimeVr::ObjectView(_release, node, node.entry.startTime);
		return object;
	}

	QuickTimeVr::ObjectView *objectView(QuickTimeVr::NodeView &view) override {
		return view.type() == QuickTimeVr::kNodeObject ? static_cast<QuickTimeVr::ObjectView *>(&view) : nullptr;
	}

	QuickTimeVr::ObjectView *object;

private:
	QuickTime::Version _release;
};

struct ObjectRig {
	ObjectRig(QuickTime::Version version, uint32 animation, QuickTime::ResourcePack *pack = nullptr) : rig(version), factory(new ObjectFactory(version)) {
		delete rig.factory;
		rig.factory = factory;
		rig.options.host = &host;
		rig.options.resources = pack;

		rig.nodes->add(1, QuickTimeVr::kNodePanorama);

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
		object.animationSettings = animation;
		object.frameRate = 12.0f;
		object.viewRate = 2.0f;
		rig.nodes->setDefault(3);
	}

	bool key(Common::KeyCode code, int flags = 0) {
		Common::Event event;

		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.flags = flags;
		return rig.player->handleEvent(event);
	}

	QuickTimeVrPlayerTest::Rig rig;
	VolumeHost host;
	ObjectFactory *factory;
};

} // End of namespace QuickTimeVrPlayerObjectTest

class QuickTimeVrPlayerObjectTestSuite : public CxxTest::TestSuite {
public:
	// Space starts and stops the animation of the views and Return the one of the frames, for a movie that animates;
	// a movie that does not keeps still and the keys are taken all the same.
	void testSpaceAndReturnToggleTheAnimation() {
		using namespace QuickTimeVrPlayerObjectTest;

		for (int i = 0; i < 3; i++) {
			ObjectRig made(kReleases[i], QuickTimeVr::kAnimateViews | QuickTimeVr::kAnimateViewFrames);

			made.rig.start();
			made.rig.player->setKeysEnabled(true);
			TS_ASSERT(made.factory->object->viewAnimationEnabled());
			TS_ASSERT(made.factory->object->frameAnimationEnabled());

			TS_ASSERT(made.key(Common::KEYCODE_SPACE));
			TS_ASSERT(!made.factory->object->viewAnimationEnabled());
			TS_ASSERT(made.factory->object->frameAnimationEnabled());

			TS_ASSERT(made.key(Common::KEYCODE_RETURN));
			TS_ASSERT(!made.factory->object->frameAnimationEnabled());

			TS_ASSERT(made.key(Common::KEYCODE_SPACE));
			TS_ASSERT(made.factory->object->viewAnimationEnabled());

			TS_ASSERT(made.key(Common::KEYCODE_RETURN));
			TS_ASSERT(made.factory->object->frameAnimationEnabled());

			ObjectRig still(kReleases[i], 0);

			still.rig.start();
			still.rig.player->setKeysEnabled(true);
			TS_ASSERT(still.key(Common::KEYCODE_SPACE));
			TS_ASSERT(still.key(Common::KEYCODE_RETURN));
			TS_ASSERT(!still.factory->object->viewAnimationEnabled());
			TS_ASSERT(!still.factory->object->frameAnimationEnabled());
		}
	}

	// The two keys belong to objects: over a panorama they are not taken.
	void testTheKeysAreNotTakenOverAPanorama() {
		using namespace QuickTimeVrPlayerObjectTest;

		ObjectRig made(QuickTime::kVersion4_12, QuickTimeVr::kAnimateViews);

		made.rig.nodes->setDefault(1);
		made.rig.start();
		made.rig.player->setKeysEnabled(true);
		TS_ASSERT(!made.key(Common::KEYCODE_SPACE));
		TS_ASSERT(!made.key(Common::KEYCODE_RETURN));
	}

	// Control and the up or down arrow set the volume by steps of 64, and the arrows are taken.
	void testControlWithTheArrowsSetsTheVolume() {
		using namespace QuickTimeVrPlayerObjectTest;

		for (int i = 0; i < 3; i++) {
			ObjectRig made(kReleases[i], 0);

			made.rig.start();
			made.rig.player->setKeysEnabled(true);
			made.host.volumeValue = 100;

			TS_ASSERT(made.key(Common::KEYCODE_UP, Common::KBD_CTRL));
			TS_ASSERT_EQUALS(made.host.volumeValue, 164);
			TS_ASSERT(made.key(Common::KEYCODE_DOWN, Common::KBD_CTRL));
			TS_ASSERT(made.key(Common::KEYCODE_DOWN, Common::KBD_CTRL));
			TS_ASSERT_EQUALS(made.host.volumeValue, 36);
			TS_ASSERT(made.key(Common::KEYCODE_DOWN, Common::KBD_CTRL));
			TS_ASSERT_EQUALS(made.host.volumeValue, 0);

			TS_ASSERT(made.key(Common::KEYCODE_UP, Common::KBD_META | Common::KBD_SHIFT));
			made.host.volumeValue = 256;
			TS_ASSERT(made.key(Common::KEYCODE_UP, Common::KBD_CTRL | Common::KBD_SHIFT));
			TS_ASSERT_EQUALS(made.host.volumeValue, 320);
		}
	}

	// The calls for the view states, the animation, the rates and the time of the object that the view is in.
	void testTheObjectCalls() {
		using namespace QuickTimeVrPlayerObjectTest;

		for (int i = 0; i < 3; i++) {
			ObjectRig made(kReleases[i], QuickTimeVr::kAnimateViewFrames);
			QuickTimeVr::Player *player;
			uint16 state = 0;

			made.rig.start();
			player = made.rig.player;

			TS_ASSERT_EQUALS(player->currentViewDuration(), 10);
			TS_ASSERT_EQUALS(player->setViewCurrentTime(50), QuickTimeVr::kErrOutOfRange);
			TS_ASSERT_EQUALS(player->setViewCurrentTime(4), QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(player->viewCurrentTime(), 4);

			TS_ASSERT_EQUALS(player->viewStateCount(), 3);
			TS_ASSERT_EQUALS(player->getViewState(QuickTimeVr::kViewStateCurrent, state), QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(state, 1);
			TS_ASSERT_EQUALS(player->getViewState(QuickTimeVr::kViewStateMouseDown, state), QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(state, 2);
			TS_ASSERT_EQUALS(player->getViewState(7, state), QuickTimeVr::kErrParam);

			const uint changes = made.host.changes;

			TS_ASSERT_EQUALS(player->setViewState(QuickTimeVr::kViewStateCurrent, 3), QuickTimeVr::kErrNone);
			TS_ASSERT(made.host.changes > changes);
			player->getViewState(QuickTimeVr::kViewStateCurrent, state);
			TS_ASSERT_EQUALS(state, 3);
			TS_ASSERT_EQUALS(player->setViewState(QuickTimeVr::kViewStateDefault, 9), QuickTimeVr::kErrViewState);
			player->getViewState(QuickTimeVr::kViewStateDefault, state);
			TS_ASSERT_EQUALS(state, 3);

			TS_ASSERT(player->frameAnimation());
			TS_ASSERT_EQUALS(player->enableFrameAnimation(false), QuickTimeVr::kErrNone);
			TS_ASSERT(!player->frameAnimation());
			TS_ASSERT_EQUALS(player->enableViewAnimation(true), QuickTimeVr::kErrNone);
			TS_ASSERT(made.factory->object->viewAnimationEnabled());

			bool enabled = true;

			TS_ASSERT_EQUALS(player->setAnimationSetting(QuickTimeVr::kAnimationPalindromeViews, true), QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(player->getAnimationSetting(QuickTimeVr::kAnimationPalindromeViews, enabled), QuickTimeVr::kErrNone);
			TS_ASSERT(enabled);
			TS_ASSERT_EQUALS(player->getAnimationSetting(99, enabled), QuickTimeVr::kErrSetting);

			TS_ASSERT_EQUALS(player->frameRate(), 12.0f);
			TS_ASSERT_EQUALS(player->viewRate(), 2.0f);
			TS_ASSERT_EQUALS(player->setFrameRate(30.0f), QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(player->frameRate(), 30.0f);
			TS_ASSERT_EQUALS(player->setViewRate(1000.0f), QuickTimeVr::kErrOutOfRange);
			TS_ASSERT_EQUALS(player->viewRate(), 100.0f);
		}
	}

	// A panorama has none of it.
	void testAPanoramaHasNoObjectCalls() {
		using namespace QuickTimeVrPlayerObjectTest;

		ObjectRig made(QuickTime::kVersion5_02, 0);
		uint16 state = 5;
		bool enabled = true;

		made.rig.nodes->setDefault(1);
		made.rig.start();

		QuickTimeVr::Player *player = made.rig.player;

		TS_ASSERT_EQUALS(player->viewStateCount(), 0);
		TS_ASSERT_EQUALS(player->getViewState(QuickTimeVr::kViewStateCurrent, state), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->setViewState(QuickTimeVr::kViewStateCurrent, 1), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->enableFrameAnimation(true), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->enableViewAnimation(true), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->getAnimationSetting(QuickTimeVr::kAnimationPalindromeViews, enabled), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->setFrameRate(3.0f), QuickTimeVr::kErrUnimplemented);
		TS_ASSERT_EQUALS(player->frameRate(), 0.0f);
		TS_ASSERT_EQUALS(player->currentViewDuration(), 0);
		TS_ASSERT(!player->frameAnimation());
	}
};

#endif
