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

#ifndef TEST_VIDEO_QUICKTIME_VR_PLAYER_CURSORS_H
#define TEST_VIDEO_QUICKTIME_VR_PLAYER_CURSORS_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_bar_support.h"
#include "test/video/quicktime/vr_player_support.h"

#include "video/quicktime/vr/cursors.h"

// The cursors that the movie stores for its hot spots.

class QuickTimeVrPlayerCursorsTestSuite : public CxxTest::TestSuite {
public:
	// A cursor that a hot spot names is the movie's own when the movie carries it: a colour cursor first, else one of two
	// colours. One that the movie does not carry comes from the pack.
	void testTheMovieCursorsComeFirst() {
		QuickTimeVrBarTest::TestPack pack;
		QuickTimeVrPlayerTest::Rig made(QuickTime::kVersion4_12);

		made.options.resources = pack.pack();
		made.nodes->add(3, QuickTimeVr::kNodeObject);
		made.nodes->setDefault(3);

		// Sixteen rows of which the first has the black pixel on the left, the mask all set, and the hot spot at 2 and 3
		byte two[68];
		memset(two, 0, sizeof(two));
		two[0] = 0x80;
		memset(two + 32, 0xFF, 32);
		two[65] = 2;
		two[67] = 3;
		made.nodes->addCursor(MKTAG('C', 'U', 'R', 'S'), 7, two, sizeof(two));
		made.start();

		const Graphics::Cursor *cursor = made.player->cursorImage(QuickTimeVr::hotSpotCursor(QuickTimeVr::kHotSpotLink, 7, 0));

		TS_ASSERT(cursor != nullptr);

		if (cursor) {
			TS_ASSERT_EQUALS(cursor->getWidth(), 16);
			TS_ASSERT_EQUALS(cursor->getHeight(), 16);
			TS_ASSERT_EQUALS(cursor->getHotspotX(), 3);
			TS_ASSERT_EQUALS(cursor->getHotspotY(), 2);
			TS_ASSERT_EQUALS(cursor->getSurface()[0], 0);
			TS_ASSERT_EQUALS(cursor->getSurface()[1], 1);
		}

		// The same id asked for as a resource of the pack is not the movie's
		QuickTimeVr::CursorRef plain = QuickTimeVr::resourceCursor(7);

		TS_ASSERT(made.player->cursorImage(plain) == nullptr);
	}

	// A colour cursor of the movie: two columns and two rows of 256 colours, of which the mask shows the first row.
	void testAColourCursorOfTheMovie() {
		QuickTimeVrBarTest::TestPack pack;
		QuickTimeVrPlayerTest::Rig made(QuickTime::kVersion3_0);
		const byte colour[] = {
			0x80, 0x01, 0x00, 0x00, 0x00, 0x60, 0x00, 0x00, 0x00, 0x92, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // header
			0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                            // small picture
			0xC0, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,                      // mask
			0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x96, 0x00, 0x00, 0x00, 0x00,                                                    // hot spot, table, id
			0x00, 0x00, 0x00, 0x00, 0x80, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0x00, 0x02,                                        // pixel map: address, row bytes, bounds
			0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x08,    // version .. pixel size
			0x00, 0x01, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,                                // components .. reserved
			0x00, 0x01, 0x00, 0x01,                                                                                                    // pixels
			0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,                                                                            // table: seed, flags, size
			0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0xFF, 0xFF, 0x00, 0x00};

		made.options.resources = pack.pack();
		made.nodes->add(3, QuickTimeVr::kNodeObject);
		made.nodes->setDefault(3);
		made.nodes->addCursor(MKTAG('c', 'r', 's', 'r'), 5, colour, sizeof(colour));
		made.start();

		const Graphics::Cursor *cursor = made.player->cursorImage(QuickTimeVr::hotSpotCursor(QuickTimeVr::kHotSpotUrl, 5, 1));

		TS_ASSERT(cursor != nullptr);

		if (cursor) {
			TS_ASSERT_EQUALS(cursor->getWidth(), 2);
			TS_ASSERT_EQUALS(cursor->getHeight(), 2);
			TS_ASSERT_EQUALS(cursor->getHotspotX(), 1);
			TS_ASSERT_EQUALS(cursor->getHotspotY(), 0);

			const byte *pixels = cursor->getSurface();
			const byte *colors = cursor->getPalette();

			TS_ASSERT_EQUALS(colors[pixels[0] * 3], 255);
			TS_ASSERT_EQUALS(colors[pixels[0] * 3 + 1], 0);
			TS_ASSERT_EQUALS(colors[pixels[1] * 3], 0);
			TS_ASSERT_EQUALS(colors[pixels[1] * 3 + 1], 255);
			TS_ASSERT_EQUALS(pixels[2], cursor->getKeyColor());
			TS_ASSERT_EQUALS(pixels[3], cursor->getKeyColor());
		}
	}
};

#endif
