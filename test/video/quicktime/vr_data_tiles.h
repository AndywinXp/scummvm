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

// The canvases that the tiles of an image make: the numbering of the tiles, the two layouts of the
// releases, the rows and columns that are added, the layouts of the pixels, and what a tile that
// cannot be decoded shows.

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/tiles.h"

class QuickTimeVrDataTilesTestSuite : public CxxTest::TestSuite {
	// The set of tiles of an image of tilesAcross by tilesDown tiles of size 4 by 4, in the first
	// track
	static QuickTimeVr::TileSetInfo makeSet(uint16 across, uint16 down, bool vertical, uint32 first = 10, uint16 width = 4, uint16 height = 4) {
		QuickTimeVr::TileSetInfo set;
		set.trackId = 1;
		set.firstSample = first;
		set.tileWidth = width;
		set.tileHeight = height;
		set.tilesAcross = across;
		set.tilesDown = down;
		set.imageWidth = across * width;
		set.imageHeight = down * height;
		set.verticalLayout = vertical;
		return set;
	}

	static const byte *pixel(const QuickTimeVr::TileCanvas &canvas, int x, int y) {
		return canvas.pixels() + y * canvas.rowBytes() + x * QuickTimeVr::bytesPerPixel(canvas.kind());
	}

public:
	void testTheBytesOfAPixel() {
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelIndexed8), 1);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelRgb555Le), 2);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelBgr24), 3);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelAbgr32), 4);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelNone), 0);
	}

	// The format that describes a layout, and the layout that a format is: they agree for the
	// layouts that the host has words for
	void testTheFormatOfALayout() {
		static const QuickTimeVr::PixelKind kinds[] = {
			QuickTimeVr::kPixelIndexed8, QuickTimeVr::kPixelRgb24, QuickTimeVr::kPixelBgr24, QuickTimeVr::kPixelBgra32, QuickTimeVr::kPixelRgba32
		};

		for (uint i = 0; i < ARRAYSIZE(kinds); i++) {
			Graphics::PixelFormat format = QuickTimeVr::pixelFormatOf(kinds[i]);
			TS_ASSERT_EQUALS(format.bytesPerPixel, QuickTimeVr::bytesPerPixel(kinds[i]));
			TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(format), (int)kinds[i]);
		}

		TS_ASSERT_EQUALS(QuickTimeVr::pixelFormatOf(QuickTimeVr::kPixelRgb565Le).gBits(), 6);
		TS_ASSERT_EQUALS(QuickTimeVr::pixelFormatOf(QuickTimeVr::kPixelRgb555Be).gBits(), 5);
		TS_ASSERT_EQUALS(QuickTimeVr::pixelFormatOf(QuickTimeVr::kPixelArgb32).aBits(), 8);
		TS_ASSERT_EQUALS(QuickTimeVr::pixelFormatOf(QuickTimeVr::kPixelNone).bytesPerPixel, 0);

		Graphics::PixelFormat argb = QuickTimeVr::pixelFormatOf(QuickTimeVr::kPixelArgb32);
		Graphics::PixelFormat expected = Graphics::PixelFormat::createFormatARGB32();
		TS_ASSERT(argb == expected);
	}

	// The first layout: the image as it is stored, a row after its last that repeats the first, and
	// more rows to make as many as the depth asks for
	void testTheFirstLayout() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.isEmpty());
		TS_ASSERT(canvas.load(makeSet(2, 3, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT(!canvas.isEmpty());
		TS_ASSERT_EQUALS(canvas.width(), 8);
		TS_ASSERT_EQUALS(canvas.height(), 12 + 8);
		TS_ASSERT_EQUALS(canvas.rowBytes(), 32);
		TS_ASSERT_EQUALS(canvas.decodedTiles(), 6u);
		TS_ASSERT_EQUALS((int)canvas.kind(), (int)QuickTimeVr::kPixelBgra32);
		TS_ASSERT_EQUALS(decoder.calls(), 6u);

		// every pixel tells the tile and the place in it that it comes from; the tiles of a stored
		// image are numbered along its rows
		for (int y = 0; y < 12; y++) {
			for (int x = 0; x < 8; x++) {
				const byte *at = pixel(canvas, x, y);
				uint32 sample = 10 + x / 4 + 2 * (y / 4);
				TS_ASSERT_EQUALS(at[0], (byte)sample);
				TS_ASSERT_EQUALS(at[1], (byte)(x % 4));
				TS_ASSERT_EQUALS(at[2], (byte)(y % 4));
			}
		}

		// the row after the last is the first again
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(memcmp(pixel(canvas, x, 12), pixel(canvas, x, 0), 4), 0);

		// the rows after that are black, with an alpha that is opaque
		for (int y = 13; y < 20; y++) {
			for (int x = 0; x < 8; x++) {
				const byte *at = pixel(canvas, x, y);
				TS_ASSERT(at[0] == 0 && at[1] == 0 && at[2] == 0 && at[3] == 0xFF);
			}
		}
	}

	// The rows that are added are as many as a quarter of the bits of a pixel
	void testTheRowsThatAreAdded() {
		static const struct {
			QuickTimeVr::PixelKind kind;
			int added;
			int rowBytes;
		} cases[] = {
			{QuickTimeVr::kPixelIndexed8, 2, 8}, {QuickTimeVr::kPixelRgb555Le, 4, 16}, {QuickTimeVr::kPixelRgb565Be, 4, 16}, {QuickTimeVr::kPixelRgb24, 6, 24},
			{QuickTimeVr::kPixelBgr24, 6, 24}, {QuickTimeVr::kPixelRgba32, 8, 32}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			QuickTimeVrDataTest::NumberedDecoder decoder;
			QuickTimeVr::TileCanvas canvas;
			TS_ASSERT(canvas.load(makeSet(2, 2, true), cases[i].kind, QuickTime::kCanvasRotated, decoder));
			TS_ASSERT_EQUALS(canvas.width(), 8);
			TS_ASSERT_EQUALS(canvas.height(), 8 + cases[i].added);
			TS_ASSERT_EQUALS(canvas.rowBytes(), cases[i].rowBytes);
		}
	}

	// The rows of a canvas are a multiple of four bytes long
	void testTheRowsAreAligned() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		decoder.setTileSize(3, 3);
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(1, 1, true, 0, 3, 3), QuickTimeVr::kPixelRgb24, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 3);
		TS_ASSERT_EQUALS(canvas.rowBytes(), 12);
	}

	// The upright layout of a file that stores its image turned: each tile is turned back by a
	// quarter, clockwise, and the first columns follow the last
	void testTheUprightLayoutOfAFileThatIsStoredTurned() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 3, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasUpright, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 12 + 4);
		TS_ASSERT_EQUALS(canvas.height(), 8);
		TS_ASSERT_EQUALS(canvas.decodedTiles(), 6u);

		for (int y = 0; y < 8; y++) {
			for (int x = 0; x < 12; x++) {
				const byte *at = pixel(canvas, x, y);

				// the first row of the stored image is the last column of the canvas
				int across = y / 4;
				int down = 2 - x / 4;
				uint32 sample = 10 + across + 2 * down;
				TS_ASSERT_EQUALS(at[0], (byte)sample);
				TS_ASSERT_EQUALS(at[1], (byte)(y % 4));
				TS_ASSERT_EQUALS(at[2], (byte)(3 - x % 4));
			}

			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(memcmp(pixel(canvas, 12 + x, y), pixel(canvas, x, y), 4), 0);
		}
	}

	// A file that stores its image upright keeps the tiles as they are, numbers them down the
	// columns, and also repeats its first columns
	void testTheUprightLayoutOfAFileThatIsStoredUpright() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 3, false), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasUpright, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 8 + 4);
		TS_ASSERT_EQUALS(canvas.height(), 12);

		for (int y = 0; y < 12; y++) {
			for (int x = 0; x < 8; x++) {
				const byte *at = pixel(canvas, x, y);
				uint32 sample = 10 + y / 4 + 3 * (x / 4);
				TS_ASSERT_EQUALS(at[0], (byte)sample);
				TS_ASSERT_EQUALS(at[1], (byte)(x % 4));
				TS_ASSERT_EQUALS(at[2], (byte)(y % 4));
			}

			for (int x = 0; x < 4; x++)
				TS_ASSERT_EQUALS(memcmp(pixel(canvas, 8 + x, y), pixel(canvas, x, y), 4), 0);
		}
	}

	// The layout that the first generation reads can hold a file that stores its image upright as
	// well: the pictures keep their place
	void testTheFirstLayoutOfAnUprightFile() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 3, false), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 8);
		TS_ASSERT_EQUALS(canvas.height(), 12 + 8);
		TS_ASSERT_EQUALS(pixel(canvas, 5, 9)[0], (byte)(10 + 1 * 3 + 2));
	}

	// The pictures of hot spots are indices that are copied as they are
	void testIndexedPictures() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(1, 2, true), QuickTimeVr::kPixelIndexed8, QuickTime::kCanvasUpright, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 8 + 4);
		TS_ASSERT_EQUALS(canvas.height(), 4);
		for (int x = 0; x < 8; x++)
			TS_ASSERT_EQUALS(pixel(canvas, x, 2)[0], (byte)(10 + 1 - x / 4));

		// the cells that no tile covers stay at 0: no hot spot
		QuickTimeVrDataTest::NumberedDecoder second;
		QuickTimeVr::TileCanvas rotated;
		TS_ASSERT(rotated.load(makeSet(1, 2, true), QuickTimeVr::kPixelIndexed8, QuickTime::kCanvasRotated, second));
		TS_ASSERT_EQUALS(pixel(rotated, 0, 9)[0], 0);
	}

	// A word of 16 bits that is not in the order of the host is stored in the order of its layout
	void testSixteenBitLayoutsOfEitherOrder() {
		QuickTimeVrDataTest::NumberedDecoder little;
		QuickTimeVr::TileCanvas littleCanvas;
		TS_ASSERT(littleCanvas.load(makeSet(1, 1, true), QuickTimeVr::kPixelRgb565Le, QuickTime::kCanvasRotated, little));

		QuickTimeVrDataTest::NumberedDecoder big;
		QuickTimeVr::TileCanvas bigCanvas;
		TS_ASSERT(bigCanvas.load(makeSet(1, 1, true), QuickTimeVr::kPixelRgb565Be, QuickTime::kCanvasRotated, big));

		// the pixel of the tile 10 at column 2 and row 1 is the word 0x0A21: the byte that holds
		// the sample comes first in the big endian layout
		TS_ASSERT_EQUALS(pixel(littleCanvas, 2, 1)[0], 0x21);
		TS_ASSERT_EQUALS(pixel(littleCanvas, 2, 1)[1], 0x0A);
		TS_ASSERT_EQUALS(pixel(bigCanvas, 2, 1)[0], 0x0A);
		TS_ASSERT_EQUALS(pixel(bigCanvas, 2, 1)[1], 0x21);
	}

	// A tile that cannot be decoded is black with grey lines on it; the others are not touched
	void testATileThatCannotBeDecoded() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		decoder.setTileSize(16, 16);
		decoder.fail(10);
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 2, true, 10, 16, 16), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT_EQUALS(canvas.decodedTiles(), 3u);

		// the picture is 32 pixels across, so a vertical line every 4 pixels, one pixel wide, and
		// one at the edge of each tile
		const byte *onTheLine = pixel(canvas, 4, 5);
		TS_ASSERT(onTheLine[0] == 0xA4 && onTheLine[1] == 0xA4 && onTheLine[2] == 0xA4 && onTheLine[3] == 0xFF);
		const byte *between = pixel(canvas, 2, 5);
		TS_ASSERT(between[0] == 0 && between[1] == 0 && between[2] == 0 && between[3] == 0xFF);

		// the line at the top of the tile is drawn on its first row
		const byte *edge = pixel(canvas, 2, 0);
		TS_ASSERT(edge[0] == 0xA4 && edge[1] == 0xA4 && edge[2] == 0xA4);

		// the tiles that were decoded are as they were decoded
		TS_ASSERT_EQUALS(pixel(canvas, 20, 3)[0], (byte)11);
		TS_ASSERT_EQUALS(pixel(canvas, 3, 20)[0], (byte)12);
		TS_ASSERT_EQUALS(pixel(canvas, 20, 20)[0], (byte)13);
	}

	// The pattern of an upright canvas has rows where the other has columns
	void testTheMissingTilePatternOfAnUprightCanvas() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		decoder.setTileSize(16, 16);
		decoder.fail(10);
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 2, true, 10, 16, 16), QuickTimeVr::kPixelRgb565Le, QuickTime::kCanvasUpright, decoder));

		// the failing tile is the one of the first row of the stored image and its first column:
		// the last tile column, first canvas row
		const byte *onTheLine = pixel(canvas, 20, 4);
		TS_ASSERT(onTheLine[0] != 0 || onTheLine[1] != 0);
		const byte *between = pixel(canvas, 20, 2);
		TS_ASSERT(between[0] == 0 && between[1] == 0);
	}

	void testNothingToShowIsNoCanvas() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		for (uint32 sample = 0; sample < 40; sample++)
			decoder.fail(sample);

		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(!canvas.load(makeSet(2, 2, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT(canvas.isEmpty());
		TS_ASSERT(canvas.pixels() == nullptr);
		TS_ASSERT_EQUALS(canvas.decodedTiles(), 0u);
		TS_ASSERT_EQUALS(canvas.width(), 0);
	}

	void testASetThatCannotBeLoaded() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;

		QuickTimeVr::TileSetInfo noTrack = makeSet(2, 2, true);
		noTrack.trackId = 0;
		TS_ASSERT(!canvas.load(noTrack, QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));

		QuickTimeVr::TileSetInfo noTiles = makeSet(0, 2, true);
		TS_ASSERT(!canvas.load(noTiles, QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));

		QuickTimeVr::TileSetInfo flat = makeSet(2, 2, true, 10, 4, 0);
		TS_ASSERT(!canvas.load(flat, QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));

		TS_ASSERT(!canvas.load(makeSet(2, 2, true), QuickTimeVr::kPixelNone, QuickTime::kCanvasRotated, decoder));

		// too big for a canvas
		QuickTimeVr::TileSetInfo huge = makeSet(4000, 10, true, 0, 4000, 4000);
		TS_ASSERT(!canvas.load(huge, QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT_EQUALS(decoder.calls(), 0u);
	}

	// A canvas that is loaded again is a new one, and one that fails leaves nothing of the old
	void testLoadingAgain() {
		QuickTimeVrDataTest::NumberedDecoder decoder;
		QuickTimeVr::TileCanvas canvas;
		TS_ASSERT(canvas.load(makeSet(2, 2, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 8);

		TS_ASSERT(canvas.load(makeSet(1, 1, true, 50), QuickTimeVr::kPixelRgb24, QuickTime::kCanvasUpright, decoder));
		TS_ASSERT_EQUALS(canvas.width(), 4 + 4);
		TS_ASSERT_EQUALS(canvas.height(), 4);
		TS_ASSERT_EQUALS((int)canvas.kind(), (int)QuickTimeVr::kPixelRgb24);
		TS_ASSERT_EQUALS(canvas.decodedTiles(), 1u);

		QuickTimeVr::TileSetInfo noTrack = makeSet(2, 2, true);
		noTrack.trackId = 0;
		TS_ASSERT(!canvas.load(noTrack, QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, decoder));
		TS_ASSERT(canvas.isEmpty());
	}

	// A picture that is smaller or larger than its place is cut to the place; what lies beyond is
	// not drawn on
	void testPicturesThatDoNotFitTheirPlace() {
		QuickTimeVrDataTest::NumberedDecoder small;
		small.setTileSize(2, 2);
		QuickTimeVr::TileCanvas smallCanvas;
		TS_ASSERT(smallCanvas.load(makeSet(1, 1, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, small));
		TS_ASSERT_EQUALS(pixel(smallCanvas, 1, 1)[0], (byte)10);
		const byte *uncovered = pixel(smallCanvas, 3, 3);
		TS_ASSERT(uncovered[0] == 0 && uncovered[3] == 0xFF);

		QuickTimeVrDataTest::NumberedDecoder large;
		large.setTileSize(9, 9);
		QuickTimeVr::TileCanvas largeCanvas;
		TS_ASSERT(largeCanvas.load(makeSet(1, 1, true), QuickTimeVr::kPixelBgra32, QuickTime::kCanvasRotated, large));
		TS_ASSERT_EQUALS(largeCanvas.width(), 4);
		TS_ASSERT_EQUALS(largeCanvas.height(), 4 + 8);

		// the rows that were added hold the first row and black, and nothing of the picture that
		// was too large
		for (int x = 0; x < 4; x++)
			TS_ASSERT_EQUALS(memcmp(pixel(largeCanvas, x, 4), pixel(largeCanvas, x, 0), 4), 0);

		for (int y = 5; y < 12; y++)
			TS_ASSERT_EQUALS(pixel(largeCanvas, 1, y)[0], 0);
	}
};
