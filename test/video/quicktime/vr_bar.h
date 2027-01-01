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

// The bar under the view of a QuickTime VR movie: where its buttons are in each release, which cell
// of the sheet each one is drawn from, how the mouse presses them and what they say when the
// pointer is over them. The resource pack is made in the test, with cells that can be told apart.

#include <cxxtest/TestSuite.h>

#include "common/keyboard.h"

#include "test/video/quicktime/vr_bar_support.h"

namespace QuickTimeVrBarTest {

// A bar of a release over a host and a test pack, as wide as the picture of the movies of the
// samples
struct Fixture {
	explicit Fixture(QuickTime::Version version, int width = 500, bool sheets = true)
		: version(version), pack(sheets), bar(version, host, *pack.pack()), surface(width, QuickTimeVr::kBarHeight, format()) {
		bar.setWidth(width);
		surface.fillRect(Common::Rect(width, QuickTimeVr::kBarHeight), 0);
	}

	static Graphics::PixelFormat format() { return QuickTime::DisplayModel::forDepth(32).frameFormat(); }

	Common::Point center(int part) const {
		const QuickTimeVr::BarRects rects = bar.layout(bar.width());
		const Common::Rect &rect = rects.part[part];

		return Common::Point((rect.left + rect.right) / 2, QuickTimeVr::kBarHeight / 2);
	}

	// The index of the colour of the cell that is drawn in the middle of a part of the bar after it
	// was drawn
	int drawnIndex(int part) {
		bar.draw(surface, Common::Rect(0, 0, bar.width(), QuickTimeVr::kBarHeight));
		return indexAt(center(part).x, center(part).y);
	}

	int indexAt(int x, int y) const {
		byte red, green, blue;

		pixelRgb(surface, x, y, red, green, blue);

		for (int i = 0; i < 256; i++) {
			byte r, g, b;

			cellColor(i, r, g, b);

			if (r == red && g == green && b == blue)
				return i;
		}

		return -1;
	}

	QuickTime::Version version;
	FakeHost host;
	TestPack pack;
	QuickTimeVr::Bar bar;
	Graphics::ManagedSurface surface;
};

const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

} // End of namespace QuickTimeVrBarTest

class QuickTimeVrBarTestSuite : public CxxTest::TestSuite {
public:
	// A bar of the oldest release with all its parts: the volume button first, then the others in
	// order, the help button and the size box at the right end, and what is left of the width for
	// the text.
	void testLayoutOfTheOldestRelease() {
		using namespace QuickTimeVrBarTest;

		Fixture plain(QuickTime::kVersion3_0);
		QuickTimeVr::BarRects rects = plain.bar.layout(500);

		TS_ASSERT(rects.part[QuickTimeVr::kBarVolume].isEmpty());
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarBack], Common::Rect(0, 0, 17, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomOut], Common::Rect(16, 0, 33, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomIn], Common::Rect(32, 0, 49, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHotSpots], Common::Rect(48, 0, 65, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarTranslate], Common::Rect(64, 0, 81, 16));
		TS_ASSERT(rects.part[QuickTimeVr::kBarHelp].isEmpty());
		TS_ASSERT(rects.part[QuickTimeVr::kBarSizeBox].isEmpty());
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(80, 0, 500, 16));

		Fixture full(QuickTime::kVersion3_0);

		full.host.sound = true;
		full.bar.setFlags(0x20);
		full.bar.setSizeBox(true);
		rects = full.bar.layout(500);
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarVolume], Common::Rect(0, 0, 17, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarBack], Common::Rect(16, 0, 33, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarTranslate], Common::Rect(80, 0, 97, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHelp], Common::Rect(469, 0, 485, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarSizeBox], Common::Rect(484, 0, 500, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(96, 0, 470, 16));
	}

	// The release of 4.1.2 has its buttons 15 pixels apart, each 16 wide.
	void testLayoutOfTheMiddleRelease() {
		using namespace QuickTimeVrBarTest;

		Fixture plain(QuickTime::kVersion4_12);
		QuickTimeVr::BarRects rects = plain.bar.layout(500);

		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarBack], Common::Rect(0, 0, 16, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomOut], Common::Rect(15, 0, 31, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomIn], Common::Rect(30, 0, 46, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHotSpots], Common::Rect(45, 0, 61, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarTranslate], Common::Rect(60, 0, 76, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(75, 0, 500, 16));

		Fixture full(QuickTime::kVersion4_12);

		full.host.sound = true;
		full.bar.setFlags(0x20);
		full.bar.setSizeBox(true);
		rects = full.bar.layout(500);
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarVolume], Common::Rect(0, 0, 16, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarTranslate], Common::Rect(75, 0, 91, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHelp], Common::Rect(469, 0, 485, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarSizeBox], Common::Rect(484, 0, 500, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(90, 0, 470, 16));
	}

	// The newest release has its buttons 16 apart and 17 wide, and the help button and the size box
	// 17 wide.
	void testLayoutOfTheNewestRelease() {
		using namespace QuickTimeVrBarTest;

		Fixture full(QuickTime::kVersion5_02);

		full.host.sound = true;
		full.bar.setFlags(0x20);
		full.bar.setSizeBox(true);

		const QuickTimeVr::BarRects rects = full.bar.layout(500);

		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarVolume], Common::Rect(0, 0, 17, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarBack], Common::Rect(16, 0, 33, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarTranslate], Common::Rect(80, 0, 97, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHelp], Common::Rect(467, 0, 484, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarSizeBox], Common::Rect(483, 0, 500, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(96, 0, 468, 16));
	}

	// A bar that is too narrow leaves buttons out in a fixed order of importance: the zoom buttons
	// are kept over the others.
	void testNarrowBarsKeepTheZoomButtons() {
		using namespace QuickTimeVrBarTest;

		for (int i = 0; i < 3; i++) {
			Fixture narrow(kReleases[i], 40);
			const QuickTimeVr::BarRects rects = narrow.bar.layout(40);
			const int step = i == 1 ? 15 : 16;

			TS_ASSERT(rects.part[QuickTimeVr::kBarBack].isEmpty());
			TS_ASSERT(rects.part[QuickTimeVr::kBarHotSpots].isEmpty());
			TS_ASSERT(rects.part[QuickTimeVr::kBarTranslate].isEmpty());
			TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomOut], Common::Rect(0, 0, step + 1, 16));
			TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomIn], Common::Rect(step, 0, 2 * step + 1, 16));
			TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarStatus], Common::Rect(2 * step, 0, 40, 16));
		}
	}

	void testFlagsLeaveButtonsOut() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		f.host.sound = true;
		f.bar.setFlags(0x20000 | 0x80000);

		QuickTimeVr::BarRects rects = f.bar.layout(500);

		TS_ASSERT(rects.part[QuickTimeVr::kBarZoomOut].isEmpty());
		TS_ASSERT(rects.part[QuickTimeVr::kBarZoomIn].isEmpty());
		TS_ASSERT(rects.part[QuickTimeVr::kBarTranslate].isEmpty());
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarVolume], Common::Rect(0, 0, 17, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarBack], Common::Rect(16, 0, 33, 16));
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarHotSpots], Common::Rect(32, 0, 49, 16));

		f.bar.setFlags(QuickTimeVr::kBarFlagNoVolume | QuickTimeVr::kBarFlagNoBack | QuickTimeVr::kBarFlagNoHotSpots);
		rects = f.bar.layout(500);
		TS_ASSERT(rects.part[QuickTimeVr::kBarVolume].isEmpty());
		TS_ASSERT(rects.part[QuickTimeVr::kBarBack].isEmpty());
		TS_ASSERT(rects.part[QuickTimeVr::kBarHotSpots].isEmpty());
		TS_ASSERT_EQUALS(rects.part[QuickTimeVr::kBarZoomOut], Common::Rect(0, 0, 17, 16));

		// The extended flags show the volume button of a movie without sound
		Fixture silent(QuickTime::kVersion3_0);

		TS_ASSERT(silent.bar.layout(500).part[QuickTimeVr::kBarVolume].isEmpty());
		silent.bar.setFlags(0x80000000u | QuickTimeVr::kBarExtendedVolume);
		TS_ASSERT_EQUALS(silent.bar.layout(500).part[QuickTimeVr::kBarVolume], Common::Rect(0, 0, 17, 16));
	}

	void testTheFirstOfTwoOverlappingButtonsHasTheSharedColumn() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		TS_ASSERT_EQUALS(f.bar.partAt(Common::Point(16, 8)), (int)QuickTimeVr::kBarBack);
		TS_ASSERT_EQUALS(f.bar.partAt(Common::Point(17, 8)), (int)QuickTimeVr::kBarZoomOut);
		TS_ASSERT_EQUALS(f.bar.partAt(Common::Point(300, 8)), (int)QuickTimeVr::kBarStatus);
		TS_ASSERT_EQUALS(f.bar.partAt(Common::Point(300, 20)), (int)QuickTimeVr::kBarNone);
		TS_ASSERT(f.bar.contains(Common::Point(499, 15)));
		TS_ASSERT(!f.bar.contains(Common::Point(500, 15)));
	}

	// Every release draws a button from the cell of its sheet for the state that it is in:
	// unavailable, ready or pressed.
	void testButtonsAreDrawnFromTheirCells() {
		using namespace QuickTimeVrBarTest;

		for (int i = 0; i < 3; i++) {
			Fixture f(kReleases[i]);
			const QuickTime::BarLayout layout = f.version >= QuickTime::kVersion5_02 ? QuickTime::kBarPicture :
					(f.version >= QuickTime::kVersion4_12 ? QuickTime::kBarGreyRound : QuickTime::kBarWhiteIcons);

			// Nothing to go back to, zoom and hot spots are there, nothing to move
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarBack), cellIndex(layout, QuickTimeVr::kBarBack, 1, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomOut), cellIndex(layout, QuickTimeVr::kBarZoomOut, 2, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 2, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarHotSpots), cellIndex(layout, QuickTimeVr::kBarHotSpots, 2, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarTranslate), cellIndex(layout, QuickTimeVr::kBarTranslate, 1, 0));

			f.host.back = true;
			f.host.translate = true;
			f.host.hotShown = true;
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarBack), cellIndex(layout, QuickTimeVr::kBarBack, 2, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarTranslate), cellIndex(layout, QuickTimeVr::kBarTranslate, 2, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarHotSpots), cellIndex(layout, QuickTimeVr::kBarHotSpots, 3, 0));

			f.host.translateOn = true;
			f.host.hotAvailable = false;
			f.host.zoom = false;
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarTranslate), cellIndex(layout, QuickTimeVr::kBarTranslate, 3, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarHotSpots), cellIndex(layout, QuickTimeVr::kBarHotSpots, 1, 0));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 1, 0));
		}
	}

	// A button that the mouse holds is drawn pressed while the pointer is over it, and as it was
	// when the pointer is not.
	void testAHeldButtonIsDrawnPressed() {
		using namespace QuickTimeVrBarTest;

		for (int i = 0; i < 3; i++) {
			Fixture f(kReleases[i]);
			const QuickTime::BarLayout layout = f.version >= QuickTime::kVersion5_02 ? QuickTime::kBarPicture :
					(f.version >= QuickTime::kVersion4_12 ? QuickTime::kBarGreyRound : QuickTime::kBarWhiteIcons);
			const Common::Point where = f.center(QuickTimeVr::kBarZoomIn);

			TS_ASSERT(f.bar.mouseDown(where));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 3, 0));
			f.bar.stillDown(Common::Point(300, 8));
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 2, 0));
			f.bar.stillDown(where);
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 3, 0));
			f.bar.mouseUp(where);
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarZoomIn), cellIndex(layout, QuickTimeVr::kBarZoomIn, 2, 0));
		}
	}

	// The speaker has four looks that follow the volume of the movie: above 200, above 80, above 0
	// and silent.
	void testTheSpeakerFollowsTheVolume() {
		using namespace QuickTimeVrBarTest;

		static const int kVolumes[4] = {256, 150, 50, 0};

		for (int i = 0; i < 3; i++) {
			Fixture f(kReleases[i]);
			const QuickTime::BarLayout layout = f.version >= QuickTime::kVersion5_02 ? QuickTime::kBarPicture :
					(f.version >= QuickTime::kVersion4_12 ? QuickTime::kBarGreyRound : QuickTime::kBarWhiteIcons);

			f.host.sound = true;

			for (int level = 0; level < 4; level++) {
				f.host.volumeValue = kVolumes[level];
				TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarVolume), cellIndex(layout, QuickTimeVr::kBarVolume, 2, level));
			}

			// A volume below zero is the volume of a movie that is switched off
			f.host.volumeValue = -256;
			TS_ASSERT_EQUALS(f.drawnIndex(QuickTimeVr::kBarVolume), cellIndex(layout, QuickTimeVr::kBarVolume, 2, 3));
		}
	}

	// The text area is the strip of background: its two ends and the middle repeated. The edges of
	// the bar are what each release makes of them.
	void testBackgroundAndEdges() {
		using namespace QuickTimeVrBarTest;

		Fixture oldest(QuickTime::kVersion3_0);
		const QuickTimeVr::Bar &bar = oldest.bar;

		oldest.bar.draw(oldest.surface, Common::Rect(0, 0, 500, 16));
		TS_ASSERT_EQUALS(oldest.indexAt(80, 5), (int)kBackgroundLeft);
		TS_ASSERT_EQUALS(oldest.indexAt(83, 5), (int)kBackgroundLeft);
		TS_ASSERT_EQUALS(oldest.indexAt(84, 5), (int)kBackgroundMiddle);
		TS_ASSERT_EQUALS(oldest.indexAt(300, 5), (int)kBackgroundMiddle);
		TS_ASSERT_EQUALS(oldest.indexAt(495, 5), (int)kBackgroundMiddle);
		TS_ASSERT_EQUALS(oldest.indexAt(496, 5), (int)kBackgroundRight);
		TS_ASSERT_EQUALS(oldest.indexAt(499, 5), (int)kBackgroundRight);
		TS_ASSERT_EQUALS(bar.width(), 500);

		// The bar of 4.1.2 has a black line at each end, over the buttons and the background
		Fixture middle(QuickTime::kVersion4_12);

		middle.bar.draw(middle.surface, Common::Rect(0, 0, 500, 16));

		byte red, green, blue;

		pixelRgb(middle.surface, 0, 5, red, green, blue);
		TS_ASSERT(red == 0 && green == 0 && blue == 0);
		pixelRgb(middle.surface, 499, 5, red, green, blue);
		TS_ASSERT(red == 0 && green == 0 && blue == 0);
		TS_ASSERT_EQUALS(middle.indexAt(1, 5), cellIndex(QuickTime::kBarGreyRound, QuickTimeVr::kBarBack, 1, 0));
		TS_ASSERT_EQUALS(middle.indexAt(498, 5), (int)kBackgroundRight);

		// The newest has the last column of its sheet there
		Fixture newest(QuickTime::kVersion5_02);

		newest.bar.draw(newest.surface, Common::Rect(0, 0, 500, 16));
		TS_ASSERT_EQUALS(newest.indexAt(0, 5), (int)kEdgeColumn);
		TS_ASSERT_EQUALS(newest.indexAt(499, 5), (int)kEdgeColumn);
		TS_ASSERT_EQUALS(newest.indexAt(300, 5), (int)kBackgroundMiddle);
	}

	// The bar draws where it is told in a larger picture and touches nothing else.
	void testTheBarIsDrawnWhereItIsGiven() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);
		Graphics::ManagedSurface picture(500, 40, Fixture::format());

		picture.fillRect(Common::Rect(500, 40), picture.format.RGBToColor(1, 2, 3));
		f.bar.draw(picture, Common::Rect(0, 20, 500, 36));

		byte red, green, blue;

		pixelRgb(picture, 250, 19, red, green, blue);
		TS_ASSERT(red == 1 && green == 2 && blue == 3);
		pixelRgb(picture, 250, 36, red, green, blue);
		TS_ASSERT(red == 1 && green == 2 && blue == 3);
		pixelRgb(picture, 250, 28, red, green, blue);
		TS_ASSERT(!(red == 1 && green == 2 && blue == 3));
	}

	void testWithoutASheetThereIsNoBar() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0, 500, false);

		TS_ASSERT(!f.bar.valid());

		Fixture complete(QuickTime::kVersion3_0);

		TS_ASSERT(complete.bar.valid());
	}

	// A click on the button that goes back goes back when the mouse is let go over it, and not when
	// the pointer went away.
	void testBackGoesBackWhenReleasedOverTheButton() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);
		const Common::Point where = f.center(QuickTimeVr::kBarBack);

		// A button that is not available answers nothing
		TS_ASSERT(f.bar.mouseDown(where));
		f.bar.mouseUp(where);
		TS_ASSERT_EQUALS(f.host.log, Common::String());

		f.host.back = true;
		TS_ASSERT(f.bar.mouseDown(where));
		TS_ASSERT_EQUALS(f.host.log, Common::String());
		f.bar.mouseUp(where);
		TS_ASSERT_EQUALS(f.host.log, Common::String("back;"));

		f.host.log.clear();
		TS_ASSERT(f.bar.mouseDown(where));
		f.bar.stillDown(Common::Point(300, 8));
		f.bar.mouseUp(Common::Point(300, 8));
		TS_ASSERT_EQUALS(f.host.log, Common::String());
	}

	// A zoom button zooms while it is held and the pointer is over it: out for the first, in for
	// the second.
	void testZoomButtonsZoomWhileHeld() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);
		const Common::Point out = f.center(QuickTimeVr::kBarZoomOut);
		const Common::Point in = f.center(QuickTimeVr::kBarZoomIn);

		TS_ASSERT(f.bar.mouseDown(in));
		f.bar.stillDown(in);
		f.bar.stillDown(Common::Point(300, 8));
		f.bar.stillDown(Common::Point(300, 9));
		f.bar.stillDown(in);
		f.bar.mouseUp(in);
		TS_ASSERT_EQUALS(f.host.log, Common::String("zoom in;zoom none;zoom in;zoom none;"));

		f.host.log.clear();
		TS_ASSERT(f.bar.mouseDown(out));
		f.bar.mouseUp(out);
		TS_ASSERT_EQUALS(f.host.log, Common::String("zoom out;zoom none;"));

		// With nothing to zoom the buttons are dead, but letting go still stops a zoom that
		// something else started
		f.host.log.clear();
		f.host.zoom = false;
		TS_ASSERT(f.bar.mouseDown(in));
		f.bar.mouseUp(in);
		TS_ASSERT_EQUALS(f.host.log, Common::String("zoom none;"));
	}

	// In the older releases the button of the hot spots shows them while it is held and for the
	// time of a double click after, and a double click keeps them.
	void testHotSpotsButtonLatchesInTheOlderReleases() {
		using namespace QuickTimeVrBarTest;

		for (int i = 0; i < 2; i++) {
			Fixture f(kReleases[i]);
			const Common::Point where = f.center(QuickTimeVr::kBarHotSpots);

			f.host.now = 1000;
			TS_ASSERT(f.bar.mouseDown(where));
			TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;"));
			f.host.now = 1010;
			f.bar.mouseUp(where);
			f.host.now = 1020;
			f.bar.idle();
			TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;"));

			// The click is over when the double click time is, and the hot spots are hidden
			f.host.now = 1040;
			f.bar.idle();
			TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;hot off;"));

			// A second click in time keeps them
			f.host.log.clear();
			f.host.now = 2000;
			TS_ASSERT(f.bar.mouseDown(where));
			f.host.now = 2005;
			f.bar.mouseUp(where);
			f.host.now = 2010;
			TS_ASSERT(f.bar.mouseDown(where));
			f.host.now = 2012;
			f.bar.mouseUp(where);
			f.host.now = 3000;
			f.bar.idle();
			TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;hot on always;"));
			TS_ASSERT(f.host.hotShown);

			// and the next click hides them
			f.host.log.clear();
			f.host.now = 4000;
			TS_ASSERT(f.bar.mouseDown(where));
			f.bar.mouseUp(where);
			TS_ASSERT_EQUALS(f.host.log, Common::String("hot off;"));
		}
	}

	// A click on a hot spots button that waits is not the second click of a click somewhere else.
	void testASecondClickElsewhereEndsTheFirst() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);
		const Common::Point hot = f.center(QuickTimeVr::kBarHotSpots);
		const Common::Point in = f.center(QuickTimeVr::kBarZoomIn);

		f.host.now = 1000;
		f.bar.mouseDown(hot);
		f.host.now = 1005;
		f.bar.mouseUp(hot);
		f.host.now = 1010;
		f.bar.mouseDown(in);
		TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;hot off;zoom in;"));
	}

	// The newest release switches the hot spots with a click, which no waiting changes.
	void testHotSpotsButtonSwitchesInTheNewestRelease() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion5_02);
		const Common::Point where = f.center(QuickTimeVr::kBarHotSpots);

		f.host.now = 1000;
		TS_ASSERT(f.bar.mouseDown(where));
		f.bar.mouseUp(where);
		f.host.now = 5000;
		f.bar.idle();
		TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;"));

		f.host.now = 6000;
		TS_ASSERT(f.bar.mouseDown(where));
		f.bar.mouseUp(where);
		TS_ASSERT_EQUALS(f.host.log, Common::String("hot on always;hot off;"));
	}

	// With the option key down the hot spots are shown only while the view is at rest; a button
	// that is not there does nothing.
	void testOptionKeyShowsHotSpotsOnlyAtRest() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);
		const Common::Point where = f.center(QuickTimeVr::kBarHotSpots);

		f.host.modifierFlags = Common::KBD_ALT;
		TS_ASSERT(f.bar.mouseDown(where));
		TS_ASSERT_EQUALS(f.host.log, Common::String("hot on;"));
		f.bar.mouseUp(where);

		Fixture none(QuickTime::kVersion3_0);

		none.host.hotAvailable = false;
		TS_ASSERT(none.bar.mouseDown(where));
		none.bar.mouseUp(where);
		TS_ASSERT_EQUALS(none.host.log, Common::String());
	}

	// The button that moves an object switches what a press does; the help button tells the host;
	// the size box follows the pointer.
	void testTranslateHelpAndSizeBox() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		f.host.translate = true;
		f.bar.setFlags(0x20);
		f.bar.setSizeBox(true);

		const Common::Point translate = f.center(QuickTimeVr::kBarTranslate);

		TS_ASSERT(f.bar.mouseDown(translate));
		f.bar.mouseUp(translate);
		TS_ASSERT(f.bar.mouseDown(translate));
		f.bar.mouseUp(translate);
		TS_ASSERT_EQUALS(f.host.log, Common::String("translate on;translate off;"));

		f.host.log.clear();

		const Common::Point help = f.center(QuickTimeVr::kBarHelp);

		TS_ASSERT(f.bar.mouseDown(help));
		f.bar.mouseUp(help);
		TS_ASSERT_EQUALS(f.host.log, Common::String("help;"));

		f.host.log.clear();

		const Common::Point box = f.center(QuickTimeVr::kBarSizeBox);

		TS_ASSERT(f.bar.mouseDown(box));
		f.bar.stillDown(box);
		f.bar.stillDown(Common::Point(box.x + 10, box.y + 3));
		f.bar.stillDown(Common::Point(box.x + 10, box.y + 3));
		f.bar.mouseUp(Common::Point(box.x + 10, box.y + 3));
		f.bar.stillDown(Common::Point(box.x + 20, box.y));
		TS_ASSERT_EQUALS(f.host.log, Common::String("size 0,0;size 10,3;"));

		// An object that cannot be moved leaves the button where it is
		Fixture still(QuickTime::kVersion3_0);

		TS_ASSERT(still.bar.mouseDown(translate));
		still.bar.mouseUp(translate);
		TS_ASSERT_EQUALS(still.host.log, Common::String());
	}

	// The volume slider follows the pointer up and down, goes back to the volume that the movie had
	// when the pointer is far from it, and does not change the volume at the first look.
	void testVolumeSliderFollowsThePointer() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		f.host.sound = true;
		f.host.volumeValue = 128;

		const Common::Point where = f.center(QuickTimeVr::kBarVolume);

		TS_ASSERT(f.bar.mouseDown(where));
		TS_ASSERT_EQUALS(f.host.log, Common::String());
		f.bar.stillDown(Common::Point(where.x, where.y + 10));
		TS_ASSERT(f.host.volumeValue < 128);

		const int lower = f.host.volumeValue;

		f.bar.stillDown(Common::Point(where.x, where.y - 10));
		TS_ASSERT(f.host.volumeValue > lower);

		// Far from the slider the volume is the one that it started from
		f.bar.stillDown(Common::Point(-100, where.y));
		TS_ASSERT_EQUALS(f.host.volumeValue, 128);
		f.bar.mouseUp(where);

		// The slider is pressed in the way that shift makes it go up to three times the full volume
		Fixture loud(QuickTime::kVersion3_0);

		loud.host.sound = true;
		loud.host.volumeValue = 256;
		loud.host.modifierFlags = Common::KBD_SHIFT;
		TS_ASSERT(loud.bar.mouseDown(where));
		loud.bar.stillDown(Common::Point(where.x, where.y - 20));
		TS_ASSERT(loud.host.volumeValue > 256);
	}

	// The slider that pops up while the volume button is held: its window is at the left of the bar
	// with the thumb under the pointer, as large as the pictures of the release, and the volume
	// that follows the pointer is worked out with the numbers of its thumb
	void testTheSliderOfTheVolumeIsUpWhileTheButtonIsHeld() {
		using namespace QuickTimeVrBarTest;

		static const struct {
			QuickTime::Version version;
			int width, height, thumbHeight, span, thumbUnderPointer;
		} releases[] = {
			{QuickTime::kVersion3_0, 17, 73, 10, 57, 39},
			{QuickTime::kVersion4_12, 14, 73, 12, 53, 39},
			{QuickTime::kVersion5_02, 15, 71, 14, 47, 38}
		};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			Fixture f(releases[i].version);

			f.host.sound = true;
			f.host.volumeValue = 128;

			QuickTimeVr::BarPopup popup;
			TS_ASSERT(!f.bar.popup(popup));

			const Common::Point where = f.center(QuickTimeVr::kBarVolume);
			TS_ASSERT(f.bar.mouseDown(where));
			TS_ASSERT(f.bar.popup(popup));
			const int top = where.y - releases[i].thumbUnderPointer;
			TS_ASSERT_EQUALS(popup.window, Common::Rect(0, top, releases[i].width, top + releases[i].height));
			TS_ASSERT_EQUALS(popup.thumbHeight, releases[i].thumbHeight);
			TS_ASSERT_EQUALS(popup.span, releases[i].span);
			TS_ASSERT_EQUALS(popup.maxVolume, 256);

			// The thumb shows what the pointer says, and goes up with it
			f.bar.stillDown(Common::Point(where.x, where.y - 10));
			const int higher = popup.volume;
			TS_ASSERT(f.bar.popup(popup));
			TS_ASSERT(popup.volume > higher);
			TS_ASSERT_EQUALS(popup.volume, f.host.volumeValue);

			f.bar.mouseUp(where);
			TS_ASSERT(!f.bar.popup(popup));
		}
	}

	// With the option key the speaker is a switch: the volume goes to its opposite while the
	// pointer is over it, and what is let go over it stays.
	void testOptionKeyMakesTheSpeakerASwitch() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		f.host.sound = true;
		f.host.modifierFlags = Common::KBD_ALT;

		const Common::Point where = f.center(QuickTimeVr::kBarVolume);

		TS_ASSERT(f.bar.mouseDown(where));
		TS_ASSERT_EQUALS(f.host.log, Common::String("volume -256;"));
		f.bar.stillDown(Common::Point(300, 8));
		f.bar.stillDown(where);
		f.bar.mouseUp(where);
		TS_ASSERT_EQUALS(f.host.log, Common::String("volume -256;volume 256;volume -256;"));
		TS_ASSERT_EQUALS(f.host.volumeValue, -256);

		// The next press brings the volume back
		f.host.log.clear();
		TS_ASSERT(f.bar.mouseDown(where));
		f.bar.mouseUp(where);
		TS_ASSERT_EQUALS(f.host.log, Common::String("volume 256;"));
	}

	// Over a button the status text names it, a button that does not answer in a lighter colour;
	// the text goes when the pointer does.
	void testHoverNamesTheButtons() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		f.bar.enter();
		TS_ASSERT_EQUALS(f.host.arrows, 1);

		// The first button of the bar is the one that goes back, with the second text of the list
		f.bar.hover(f.center(QuickTimeVr::kBarBack));
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("Text 2"));
		TS_ASSERT(f.bar.look().dimmed);

		f.bar.hover(f.center(QuickTimeVr::kBarZoomOut));
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("Text 3"));
		TS_ASSERT(!f.bar.look().dimmed);
		TS_ASSERT_EQUALS(f.host.log, Common::String("status 'Text 2';status 'Text 3';"));

		// The same button again says nothing new
		f.bar.hover(Common::Point(f.center(QuickTimeVr::kBarZoomOut).x + 1, 8));
		TS_ASSERT_EQUALS(f.host.log, Common::String("status 'Text 2';status 'Text 3';"));

		f.bar.hover(Common::Point(300, 8));
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("Text 9"));

		f.bar.leave();
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String());

		// With the keys on the texts name them
		f.host.keys = true;
		f.bar.enter();
		f.bar.hover(f.center(QuickTimeVr::kBarZoomIn));
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("Keys 4"));
	}

	// The flag that stops the buttons from naming themselves leaves the text to what else sets it.
	void testTheNamesCanBeSwitchedOff() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion4_12);

		f.bar.setFlags(0x100000);
		f.bar.enter();
		f.bar.setStatusText("A hot spot", false);
		f.bar.hover(f.center(QuickTimeVr::kBarZoomIn));
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("A hot spot"));
		f.bar.leave();
		TS_ASSERT_EQUALS(f.bar.statusText(), Common::String("A hot spot"));
	}

	void testTheBarAsksForADrawWhenItLooksDifferent() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion4_12);

		TS_ASSERT(f.bar.needsDraw());
		f.bar.draw(f.surface, Common::Rect(0, 0, 500, 16));
		TS_ASSERT(!f.bar.needsDraw());

		f.host.back = true;
		TS_ASSERT(f.bar.needsDraw());
		f.bar.draw(f.surface, Common::Rect(0, 0, 500, 16));
		TS_ASSERT(!f.bar.needsDraw());

		f.host.sound = true;
		TS_ASSERT(f.bar.needsDraw());
		f.bar.draw(f.surface, Common::Rect(0, 0, 500, 16));

		f.host.volumeValue = 40;
		TS_ASSERT(f.bar.needsDraw());
		f.bar.draw(f.surface, Common::Rect(0, 0, 500, 16));

		f.bar.setStatusText("Name", false);
		TS_ASSERT(f.bar.needsDraw());
		f.bar.draw(f.surface, Common::Rect(0, 0, 500, 16));
		TS_ASSERT(!f.bar.needsDraw());

		TS_ASSERT(f.bar.mouseDown(f.center(QuickTimeVr::kBarZoomIn)));
		TS_ASSERT(f.bar.needsDraw());
	}

	// The arrow keys that set the volume step it by 64; alt takes the volume to the end, and shift
	// raises the limit to three times the full volume.
	void testVolumeKeysStepTheVolume() {
		using namespace QuickTimeVrBarTest;

		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, true, 0), 164);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(200, true, 0), 256);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(256, true, 0), 256);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, false, 0), 36);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(30, false, 0), 0);

		// A volume that is switched off with a negative number comes back as silent
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(-256, true, 0), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(-10, false, 0), 0);

		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, true, Common::KBD_ALT), 256);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, false, Common::KBD_ALT), 0);

		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(256, true, Common::KBD_SHIFT), 320);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(740, true, Common::KBD_SHIFT), 768);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(300, false, Common::KBD_SHIFT), 236);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, true, Common::KBD_SHIFT | Common::KBD_ALT), 768);

		// A movie of the newest release can set the step
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, true, 0, 100), 200);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, false, 0, 30), 70);
		TS_ASSERT_EQUALS(QuickTimeVr::volumeAfterKey(100, true, Common::KBD_ALT, 4), 256);
	}

	void testAPressOutsideTheBarIsNotTaken() {
		using namespace QuickTimeVrBarTest;

		Fixture f(QuickTime::kVersion3_0);

		TS_ASSERT(!f.bar.mouseDown(Common::Point(10, 30)));
		TS_ASSERT(!f.bar.mouseDown(Common::Point(-1, 5)));
		TS_ASSERT_EQUALS(f.host.log, Common::String());
	}
};
