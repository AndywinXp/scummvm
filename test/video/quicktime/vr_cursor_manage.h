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

// The cursor of a movie of QuickTime VR that the library sets itself: what reaches the cursor
// manager when the pointer enters a movie, changes its cursor, leaves it, and when the movie goes,
// and that nothing reaches it when the movie is told not to manage the cursor. The system of the
// tests records what the cursor manager hands to it. The cursors are the ones of the real resource
// pack (QUICKTIME_RESOURCE_PACK), and the tests pass at once without it.

#include <cxxtest/TestSuite.h>

#include "backends/graphics/null/null-graphics.h"
#include "graphics/cursorman.h"

#include "test/video/quicktime/vr_glue_support.h"

namespace QuickTimeVrCursorManageTest {

// What the cursor manager did to the system: the size of the last cursor and the number of colours
// and the first colour of the last palette, and how many times each was set
class RecordingGraphics : public NullGraphicsManager {
public:
	RecordingGraphics() : cursorWidth(0), paletteColors(0), firstColor(0), cursorSets(0), paletteSets(0) {}

	bool hasFeature(OSystem::Feature f) const override { return f == OSystem::kFeatureCursorPalette; }
	void setFeatureState(OSystem::Feature f, bool enable) override {}

	void setMouseCursor(const void *buf, uint w, uint h, int hotspotX, int hotspotY, uint32 keycolor, const Graphics::PixelFormat *format,
	                    const byte *mask, frac_t scaleX, frac_t scaleY) override {
		cursorWidth = w;
		cursorSets++;
	}

	void setCursorPalette(const byte *colors, uint start, uint num) override {
		paletteColors = num;
		firstColor = num ? colors[0] : 0;
		paletteSets++;
	}

	uint cursorWidth;
	uint paletteColors;
	byte firstColor;
	uint cursorSets;
	uint paletteSets;
};

class CursorSystem : public QuickTimeVrGlueTest::GlueSystem {
public:
	CursorSystem() {
		delete _graphicsManager;

		_recorder = new RecordingGraphics();
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		_recorder->initSize(16, 16, &format);
		_graphicsManager = _recorder;
	}

	RecordingGraphics *recorder() const { return _recorder; }

private:
	RecordingGraphics *_recorder;
};

// The system for a test, with the cursor of the host already on the manager: 7 pixels wide and a
// palette of 3 colours that start with 77
class HostWorld {
public:
	HostWorld() {
		g_system = _system = new CursorSystem();

		static const byte kPixels[7 * 7] = {0};
		static const byte kHostPalette[3 * 3] = {77, 1, 2, 3, 4, 5, 6, 7, 8};

		CursorMan.pushCursor(kPixels, 7, 7, 0, 0, 1);
		CursorMan.pushCursorPalette(kHostPalette, 0, 3);
	}

	~HostWorld() {
		CursorMan.popCursorPalette();
		CursorMan.popCursor();
		g_system->destroy();
		g_system = nullptr;
	}

	const RecordingGraphics &seen() const { return *_system->recorder(); }

	// The cursor and the palette on the manager are the ones of the host
	bool hostHasTheCursor() const { return seen().cursorWidth == 7 && seen().paletteColors == 3 && seen().firstColor == 77; }

	// A cursor of the movie, with a palette of its own that is not the one of the host
	bool movieHasTheCursor() const { return seen().cursorWidth != 7 && seen().cursorWidth != 0 && seen().paletteColors == 256; }

private:
	CursorSystem *_system;
};

} // End of namespace QuickTimeVrCursorManageTest

class QuickTimeVrCursorManageTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	static Common::Event event(Common::EventType type, int x, int y) {
		return QuickTimeVrGlueTest::mouseEvent(type, x, y);
	}

	// The pack is read once, under a system of its own
	static bool havePack() {
		QuickTimeVrGlueTest::GlueWorld world;

		return QuickTimeVrGlueTest::resourcePack() != nullptr;
	}

public:
	// The navigation controller of the legacy releases shows the cursor of the zone while the
	// button is held, with a palette of its own, and gives the cursor of the host back when it is
	// let go.
	void testLegacyNavigationCursorGoesAndComesBack() {
		if (!havePack())
			return;

		for (uint i = 1; i < 3; i++) {
			QuickTimeVrCursorManageTest::HostWorld world;
			Rig rig(QuickTimeVrGlueTest::legacyReleases()[i], 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNavigation));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setActive(true);
			TS_ASSERT(world.hostHasTheCursor());

			TS_ASSERT(movie->handleEvent(event(Common::EVENT_LBUTTONDOWN, 14, 6)));
			TS_ASSERT(world.movieHasTheCursor());

			// Another zone is another cursor, put in place of the first one
			const uint sets = world.seen().cursorSets;
			TS_ASSERT(movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 1, 6)));
			TS_ASSERT(world.movieHasTheCursor());
			TS_ASSERT(world.seen().cursorSets > sets);

			TS_ASSERT(movie->handleEvent(event(Common::EVENT_LBUTTONUP, 1, 6)));
			TS_ASSERT(world.hostHasTheCursor());
		}
	}

	// A movie that goes while it has the cursor gives it back.
	void testClosingTheMovieGivesTheCursorBack() {
		if (!havePack())
			return;

		QuickTimeVrCursorManageTest::HostWorld world;

		{
			Rig rig(QuickTime::kVersion2_12, 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNavigation));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setActive(true);
			TS_ASSERT(movie->handleEvent(event(Common::EVENT_LBUTTONDOWN, 14, 6)));
			TS_ASSERT(world.movieHasTheCursor());
		}

		TS_ASSERT(world.hostHasTheCursor());
	}

	// A movie that is told not to manage the cursor never touches the manager, and the player
	// still says which cursor it wants and gives its picture.
	void testUnmanagedMovieLeavesTheManagerAlone() {
		if (!havePack())
			return;

		QuickTime::Version releases[2] = {QuickTime::kVersion2_12, QuickTime::kVersion4_12};

		for (uint i = 0; i < 2; i++) {
			QuickTimeVrCursorManageTest::HostWorld world;
			Rig rig(releases[i], 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(i == 0 ? QuickTimeVrGlueTest::kObjectNavigation :
			                                                                                  QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setManageCursor(false);
			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);

			const uint sets = world.seen().cursorSets;
			const uint palettes = world.seen().paletteSets;

			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 8, 6));
			movie->handleEvent(event(Common::EVENT_LBUTTONDOWN, 8, 6));
			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 14, 6));
			rig.clock.advance(20);
			rig.runtime()->task();

			TS_ASSERT_EQUALS(world.seen().cursorSets, sets);
			TS_ASSERT_EQUALS(world.seen().paletteSets, palettes);
			TS_ASSERT(!movie->vr()->cursor().arrow);
			TS_ASSERT(movie->vr()->cursorImage(movie->vr()->cursor()) != nullptr);

			movie->handleEvent(event(Common::EVENT_LBUTTONUP, 14, 6));
			TS_ASSERT_EQUALS(world.seen().cursorSets, sets);
			TS_ASSERT_EQUALS(world.seen().paletteSets, palettes);
		}
	}

	// The player of the modern releases puts its cursor on the manager while the pointer is over
	// its picture, and the cursor of the host is back when the pointer is moved out of it.
	void testModernCursorFollowsThePointerOutOfTheView() {
		if (!havePack())
			return;

		for (uint i = 0; i < 3; i++) {
			QuickTimeVrCursorManageTest::HostWorld world;
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i], 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(world.hostHasTheCursor());

			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 8, 6));
			movie->handleEvent(event(Common::EVENT_LBUTTONDOWN, 8, 6));
			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 12, 6));
			rig.clock.advance(20);
			rig.runtime()->task();
			TS_ASSERT(world.movieHasTheCursor());

			// Let go: the pointer is still over the picture, and the cursor stays
			movie->handleEvent(event(Common::EVENT_LBUTTONUP, 12, 6));
			rig.clock.advance(20);
			rig.runtime()->task();
			TS_ASSERT(world.movieHasTheCursor());

			// Out of the picture, with no button held
			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 400, 300));
			TS_ASSERT(world.hostHasTheCursor());

			// And back over it: the cursor of the movie is set again
			movie->handleEvent(event(Common::EVENT_MOUSEMOVE, 8, 6));
			rig.clock.advance(20);
			rig.runtime()->task();
			TS_ASSERT(world.movieHasTheCursor());
		}
	}
};
