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

// The pictures of the cursors of the controller: how a cursor of the resource pack becomes a cursor
// of the system, and the cursors that the player picks from the pack. QUICKTIME_RESOURCE_PACK names
// the real pack for the last test; without it that test passes at once.

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "common/ptr.h"
#include "common/system.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"

#include "video/quicktime/resources.h"
#include "video/quicktime/vr/cursors.h"

namespace QuickTimeVrCursorsTest {

// The four kinds of pixel of a cursor of the pack
enum {
	kBlack = 0,
	kWhite = 1,
	kTransparent = 2,
	kInverts = 3
};

// The pixels of the cursor that the tests make, four wide and three high
const byte kPixels[3][4] = {
	{kBlack, kWhite, kTransparent, kInverts},
	{kInverts, kTransparent, kWhite, kBlack},
	{kTransparent, kTransparent, kBlack, kWhite}
};

const byte kPalette[4 * 3] = {0, 0, 0, 255, 255, 255, 255, 0, 255, 128, 128, 128};

// The palette of a picture that the pack gives has 256 entries, whatever the picture uses
struct FullPalette {
	byte colors[256 * 3];

	FullPalette() {
		memset(colors, 0, sizeof(colors));
		memcpy(colors, kPalette, sizeof(kPalette));
	}
};

// A resource pack with the cursor of the tests under three names: the Macintosh cursor of two
// releases and a cursor of a Windows module
class CursorPack {
public:
	CursorPack() {
		QuickTime::ResourcePackWriter writer;
		Graphics::Surface surface;

		surface.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());

		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 4; x++)
				*((byte *)surface.getBasePtr(x, y)) = kPixels[y][x];
		}

		QuickTime::ResourcePackImage image;

		image.surface = &surface;
		image.storedDepth = 8;
		image.palette = kPalette;
		image.paletteCount = 4;
		image.hotX = 2;
		image.hotY = 1;
		TS_ASSERT(writer.addImage(QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-32000, image));
		TS_ASSERT(writer.addImage(QuickTime::kVersion2_12, "QTVRW32.QTC", QuickTime::ResourcePack::kCursor, 128, image));

		image.hotX = 3;
		image.hotY = 2;
		TS_ASSERT(writer.addImage(QuickTime::kVersion4_12, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-32000, image));
		surface.free();

		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);

		writer.write(out);
		_bytes.resize(out.size());
		memcpy(_bytes.data(), out.getData(), out.size());

		Common::MemoryReadStream stream(_bytes.data(), _bytes.size());

		_pack.reset(QuickTime::ResourcePack::open(stream));
		TS_ASSERT(_pack.get() != nullptr);
	}

	const QuickTime::ResourcePack *pack() const { return _pack.get(); }

private:
	Common::Array<byte> _bytes;
	Common::ScopedPtr<QuickTime::ResourcePack> _pack;
};

void makeColorSurface(Graphics::Surface &surface, int width, int height) {
	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();

	surface.create(width, height, format);
	memset(surface.getPixels(), 0, width * height * 4);
}

} // End of namespace QuickTimeVrCursorsTest

class QuickTimeVrCursorsTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeVrCursorsTestSuite() : _systemInstalled(false) {}

	void setUp() {
		_systemInstalled = false;
#if NULL_OSYSTEM_IS_AVAILABLE
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK").empty())
			return;

		Common::install_null_g_system();
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	// A cursor of the pack with four colours keeps its pixels and its palette, and says which of
	// them show, which are not there and which turn what is under them over.
	void testIndexedCursorKeepsItsPixelsAndMask() {
		using namespace QuickTimeVrCursorsTest;

		Graphics::Surface surface;

		surface.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());

		for (int y = 0; y < 3; y++) {
			for (int x = 0; x < 4; x++)
				*((byte *)surface.getBasePtr(x, y)) = kPixels[y][x];
		}

		const FullPalette palette;
		Common::ScopedPtr<QuickTimeVr::CursorImage> cursor(QuickTimeVr::CursorImage::create(surface, palette.colors, 2, 1));

		TS_ASSERT(cursor.get() != nullptr);

		if (cursor) {
			TS_ASSERT_EQUALS(cursor->getWidth(), 4);
			TS_ASSERT_EQUALS(cursor->getHeight(), 3);
			TS_ASSERT_EQUALS(cursor->getHotspotX(), 2);
			TS_ASSERT_EQUALS(cursor->getHotspotY(), 1);
			TS_ASSERT_EQUALS(cursor->getKeyColor(), (byte)kTransparent);
			TS_ASSERT_EQUALS(cursor->getPaletteStartIndex(), 0);
			TS_ASSERT_EQUALS(cursor->getPaletteCount(), 256);
			TS_ASSERT(memcmp(cursor->getPalette(), kPalette, sizeof(kPalette)) == 0);

			for (int y = 0; y < 3; y++) {
				for (int x = 0; x < 4; x++) {
					const byte pixel = kPixels[y][x];
					byte mask = kCursorMaskOpaque;

					if (pixel == kTransparent)
						mask = kCursorMaskTransparent;
					else if (pixel == kInverts)
						mask = kCursorMaskInvert;

					TS_ASSERT_EQUALS(cursor->getSurface()[y * 4 + x], pixel);
					TS_ASSERT_EQUALS(cursor->getMask()[y * 4 + x], mask);
				}
			}
		}

		surface.free();
	}

	void testHotSpotStaysInsideTheCursor() {
		using namespace QuickTimeVrCursorsTest;

		Graphics::Surface surface;

		surface.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());
		memset(surface.getPixels(), kBlack, 12);

		const FullPalette palette;
		Common::ScopedPtr<QuickTimeVr::CursorImage> far(QuickTimeVr::CursorImage::create(surface, palette.colors, 40, 30));
		Common::ScopedPtr<QuickTimeVr::CursorImage> behind(QuickTimeVr::CursorImage::create(surface, palette.colors, -5, -1));

		TS_ASSERT(far.get() != nullptr && behind.get() != nullptr);

		if (far && behind) {
			TS_ASSERT_EQUALS(far->getHotspotX(), 3);
			TS_ASSERT_EQUALS(far->getHotspotY(), 2);
			TS_ASSERT_EQUALS(behind->getHotspotX(), 0);
			TS_ASSERT_EQUALS(behind->getHotspotY(), 0);
		}

		surface.free();
	}

	// A cursor in true colours is turned into one with a palette: its colours in the order that
	// they appear, one entry for a colour that comes again, and the last entry for the pixels that
	// are more than half transparent.
	void testColorCursorBecomesAPaletteCursor() {
		using namespace QuickTimeVrCursorsTest;

		Graphics::Surface surface;

		makeColorSurface(surface, 3, 2);

		const Graphics::PixelFormat format = surface.format;

		*((uint32 *)surface.getBasePtr(0, 0)) = format.ARGBToColor(255, 200, 0, 0);
		*((uint32 *)surface.getBasePtr(1, 0)) = format.ARGBToColor(255, 0, 200, 0);
		*((uint32 *)surface.getBasePtr(2, 0)) = format.ARGBToColor(0, 9, 9, 9);
		*((uint32 *)surface.getBasePtr(0, 1)) = format.ARGBToColor(255, 200, 0, 0);
		*((uint32 *)surface.getBasePtr(1, 1)) = format.ARGBToColor(100, 1, 2, 3);
		*((uint32 *)surface.getBasePtr(2, 1)) = format.ARGBToColor(200, 0, 0, 200);

		Common::ScopedPtr<QuickTimeVr::CursorImage> cursor(QuickTimeVr::CursorImage::create(surface, nullptr, 1, 1));

		TS_ASSERT(cursor.get() != nullptr);

		if (cursor) {
			TS_ASSERT_EQUALS(cursor->getKeyColor(), (byte)255);

			const byte *pixels = cursor->getSurface();
			const byte *mask = cursor->getMask();
			const byte *palette = cursor->getPalette();

			TS_ASSERT_EQUALS(pixels[0], 0);
			TS_ASSERT_EQUALS(pixels[1], 1);
			TS_ASSERT_EQUALS(pixels[2], 255);
			TS_ASSERT_EQUALS(pixels[3], 0);
			TS_ASSERT_EQUALS(pixels[4], 255);
			TS_ASSERT_EQUALS(pixels[5], 2);
			TS_ASSERT_EQUALS(mask[0], kCursorMaskOpaque);
			TS_ASSERT_EQUALS(mask[2], kCursorMaskTransparent);
			TS_ASSERT_EQUALS(mask[4], kCursorMaskTransparent);
			TS_ASSERT_EQUALS(mask[5], kCursorMaskOpaque);
			TS_ASSERT(palette[0] == 200 && palette[1] == 0 && palette[2] == 0);
			TS_ASSERT(palette[3] == 0 && palette[4] == 200 && palette[5] == 0);
			TS_ASSERT(palette[6] == 0 && palette[7] == 0 && palette[8] == 200);
		}

		surface.free();

		// A cursor of 255 colours fits and one of 256 does not: the last entry is for what is not
		// there
		Graphics::Surface many;

		makeColorSurface(many, 16, 16);

		for (int i = 0; i < 255; i++)
			*((uint32 *)many.getBasePtr(i % 16, i / 16)) = format.ARGBToColor(255, (uint8)i, 7, 7);

		Common::ScopedPtr<QuickTimeVr::CursorImage> full(QuickTimeVr::CursorImage::create(many, nullptr, 0, 0));

		TS_ASSERT(full.get() != nullptr);

		*((uint32 *)many.getBasePtr(15, 15)) = format.ARGBToColor(255, 0, 0, 1);

		Common::ScopedPtr<QuickTimeVr::CursorImage> over(QuickTimeVr::CursorImage::create(many, nullptr, 0, 0));

		TS_ASSERT(over.get() == nullptr);
		many.free();
	}

	// A picture that cannot be a cursor is refused: it has no pixels, it is too large for a cursor,
	// it has no palette to go with its indexes, or its pixels have a size that the cursors do not
	// use.
	void testPicturesThatAreNotCursorsAreRefused() {
		using namespace QuickTimeVrCursorsTest;

		const FullPalette palette;
		Graphics::Surface empty;

		TS_ASSERT(QuickTimeVr::CursorImage::create(empty, palette.colors, 0, 0) == nullptr);

		Graphics::Surface wide;

		wide.create(256, 1, Graphics::PixelFormat::createFormatCLUT8());
		memset(wide.getPixels(), 0, 256);
		TS_ASSERT(QuickTimeVr::CursorImage::create(wide, palette.colors, 0, 0) == nullptr);
		wide.free();

		Graphics::Surface indexed;

		indexed.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());
		memset(indexed.getPixels(), 0, 12);
		TS_ASSERT(QuickTimeVr::CursorImage::create(indexed, nullptr, 0, 0) == nullptr);
		indexed.free();

		Graphics::Surface small;

		small.create(4, 3, Graphics::PixelFormat(2, 5, 5, 5, 0, 10, 5, 0, 0));
		memset(small.getPixels(), 0, 24);
		TS_ASSERT(QuickTimeVr::CursorImage::create(small, palette.colors, 0, 0) == nullptr);
		small.free();
	}

	// The ordinary arrow, no cursor and a cursor that the pack does not have are all answered with
	// no picture, and the set does not ask the pack again for the one that it did not have.
	void testSetAnswersNoPictureForWhatItDoesNotHave() {
		using namespace QuickTimeVrCursorsTest;

		CursorPack made;
		QuickTimeVr::CursorSet set(made.pack(), QuickTime::kVersion3_0, nullptr);

		TS_ASSERT(set.find(QuickTimeVr::arrowCursor()) == nullptr);
		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(0)) == nullptr);

		QuickTimeVr::CursorRef arrow = QuickTimeVr::resourceCursor(-32000);

		arrow.arrow = true;
		TS_ASSERT(set.find(arrow) == nullptr);

		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(-31999)) == nullptr);
		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(-31999)) == nullptr);

		// A cursor of a Windows module is out of reach when the set was not told the module
		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(128)) == nullptr);

		QuickTimeVr::CursorSet none(nullptr, QuickTime::kVersion3_0, nullptr);

		TS_ASSERT(none.find(QuickTimeVr::resourceCursor(-32000)) == nullptr);
	}

	// A cursor is read from the pack the first time it is asked for, with the hot spot that the
	// pack has, and the same one is given afterwards.
	void testSetReadsACursorOnceFromThePack() {
		using namespace QuickTimeVrCursorsTest;

		CursorPack made;
		QuickTimeVr::CursorSet set(made.pack(), QuickTime::kVersion3_0, nullptr);
		const Graphics::Cursor *first = set.find(QuickTimeVr::resourceCursor(-32000));

		TS_ASSERT(first != nullptr);

		if (first) {
			TS_ASSERT_EQUALS(first->getWidth(), 4);
			TS_ASSERT_EQUALS(first->getHeight(), 3);
			TS_ASSERT_EQUALS(first->getHotspotX(), 2);
			TS_ASSERT_EQUALS(first->getHotspotY(), 1);
			TS_ASSERT_EQUALS(first->getKeyColor(), (byte)kTransparent);
			TS_ASSERT_EQUALS(first->getMask()[1], kCursorMaskOpaque);
			TS_ASSERT_EQUALS(first->getMask()[2], kCursorMaskTransparent);
			TS_ASSERT_EQUALS(first->getMask()[3], kCursorMaskInvert);
		}

		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(-32000)) == first);
	}

	// The release of the set picks the resources: the same id has another hot spot in another
	// release, and a release that does not have it has no cursor.
	void testReleasesHaveTheirOwnCursors() {
		using namespace QuickTimeVrCursorsTest;

		CursorPack made;
		QuickTimeVr::CursorSet oldest(made.pack(), QuickTime::kVersion3_0, nullptr);
		QuickTimeVr::CursorSet middle(made.pack(), QuickTime::kVersion4_12, nullptr);
		QuickTimeVr::CursorSet newest(made.pack(), QuickTime::kVersion5_02, nullptr);
		const Graphics::Cursor *a = oldest.find(QuickTimeVr::resourceCursor(-32000));
		const Graphics::Cursor *b = middle.find(QuickTimeVr::resourceCursor(-32000));

		TS_ASSERT(a != nullptr && b != nullptr);
		TS_ASSERT(newest.find(QuickTimeVr::resourceCursor(-32000)) == nullptr);

		if (a && b) {
			TS_ASSERT_EQUALS(a->getHotspotX(), 2);
			TS_ASSERT_EQUALS(b->getHotspotX(), 3);
			TS_ASSERT_EQUALS(b->getHotspotY(), 2);
		}
	}

	// The cursors of the Windows releases are asked for by a positive number and found in the
	// module that the set was given.
	void testWindowsCursorsAreFoundInTheirModule() {
		using namespace QuickTimeVrCursorsTest;

		CursorPack made;
		QuickTimeVr::CursorSet set(made.pack(), QuickTime::kVersion2_12, "QTVRW32.QTC");
		const Graphics::Cursor *windows = set.find(QuickTimeVr::resourceCursor(128));

		TS_ASSERT(windows != nullptr);

		if (windows) {
			TS_ASSERT_EQUALS(windows->getWidth(), 4);
			TS_ASSERT_EQUALS(windows->getHotspotY(), 1);
		}

		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(129)) == nullptr);

		// A negative number is a cursor of the Macintosh resources, which this release does not
		// have
		TS_ASSERT(set.find(QuickTimeVr::resourceCursor(-32000)) == nullptr);
	}

	// Every cursor that the rules of the controller can pick is in the pack for the three releases
	// of the controller, with the same size, hot spot and kinds of pixel as the pack says.
	void testEveryCursorTheRulesPickIsInTheRealPack() {
		using namespace QuickTimeVrCursorsTest;

		const Common::String path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");

		if (path.empty() || !_systemInstalled)
			return;

		Common::Array<byte> bytes;

		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return;

		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		Common::ScopedPtr<QuickTime::ResourcePack> pack(QuickTime::ResourcePack::open(stream));

		TS_ASSERT(pack.get() != nullptr);

		if (!pack)
			return;

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int r = 0; r < 3; r++) {
			QuickTimeVr::CursorSet set(pack.get(), kReleases[r], nullptr);
			int found = 0;

			for (int phase = 0; phase < 3; phase++) {
				found += checkCursor(set, *pack, kReleases[r], QuickTimeVr::hotSpotCursor(QuickTimeVr::kHotSpotLink, 0, phase));
				found += checkCursor(set, *pack, kReleases[r], QuickTimeVr::hotSpotCursor(QuickTimeVr::kHotSpotUndefined, 0, phase));
				found += checkCursor(set, *pack, kReleases[r], QuickTimeVr::hotSpotCursor(QuickTimeVr::kHotSpotUrl, 0, phase));
			}

			for (int i = 0; i < 7; i++)
				found += checkCursor(set, *pack, kReleases[r], QuickTimeVr::zoomCursor(i));

			for (int i = 0; i < 26; i++)
				found += checkCursor(set, *pack, kReleases[r], QuickTimeVr::panoramaCursor(i));

			QuickTimeVr::CursorRef cursor;

			for (int kind = QuickTimeVr::kObjectCursorGrabber; kind <= QuickTimeVr::kObjectCursorAbsolute; kind++) {
				for (int i = 0; QuickTimeVr::objectCursor(kind, i, cursor); i++)
					found += checkCursor(set, *pack, kReleases[r], cursor);
			}

			// The cursors of the three kinds of hot spot are 9, the zoom family 7, the panorama 26,
			// and the families of an object 2, 40, 18 and 1
			TS_ASSERT_EQUALS(found, 9 + 7 + 26 + 2 + 40 + 18 + 1);
		}
	}

private:
	// A cursor of the real pack: it is there, 16 by 16, with the hot spot of the pack and only the
	// four kinds of pixel. Returns 1 for a cursor that was checked.
	int checkCursor(QuickTimeVr::CursorSet &set, const QuickTime::ResourcePack &pack, QuickTime::Version release, const QuickTimeVr::CursorRef &ref) {
		const Graphics::Cursor *cursor = set.find(ref);

		TSM_ASSERT("a cursor of the pack is missing", cursor != nullptr);

		if (!cursor)
			return 0;

		int16 hotX = -1;
		int16 hotY = -1;

		TS_ASSERT(pack.loadHotSpot(release, "CURS", (uint16)ref.resourceId, hotX, hotY));
		TS_ASSERT_EQUALS(cursor->getWidth(), 16);
		TS_ASSERT_EQUALS(cursor->getHeight(), 16);
		TS_ASSERT_EQUALS((int)cursor->getHotspotX(), (int)hotX);
		TS_ASSERT_EQUALS((int)cursor->getHotspotY(), (int)hotY);

		bool shows = false;

		for (int i = 0; i < 16 * 16; i++) {
			const byte pixel = cursor->getSurface()[i];
			const byte mask = cursor->getMask()[i];

			TS_ASSERT(pixel < 4);
			TS_ASSERT_EQUALS(mask == kCursorMaskTransparent, pixel == QuickTimeVrCursorsTest::kTransparent);
			shows = shows || mask != kCursorMaskTransparent;
		}

		TSM_ASSERT("a cursor shows something", shows);
		return 1;
	}

	bool _systemInstalled;
};
