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

#ifndef TEST_VIDEO_QUICKTIME_VR_OBJECT_HOTSPOTS_H
#define TEST_VIDEO_QUICKTIME_VR_OBJECT_HOTSPOTS_H

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/modern/movie.h"

// The hot spots of an object of the second file format: the pictures of a track of 8 bits that hold the id of the
// hot spot in every pixel, the pointer over them, and what a click does. The movie that the tests make has two
// objects: the first has a hot spot in the middle of its picture that links to the second, and the second has one in
// its corner that links back.

namespace QuickTimeVrObjectHotSpotsTest {

namespace Data = QuickTimeVrDataTest;

const int kWidth = 32;
const int kHeight = 24;
const uint32 kNodeDuration = 600;

const uint32 kLinkToSecond = 5;
const uint32 kLinkBack = 9;

// The pixels of the hot spot pictures that carry an id
inline Common::Rect firstHotSpot() { return Common::Rect(8, 6, 24, 18); }
inline Common::Rect secondHotSpot() { return Common::Rect(0, 0, 8, 8); }

inline Data::Atom objectSampleAtom() {
	Data::Writer w;
	w.u16(2).u16(0).u16(1).u16(1).u16(1).u16(1).u32(kNodeDuration).u32(1).u32(1);

	// the scale of the mouse, the pan, the tilt of the first row and of the last, the smallest, the largest and the
	// default field of view, the centre, the rates, then the animation and the controls: the view can zoom
	w.f32(180.0f).f32(0.0f).f32(360.0f).f32(0.0f).f32(0.0f).f32(0.0f).f32(0.0f);
	w.f32(20.0f).f32(90.0f).f32(90.0f).f32(kWidth / 2).f32(kHeight / 2).f32(0.0f).f32(0.0f);
	w.u32(0).u32(1 << 2);
	return Data::Atom("obji", 1, w.data());
}

inline Data::Atom linkTo(uint32 node) {
	return Data::linkAtom(node, 0, 0.0f, 0.0f, 0.0f);
}

inline Data::Atom hotSpotAtom(uint32 id, uint32 toNode, const Common::Rect &rect) {
	Data::HotSpotSpec spec(id, "link");
	spec.rect[0] = (int16)rect.top;
	spec.rect[1] = (int16)rect.left;
	spec.rect[2] = (int16)rect.bottom;
	spec.rect[3] = (int16)rect.right;

	Data::Atom hotSpot = spec.atom();
	hotSpot.add(linkTo(toNode));
	return hotSpot;
}

inline QuickTimeTestAtoms::Bytes withReferences(const QuickTimeTestAtoms::Bytes &track, const QuickTimeTestAtoms::Bytes &references) {
	using namespace QuickTimeTestAtoms;

	const uint32 headerSize = READ_BE_UINT32(&track[8]);
	Writer rebuilt;
	rebuilt.bytes(Bytes(&track[8], headerSize)).bytes(atom("tref", references)).bytes(Bytes(&track[8 + headerSize], track.size() - 8 - headerSize));
	return atom("trak", rebuilt.data());
}

/**
 * A movie with two nodes of objects, each a frame of one colour (red, then blue) with a track of hot spot pictures that
 * is not enabled. The first node has the hot spot 5 over firstHotSpot(), which links to the second node; the second has
 * the hot spot 9 over secondHotSpot(), which links to the first. The tracks of the nodes and of the object have the height
 * that is asked for, which may be more than the one of the pictures.
 */
inline Common::Array<byte> syntheticLinkedObjects(int nodesHeight = kHeight) {
	using namespace QuickTimeTestAtoms;

	Data::Atom nodes("vrnp", 1);
	nodes.add(Data::nodeAtom(1, "obje")).add(Data::nodeAtom(2, "obje"));
	Data::Atom world = Data::root();
	world.add(Data::worldHeaderAtom(1)).add(nodes);

	Data::Atom first = Data::root();
	Data::Atom firstList("hspa", 1);
	firstList.add(hotSpotAtom(kLinkToSecond, 2, firstHotSpot()));
	first.add(Data::stringAtom(1, "First")).add(Data::nodeHeaderAtom("obje", 1, 1)).add(firstList);

	Data::Atom second = Data::root();
	Data::Atom secondList("hspa", 1);
	secondList.add(hotSpotAtom(kLinkBack, 1, secondHotSpot()));
	second.add(Data::stringAtom(1, "Second")).add(Data::nodeHeaderAtom("obje", 2, 1)).add(secondList);

	Data::Atom object = Data::root();
	object.add(objectSampleAtom());

	const Bytes worldImage = Data::containerImage(world);
	const Bytes nodeImages[2] = {Data::containerImage(first), Data::containerImage(second)};
	const Bytes objectImage = Data::containerImage(object);

	Writer data;
	uint32 nodeOffsets[2];
	uint32 objectOffsets[2];
	for (int i = 0; i < 2; i++) {
		nodeOffsets[i] = 8 + data.size();
		data.bytes(nodeImages[i]);
	}

	for (int i = 0; i < 2; i++) {
		objectOffsets[i] = 8 + data.size();
		data.bytes(objectImage);
	}

	const uint32 duration = 2 * kNodeDuration;
	const uint32 pixels = kWidth * kHeight;

	TrackSpec image;
	image.id = 3;
	image.flags = 15;
	image.duration = duration;
	image.width = kWidth;
	image.height = kHeight;
	image.mediaDuration = duration;
	image.descriptions.push_back(videoDescription("raw ", kWidth, kHeight, 24));
	image.times.push_back(RunSpec(2, kNodeDuration));
	image.chunks.push_back(ChunkSpec(1, 1, 1));

	for (int node = 0; node < 2; node++) {
		image.sizes.push_back(pixels * 3);
		image.offsets.push_back(8 + data.size());

		for (uint32 i = 0; i < pixels; i++) {
			if (node == 0)
				data.u8(200).u8(40).u8(40);
			else
				data.u8(40).u8(40).u8(200);
		}
	}

	TrackSpec hotSpots = image;
	hotSpots.id = 4;
	hotSpots.flags = 14;
	hotSpots.descriptions.clear();
	hotSpots.descriptions.push_back(videoDescription("raw ", kWidth, kHeight, 8));
	hotSpots.sizes.clear();
	hotSpots.offsets.clear();

	for (int node = 0; node < 2; node++) {
		const Common::Rect area = node == 0 ? firstHotSpot() : secondHotSpot();
		const byte id = node == 0 ? kLinkToSecond : kLinkBack;

		hotSpots.sizes.push_back(pixels);
		hotSpots.offsets.push_back(8 + data.size());

		for (int y = 0; y < kHeight; y++) {
			for (int x = 0; x < kWidth; x++)
				data.u8(area.contains(x, y) ? id : 0);
		}
	}

	Writer worldDescription;
	worldDescription.u32(16 + worldImage.size()).tag("qtvr").zeros(6).u16(1).bytes(worldImage);

	TrackSpec nodesTrack;
	nodesTrack.id = 1;
	nodesTrack.flags = 15;
	nodesTrack.duration = duration;
	nodesTrack.width = kWidth;
	nodesTrack.height = nodesHeight;
	nodesTrack.mediaType = "qtvr";
	nodesTrack.mediaDuration = duration;
	nodesTrack.descriptions.push_back(worldDescription.data());
	nodesTrack.times.push_back(RunSpec(2, kNodeDuration));
	nodesTrack.chunks.push_back(ChunkSpec(1, 1, 1));

	for (int i = 0; i < 2; i++) {
		nodesTrack.sizes.push_back(nodeImages[i].size());
		nodesTrack.offsets.push_back(nodeOffsets[i]);
	}

	TrackSpec objectTrack = nodesTrack;
	objectTrack.id = 2;
	objectTrack.mediaType = "obje";
	objectTrack.descriptions.clear();
	objectTrack.descriptions.push_back(Writer().u32(16).u32(0).zeros(6).u16(1).data());
	objectTrack.sizes.clear();
	objectTrack.offsets.clear();

	for (int i = 0; i < 2; i++) {
		objectTrack.sizes.push_back(objectImage.size());
		objectTrack.offsets.push_back(objectOffsets[i]);
	}

	const Bytes tracks = join(withReferences(trak(nodesTrack), atom("obje", Writer().u32(2).data())),
		withReferences(trak(objectTrack), join(atom("imgt", Writer().u32(3).data()), atom("hott", Writer().u32(4).data()))),
		trak(image), trak(hotSpots));
	const Bytes body = join(mvhd(600, duration), tracks, atom("udta", atom("ctyp", Writer().tag("qtvr").data())));
	return join(atom("mdat", data.data()), atom("moov", body));
}

} // End of namespace QuickTimeVrObjectHotSpotsTest

class QuickTimeVrObjectHotSpotsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	static QuickTime::Movie *open(Rig &rig, int nodesHeight = QuickTimeVrObjectHotSpotsTest::kHeight) {
		QuickTime::Movie *movie = rig.open(QuickTimeVrObjectHotSpotsTest::syntheticLinkedObjects(nodesHeight));

		if (movie && movie->vr()) {
			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);
		}

		return movie;
	}

	// The pointer is looked at when the controller has its idle, as the movie runs its task
	static void moveTo(Rig &rig, QuickTime::Movie *movie, int x, int y) {
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
		QuickTimeVrGlueTest::show(rig, movie);
	}

	static bool click(Rig &rig, QuickTime::Movie *movie, int x, int y) {
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));
		QuickTimeVrGlueTest::show(rig, movie);
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, x, y));
		QuickTimeVrGlueTest::show(rig, movie);
		return true;
	}

	// How many points of the view a hot spot covers
	static uint covered(QuickTimeVr::Player &player, uint32 id) {
		uint count = 0;

		for (int y = 0; y < QuickTimeVrObjectHotSpotsTest::kHeight; y++) {
			for (int x = 0; x < QuickTimeVrObjectHotSpotsTest::kWidth; x++) {
				if (player.hotSpotAt(Common::Point(x, y)) == id)
					count++;
			}
		}

		return count;
	}

public:
	// The hot spot under a point is the id that the hot spot picture of the frame has there, whatever the depth of the display
	void testTheHotSpotUnderAPointIsTheOneOfThePicture() {
		static const uint kDepths[] = {32, 16, 8};

		for (uint i = 0; i < 9; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i % 3], kDepths[i / 3]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT_EQUALS(player->nodeId(), 1u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 12)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(8, 6)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(23, 17)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(7, 6)), 0u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(24, 17)), 0u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(2, 2)), 0u);

			// a point outside the picture is not over anything
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(-1, 12)), 0u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(QuickTimeVrObjectHotSpotsTest::kWidth, 12)), 0u);
			TS_ASSERT_EQUALS(covered(*player, QuickTimeVrObjectHotSpotsTest::kLinkToSecond), 16u * 12u);
		}
	}

	void testThePointerOverAHotSpotShowsTheCursorOfTheHotSpot() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			moveTo(rig, movie, 2, 2);
			const QuickTimeVr::CursorRef outside = player->cursor();

			moveTo(rig, movie, 16, 12);
			const QuickTimeVr::CursorRef over = player->cursor();
			TS_ASSERT(over.resourceId != outside.resourceId || over.arrow != outside.arrow);
			TS_ASSERT(!over.arrow);

			moveTo(rig, movie, 2, 2);
			TS_ASSERT_EQUALS(player->cursor().resourceId, outside.resourceId);
			TS_ASSERT_EQUALS(player->cursor().arrow, outside.arrow);
		}
	}

	void testAClickOnAHotSpotGoesToTheNodeItLinksTo() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			click(rig, movie, 16, 12);
			TS_ASSERT_EQUALS(player->nodeId(), 2u);

			// the movie shows the second node now, with the hot spot of its picture
			TS_ASSERT_EQUALS(movie->getCurrentTime(), (QuickTime::TimeValue)QuickTimeVrObjectHotSpotsTest::kNodeDuration);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 12)), 0u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(2, 2)), QuickTimeVrObjectHotSpotsTest::kLinkBack);

			click(rig, movie, 2, 2);
			TS_ASSERT_EQUALS(player->nodeId(), 1u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 12)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
		}
	}

	void testAClickOutsideTheHotSpotsStaysInTheNode() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			click(rig, movie, 2, 2);
			TS_ASSERT_EQUALS(movie->vr()->nodeId(), 1u);
			click(rig, movie, 28, 20);
			TS_ASSERT_EQUALS(movie->vr()->nodeId(), 1u);
		}
	}

	// The hot spots that the picture shows now are listed, and a hot spot has the region of its pixels
	void testTheHotSpotsOfTheViewAreListedWithTheirRegions() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			Common::Array<uint32> ids;
			TS_ASSERT_EQUALS(player->visibleHotSpots(ids), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(ids.size(), 1u);
			if (ids.size() == 1)
				TS_ASSERT_EQUALS(ids[0], QuickTimeVrObjectHotSpotsTest::kLinkToSecond);

			QuickTime::Region region;
			TS_ASSERT_EQUALS(player->hotSpotRegion(QuickTimeVrObjectHotSpotsTest::kLinkToSecond, region), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT(region == QuickTime::Region(QuickTimeVrObjectHotSpotsTest::firstHotSpot()));

			// a hot spot that the picture does not show has no region
			QuickTime::Region none;
			TS_ASSERT_EQUALS(player->hotSpotRegion(QuickTimeVrObjectHotSpotsTest::kLinkBack, none), (int32)QuickTimeVr::kErrBadHotSpot);

			click(rig, movie, 16, 12);
			ids.clear();
			TS_ASSERT_EQUALS(player->visibleHotSpots(ids), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(ids.size(), 1u);
			if (ids.size() == 1)
				TS_ASSERT_EQUALS(ids[0], QuickTimeVrObjectHotSpotsTest::kLinkBack);

			TS_ASSERT_EQUALS(player->hotSpotRegion(QuickTimeVrObjectHotSpotsTest::kLinkBack, region), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT(region == QuickTime::Region(QuickTimeVrObjectHotSpotsTest::secondHotSpot()));
		}
	}

	// A hot spot that is switched off does not answer the pointer
	void testAHotSpotThatIsSwitchedOffDoesNotLink() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT_EQUALS(player->enableHotSpot(0, QuickTimeVrObjectHotSpotsTest::kLinkToSecond, false), (int32)QuickTimeVr::kErrNone);
			click(rig, movie, 16, 12);
			TS_ASSERT_EQUALS(player->nodeId(), 1u);

			TS_ASSERT_EQUALS(player->enableHotSpot(0, QuickTimeVrObjectHotSpotsTest::kLinkToSecond, true), (int32)QuickTimeVr::kErrNone);
			click(rig, movie, 16, 12);
			TS_ASSERT_EQUALS(player->nodeId(), 2u);
		}
	}

	// An image that is smaller than the track of the nodes is in the middle of it, and so are the hot spots
	void testAnImageSmallerThanTheTrackOfTheNodesIsInTheMiddle() {
		using namespace QuickTimeVrObjectHotSpotsTest;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig, kHeight + 6);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(kWidth, kHeight + 6));

			// three rows above the image and three below
			QuickTimeVr::ObjectFrame frame;
			TS_ASSERT(player->objectFrame(frame));
			TS_ASSERT_EQUALS(frame.matrix.m[2][1], (QuickTime::Fixed)(3 << 16));
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 8)), 0u);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 9)), kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 20)), kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 21)), 0u);

			click(rig, movie, 16, 15);
			TS_ASSERT_EQUALS(player->nodeId(), 2u);
		}
	}

	// The picture of the hot spots is drawn with the matrix of the image, so the hot spot grows with the zoom
	void testTheHotSpotFollowsTheZoomOfTheImage() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = open(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			QuickTimeVr::Player *player = movie->vr();
			const uint before = covered(*player, QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(2, 12)), 0u);

			TS_ASSERT_EQUALS(player->setFieldOfView(45.0f), (int32)QuickTimeVr::kErrNone);
			QuickTimeVrGlueTest::show(rig, movie);

			const uint after = covered(*player, QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT(after > 3 * before);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(16, 12)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
			TS_ASSERT_EQUALS(player->hotSpotAt(Common::Point(2, 12)), QuickTimeVrObjectHotSpotsTest::kLinkToSecond);
		}
	}
};

#endif
