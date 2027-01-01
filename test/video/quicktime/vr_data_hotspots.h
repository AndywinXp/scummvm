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

// The hot spots and the names of a node of the second file format: the atoms of the node info, the
// links and addresses, and the strings with their text encodings.

#include <cxxtest/TestSuite.h>

#include "common/ptr.h"

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataHotSpotsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrDataTest::Atom Atom;
	typedef QuickTimeVrDataTest::Bytes Bytes;
	typedef QuickTimeVrDataTest::Writer Writer;
	typedef QuickTimeVrDataTest::HotSpotSpec HotSpotSpec;
	typedef QuickTimeVrDataTest::PanoramaMovie PanoramaMovie;

	static int32 load(PanoramaMovie &fixture, QuickTime::Version version, QuickTimeVr::NodeData &data) {
		fixture.build();

		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		if (!world)
			return QuickTimeVr::kErrBadNodeData;

		return world->loadNode(7, data);
	}

	static Atom hotSpotList(const Atom &first) {
		Atom list("hspa", 1);
		list.add(first);
		return list;
	}

public:
	void testTheFieldsOfAHotSpot() {
		HotSpotSpec spec(12, "undf");
		spec.cursors[0] = 130;
		spec.cursors[1] = -4;
		spec.cursors[2] = 0;
		spec.bestPan = 90.0f;
		spec.bestTilt = -10.0f;
		spec.bestFov = 30.0f;
		spec.centerX = 5.5f;
		spec.centerY = 6.5f;
		spec.rect[0] = 10;
		spec.rect[1] = 20;
		spec.rect[2] = 110;
		spec.rect[3] = 220;
		spec.flags = 5;

		PanoramaMovie fixture;
		fixture.nodeInfo.add(hotSpotList(spec.atom()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		if (data.hotSpots.size() != 1)
			return;

		const QuickTimeVr::HotSpot &spot = data.hotSpots[0];
		TS_ASSERT_EQUALS(spot.id, 12u);
		TS_ASSERT_EQUALS(spot.type, (uint32)QuickTimeVr::kHotSpotUndefined);
		TS_ASSERT_EQUALS(spot.cursorIds[0], 130);
		TS_ASSERT_EQUALS(spot.cursorIds[1], -4);
		TS_ASSERT_EQUALS(spot.cursorIds[2], 0);
		TS_ASSERT_EQUALS(spot.bestPan, QuickTimeVr::degreesToRadians(90.0f, false));
		TS_ASSERT_EQUALS(spot.bestTilt, QuickTimeVr::degreesToRadians(-10.0f, false));
		TS_ASSERT_EQUALS(spot.bestFieldOfView, QuickTimeVr::degreesToRadians(30.0f, false));
		TS_ASSERT_EQUALS(spot.bestCenterX, 5.5f);
		TS_ASSERT_EQUALS(spot.bestCenterY, 6.5f);
		TS_ASSERT(spot.bounds == Common::Rect(20, 10, 220, 110));
		TS_ASSERT_EQUALS(spot.flags, 5u);
		TS_ASSERT(spot.name.empty());
		TS_ASSERT(spot.url.empty());
		TS_ASSERT_EQUALS(spot.link.nodeId, 0u);
	}

	// A hot spot that crosses the seam of a panorama has its left side past its right side
	void testARectangleThatCrossesTheSeam() {
		HotSpotSpec spec(3);
		spec.rect[0] = 51;
		spec.rect[1] = 2260;
		spec.rect[2] = 460;
		spec.rect[3] = 618;

		PanoramaMovie fixture;
		fixture.nodeInfo.add(hotSpotList(spec.atom()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		if (data.hotSpots.empty())
			return;

		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.left, 2260);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.right, 618);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.top, 51);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.bottom, 460);
	}

	void testTheOrderAndTheIdsAreThoseOfTheFile() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);
		list.add(HotSpotSpec(252).atom()).add(HotSpotSpec(3).atom()).add(HotSpotSpec(3).atom()).add(HotSpotSpec(1).atom());
		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 4u);
		if (data.hotSpots.size() != 4)
			return;

		TS_ASSERT_EQUALS(data.hotSpots[0].id, 252u);
		TS_ASSERT_EQUALS(data.hotSpots[1].id, 3u);
		TS_ASSERT_EQUALS(data.hotSpots[2].id, 3u);
		TS_ASSERT_EQUALS(data.hotSpots[3].id, 1u);
	}

	void testANodeWithoutHotSpots() {
		PanoramaMovie fixture;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.hotSpots.empty());

		PanoramaMovie emptyList;
		emptyList.nodeInfo.add(Atom("hspa", 1));
		TS_ASSERT_EQUALS(load(emptyList, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.hotSpots.empty());
	}

	// A link says where it goes, and which parts of the view it sets
	void testALink() {
		for (uint folded = 0; folded < 2; folded++) {
			PanoramaMovie fixture;
			HotSpotSpec spec(5, "link");
			Atom hotSpot = spec.atom();
			hotSpot.add(QuickTimeVrDataTest::linkAtom(3, 7, 230.5f, -4.0f, 40.0f, 12.0f, 14.0f));
			fixture.nodeInfo.add(hotSpotList(hotSpot));

			QuickTime::Version version = folded ? QuickTime::kVersion5_02 : QuickTime::kVersion3_0;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, version, data), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
			if (data.hotSpots.empty())
				return;

			const QuickTimeVr::HotSpot &spot = data.hotSpots[0];
			TS_ASSERT_EQUALS(spot.type, (uint32)QuickTimeVr::kHotSpotLink);
			TS_ASSERT_EQUALS(spot.link.nodeId, 3u);
			TS_ASSERT_EQUALS(spot.link.validMask, 7u);
			TS_ASSERT_EQUALS(spot.link.pan, QuickTimeVr::linkDegreesToRadians(230.5f, folded != 0));
			TS_ASSERT_EQUALS(spot.link.tilt, QuickTimeVr::linkDegreesToRadians(-4.0f, folded != 0));
			TS_ASSERT_EQUALS(spot.link.fieldOfView, QuickTimeVr::linkDegreesToRadians(40.0f, folded != 0));
			TS_ASSERT_EQUALS(spot.link.centerX, 12.0f);
			TS_ASSERT_EQUALS(spot.link.centerY, 14.0f);
		}
	}

	void testALinkWithoutAFieldOfViewSetsItAnyway() {
		PanoramaMovie fixture;
		Atom hotSpot = HotSpotSpec(5, "link").atom();
		hotSpot.add(QuickTimeVrDataTest::linkAtom(2, 3, 10.0f, 20.0f, 0.0f));
		fixture.nodeInfo.add(hotSpotList(hotSpot));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		if (data.hotSpots.empty())
			return;

		TS_ASSERT_EQUALS(data.hotSpots[0].link.validMask, 7u);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.fieldOfView, 0.0f);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.pan, QuickTimeVr::linkDegreesToRadians(10.0f, false));
	}

	void testTheValidFlagsOfALinkAreOneByte() {
		PanoramaMovie fixture;
		Atom hotSpot = HotSpotSpec(5, "link").atom();
		hotSpot.add(QuickTimeVrDataTest::linkAtom(2, 0x1F9, 10.0f, 20.0f, 30.0f));
		fixture.nodeInfo.add(hotSpotList(hotSpot));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.validMask, 0xF9u);
	}

	// A link hot spot with no link atom goes nowhere; a link atom that is cut short is as good as
	// none
	void testALinkThatIsMissingGoesNowhere() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);
		list.add(HotSpotSpec(5, "link").atom());
		Atom shortLink = HotSpotSpec(6, "link").atom();
		shortLink.add(Atom("link", 1, Writer().u16(2).u16(0).u32(4).data()));
		list.add(shortLink);
		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 2u);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.nodeId, 0u);
		TS_ASSERT_EQUALS(data.hotSpots[1].link.nodeId, 0u);
	}

	void testAnAddress() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);
		Atom hotSpot = HotSpotSpec(8, "url ").atom();
		hotSpot.add(Atom("url ", 1, Writer().text("http://example.com/a").u8(0).text("junk").data()));
		list.add(hotSpot);
		Atom unterminated = HotSpotSpec(9, "url ").atom();
		unterminated.add(Atom("url ", 1, Writer().text("abc").data()));
		list.add(unterminated);
		list.add(HotSpotSpec(10, "url ").atom());
		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 3u);
		TS_ASSERT_EQUALS(data.hotSpots[0].type, (uint32)QuickTimeVr::kHotSpotUrl);
		TS_ASSERT_EQUALS(data.hotSpots[0].url, "http://example.com/a");
		TS_ASSERT_EQUALS(data.hotSpots[1].url, "abc");
		TS_ASSERT(data.hotSpots[2].url.empty());
	}

	// A hot spot of the first version of the format has no type and no cursors
	void testAnOldHotSpotIsUndefined() {
		PanoramaMovie fixture;
		HotSpotSpec spec(4, "link");
		spec.major = 1;
		spec.cursors[0] = 77;
		fixture.nodeInfo.add(hotSpotList(spec.atom()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		TS_ASSERT_EQUALS(data.hotSpots[0].id, 4u);
		TS_ASSERT_EQUALS(data.hotSpots[0].type, (uint32)QuickTimeVr::kHotSpotUndefined);
		TS_ASSERT_EQUALS(data.hotSpots[0].cursorIds[0], 0);
	}

	// A hot spot without an information atom is there, and does nothing; one whose atom is cut
	// short fails the node
	void testHotSpotsWithoutOrWithDamagedInformation() {
		PanoramaMovie withoutInfo;
		Atom list("hspa", 1);
		list.add(Atom("hots", 20));
		withoutInfo.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(withoutInfo, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		TS_ASSERT_EQUALS(data.hotSpots[0].id, 20u);
		TS_ASSERT_EQUALS(data.hotSpots[0].type, (uint32)QuickTimeVr::kHotSpotUndefined);

		PanoramaMovie cutShort;
		Atom shortList("hspa", 1);
		Atom hotSpot("hots", 21);
		hotSpot.add(Atom("hsin", 1, Writer().u16(2).u16(0).tag("link").zeros(20).data()));
		shortList.add(hotSpot);
		cutShort.nodeInfo.add(shortList);
		TS_ASSERT_EQUALS(load(cutShort, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The name of a hot spot is a string of the hot spot, or else of the list, whose id the
	// information atom gives
	void testTheNamesOfHotSpots() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);

		HotSpotSpec own(1);
		own.nameId = 4;
		Atom first = own.atom();
		first.add(QuickTimeVrDataTest::stringAtom(4, "Door"));
		list.add(first);

		HotSpotSpec shared(2);
		shared.nameId = 5;
		list.add(shared.atom());
		list.add(QuickTimeVrDataTest::stringAtom(5, "Shared name"));

		HotSpotSpec missing(3);
		missing.nameId = 6;
		list.add(missing.atom());
		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 3u);
		TS_ASSERT_EQUALS(data.hotSpots[0].name, "Door");
		TS_ASSERT_EQUALS(data.hotSpots[1].name, "Shared name");
		TS_ASSERT(data.hotSpots[2].name.empty());
	}

	// A string is as long as its length says, or as long as the atom is, and ends at a zero
	void testTheLengthOfAString() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);

		HotSpotSpec longer(1);
		longer.nameId = 1;
		Atom first = longer.atom();
		first.add(Atom("vrsg", 1, Writer().u16(1).u16(200).text("short").data()));
		list.add(first);

		HotSpotSpec shorter(2);
		shorter.nameId = 2;
		Atom second = shorter.atom();
		second.add(Atom("vrsg", 2, Writer().u16(1).u16(3).text("abcdef").data()));
		list.add(second);

		HotSpotSpec nulled(3);
		nulled.nameId = 3;
		Atom third = nulled.atom();
		third.add(Atom("vrsg", 3, Writer().u16(1).u16(9).text("ab").u8(0).text("cd").data()));
		list.add(third);

		HotSpotSpec tiny(4);
		tiny.nameId = 4;
		Atom fourth = tiny.atom();
		fourth.add(Atom("vrsg", 4, Writer().u16(1).data()));
		list.add(fourth);

		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 4u);
		TS_ASSERT_EQUALS(data.hotSpots[0].name, "short");
		TS_ASSERT_EQUALS(data.hotSpots[1].name, "abc");
		TS_ASSERT_EQUALS(data.hotSpots[2].name, "ab");
		TS_ASSERT(data.hotSpots[3].name.empty());
	}

	// Text is read as the encoding atom of the string says; a name is UTF-8 afterwards
	void testTheEncodingOfAName() {
		PanoramaMovie fixture;
		Atom list("hspa", 1);

		// e with an acute accent: 0x8E in the Mac OS Roman, 0xE9 in Latin 1, 0xC3 0xA9 in UTF-8
		static const struct {
			bool hasEncoding;
			uint32 encoding;
			byte text[3];
			uint32 length;
		} cases[] = {
			{false, 0, {'C', 0x8E, 0}, 2}, {true, 0, {'C', 0x8E, 0}, 2}, {true, 0x0201, {'C', 0xE9, 0}, 2}, {true, 0x0500, {'C', 0xE9, 0}, 2},
			{true, 0x08000100, {'C', 0xC3, 0xA9}, 3}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			HotSpotSpec spec(i + 1);
			spec.nameId = i + 1;
			Atom hotSpot = spec.atom();
			Bytes text;
			for (uint32 c = 0; c < cases[i].length; c++)
				text.push_back(cases[i].text[c]);

			hotSpot.add(Atom("vrsg", i + 1, Writer().u16(1).u16(cases[i].length).bytes(text).data()));
			if (cases[i].hasEncoding)
				hotSpot.add(QuickTimeVrDataTest::encodingAtom(i + 1, cases[i].encoding));

			list.add(hotSpot);
		}

		fixture.nodeInfo.add(list);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), ARRAYSIZE(cases));
		for (uint i = 0; i < data.hotSpots.size(); i++)
			TS_ASSERT_EQUALS(data.hotSpots[i].name, "C\xC3\xA9");
	}

	void testTheNameOfTheNode() {
		PanoramaMovie fixture;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.name, "Hall");

		// a header that names no string, or one that does not exist
		PanoramaMovie unnamed;
		unnamed.nodeInfo = QuickTimeVrDataTest::root();
		unnamed.nodeInfo.add(QuickTimeVrDataTest::nodeHeaderAtom("pano", 7, 0));
		TS_ASSERT_EQUALS(load(unnamed, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.name.empty());

		PanoramaMovie noHeader;
		noHeader.nodeInfo = QuickTimeVrDataTest::root();
		noHeader.nodeInfo.add(QuickTimeVrDataTest::stringAtom(1, "Lost"));
		TS_ASSERT_EQUALS(load(noHeader, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.name.empty());
	}
};
