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

// The display of the hot spots: the picture of the ids that the overlay is drawn from, and what
// each release makes of it. The arithmetic of the colours is checked on flat pictures, where it can
// be worked out by hand; the movies and the original are compared in vr_overlay_movies.h.

#include <cxxtest/TestSuite.h>

#include "video/quicktime/display.h"
#include "video/quicktime/vr/overlay.h"

namespace QuickTimeVrOverlayTest {

struct Rgb {
	int red;
	int green;
	int blue;

	Rgb(int r, int g, int b) : red(r), green(g), blue(b) {}

	bool operator==(const Rgb &other) const { return red == other.red && green == other.green && blue == other.blue; }
};

// A picture of one flat grey with a hot spot picture of the same size over it, and the overlay of a
// release
struct Scene {
	Scene(QuickTime::Version version, int width, int height, int grey, int depth = 32)
		: version(version), surface(width, height, QuickTime::DisplayModel::forDepth(depth).frameFormat()), overlay(version),
		  area(0, 0, width, height) {
		surface.fillRect(area, surface.format.RGBToColor((byte)grey, (byte)grey, (byte)grey));
		picture.create(width, height);
	}

	void cover(uint32 id, const Common::Rect &rect) {
		picture.addRegion(id, QuickTime::Region(rect));
		picture.setAnswering(id, true);
	}

	void draw() { overlay.draw(surface, area, picture); }

	Rgb at(int x, int y) const {
		const byte *where = (const byte *)surface.getBasePtr(x, y);
		uint32 color = surface.format.bytesPerPixel == 2 ? *((const uint16 *)where) : *((const uint32 *)where);
		byte red, green, blue;

		surface.format.colorToRGB(color, red, green, blue);
		return Rgb(red, green, blue);
	}

	// The steps of 5 bits that a picture of 15 bits holds
	Rgb raw(int x, int y) const {
		const uint16 color = *((const uint16 *)surface.getBasePtr(x, y));

		return Rgb((color >> 10) & 31, (color >> 5) & 31, color & 31);
	}

	QuickTime::Version version;
	Graphics::ManagedSurface surface;
	QuickTimeVr::HotSpotOverlay overlay;
	QuickTimeVr::HotSpotPicture picture;
	Common::Rect area;
};

const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

const Rgb kWhite(255, 255, 255);
const Rgb kBlack(0, 0, 0);

} // End of namespace QuickTimeVrOverlayTest

class QuickTimeVrOverlayTestSuite : public CxxTest::TestSuite {
public:
	// The picture of the ids is a block of memory with rows padded to a multiple of four bytes.
	void testPictureHoldsTheIdsOfItsPixels() {
		QuickTimeVr::HotSpotPicture picture;

		TS_ASSERT_EQUALS(picture.width(), 0);
		TS_ASSERT_EQUALS(picture.id(0, 0), 0);

		picture.create(10, 4);
		TS_ASSERT_EQUALS(picture.width(), 10);
		TS_ASSERT_EQUALS(picture.height(), 4);
		TS_ASSERT_EQUALS(picture.rowBytes(), 12);

		picture.setId(3, 2, 9);
		TS_ASSERT_EQUALS(picture.id(3, 2), 9);
		TS_ASSERT_EQUALS(picture.memory(2 * 12 + 3), 9);

		// Outside the picture there is nothing, and a pixel that is not in it is not set
		picture.setId(10, 2, 5);
		picture.setId(-1, 0, 5);
		TS_ASSERT_EQUALS(picture.id(10, 2), 0);
		TS_ASSERT_EQUALS(picture.id(-1, 0), 0);
		TS_ASSERT_EQUALS(picture.id(0, 4), 0);
		TS_ASSERT_EQUALS(picture.memory(-1), 0);
		TS_ASSERT_EQUALS(picture.memory(100000), 0);

		// A new picture is empty
		picture.create(10, 4);
		TS_ASSERT_EQUALS(picture.id(3, 2), 0);
	}

	// The pixels of a region go to the hot spot that owns it, as far as the picture reaches.
	void testRegionsGiveTheirPixelsToTheHotSpot() {
		QuickTimeVr::HotSpotPicture picture;

		picture.create(16, 8);
		picture.addRegion(3, QuickTime::Region(Common::Rect(2, 1, 6, 3)));
		TS_ASSERT_EQUALS(picture.id(2, 1), 3);
		TS_ASSERT_EQUALS(picture.id(5, 2), 3);
		TS_ASSERT_EQUALS(picture.id(6, 2), 0);
		TS_ASSERT_EQUALS(picture.id(5, 3), 0);

		// The part of a region outside the picture is left out; a later hot spot takes over the
		// pixels that it covers
		picture.addRegion(4, QuickTime::Region(Common::Rect(12, 6, 30, 30)));
		TS_ASSERT_EQUALS(picture.id(15, 7), 4);
		TS_ASSERT_EQUALS(picture.id(11, 7), 0);
		picture.addRegion(5, QuickTime::Region(Common::Rect(4, 2, 8, 4)));
		TS_ASSERT_EQUALS(picture.id(5, 2), 5);
		TS_ASSERT_EQUALS(picture.id(3, 2), 3);

		// Nothing has the id 0 or an id that does not fit a byte
		picture.addRegion(0, QuickTime::Region(Common::Rect(0, 0, 16, 8)));
		picture.addRegion(256, QuickTime::Region(Common::Rect(0, 0, 16, 8)));
		TS_ASSERT_EQUALS(picture.id(0, 0), 0);
		TS_ASSERT_EQUALS(picture.id(10, 4), 0);
	}

	// Whether a hot spot answers is told by its id; a new picture answers nowhere.
	void testAnsweringIsKeptForEachId() {
		QuickTimeVr::HotSpotPicture picture;

		picture.create(4, 4);
		TS_ASSERT(!picture.answering(7));
		picture.setAnswering(7, true);
		TS_ASSERT(picture.answering(7));
		TS_ASSERT(!picture.answering(8));
		picture.setAnswering(7, false);
		TS_ASSERT(!picture.answering(7));
		TS_ASSERT(!picture.answering(300));
	}

	// A place after the end of a row is, in the memory of the picture, the next row when the rows
	// have no padding and the padding when they have.
	void testMemoryRunsOnIntoTheNextRow() {
		QuickTimeVr::HotSpotPicture exact;

		exact.create(8, 3);
		exact.setId(0, 1, 6);
		TS_ASSERT_EQUALS(exact.memory(8), 6);

		QuickTimeVr::HotSpotPicture padded;

		padded.create(5, 3);
		padded.setId(0, 1, 6);
		TS_ASSERT_EQUALS(padded.rowBytes(), 8);
		TS_ASSERT_EQUALS(padded.memory(5), 0);
		TS_ASSERT_EQUALS(padded.memory(8), 6);
	}

	// A hot spot of the first release is a region: the pixels with something else next to them are
	// white, the ones two away from it are black, and the rest are blended with a blue by three
	// quarters and a quarter.
	void testRegionsOfTheOldestRelease() {
		using namespace QuickTimeVrOverlayTest;

		Scene scene(QuickTime::kVersion3_0, 20, 20, 100);

		scene.cover(1, Common::Rect(4, 4, 16, 16));
		scene.draw();

		TS_ASSERT(scene.at(3, 3) == Rgb(100, 100, 100));
		TS_ASSERT(scene.at(16, 16) == Rgb(100, 100, 100));
		TS_ASSERT(scene.at(4, 4) == kWhite);
		TS_ASSERT(scene.at(15, 9) == kWhite);
		TS_ASSERT(scene.at(9, 15) == kWhite);
		TS_ASSERT(scene.at(5, 5) == kBlack);
		TS_ASSERT(scene.at(14, 8) == kBlack);
		TS_ASSERT(scene.at(6, 6) == Rgb(75, 87, 138));
		TS_ASSERT(scene.at(13, 13) == Rgb(75, 87, 138));
		TS_ASSERT(scene.at(5, 6) == kBlack);

		int white = 0, black = 0, blended = 0;

		for (int y = 0; y < 20; y++) {
			for (int x = 0; x < 20; x++) {
				const Rgb color = scene.at(x, y);

				if (color == kWhite)
					white++;
				else if (color == kBlack)
					black++;
				else if (color == Rgb(75, 87, 138))
					blended++;
			}
		}

		TS_ASSERT_EQUALS(white, 12 * 12 - 10 * 10);
		TS_ASSERT_EQUALS(black, 10 * 10 - 8 * 8);
		TS_ASSERT_EQUALS(blended, 8 * 8);

		// A bright picture is blended to a bright blue
		Scene bright(QuickTime::kVersion3_0, 20, 20, 250);

		bright.cover(1, Common::Rect(4, 4, 16, 16));
		bright.draw();
		TS_ASSERT(bright.at(9, 9) == Rgb(187, 199, 251));
	}

	// The two later releases draw the same marks from a picture of the ids; the blend is lighter in
	// the first and the colours are not quite the same in the last, which keeps a quarter less of
	// what is there and adds more green.
	void testPicturesOfTheLaterReleases() {
		using namespace QuickTimeVrOverlayTest;

		Scene middle(QuickTime::kVersion4_12, 20, 20, 250);

		middle.cover(1, Common::Rect(4, 4, 16, 16));
		middle.draw();
		TS_ASSERT(middle.at(4, 4) == kWhite);
		TS_ASSERT(middle.at(15, 9) == kWhite);
		TS_ASSERT(middle.at(5, 9) == kBlack);
		TS_ASSERT(middle.at(14, 14) == kBlack);
		TS_ASSERT(middle.at(9, 9) == Rgb(187, 199, 250));
		TS_ASSERT(middle.at(3, 9) == Rgb(250, 250, 250));

		Scene newest(QuickTime::kVersion5_02, 20, 20, 250);

		newest.cover(1, Common::Rect(4, 4, 16, 16));
		newest.draw();
		TS_ASSERT(newest.at(4, 4) == kWhite);
		TS_ASSERT(newest.at(15, 15) == kWhite);
		TS_ASSERT(newest.at(5, 9) == kBlack);
		TS_ASSERT(newest.at(6, 6) == Rgb(188, 212, 251));
		TS_ASSERT(newest.at(13, 13) == Rgb(188, 212, 251));

		// On a darker picture the first two have the same colour and the last has more green
		Scene darkMiddle(QuickTime::kVersion4_12, 20, 20, 100);
		Scene darkNewest(QuickTime::kVersion5_02, 20, 20, 100);

		darkMiddle.cover(1, Common::Rect(4, 4, 16, 16));
		darkNewest.cover(1, Common::Rect(4, 4, 16, 16));
		darkMiddle.draw();
		darkNewest.draw();
		TS_ASSERT(darkMiddle.at(9, 9) == Rgb(75, 87, 138));
		TS_ASSERT(darkNewest.at(9, 9) == Rgb(75, 99, 138));
	}

	void testOnlyHotSpotsThatAnswerAreMarked() {
		using namespace QuickTimeVrOverlayTest;

		for (int i = 0; i < 3; i++) {
			Scene scene(kReleases[i], 24, 12, 100);

			scene.cover(1, Common::Rect(2, 2, 10, 10));
			scene.cover(2, Common::Rect(13, 2, 21, 10));
			scene.picture.setAnswering(2, false);
			scene.draw();

			TS_ASSERT(scene.at(2, 2) == kWhite);
			TS_ASSERT(scene.at(13, 2) == Rgb(100, 100, 100));
			TS_ASSERT(scene.at(17, 6) == Rgb(100, 100, 100));
			TS_ASSERT(scene.at(20, 9) == Rgb(100, 100, 100));
		}
	}

	// A hot spot that touches another, or the border of the picture, is framed there: what is next
	// to it is not the hot spot.
	void testNeighboursAndBordersAreEdges() {
		using namespace QuickTimeVrOverlayTest;

		for (int i = 0; i < 3; i++) {
			Scene scene(kReleases[i], 24, 12, 100);

			scene.cover(1, Common::Rect(0, 0, 12, 12));
			scene.cover(2, Common::Rect(12, 0, 24, 12));
			scene.draw();

			// The seam between the two: both sides are white
			TS_ASSERT(scene.at(11, 6) == kWhite);
			TS_ASSERT(scene.at(12, 6) == kWhite);
			TS_ASSERT(scene.at(10, 6) == kBlack);
			TS_ASSERT(scene.at(13, 6) == kBlack);

			// The top and the bottom of the picture
			TS_ASSERT(scene.at(5, 0) == kWhite);
			TS_ASSERT(scene.at(5, 11) == kWhite);
			TS_ASSERT(scene.at(5, 1) == kBlack);
			TS_ASSERT(scene.at(5, 10) == kBlack);
			TS_ASSERT(scene.at(0, 5) == kWhite);
			TS_ASSERT(scene.at(1, 5) == kBlack);
		}
	}

	// The picture of the second release is read from a block of memory, so that the pixel after the
	// last of a row is the first of the next: a hot spot as wide as the picture has no white at its
	// right end where its next row begins with it. The release after it tests the end of the row.
	void testRightEndOfARowInTheMemoryOfThePicture() {
		using namespace QuickTimeVrOverlayTest;

		Scene middle(QuickTime::kVersion4_12, 16, 16, 250);

		middle.cover(1, Common::Rect(0, 0, 16, 16));
		middle.draw();
		TS_ASSERT(middle.at(15, 8) == Rgb(187, 199, 250));
		TS_ASSERT(middle.at(14, 8) == Rgb(187, 199, 250));
		TS_ASSERT(middle.at(0, 8) == kWhite);
		TS_ASSERT(middle.at(15, 0) == kWhite);

		Scene newest(QuickTime::kVersion5_02, 16, 16, 250);

		newest.cover(1, Common::Rect(0, 0, 16, 16));
		newest.draw();
		TS_ASSERT(newest.at(15, 8) == kWhite);
		TS_ASSERT(newest.at(14, 8) == kBlack);
		TS_ASSERT(newest.at(13, 8) == Rgb(188, 212, 251));
		TS_ASSERT(newest.at(0, 8) == kWhite);

		// With a row that has bytes of padding the end is seen by every release
		Scene padded(QuickTime::kVersion4_12, 15, 15, 250);

		padded.cover(1, Common::Rect(0, 0, 15, 15));
		padded.draw();
		TS_ASSERT(padded.at(14, 8) == kWhite);
		TS_ASSERT(padded.at(13, 8) == kBlack);

		// The regions of the first release are exact at the end of a row
		Scene oldest(QuickTime::kVersion3_0, 16, 16, 250);

		oldest.cover(1, Common::Rect(0, 0, 16, 16));
		oldest.draw();
		TS_ASSERT(oldest.at(15, 8) == kWhite);
		TS_ASSERT(oldest.at(14, 8) == kBlack);
	}

	// A picture of 15 bits is read and written in steps of eight, and the colours are worked out on
	// the middle of the step that a value stands for: the original draws the overlay before the
	// picture is reduced to the depth of the display, so this is the value that is nearest on
	// average.
	void testPicturesOfFifteenBits() {
		using namespace QuickTimeVrOverlayTest;

		// A grey of 20 steps of 5 bits is 160 in 8 bits, and 164 in the middle of its step
		Scene oldest(QuickTime::kVersion3_0, 20, 20, 160, 15);

		oldest.cover(1, Common::Rect(4, 4, 16, 16));
		oldest.draw();
		TS_ASSERT(oldest.raw(4, 4) == Rgb(31, 31, 31));
		TS_ASSERT(oldest.raw(5, 5) == Rgb(0, 0, 0));
		TS_ASSERT(oldest.raw(2, 2) == Rgb(20, 20, 20));
		TS_ASSERT(oldest.raw(9, 9) == Rgb(15, 16, 23));

		Scene middle(QuickTime::kVersion4_12, 20, 20, 160, 15);

		middle.cover(1, Common::Rect(4, 4, 16, 16));
		middle.draw();
		TS_ASSERT(middle.raw(9, 9) == Rgb(15, 16, 23));

		Scene newest(QuickTime::kVersion5_02, 20, 20, 160, 15);

		newest.cover(1, Common::Rect(4, 4, 16, 16));
		newest.draw();
		TS_ASSERT(newest.raw(9, 9) == Rgb(15, 18, 23));

		// A picture of 16 bits has six bits of green, whose steps are four apart
		Scene sixteen(QuickTime::kVersion5_02, 20, 20, 160, 16);

		sixteen.cover(1, Common::Rect(4, 4, 16, 16));
		sixteen.draw();

		const uint16 color = *((const uint16 *)sixteen.surface.getBasePtr(9, 9));

		TS_ASSERT_EQUALS((color >> 11) & 31, 15u);
		TS_ASSERT_EQUALS((color >> 5) & 63, 36u);
		TS_ASSERT_EQUALS(color & 31, 23u);
	}

	// A picture of 256 colours takes the colours of its palette that are the nearest to the ones
	// that the overlay works out.
	void testPicturesWithAPalette() {
		using namespace QuickTimeVrOverlayTest;

		const QuickTime::Version version = QuickTime::kVersion3_0;
		Graphics::ManagedSurface surface(20, 20, Graphics::PixelFormat::createFormatCLUT8());
		byte palette[256 * 3];

		memset(palette, 0, sizeof(palette));

		// 1 is white, 2 is a blue, and everything else is a grey ramp
		for (int i = 0; i < 256; i++)
			palette[i * 3] = palette[i * 3 + 1] = palette[i * 3 + 2] = (byte)i;

		palette[2 * 3] = 75;
		palette[2 * 3 + 1] = 87;
		palette[2 * 3 + 2] = 138;
		palette[1 * 3] = palette[1 * 3 + 1] = palette[1 * 3 + 2] = 255;
		palette[255 * 3] = palette[255 * 3 + 1] = palette[255 * 3 + 2] = 255;
		surface.setPalette(palette, 0, 256);
		surface.fillRect(Common::Rect(20, 20), 100);

		QuickTimeVr::HotSpotPicture picture;
		QuickTimeVr::HotSpotOverlay overlay(version);

		picture.create(20, 20);
		picture.addRegion(1, QuickTime::Region(Common::Rect(4, 4, 16, 16)));
		picture.setAnswering(1, true);
		overlay.draw(surface, Common::Rect(0, 0, 20, 20), picture);

		TS_ASSERT_EQUALS(*((const byte *)surface.getBasePtr(9, 9)), 2);
		TS_ASSERT_EQUALS(*((const byte *)surface.getBasePtr(4, 4)), 1);
		TS_ASSERT_EQUALS(*((const byte *)surface.getBasePtr(5, 5)), 0);
		TS_ASSERT_EQUALS(*((const byte *)surface.getBasePtr(2, 2)), 100);
	}

	// The overlay is drawn only where the hot spot picture is: a picture of another size, or a
	// place that is not in the target, is left alone.
	void testNothingIsDrawnOutOfPlace() {
		using namespace QuickTimeVrOverlayTest;

		for (int i = 0; i < 3; i++) {
			Scene scene(kReleases[i], 20, 20, 100);

			scene.cover(1, Common::Rect(4, 4, 16, 16));
			scene.overlay.draw(scene.surface, Common::Rect(0, 0, 10, 20), scene.picture);
			scene.overlay.draw(scene.surface, Common::Rect(5, 5, 25, 25), scene.picture);

			for (int y = 0; y < 20; y++) {
				for (int x = 0; x < 20; x++)
					TS_ASSERT(scene.at(x, y) == Rgb(100, 100, 100));
			}

			// The place of the picture in the target is where the marks go
			Graphics::ManagedSurface wide(30, 30, scene.surface.format);

			wide.fillRect(Common::Rect(30, 30), wide.format.RGBToColor(100, 100, 100));
			scene.overlay.draw(wide, Common::Rect(5, 8, 25, 28), scene.picture);

			byte red, green, blue;

			wide.format.colorToRGB(*((const uint32 *)wide.getBasePtr(9, 12)), red, green, blue);
			TS_ASSERT(red == 255 && green == 255 && blue == 255);
			wide.format.colorToRGB(*((const uint32 *)wide.getBasePtr(4, 12)), red, green, blue);
			TS_ASSERT(red == 100 && green == 100 && blue == 100);
		}
	}

	// A picture without hot spots, or one that has none that answers, changes nothing.
	void testEmptyPicturesChangeNothing() {
		using namespace QuickTimeVrOverlayTest;

		for (int i = 0; i < 3; i++) {
			Scene empty(kReleases[i], 20, 20, 100);

			empty.draw();
			TS_ASSERT(empty.at(10, 10) == Rgb(100, 100, 100));
			TS_ASSERT(empty.at(0, 0) == Rgb(100, 100, 100));

			Scene silent(kReleases[i], 20, 20, 100);

			silent.cover(1, Common::Rect(4, 4, 16, 16));
			silent.picture.setAnswering(1, false);
			silent.draw();
			TS_ASSERT(silent.at(10, 10) == Rgb(100, 100, 100));
			TS_ASSERT(silent.at(4, 4) == Rgb(100, 100, 100));
		}
	}
};
