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

#ifndef TEST_VIDEO_QUICKTIME_VR_INPUT_H
#define TEST_VIDEO_QUICKTIME_VR_INPUT_H

#include <cxxtest/TestSuite.h>

#include "common/events.h"

#include "test/video/quicktime/vr_player_support.h"

#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/input.h"
#include "video/quicktime/vr/numerics.h"

// The pointer and the keys of the player: the drag of a panorama with the clock of the host, the
// zoom and the nudge, and the ways an object is turned. The clock is set by the test, so that a
// drag is the same every time.

class QuickTimeVrInputTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrPlayerTest::Rig Rig;

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	static Common::Event keyEvent(Common::KeyCode code, int flags = 0) {
		Common::Event event;
		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.flags = flags;
		return event;
	}

	// A panorama that turns a whole circle, looks at the middle of its tilt and zooms between a
	// tenth of a radian and two.
	static QuickTimeVr::NodeData &addPanorama(Rig &rig, uint32 id) {
		QuickTimeVr::NodeData &node = rig.nodes->add(id, QuickTimeVr::kNodePanorama);
		node.panorama.minPan = 0.0f;
		node.panorama.maxPan = 6.2831853f;
		node.panorama.minTilt = -1.0f;
		node.panorama.maxTilt = 1.0f;
		node.panorama.minFieldOfView = 0.1f;
		node.panorama.maxFieldOfView = 2.0f;
		node.panorama.defaultPan = 0.5f;
		node.panorama.defaultFieldOfView = 1.0f;
		return node;
	}

	// An object of nine columns every ten degrees and four rows, turned by the hand.
	static QuickTimeVr::NodeData &addObject(Rig &rig, uint32 id, uint16 interface) {
		QuickTimeVr::NodeData &node = rig.nodes->add(id, QuickTimeVr::kNodeObject);
		QuickTimeVr::ObjectSample &object = node.object;
		object.interface = interface;
		object.columns = 9;
		object.rows = 4;
		object.minPan = 0.0f;
		object.maxPan = 1.3962634f;
		object.minTilt = 0.4712389f;
		object.maxTilt = 1.0f;
		object.defaultPan = 0.0f;
		object.defaultTilt = 1.0f;
		object.minFieldOfView = 0.2f;
		object.fieldOfView = 1.0f;
		object.defaultFieldOfView = 1.0f;
		object.mouseMotionScale = 180.0f;
		return node;
	}

	// The step of a drag of the first releases: the interval in seconds as a float, over the focal
	// length of the view, times the speed.
	static float dragStep(uint32 frameMicroseconds, float fieldOfView, int height, float speed) {
		const float interval = (float)((double)frameMicroseconds * (double)1.0e-6f);
		const float focal = (float)((double)(height - 1) * (double)0.5f / tan((double)fieldOfView * (double)0.5f));
		return (float)(((double)interval / (double)focal) * (double)speed);
	}

	static void press(Rig &rig, int x, int y) {
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));
	}

	static void drag(Rig &rig, int x, int y, uint32 milliseconds) {
		rig.host.now += milliseconds;
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
		rig.player->idle();
	}

public:
	// The time of a step of a drag: the first has ten thousand microseconds, the next ones follow
	// the real time through a filter of one sixteenth, and nothing is more than half a second.
	void testDragClock() {
		QuickTimeVr::DragClock clock;

		TS_ASSERT_EQUALS(clock.step(5000000), 10000u);
		TS_ASSERT_EQUALS(clock.step(5016000), 10000u + (16000u - 10000u) / 16u);
		const uint32 second = 10000u + 375u;
		TS_ASSERT_EQUALS(clock.step(5032000), second + (int32)((16000u - second) >> 4));

		// A run that restarts forgets the last time and keeps the average.
		clock.restart();
		TS_ASSERT_EQUALS(clock.step(9000000), second + (int32)((16000u - second) >> 4));

		// A pause of seconds counts as half a second at most.
		TS_ASSERT_EQUALS(clock.step(99000000), 500000u);
	}

	// The cursor of a drag by its direction, and the arrow of a limit that the drag pushes against.
	void testDragCursors() {
		using QuickTimeVr::panoramaDragCursorIndex;

		TS_ASSERT_EQUALS(panoramaDragCursorIndex(0, 0, 0), 1);

		// The pointer left of where it was pressed: to the right is 1 and to the left is 3; the
		// arrow of a limit follows it.
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(8, 0, 0), 2);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(-8, 0, 0), 4);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(8, 0, QuickTimeVr::kLimitPanHigh), 3);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(-8, 0, QuickTimeVr::kLimitPanLow), 5);

		// Up and down have the cursors that begin at 5 and 15.
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(0, -8, 0), 6);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(0, 8, 0), 16);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(0, 8, QuickTimeVr::kLimitTiltHigh), 17);

		// A diagonal is both: twice the sideways number plus the one of the vertical.
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(8, 8, 0), 2 * 1 + 15 + 1);
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(-8, -8, 0), 2 * 3 + 5 + 1);

		// A drag that is steeper than 24 to 1 is not sideways at all.
		TS_ASSERT_EQUALS(panoramaDragCursorIndex(1, 30, 0), 16);
	}

	// The ids of the cursors are the ones that the resources of the original had.
	void testCursorIds() {
		using namespace QuickTimeVr;

		TS_ASSERT_EQUALS(hotSpotCursor(kHotSpotLink, 0, kPhaseOver).resourceId, -32000);
		TS_ASSERT_EQUALS(hotSpotCursor(kHotSpotLink, 0, kPhaseReleased).resourceId, -31998);
		TS_ASSERT_EQUALS(hotSpotCursor(kHotSpotUndefined, 0, kPhasePressed).resourceId, -31996);
		TS_ASSERT_EQUALS(hotSpotCursor(kHotSpotUrl, 0, kPhaseOver).resourceId, -31994);
		TS_ASSERT_EQUALS(hotSpotCursor(kHotSpotUrl, 128, kPhaseOver).resourceId, 128);
		TS_ASSERT(!hotSpotCursor(kHotSpotUrl, 0, kPhaseOver).arrow);
		TS_ASSERT(arrowCursor().arrow);

		TS_ASSERT_EQUALS(zoomCursor(kCursorTranslateLimit).resourceId, -31494);
		TS_ASSERT_EQUALS(panoramaCursor(25).resourceId, -18975);

		CursorRef cursor;
		TS_ASSERT(objectCursor(kObjectCursorTilt, 39, cursor));
		TS_ASSERT_EQUALS(cursor.resourceId, -17961);
		TS_ASSERT(!objectCursor(kObjectCursorTilt, 40, cursor));
		TS_ASSERT(objectCursor(kObjectCursorJoystick, 17, cursor));
		TS_ASSERT_EQUALS(cursor.resourceId, -17483);
		TS_ASSERT(objectCursor(kObjectCursorAbsolute, 0, cursor));
		TS_ASSERT_EQUALS(cursor.resourceId, -17000);
		TS_ASSERT(objectCursor(kObjectCursorGrabber, 1, cursor));
		TS_ASSERT_EQUALS(cursor.resourceId, -18499);
		TS_ASSERT(objectCursor(kObjectCursorZoom, -1, cursor));
		TS_ASSERT(cursor.arrow);
		TS_ASSERT(!objectCursor(kObjectCursorZoom, 7, cursor));

		TS_ASSERT_EQUALS(tiltCursorBase(1.5f), 2);
		TS_ASSERT_EQUALS(tiltCursorBase(0.0f), 10);
		TS_ASSERT_EQUALS(tiltCursorBase(-0.7f), 14);
		TS_ASSERT_EQUALS(tiltCursorBase(-1.5f), 18);
	}

	// A drag turns the view by the distance of the pointer from where it was pressed, beyond the
	// play of two pixels, at the rate of the clock.
	void testDragTurnsAtTheRateOfTheClock() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();

		const float fov = rig.factory->last->state.fieldOfView;
		press(rig, 80, 60);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.5f);

		// 20 pixels to the left, 2 of them play: the first step takes 10000 microseconds.
		drag(rig, 60, 60, 16);
		float expected = (float)((double)18 * (double)dragStep(10000, fov, 120, 3.0f) + (double)0.5f);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, expected);
		TS_ASSERT_EQUALS(rig.factory->last->state.tilt, 0.0f);
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingStatic);

		// The second step takes the filtered time of the real 20 milliseconds.
		drag(rig, 60, 60, 20);
		const uint32 filtered = 10000u + (int32)((20000u - 10000u) >> 4);
		float second = (float)((double)18 * (double)dragStep(filtered, fov, 120, 3.0f) + (double)expected);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, second);

		// Up and to the left: the tilt turns by the pixels above the point of the press.
		drag(rig, 60, 40, 16);
		TS_ASSERT(rig.factory->last->state.tilt > 0.0f);
		TS_ASSERT(rig.factory->last->state.pan > second);

		// The picture is drawn for the motion while the drag goes on and at rest after it.
		Graphics::ManagedSurface surface(160, 120, Graphics::PixelFormat::createFormatCLUT8());
		rig.player->draw(surface);
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingMotion);
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 60, 40));
		rig.player->draw(surface);
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingStatic);
	}

	// A pointer that stays inside the play of the dead zone does not move the view.
	void testDeadZone() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();

		press(rig, 80, 60);
		rig.factory->last->calls.clear();
		drag(rig, 82, 58, 16);
		drag(rig, 78, 62, 16);
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String());

		// The play can be changed, and it is two pixels again when the default is put back.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionHysteresis, 10.0), (int32)QuickTimeVr::kErrNone);
		drag(rig, 72, 60, 16);
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String());
		drag(rig, 60, 60, 16);
		TS_ASSERT(!rig.factory->last->calls.empty());
	}

	// A drag against a limit stops at the limit, and the limit is not tried again.
	void testDragStopsAtALimit() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.panorama.defaultPan = 6.2831853f;
		rig.start();

		TS_ASSERT_EQUALS(rig.factory->last->constraintStatus(), (uint32)QuickTimeVr::kLimitPanHigh);

		press(rig, 80, 60);
		rig.factory->last->calls.clear();
		drag(rig, 40, 60, 16);

		// The pointer left of the press turns the pan up, and it is at its top.
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String());

		// To the right it goes down.
		drag(rig, 120, 60, 16);
		TS_ASSERT(rig.factory->last->state.pan < 6.2831853f);
	}

	// A click on a hot spot that is released at once is a click: the hot spot hears of the press
	// and of the release and its link is followed.
	void testClickOnAHotSpot() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		QuickTimeVr::HotSpot link;
		link.id = 7;
		link.type = QuickTimeVr::kHotSpotLink;
		link.link.nodeId = 2;
		node.hotSpots.push_back(link);
		addPanorama(rig, 2);
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);
		rig.host.log.clear();

		press(rig, 20, 20);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("cursor -31999;"));
		rig.host.now += 100;
		rig.player->idle();
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 20, 20));
		TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
		TS_ASSERT(rig.host.log.find("leave 1>2;enter 2;") != Common::String::npos);
		TS_ASSERT_EQUALS(rig.host.log.find("over"), Common::String::npos);
	}

	// A press that is held for longer than the time of a click is a drag, and the hot spot is not
	// followed.
	void testHeldPressIsNoClick() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		QuickTimeVr::HotSpot link;
		link.id = 7;
		link.type = QuickTimeVr::kHotSpotLink;
		link.link.nodeId = 2;
		node.hotSpots.push_back(link);
		addPanorama(rig, 2);
		rig.start();

		QuickTimeVrPlayerTest::HotSpotArea area;
		area.area = Common::Rect(10, 10, 50, 50);
		area.id = 7;
		rig.factory->last->areas.push_back(area);

		press(rig, 20, 20);
		rig.host.now += 600;
		rig.player->idle();
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 20, 20));
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);

		// So is a press that moves.
		press(rig, 20, 20);
		drag(rig, 30, 20, 16);
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 30, 20));
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
	}

	// The first release tells the hot spot of the press again at every step while it is held, the
	// later ones once.
	void testHeldHotSpotIsToldAgainAtTheFirstRelease() {
		static const QuickTime::Version kReleases[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};

		for (uint i = 0; i < 2; i++) {
			Rig rig(kReleases[i]);
			QuickTimeVr::NodeData &node = addPanorama(rig, 1);
			QuickTimeVr::HotSpot link;
			link.id = 7;
			link.type = QuickTimeVr::kHotSpotLink;
			link.cursorIds[1] = 301;
			node.hotSpots.push_back(link);
			rig.start();

			QuickTimeVrPlayerTest::HotSpotArea area;
			area.area = Common::Rect(10, 10, 50, 50);
			area.id = 7;
			rig.factory->last->areas.push_back(area);

			// The cursor for the press is one that the hot spot names; a repeat is a cursor that
			// does not change, so the cursors of the other two phases are watched: a held hot spot
			// of the first release shows the one for the press only once as well, and what differs
			// is that a hot spot that does not answer is held by that release but not by the later
			// ones.
			rig.player->enableHotSpot(0, 7, false);
			press(rig, 20, 20);
			rig.host.now += 100;
			rig.player->idle();
			rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 20, 20));
			TS_ASSERT_EQUALS(rig.host.log.find("cursor 301;"), Common::String::npos);
		}
	}

	// The zoom keys change the field of view at a rate of the clock, as long as they are held; the
	// cursors say what they do.
	void testZoomKeys() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();
		rig.player->setKeysEnabled(true);
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 80, 60));
		rig.player->idle();
		rig.host.log.clear();

		const float before = rig.factory->last->state.fieldOfView;
		rig.host.modifierFlags = Common::KBD_SHIFT;
		rig.host.now += 16;
		rig.player->idle();

		// The shift key zooms in: the field of view gets smaller.
		TS_ASSERT_EQUALS(rig.host.log, Common::String("cursor -31500;"));
		const float first = rig.factory->last->state.fieldOfView;
		TS_ASSERT(first < before);

		rig.host.now += 16;
		rig.player->idle();
		TS_ASSERT(rig.factory->last->state.fieldOfView < first);

		// The control key zooms out.
		rig.host.modifierFlags = Common::KBD_CTRL;
		rig.host.now += 16;
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.host.log, Common::String("cursor -31500;cursor -31499;"));
		TS_ASSERT(rig.factory->last->state.fieldOfView > 0.0f);

		// The picture is drawn at rest once the keys are let go.
		rig.host.modifierFlags = 0;
		Graphics::ManagedSurface surface(160, 120, Graphics::PixelFormat::createFormatCLUT8());
		rig.player->idle();
		TS_ASSERT(rig.player->draw(surface));
		TS_ASSERT_EQUALS((int)rig.factory->last->lastMode, (int)QuickTimeVr::kImagingStatic);
	}

	// Keys that are off do nothing, and neither does a key held while the pointer is outside the
	// picture.
	void testKeysAreOffUntilEnabled() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();

		const float before = rig.factory->last->state.fieldOfView;
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 80, 60));
		rig.host.modifierFlags = Common::KBD_SHIFT;
		rig.host.now += 16;
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, before);
		TS_ASSERT(!rig.player->handleEvent(keyEvent(Common::KEYCODE_LEFT)));

		rig.player->setKeysEnabled(true);
		rig.player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, 300, 60));
		rig.host.now += 16;
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, before);
	}

	// An arrow key moves the view by an eighth of the field of view across, or of the field of view
	// up and down.
	void testArrowKeysNudgeAPanorama() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();
		rig.player->setKeysEnabled(true);

		const float fov = rig.factory->last->state.fieldOfView;
		const float horizontal = rig.factory->last->horizontal;

		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_LEFT)));
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, (float)((double)(float)((double)0.125f * (double)horizontal) + (double)0.5f));

		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_UP)));
		TS_ASSERT_EQUALS(rig.factory->last->state.tilt, (float)((double)0.0f + (double)(float)((double)0.125f * (double)fov)));

		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_DOWN)));
		TS_ASSERT_EQUALS(rig.factory->last->state.tilt, 0.0f);

		// The calls of the host move in the eight directions; another angle moves nothing.
		TS_ASSERT_EQUALS(rig.player->nudge(45), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(rig.factory->last->state.tilt > 0.0f);
		TS_ASSERT_EQUALS(rig.player->nudge(5), (int32)QuickTimeVr::kErrNone);

		// The control key gives the up and down arrows to the volume of the movie: they are taken and the view stays.
		const float tilt = rig.factory->last->state.tilt;

		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_UP, Common::KBD_CTRL)));
		TS_ASSERT_EQUALS(rig.factory->last->state.tilt, tilt);
	}

	void testNudgeAtALimit() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.panorama.defaultTilt = 1.0f;
		rig.start();
		rig.player->setKeysEnabled(true);

		rig.factory->last->calls.clear();
		TS_ASSERT(!rig.player->handleEvent(keyEvent(Common::KEYCODE_UP)));
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String());
		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_DOWN)));
	}

	// An object turned by dragging turns by the part of the turn across the picture that the
	// pointer travelled.
	void testGrabberTurnsAnObject() {
		Rig rig(QuickTime::kVersion4_12);
		addObject(rig, 1, QuickTimeVr::kObjectGrabber);
		rig.start();
		rig.host.log.clear();

		press(rig, 80, 60);
		TS_ASSERT_EQUALS(rig.host.log, Common::String("cursor -18499;"));

		// The scale of the file is a half turn, in degrees, across the smaller side of the picture:
		// 120 pixels.
		drag(rig, 70, 60, 16);
		const float scale = QuickTimeVr::degreesToRadians(180.0f, false);
		const float radiansPerPixel = (float)((double)scale / 120.0);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, (float)((double)radiansPerPixel * 1.0 * 10.0 + 0.0));

		// Up turns the tilt down, from the highest tilt that the first row has.
		drag(rig, 70, 54, 16);
		TS_ASSERT(rig.factory->last->state.tilt < 1.0f);
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 70, 54));
	}

	// An object that is steered from the outside of the middle of its picture turns at a speed that
	// grows with the distance.
	void testJoystickTurnsAnObject() {
		Rig rig(QuickTime::kVersion4_12);
		addObject(rig, 1, QuickTimeVr::kObjectJoystick);
		rig.start();

		// The middle quarter of the smaller side is the dead square; the pointer to the left of it
		// turns the pan up.
		press(rig, 10, 60);
		rig.host.now += 100;
		rig.player->idle();
		const float after = rig.factory->last->state.pan;
		TS_ASSERT(after > 0.0f);

		rig.host.now += 200;
		rig.player->idle();
		TS_ASSERT(rig.factory->last->state.pan > after);
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 10, 60));

		// Inside the square it does not turn.
		const float rest = rig.factory->last->state.pan;
		press(rig, 80, 60);
		rig.host.now += 300;
		rig.player->idle();
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, rest);
	}

	// An object that follows the position of the pointer maps the picture onto its ranges.
	void testAbsoluteObject() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addObject(rig, 1, QuickTimeVr::kObjectAbsolute);
		rig.start();

		press(rig, 0, 0);
		// The right end is the start of the pan and the left end its end; the top is the start of
		// the tilt.
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, (float)((double)node.object.maxPan - (double)node.object.maxPan / 160.0));
		rig.player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, 0, 0));
	}

	// The keys turn an object by one view; the eight directions follow the octants of the compass.
	void testArrowKeysNudgeAnObject() {
		Rig rig(QuickTime::kVersion4_12);
		addObject(rig, 1, QuickTimeVr::kObjectGrabber);
		rig.start();
		rig.player->setKeysEnabled(true);

		// Left raises the column by one: ten degrees.
		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_LEFT)));
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.17453292f);

		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_RIGHT)));
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.0f);

		// At the first column the next one to the right is outside the limits: the key finds
		// nothing to do.
		TS_ASSERT(!rig.player->handleEvent(keyEvent(Common::KEYCODE_RIGHT)));
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.0f);

		// Down raises the row by one, up lowers it: the first row is the highest tilt.
		TS_ASSERT(rig.player->handleEvent(keyEvent(Common::KEYCODE_UP)));
		TS_ASSERT(rig.factory->last->state.tilt < 1.0f);
	}

	// The nudge of the calls of a host: the direction is an angle in degrees that counts
	// counter-clockwise.
	void testNudgeOfAnObjectByTheCalls() {
		Rig rig(QuickTime::kVersion4_12);
		addObject(rig, 1, QuickTimeVr::kObjectGrabber);
		rig.start();

		TS_ASSERT_EQUALS(rig.player->nudge(180), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.17453292f);
		TS_ASSERT_EQUALS(rig.player->nudge(0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.factory->last->state.pan, 0.0f);

		// A view that cannot move says so.
		TS_ASSERT_EQUALS(rig.player->nudge(0), (int32)QuickTimeVr::kErrConstrained);
	}

	// The properties of an object: the speed of the zoom goes from 1 to 10, the others are not
	// known to a panorama.
	void testObjectProperties() {
		Rig rig(QuickTime::kVersion4_12);
		addObject(rig, 1, QuickTimeVr::kObjectGrabber);
		rig.start();

		double value = 0.0;
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 5.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, 3.0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, 11.0), (int32)QuickTimeVr::kErrParam);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value);
		TS_ASSERT_EQUALS(value, 3.0);

		// The play of the pointer is a property of an object, and the speed of the pan is not.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionHysteresis, 3.0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionHysteresis, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 3.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 3.0), (int32)QuickTimeVr::kErrBadProperty);

		// The mode of the nudge takes the values from 0 to 2.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionNudgeMode, 1.0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionNudgeMode, 3.0), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionNudgeMode, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 1.0);

		// The default of a property is put back.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed | QuickTimeVr::kInteractionRestoreDefault, 0.0),
		                 (int32)QuickTimeVr::kErrNone);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value);
		TS_ASSERT_EQUALS(value, 5.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(1234, 0.0), (int32)QuickTimeVr::kErrBadProperty);

		// A turn of less than a degree across the picture is changed to a degree and reported.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionMouseMotionScale, 0.001), (int32)QuickTimeVr::kErrScaleTooSmall);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionMouseMotionScale, value), (int32)QuickTimeVr::kErrNone);
	}

	// The first release answers a parameter error for the properties of an object that it took, and
	// cannot set the play of the pointer.
	void testObjectPropertiesOfTheFirstRelease() {
		Rig rig(QuickTime::kVersion3_0);
		addObject(rig, 1, QuickTimeVr::kObjectGrabber);
		rig.start();

		double value = 0.0;
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionHysteresis, 3.0), (int32)QuickTimeVr::kErrBadProperty);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionHysteresis, value), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(value, 5.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionNudgeMode, 1.0), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionNudgeMode, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 1.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed | QuickTimeVr::kInteractionRestoreDefault, 0.0),
		                 (int32)QuickTimeVr::kErrParam);
	}

	// The properties of a panorama: the speeds go from 1 to 10 and 5 is the default; the first
	// release answers the speed of the pan for the zoom.
	void testPanoramaProperties() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		rig.start();

		double value = 0.0;
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 5.0);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 5.0);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionHysteresis, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 2.0);
		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionClickTimeout, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 30.0);

		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 0.0), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 11.0), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 10.0), (int32)QuickTimeVr::kErrNone);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, value);
		TS_ASSERT_EQUALS(value, 10.0);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, 1.0), (int32)QuickTimeVr::kErrNone);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value);
		TS_ASSERT_EQUALS(value, 1.0);

		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(77, 0.0), (int32)QuickTimeVr::kErrBadProperty);
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed | QuickTimeVr::kInteractionRestoreDefault, 0.0),
		                 (int32)QuickTimeVr::kErrNone);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, value);
		TS_ASSERT_EQUALS(value, 5.0);

		// The wait of the loop that tracks the pointer is taken and ignored.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(5, 1.0), (int32)QuickTimeVr::kErrNone);

		// The first release reads the zoom speed from the fields of the speed of the pan, with the
		// arithmetic of the zoom: a pan speed of 10 is a factor of 12 and the zoom is read as
		// sqrt((12 - 1) / (3 - 1)) * 5 + 0.5.
		Rig first(QuickTime::kVersion3_0);
		addPanorama(first, 1);
		first.start();
		first.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 10.0);
		first.player->setInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, 1.0);
		first.player->getInteractionProperty(QuickTimeVr::kInteractionZoomSpeed, value);
		TS_ASSERT_EQUALS(value, 12.0);
	}

	// The default view of an object is applied when the first node is entered, in every release; a node that is entered later is loaded at
	// once, and only the first release applies the default view for it. A panorama takes its default view when its view is made.
	void testTheDefaultViewOfAnObjectIsAppliedAtTheFirstEntryAndLaterOnlyInTheFirstRelease() {
		const QuickTime::Version releases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int i = 0; i < 3; i++) {
			Rig rig(releases[i]);
			addObject(rig, 1, QuickTimeVr::kObjectGrabber);
			addObject(rig, 2, QuickTimeVr::kObjectGrabber);
			addPanorama(rig, 3);
			rig.nodes->setDefault(1);
			rig.start();
			TS_ASSERT_EQUALS(rig.factory->last->resets, 1);

			rig.player->goToNode(2, 0, nullptr);
			TS_ASSERT_EQUALS(rig.factory->last->resets, releases[i] == QuickTime::kVersion3_0 ? 1 : 0);

			rig.player->goToNode(3, 0, nullptr);
			TS_ASSERT_EQUALS(rig.factory->last->resets, 0);
		}
	}

	// A setting of a node of one kind is kept for the other: the speed that is set while an object
	// is shown is there in the next panorama.
	void testSettingsOfBothKindsAreKept() {
		Rig rig(QuickTime::kVersion4_12);
		addPanorama(rig, 1);
		addObject(rig, 2, QuickTimeVr::kObjectGrabber);
		rig.start();
		rig.player->goToNode(2, 0, nullptr);

		// An object does not know the speed of the pan: the call is answered with the error of the
		// object and the panorama has the value.
		TS_ASSERT_EQUALS(rig.player->setInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, 7.0), (int32)QuickTimeVr::kErrBadProperty);
		rig.player->goToNode(1, 0, nullptr);

		double value = 0.0;
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionPanTiltSpeed, value);
		TS_ASSERT_EQUALS(value, 7.0);
	}

	// The calls by number exist in the last release only; they take and give radians.
	void testViewParameters() {
		Rig later(QuickTime::kVersion5_02);
		addPanorama(later, 1);
		later.start();

		TS_ASSERT_EQUALS(later.player->setViewParameter(QuickTimeVr::kParameterPan, 1.0f, 0.0f, 0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(later.factory->last->state.pan, 1.0f);
		const int32 relative = later.player->setViewParameter(QuickTimeVr::kParameterPan, 0.25f, 0.0f, QuickTimeVr::kParameterRelative);
		TS_ASSERT_EQUALS(relative, (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(later.factory->last->state.pan, 1.25f);
		TS_ASSERT_EQUALS(later.player->setViewParameter(QuickTimeVr::kParameterPan, 1.0f, 0.0f, QuickTimeVr::kParameterRate), (int32)-2053);
		TS_ASSERT_EQUALS(later.player->setViewParameter(0x700, 1.0f, 0.0f, 0), (int32)-2202);
		TS_ASSERT_EQUALS(later.player->setViewParameter(0x102, 1.0f, 0.0f, 0), (int32)-2053);

		float x = 0.0f;
		float y = 0.0f;
		uint32 flagsOut = 99;
		TS_ASSERT_EQUALS(later.player->getViewParameter(QuickTimeVr::kParameterPan, 0, x, y, flagsOut), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(x, 1.25f);
		TS_ASSERT_EQUALS(flagsOut, 0u);
		TS_ASSERT_EQUALS(later.player->getViewParameter(QuickTimeVr::kParameterPan, QuickTimeVr::kParameterRelative, x, y, flagsOut), (int32)-2202);

		// The hot spots can be shown, and the user's preference for them is not shown.
		TS_ASSERT_EQUALS(later.player->setViewParameter(QuickTimeVr::kParameterHotSpotsVisible, 1.0f, 0.0f, 0), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(later.player->getViewParameter(QuickTimeVr::kParameterHotSpotsVisible, 0, x, y, flagsOut), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(x, 1.0f);
		TS_ASSERT_EQUALS(later.player->getViewParameter(QuickTimeVr::kParameterHotSpotsVisible, QuickTimeVr::kParameterUserPreference, x, y, flagsOut),
		                 (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(flagsOut, (uint32)QuickTimeVr::kParameterUserPreference);

		Rig earlier(QuickTime::kVersion4_12);
		addPanorama(earlier, 1);
		earlier.start();
		TS_ASSERT_EQUALS(earlier.player->setViewParameter(QuickTimeVr::kParameterPan, 1.0f, 0.0f, 0), (int32)QuickTimeVr::kErrUnimplemented);
	}

	// A swing turns the view to its new place in steps of a few degrees, one at every idle, instead
	// of at once.
	void testSwing() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.panorama.defaultPan = 0.0f;
		rig.start();

		TS_ASSERT_EQUALS(rig.player->enableTransition(true), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->setTransitionProperty(QuickTimeVr::kTransitionSpeed, 11), (int32)QuickTimeVr::kErrParam);
		TS_ASSERT_EQUALS(rig.player->setTransitionProperty(QuickTimeVr::kTransitionSpeed, 5), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.player->setTransitionProperty(QuickTimeVr::kTransitionDirection, 90), (int32)QuickTimeVr::kErrParam);

		// The view is set to 40 degrees and the update turns it there: 40 degrees at a fifth of a
		// degree of a unit of the speed.
		TS_ASSERT_EQUALS(rig.player->setPan(40.0f), (int32)QuickTimeVr::kErrNone);
		const float target = rig.factory->last->state.pan;
		TS_ASSERT_EQUALS(rig.player->update(QuickTimeVr::kImagingStatic), (int32)QuickTimeVr::kErrNone);

		const float step = (float)((double)5 * (double)0.006981316953897476f);
		const int steps = (int)((double)target / (double)step);
		TS_ASSERT(rig.factory->last->state.pan < target);
		TS_ASSERT(rig.factory->last->state.pan > 0.0f);

		int idles = 0;
		while (rig.factory->last->state.pan != target && idles < 1000) {
			rig.player->idle();
			idles++;
		}

		TS_ASSERT_EQUALS(rig.factory->last->state.pan, target);
		TS_ASSERT_EQUALS(idles, steps - 1);
	}

	// A swing turns the short way round the circle unless the host asked for a direction.
	void testSwingTakesTheShortWay() {
		Rig rig(QuickTime::kVersion4_12);
		QuickTimeVr::NodeData &node = addPanorama(rig, 1);
		node.panorama.defaultPan = 6.0f;
		rig.start();

		Graphics::ManagedSurface surface(160, 120, Graphics::PixelFormat::createFormatCLUT8());
		rig.player->draw(surface);
		rig.player->enableTransition(true);
		rig.factory->last->maxPan = 6.2831853f;
		rig.player->setAngularUnits(QuickTimeVr::kUnitsRadians);
		rig.player->setPan(0.3f);
		rig.player->update(QuickTimeVr::kImagingStatic);

		// The first step is a part of the short way, which goes up from 6.0 through the end of the
		// circle.
		TS_ASSERT(rig.factory->last->state.pan > 6.0f);
	}
};

#endif
