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

// The player with its bar: where the bar is, what the mouse does on it and in the view, how its
// buttons change the view, and what the overlay of the hot spots looks like when a button shows it.
// The player is the one of the second file format over fake nodes and views; the pictures of the
// bar come from a pack that the test makes.

#include <cxxtest/TestSuite.h>

#include "common/events.h"
#include "common/keyboard.h"

#include "test/video/quicktime/vr_bar_support.h"
#include "test/video/quicktime/vr_player_support.h"

namespace QuickTimeVrPlayerBarTest {

// The host of the player tests with the calls that only the bar makes
class BarHost : public QuickTimeVrPlayerTest::ScriptHost {
public:
	BarHost() : sound(false), volumeValue(256) {}

	bool hasSound() const override { return sound; }
	int volume() const override { return volumeValue; }

	void setVolume(int value) override {
		volumeValue = value;
		log += Common::String::format("volume %d;", value);
	}

	void helpPressed() override { log += "help;"; }

	void sizeBoxDragged(const Common::Point &distance, int modifiers) override {
		log += Common::String::format("size %d,%d;", distance.x, distance.y);
	}

	bool sound;
	int volumeValue;
};

// A view with a picture of one flat grey, and hot spots that are rectangles
class GreyView : public QuickTimeVrPlayerTest::FakeView {
public:
	GreyView(QuickTime::OSType type, int greyValue) : FakeView(type), grey(greyValue) {}

	bool draw(Graphics::ManagedSurface &target, const Common::Rect &area, QuickTimeVr::ImagingMode mode) override {
		target.fillRect(area, target.format.RGBToColor((byte)grey, (byte)grey, (byte)grey));
		return FakeView::draw(target, area, mode);
	}

	bool hotSpotRegion(uint32 id, QuickTime::Region &region) override {
		for (uint i = 0; i < areas.size(); i++) {
			if (areas[i].id == id) {
				region.setRect(areas[i].area);
				return true;
			}
		}

		return false;
	}

	int grey;
};

// Makes the grey views with the limits that the nodes say
class GreyFactory : public QuickTimeVrPlayerTest::FakeFactory {
public:
	GreyFactory() : grey(100) {}

	QuickTimeVr::NodeView *createView(const QuickTimeVr::NodeData &node) override {
		QuickTimeVrPlayerTest::FakeView *base = static_cast<QuickTimeVrPlayerTest::FakeView *>(FakeFactory::createView(node));
		GreyView *view = new GreyView(node.entry.type, grey);

		view->minPan = base->minPan;
		view->maxPan = base->maxPan;
		view->minTilt = base->minTilt;
		view->maxTilt = base->maxTilt;
		view->minFov = base->minFov;
		view->maxFov = base->maxFov;
		view->state = base->state;
		view->areas = areas;
		delete base;
		last = view;
		return view;
	}

	int grey;
	Common::Array<QuickTimeVrPlayerTest::HotSpotArea> areas;
};

// A player over two panoramas of the release, with the pictures of a pack for the bar. It makes the
// nodes and the factory; the player owns them. A rig with hot spots has the picture of the ids in
// its nodes and one hot spot, a rectangle of the view.
struct BarRig {
	BarRig(QuickTime::Version version, QuickTime::ResourcePack *pack, bool hotSpots = false)
		: version(version), nodes(new QuickTimeVrPlayerTest::FakeNodes()), factory(new GreyFactory()), player(nullptr) {
		options.version = version;
		options.host = &host;
		options.viewRect = Common::Rect(0, 0, 160, 120);
		options.resources = pack;

		addPanorama(1, hotSpots);
		addPanorama(2, hotSpots);
		nodes->setDefault(1);

		if (hotSpots) {
			QuickTimeVrPlayerTest::HotSpotArea area;

			area.area = Common::Rect(20, 20, 60, 60);
			area.id = 1;
			factory->areas.push_back(area);
		}
	}

	~BarRig() { delete player; }

	QuickTimeVr::NodeData &addPanorama(uint32 id, bool hotSpots = false) {
		QuickTimeVr::NodeData &node = nodes->add(id, QuickTimeVr::kNodePanorama);

		node.panorama.minPan = 0.0f;
		node.panorama.maxPan = 6.2831853f;
		node.panorama.minTilt = -1.0f;
		node.panorama.maxTilt = 1.0f;
		node.panorama.minFieldOfView = 0.1f;
		node.panorama.maxFieldOfView = 2.0f;
		node.panorama.defaultFieldOfView = 1.0f;

		if (hotSpots) {
			QuickTimeVr::HotSpot door;

			door.id = 1;
			door.type = QuickTimeVr::kHotSpotLink;
			door.name = "Door";
			node.panorama.hotSpots.trackId = 9;
			node.hotSpots.push_back(door);
		}

		return node;
	}

	// An object that can be zoomed and moved
	QuickTimeVr::NodeData &addObject(uint32 id) {
		QuickTimeVr::NodeData &node = nodes->add(id, QuickTimeVr::kNodeObject);

		node.object.controlSettings = QuickTimeVr::kCanZoom | QuickTimeVr::kTranslation;
		node.object.minPan = 0.0f;
		node.object.maxPan = 6.2831853f;
		node.object.minTilt = -1.0f;
		node.object.maxTilt = 1.0f;
		node.object.minFieldOfView = 0.1f;
		node.object.fieldOfView = 2.0f;
		node.object.defaultFieldOfView = 1.0f;
		return node;
	}

	int32 start() {
		QuickTimeVr::Vr2Player *made = new QuickTimeVr::Vr2Player(options, nodes, factory);

		player = made;

		const int32 error = made->start();

		player->idle();
		return error;
	}

	void move(int x, int y) { player->handleEvent(mouseEvent(Common::EVENT_MOUSEMOVE, x, y)); }
	bool down(const Common::Point &where) { return player->handleEvent(mouseEvent(Common::EVENT_LBUTTONDOWN, where.x, where.y)); }
	bool up(const Common::Point &where) { return player->handleEvent(mouseEvent(Common::EVENT_LBUTTONUP, where.x, where.y)); }

	bool key(Common::KeyCode code, int flags) {
		Common::Event event;

		event.type = Common::EVENT_KEYDOWN;
		event.kbd.keycode = code;
		event.kbd.flags = flags;
		return player->handleEvent(event);
	}

	// The time moves on and the player is given a moment
	void wait(uint32 milliseconds) {
		host.now += milliseconds;
		player->idle();
	}

	// The picture of the movie, as the host draws it: the view, then the bar
	void draw(Graphics::ManagedSurface &target) {
		player->draw(target);
		player->drawBar(target, player->barRect());
	}

	static Common::Event mouseEvent(Common::EventType type, int x, int y) {
		Common::Event event;

		event.type = type;
		event.mouse = Common::Point(x, y);
		return event;
	}

	QuickTime::Version version;
	BarHost host;
	QuickTimeVr::PlayerOptions options;
	QuickTimeVrPlayerTest::FakeNodes *nodes;
	GreyFactory *factory;
	QuickTimeVr::Player *player;
};

struct Rgb {
	int red;
	int green;
	int blue;

	Rgb(int r, int g, int b) : red(r), green(g), blue(b) {}

	bool operator==(const Rgb &other) const { return red == other.red && green == other.green && blue == other.blue; }
};

Rgb colorAt(const Graphics::ManagedSurface &surface, int x, int y) {
	byte red, green, blue;

	QuickTimeVrBarTest::pixelRgb(surface, x, y, red, green, blue);
	return Rgb(red, green, blue);
}

// The middle of a button of the bar, in the picture of the movie below a view of 160 by 120
Common::Point buttonCenter(QuickTime::Version version, QuickTimeVr::BarPart part, bool sound = false, uint32 flags = 0, bool sizeBox = false) {
	QuickTimeVrBarTest::FakeHost host;
	QuickTimeVrBarTest::TestPack made;
	QuickTimeVr::Bar bar(version, host, *made.pack());

	host.sound = sound;
	bar.setWidth(160);
	bar.setFlags(flags);
	bar.setSizeBox(sizeBox);

	const Common::Rect rect = bar.layout(160).part[part];

	return Common::Point((rect.left + rect.right) / 2, 120 + QuickTimeVr::kBarHeight / 2);
}

// The player is given moments of time one after the other, and the steps that changed the field of view
// of the view without the host being told that the picture changed are counted.
uint zoomSteps(BarRig &rig, int moments) {
	uint missed = 0;

	for (int i = 0; i < moments; i++) {
		const float before = rig.factory->last->state.fieldOfView;
		const uint changes = rig.host.changes;

		rig.wait(40);

		if (rig.factory->last->state.fieldOfView != before && rig.host.changes == changes)
			missed++;
	}

	return missed;
}

const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

} // End of namespace QuickTimeVrPlayerBarTest

class QuickTimeVrPlayerBarTestSuite : public CxxTest::TestSuite {
public:
	// Without a resource pack the player has no bar, takes no mouse below the view and has no
	// pictures of cursors.
	void testNoPackMeansNoBar() {
		using namespace QuickTimeVrPlayerBarTest;

		BarRig rig(QuickTime::kVersion3_0, nullptr);

		TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(rig.player->barRect().isEmpty());
		TS_ASSERT(!rig.player->barNeedsDraw());
		TS_ASSERT(!rig.down(Common::Point(40, 128)));
		TS_ASSERT(rig.player->cursorImage(QuickTimeVr::panoramaCursor(0)) == nullptr);

		Graphics::ManagedSurface surface(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

		surface.fillRect(Common::Rect(160, 136), 0);
		rig.player->drawBar(surface, Common::Rect(0, 120, 160, 136));

		byte red, green, blue;

		QuickTimeVrBarTest::pixelRgb(surface, 40, 128, red, green, blue);
		TS_ASSERT(red == 0 && green == 0 && blue == 0);
	}

	// A pack that has no sheet of buttons gives cursors and no bar.
	void testPackWithoutSheetHasNoBar() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made(false);
		BarRig rig(QuickTime::kVersion3_0, made.pack());

		TS_ASSERT_EQUALS(rig.start(), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(rig.player->barRect().isEmpty());
		TS_ASSERT(!rig.player->barNeedsDraw());
	}

	// The bar is the strip of 16 rows right under the view, as wide as the view, and it asks to be
	// drawn until it is.
	void testBarIsUnderTheView() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.start();
			TS_ASSERT_EQUALS(rig.player->barRect(), Common::Rect(0, 120, 160, 136));
			TS_ASSERT(rig.player->barNeedsDraw());

			Graphics::ManagedSurface surface(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

			surface.fillRect(Common::Rect(160, 136), 0);
			rig.player->drawBar(surface, rig.player->barRect());
			TS_ASSERT(!rig.player->barNeedsDraw());

			// Where the bar was drawn there is something now, and above it there is not
			byte red, green, blue;

			QuickTimeVrBarTest::pixelRgb(surface, 100, 128, red, green, blue);
			TS_ASSERT(red != 0 || green != 0 || blue != 0);
			QuickTimeVrBarTest::pixelRgb(surface, 100, 119, red, green, blue);
			TS_ASSERT(red == 0 && green == 0 && blue == 0);
		}
	}

	void testBarFollowsThePlaceOfTheView() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion4_12, made.pack());

		rig.options.viewRect = Common::Rect(10, 20, 150, 110);
		rig.start();
		TS_ASSERT_EQUALS(rig.player->barRect(), Common::Rect(10, 110, 150, 126));
		TS_ASSERT(rig.down(Common::Point(30, 118)));
		rig.up(Common::Point(30, 118));
		TS_ASSERT(!rig.down(Common::Point(30, 109)) || rig.up(Common::Point(30, 109)));
	}

	// With the pointer over a button the name of the button is the text of the status, and the
	// pointer going into the view takes it away again and brings the cursor of the panorama back.
	void testPointerOverTheBarNamesTheButtons() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion3_0, made.pack());

		rig.start();
		rig.host.log.clear();

		// Over the button that zooms in, which is the fourth in the list of names
		rig.move(40, 128);
		rig.player->idle();
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("status 'Text 4';"));
		TS_ASSERT(!rig.host.log.contains("cursor -19000"));

		rig.move(24, 128);
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("status 'Text 3';"));

		rig.host.log.clear();
		rig.move(80, 60);
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("status '';"));
		TS_ASSERT(rig.host.log.contains("cursor -19000;"));

		// Going back to the bar leaves the view
		rig.host.log.clear();
		rig.move(120, 128);
		rig.player->idle();
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("status 'Text 9';"));

		// and leaving the picture altogether clears the text
		rig.host.log.clear();
		rig.move(300, 300);
		rig.player->idle();
		TS_ASSERT(rig.host.log.contains("status '';"));
	}

	// A press in the strip belongs to the bar: the view does not see it, and a press below the
	// strip is nobody's.
	void testPressesInTheBarNeverReachTheView() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion3_0, made.pack());

		rig.start();
		rig.factory->last->calls.clear();

		TS_ASSERT(rig.down(Common::Point(120, 128)));
		rig.move(60, 60);
		rig.wait(30);
		rig.move(20, 20);
		rig.wait(30);
		TS_ASSERT(rig.up(Common::Point(20, 20)));
		TS_ASSERT_EQUALS(rig.factory->last->calls, Common::String());
		TS_ASSERT(!rig.down(Common::Point(60, 200)));

		// A press in the view is the view's
		TS_ASSERT(rig.down(Common::Point(60, 60)));
		TS_ASSERT(rig.up(Common::Point(60, 60)));
	}

	// The zoom buttons hold the zoom keys of the view while the pointer is over them: in zooms in,
	// out zooms out, and letting go stops them.
	void testZoomButtonsZoomTheView() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.start();

			const Common::Point zoomIn = buttonCenter(kReleases[i], QuickTimeVr::kBarZoomIn);
			const Common::Point zoomOut = buttonCenter(kReleases[i], QuickTimeVr::kBarZoomOut);
			const float start = rig.factory->last->state.fieldOfView;

			TS_ASSERT(rig.down(zoomIn));
			rig.wait(40);
			rig.wait(40);

			const float zoomedIn = rig.factory->last->state.fieldOfView;

			TS_ASSERT(zoomedIn < start);

			// Away from the button the zoom stops, and it goes on when the pointer comes back
			rig.move(zoomIn.x, 60);
			rig.wait(40);

			const float outside = rig.factory->last->state.fieldOfView;

			rig.wait(40);
			TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, outside);
			rig.move(zoomIn.x, zoomIn.y);
			rig.wait(40);
			TS_ASSERT(rig.factory->last->state.fieldOfView < outside);

			TS_ASSERT(rig.up(zoomIn));

			const float stopped = rig.factory->last->state.fieldOfView;

			rig.wait(40);
			rig.wait(40);
			TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, stopped);

			TS_ASSERT(rig.down(zoomOut));
			rig.wait(40);
			rig.wait(40);
			TS_ASSERT(rig.factory->last->state.fieldOfView > stopped);
			rig.up(zoomOut);
		}
	}

	// Every step that changes the field of view of the view is told to the host, so that the picture is
	// made again at once: an object has no other way to show that it was zoomed, and a panorama is
	// drawn again only when it is asked to be.
	void testZoomButtonsRedrawTheView() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			for (int kind = 0; kind < 2; kind++) {
				BarRig rig(kReleases[i], made.pack());

				if (kind == 1) {
					rig.addObject(3);
					rig.nodes->setDefault(3);
				}

				rig.start();

				const Common::Point zoomIn = buttonCenter(kReleases[i], QuickTimeVr::kBarZoomIn);
				const Common::Point zoomOut = buttonCenter(kReleases[i], QuickTimeVr::kBarZoomOut);
				const float start = rig.factory->last->state.fieldOfView;

				TS_ASSERT(rig.down(zoomIn));
				TS_ASSERT_EQUALS(zoomSteps(rig, 8), 0u);
				TS_ASSERT(rig.factory->last->state.fieldOfView < start);
				rig.up(zoomIn);

				// Out as well, and after the button is let go and the time of a double click is over
				// nothing changes any more.
				const float zoomedIn = rig.factory->last->state.fieldOfView;

				TS_ASSERT(rig.down(zoomOut));
				TS_ASSERT_EQUALS(zoomSteps(rig, 8), 0u);
				TS_ASSERT(rig.factory->last->state.fieldOfView > zoomedIn);
				rig.up(zoomOut);
				rig.wait(1000);

				const uint changes = rig.host.changes;
				const float stopped = rig.factory->last->state.fieldOfView;

				rig.wait(40);
				rig.wait(40);
				TS_ASSERT_EQUALS(rig.factory->last->state.fieldOfView, stopped);
				TS_ASSERT_EQUALS(rig.host.changes, changes);
			}
		}
	}

	// The keys that zoom do it the same way: with the pointer over the picture of an object, a key that
	// is held zooms it and every step is told to the host.
	void testZoomKeysRedrawTheObject() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.addObject(3);
			rig.nodes->setDefault(3);
			rig.start();
			rig.player->setKeysEnabled(true);
			rig.move(80, 60);
			rig.wait(40);

			const float start = rig.factory->last->state.fieldOfView;

			rig.host.modifierFlags = Common::KBD_SHIFT;
			TS_ASSERT_EQUALS(zoomSteps(rig, 8), 0u);
			TS_ASSERT(rig.factory->last->state.fieldOfView < start);

			const float zoomedIn = rig.factory->last->state.fieldOfView;

			rig.host.modifierFlags = Common::KBD_CTRL;
			TS_ASSERT_EQUALS(zoomSteps(rig, 8), 0u);
			TS_ASSERT(rig.factory->last->state.fieldOfView > zoomedIn);
			rig.host.modifierFlags = 0;
		}
	}

	// An object that is zoomed and dragged by its picture moves inside the view, and the host is told
	// at every step.
	void testTranslatingTheObjectRedrawsIt() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.addObject(3);
			rig.nodes->setDefault(3);
			rig.start();

			const Common::Point translate = buttonCenter(kReleases[i], QuickTimeVr::kBarTranslate);

			TS_ASSERT(rig.down(translate));
			TS_ASSERT(rig.up(translate));
			rig.wait(1000);
			TS_ASSERT(rig.down(Common::Point(60, 60)));

			const float centerX = rig.factory->last->state.centerX;
			const uint changes = rig.host.changes;

			rig.move(75, 60);
			rig.wait(40);
			TS_ASSERT(rig.factory->last->state.centerX != centerX);
			TS_ASSERT(rig.host.changes > changes);
			rig.up(Common::Point(75, 60));
		}
	}

	// The button that goes back is ready after the view has been to another node, and takes the
	// view back there when it is let go over it.
	void testBackButtonGoesBack() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.start();

			const Common::Point back = buttonCenter(kReleases[i], QuickTimeVr::kBarBack);
			Graphics::ManagedSurface surface(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

			rig.player->drawBar(surface, rig.player->barRect());
			TS_ASSERT(!rig.player->barNeedsDraw());

			// With nowhere to go back to a press does nothing
			TS_ASSERT(rig.down(back));
			rig.up(back);
			TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);

			TS_ASSERT_EQUALS(rig.player->goToNode(2, 0, nullptr), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
			TS_ASSERT(rig.player->barNeedsDraw());

			TS_ASSERT(rig.down(back));
			TS_ASSERT_EQUALS(rig.player->nodeId(), 2u);
			TS_ASSERT(rig.up(back));
			TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
			TS_ASSERT(rig.host.log.contains("leave 2>1;enter 1;"));
		}
	}

	// The overlay of the oldest release is shown while the hot spots button is held and for the
	// time of a double click after it, and a double click keeps it. The first picture of a pack of
	// 15 bits of the release is the same.
	void testHotSpotsOverlayIsMomentaryInTheOlderReleases() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		const QuickTime::Version releases[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		const Rgb expected[2] = {Rgb(187, 199, 251), Rgb(187, 199, 250)};

		for (int i = 0; i < 2; i++) {
			BarRig rig(releases[i], made.pack(), true);
			Graphics::ManagedSurface target(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

			rig.factory->grey = 250;
			rig.start();

			const Common::Point hot = buttonCenter(releases[i], QuickTimeVr::kBarHotSpots);

			rig.draw(target);
			TS_ASSERT(colorAt(target, 30, 30) == Rgb(250, 250, 250));
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));

			// Held: the hot spot is marked, white at its edge, black inside that, and blended where
			// it is far from the edge
			TS_ASSERT(rig.down(hot));
			rig.draw(target);
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));
			TS_ASSERT(colorAt(target, 21, 21) == Rgb(0, 0, 0));
			TS_ASSERT(colorAt(target, 30, 30) == expected[i]);
			TS_ASSERT(colorAt(target, 10, 10) == Rgb(250, 250, 250));
			TS_ASSERT(colorAt(target, 100, 100) == Rgb(250, 250, 250));

			// Let go: it stays for the time of a double click and goes after it
			rig.wait(10);
			TS_ASSERT(rig.up(hot));
			rig.wait(100);
			rig.draw(target);
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));
			rig.wait(600);
			rig.draw(target);
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));

			// A second click in time keeps the hot spots, and the next click takes them away
			rig.wait(2000);
			TS_ASSERT(rig.down(hot));
			rig.wait(20);
			rig.up(hot);
			rig.wait(20);
			TS_ASSERT(rig.down(hot));
			rig.wait(20);
			rig.up(hot);
			rig.wait(2000);
			rig.draw(target);
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));

			rig.down(hot);
			rig.wait(20);
			rig.up(hot);
			rig.draw(target);
			TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));
		}
	}

	void testHotSpotsOverlayIsSwitchedInTheNewestRelease() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion5_02, made.pack(), true);
		Graphics::ManagedSurface target(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

		rig.factory->grey = 250;
		rig.start();

		const Common::Point hot = buttonCenter(QuickTime::kVersion5_02, QuickTimeVr::kBarHotSpots);

		TS_ASSERT(rig.down(hot));
		rig.wait(20);
		rig.up(hot);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));
		TS_ASSERT(colorAt(target, 21, 21) == Rgb(0, 0, 0));
		TS_ASSERT(colorAt(target, 30, 30) == Rgb(188, 212, 251));

		rig.wait(3000);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));

		rig.down(hot);
		rig.wait(20);
		rig.up(hot);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));
	}

	// A hot spot that does not answer the pointer is not marked, and the button does nothing in a
	// node without a picture of hot spots.
	void testOverlayLeavesOutHotSpotsThatDoNotAnswer() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion5_02, made.pack(), true);
		Graphics::ManagedSurface target(160, 136, QuickTime::DisplayModel::forDepth(32).frameFormat());

		rig.factory->grey = 250;
		rig.start();

		const Common::Point hot = buttonCenter(QuickTime::kVersion5_02, QuickTimeVr::kBarHotSpots);

		rig.down(hot);
		rig.up(hot);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));

		TS_ASSERT_EQUALS(rig.player->enableHotSpot(0, 1, false), (int32)QuickTimeVr::kErrNone);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));
		TS_ASSERT(colorAt(target, 30, 30) == Rgb(250, 250, 250));

		TS_ASSERT_EQUALS(rig.player->enableHotSpot(2, 0, true), (int32)QuickTimeVr::kErrNone);
		rig.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(255, 255, 255));

		// A node without the picture has no hot spots to show
		BarRig bare(QuickTime::kVersion5_02, made.pack(), false);

		bare.factory->grey = 250;

		QuickTimeVrPlayerTest::HotSpotArea area;

		area.area = Common::Rect(20, 20, 60, 60);
		area.id = 1;
		bare.factory->areas.push_back(area);
		bare.start();
		bare.down(hot);
		bare.up(hot);
		bare.draw(target);
		TS_ASSERT(colorAt(target, 20, 20) == Rgb(250, 250, 250));
	}

	// The help button tells the host that it was pressed, and the size box tells it how far the
	// pointer is from where it was pressed.
	void testHelpButtonAndSizeBoxTellTheHost() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.start();
			rig.player->setBarFlags(0x20);
			rig.player->setSizeBox(Common::Rect(0, 0, 160, 136));

			const Common::Point help = buttonCenter(kReleases[i], QuickTimeVr::kBarHelp, false, 0x20, true);
			const Common::Point box = buttonCenter(kReleases[i], QuickTimeVr::kBarSizeBox, false, 0x20, true);

			rig.host.log.clear();
			TS_ASSERT(rig.down(help));
			rig.up(help);
			TS_ASSERT(rig.host.log.contains("help;"));

			rig.host.log.clear();
			TS_ASSERT(rig.down(box));
			rig.wait(20);
			rig.move(box.x + 10, box.y + 3);
			rig.wait(20);
			TS_ASSERT(rig.host.log.contains("size 0,0;"));
			TS_ASSERT(rig.host.log.contains("size 10,3;"));
			rig.up(Common::Point(box.x + 10, box.y + 3));

			// Without them the strip has no help button and no size box
			BarRig plain(kReleases[i], made.pack());

			plain.start();
			plain.host.log.clear();
			plain.down(help);
			plain.up(help);
			TS_ASSERT(!plain.host.log.contains("help;"));
		}
	}

	// The speaker follows the pointer up and down while it is held, and the arrow keys with the
	// control key are left to the controller.
	void testVolumeButtonFollowsThePointer() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion3_0, made.pack());

		rig.host.sound = true;
		rig.host.volumeValue = 128;
		rig.start();

		const Common::Point volume = buttonCenter(QuickTime::kVersion3_0, QuickTimeVr::kBarVolume, true);

		TS_ASSERT(rig.down(volume));
		rig.move(volume.x, volume.y + 10);
		rig.wait(20);
		TS_ASSERT(rig.host.volumeValue < 128);

		const int lower = rig.host.volumeValue;

		rig.move(volume.x, volume.y - 10);
		rig.wait(20);
		TS_ASSERT(rig.host.volumeValue > lower);
		rig.up(volume);

		rig.player->setKeysEnabled(true);

		const int kept = rig.host.volumeValue;

		// The control key and the up arrow raise the volume by a step
		TS_ASSERT(rig.key(Common::KEYCODE_UP, Common::KBD_CTRL));
		TS_ASSERT_EQUALS(rig.host.volumeValue, MIN(kept + 64, 256));
	}

	// The button that moves an object switches what a press of the mouse does to the object, and
	// does nothing for a view that cannot be moved.
	void testTranslateButtonSwitchesTheProperty() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;
		BarRig rig(QuickTime::kVersion4_12, made.pack());

		rig.addObject(3);
		rig.nodes->setDefault(3);
		rig.start();

		const Common::Point translate = buttonCenter(QuickTime::kVersion4_12, QuickTimeVr::kBarTranslate);
		double value = -1.0;

		TS_ASSERT_EQUALS(rig.player->getInteractionProperty(QuickTimeVr::kInteractionTranslateOnMouseDown, value), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(value, 0.0);

		TS_ASSERT(rig.down(translate));
		rig.up(translate);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionTranslateOnMouseDown, value);
		TS_ASSERT_EQUALS(value, 1.0);

		TS_ASSERT(rig.down(translate));
		rig.up(translate);
		rig.player->getInteractionProperty(QuickTimeVr::kInteractionTranslateOnMouseDown, value);
		TS_ASSERT_EQUALS(value, 0.0);

		// The button of a panorama is not available: it asks for a look of its own and a press does
		// nothing
		BarRig panorama(QuickTime::kVersion4_12, made.pack());

		panorama.start();
		TS_ASSERT(panorama.down(translate));
		panorama.up(translate);
		TS_ASSERT_EQUALS(panorama.host.log.contains("translate"), false);
	}

	// The cursors that the player picks are the pictures of the pack; the arrow and a cursor that
	// the pack lacks have none.
	void testCursorImagesComeFromThePack() {
		using namespace QuickTimeVrPlayerBarTest;

		QuickTimeVrBarTest::TestPack made;

		for (int i = 0; i < 3; i++) {
			BarRig rig(kReleases[i], made.pack());

			rig.start();

			const Graphics::Cursor *cursor = rig.player->cursorImage(QuickTimeVr::panoramaCursor(0));

			TS_ASSERT(cursor != nullptr);

			if (cursor) {
				TS_ASSERT_EQUALS(cursor->getWidth(), 4);
				TS_ASSERT_EQUALS(cursor->getHeight(), 4);
				TS_ASSERT_EQUALS(cursor->getHotspotX(), 1);
				TS_ASSERT_EQUALS(cursor->getHotspotY(), 2);
			}

			TS_ASSERT(rig.player->cursorImage(QuickTimeVr::panoramaCursor(0)) == cursor);
			TS_ASSERT(rig.player->cursorImage(QuickTimeVr::arrowCursor()) == nullptr);
			TS_ASSERT(rig.player->cursorImage(QuickTimeVr::zoomCursor(3)) == nullptr);
		}
	}
};
