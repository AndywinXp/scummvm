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

// The world of a movie of the second file format and the arithmetic of the angles: the nodes and
// their times, the imaging settings, the refusals of a world that is damaged, and the conversions
// between degrees and the radians that a view keeps.

#include <cxxtest/TestSuite.h>

#include "common/ptr.h"

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrDataTest::Atom Atom;
	typedef QuickTimeVrDataTest::Bytes Bytes;
	typedef QuickTimeVrDataTest::Writer Writer;

	// A movie of the second format with a panorama node (id 7, at time 0) and an object node (id 9,
	// at time 600)
	struct TwoNodes {
		QuickTimeVrDataTest::Movie movie;
		Atom world;
		uint32 defaultNode;

		TwoNodes() : movie(600), defaultNode(7) {}

		Atom defaultWorld() const {
			Atom nodes("vrnp", 1);
			nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano")).add(QuickTimeVrDataTest::nodeAtom(9, "obje"));

			Atom imaging("imgp", 1);
			imaging.add(QuickTimeVrDataTest::imagingAtom(1, 2, 7, 2, 0x100, 1)).add(QuickTimeVrDataTest::imagingAtom(2, 1, 7, 2, 0x300, 0));

			Atom result = QuickTimeVrDataTest::root();
			result.add(QuickTimeVrDataTest::worldHeaderAtom(defaultNode)).add(nodes).add(imaging);
			return result;
		}

		void build(bool withWorld = true) {
			uint qtvr = movie.addTrack(1, "qtvr");
			Atom image = withWorld ? (world.type ? world : defaultWorld()) : QuickTimeVrDataTest::root();
			movie.addDataDescription(qtvr, "qtvr", QuickTimeVrDataTest::containerImage(image));

			Atom firstInfo = QuickTimeVrDataTest::root();
			firstInfo.add(QuickTimeVrDataTest::stringAtom(1, "Hall")).add(QuickTimeVrDataTest::nodeHeaderAtom("pano", 7, 1));
			Atom secondInfo = QuickTimeVrDataTest::root();
			secondInfo.add(QuickTimeVrDataTest::stringAtom(1, "Statue")).add(QuickTimeVrDataTest::nodeHeaderAtom("obje", 9, 1));
			movie.addSample(qtvr, QuickTimeVrDataTest::containerImage(firstInfo), 600);
			movie.addSample(qtvr, QuickTimeVrDataTest::containerImage(secondInfo), 600);

			uint pano = movie.addTrack(2, "pano");
			movie.addDataDescription(pano, "\0\0\0\0", Bytes());
			Atom panoSample = QuickTimeVrDataTest::root();
			panoSample.add(QuickTimeVrDataTest::PanoramaSpec().atom());
			movie.addSample(pano, QuickTimeVrDataTest::containerImage(panoSample), 600);
			movie.addReference(qtvr, "pano", 2);
			movie.addReference(pano, "imgt", 3);

			uint tiles = movie.addTrack(3, "vide");
			movie.addDescription(tiles, QuickTimeVrDataTest::tileDescription("raw ", 64, 48));
			movie.addSample(tiles, Bytes(), 300);
			movie.addSample(tiles, Bytes(), 300);
			movie.finish();
		}
	};

public:
	void testTheNodesAreThoseOfTheWorldWithTheirStartTimes() {
		TwoNodes fixture;
		fixture.build();
		QuickTime::Version version = QuickTime::kVersion4_12;

		int32 error = 1;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::tryOpen(fixture.movie, version, error));
		TS_ASSERT(world);
		TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrNone);
		if (!world)
			return;

		TS_ASSERT_EQUALS((int)world->format(), (int)QuickTimeVr::kFormatVr2);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 7u);
		TS_ASSERT_EQUALS(world->nodeCount(), 2u);
		TS_ASSERT_EQUALS(world->nodeAt(0).id, 7u);
		TS_ASSERT_EQUALS(world->nodeAt(0).type, (uint32)QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);
		TS_ASSERT_EQUALS(world->nodeAt(1).id, 9u);
		TS_ASSERT_EQUALS(world->nodeAt(1).type, (uint32)QuickTimeVr::kNodeObject);
		TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 600);

		TS_ASSERT(world->findNode(9) == &world->nodeAt(1));
		TS_ASSERT(world->findNode(8) == nullptr);
		TS_ASSERT(world->findNode(QuickTimeVr::kNodeIdBack) == nullptr);
	}

	// A node that has no location is an object, a node of another file starts at 0, and the type is
	// kept as the file says.
	void testNodeLocations() {
		TwoNodes fixture;
		Atom nodes("vrnp", 1);
		nodes.add(QuickTimeVrDataTest::nodeAtom(1, "pano")).add(QuickTimeVrDataTest::nodeAtom(2, "pano", 1));
		nodes.add(Atom("vrni", 3)).add(QuickTimeVrDataTest::nodeAtom(4, "text"));
		fixture.world = QuickTimeVrDataTest::root();
		fixture.world.add(QuickTimeVrDataTest::worldHeaderAtom(1)).add(nodes);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeCount(), 4u);
		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);
		TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 0);
		TS_ASSERT_EQUALS(world->nodeAt(2).type, (uint32)QuickTimeVr::kNodeObject);
		TS_ASSERT_EQUALS(world->nodeAt(3).type, (uint32)MKTAG('t', 'e', 'x', 't'));

		// the node that is neither kind is in the table but cannot be read
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(4, data), (int32)QuickTimeVr::kErrInvalidNodeType);
		TS_ASSERT_EQUALS(world->loadNode(5, data), (int32)QuickTimeVr::kErrNodeNotFound);
	}

	// The imaging atoms of the world, by the mode they are for; the atom for both modes counts for
	// each.
	void testImagingSettings() {
		TwoNodes fixture;
		Atom imaging("imgp", 1);
		imaging.add(QuickTimeVrDataTest::imagingAtom(1, 2, 3, 2, 0x100, 5)).add(QuickTimeVrDataTest::imagingAtom(2, 1, 7, 1, 0x300, 0));
		imaging.add(QuickTimeVrDataTest::imagingAtom(3, 100, 4, 9, 9, 3));
		Atom nodes("vrnp", 1);
		nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano"));
		fixture.world = QuickTimeVrDataTest::root();
		fixture.world.add(QuickTimeVrDataTest::worldHeaderAtom(7)).add(nodes).add(imaging);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion5_02;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		const QuickTimeVr::ImagingSettings &still = world->imaging(QuickTimeVr::kImagingStatic);
		TS_ASSERT(still.present);
		TS_ASSERT_EQUALS(still.validFlags, 7u);
		TS_ASSERT_EQUALS(still.correction, 1u);
		TS_ASSERT_EQUALS(still.quality, 0x300u);
		TS_ASSERT_EQUALS(still.directDraw, 3u);

		// the motion atom says correction and quality; the atom for both modes adds the direct
		// drawing
		const QuickTimeVr::ImagingSettings &moving = world->imaging(QuickTimeVr::kImagingMotion);
		TS_ASSERT(moving.present);
		TS_ASSERT_EQUALS(moving.validFlags, 7u);
		TS_ASSERT_EQUALS(moving.correction, 2u);
		TS_ASSERT_EQUALS(moving.quality, 0x100u);
		TS_ASSERT_EQUALS(moving.directDraw, 3u);
	}

	void testAWorldWithoutImagingAtomsLeavesTheSettingsAbsent() {
		TwoNodes fixture;
		Atom nodes("vrnp", 1);
		nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano"));
		fixture.world = QuickTimeVrDataTest::root();
		fixture.world.add(QuickTimeVrDataTest::worldHeaderAtom(7)).add(nodes);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT(!world->imaging(QuickTimeVr::kImagingStatic).present);
		TS_ASSERT(!world->imaging(QuickTimeVr::kImagingMotion).present);
		TS_ASSERT_EQUALS(world->imaging(QuickTimeVr::kImagingMotion).validFlags, 0u);
	}

	// A world that a later version of the format wrote is refused with its own answer
	void testAWorldBelowVersion2IsRefused() {
		TwoNodes fixture;
		Atom nodes("vrnp", 1);
		nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano"));
		fixture.world = QuickTimeVrDataTest::root();
		fixture.world.add(QuickTimeVrDataTest::worldHeaderAtom(7, 1)).add(nodes);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion3_0;
		int32 error = 0;
		TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
		TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrBadVersion);
	}

	void testADamagedWorldIsRefused() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		int32 error = 0;

		// no header
		{
			TwoNodes fixture;
			Atom nodes("vrnp", 1);
			nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano"));
			fixture.world = QuickTimeVrDataTest::root();
			fixture.world.add(nodes);
			fixture.build();
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
			TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrBadNodeData);
		}

		// a header that is too short
		{
			TwoNodes fixture;
			Atom nodes("vrnp", 1);
			nodes.add(QuickTimeVrDataTest::nodeAtom(7, "pano"));
			fixture.world = QuickTimeVrDataTest::root();
			fixture.world.add(Atom("vrsc", 1, Writer().u16(2).u16(0).u32(0).data())).add(nodes);
			fixture.build();
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
		}

		// no nodes
		{
			TwoNodes fixture;
			fixture.world = QuickTimeVrDataTest::root();
			fixture.world.add(QuickTimeVrDataTest::worldHeaderAtom(7)).add(Atom("vrnp", 1));
			fixture.build();
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
		}

		// a container whose atoms run past its end
		{
			TwoNodes fixture;
			fixture.build();
			Bytes &world = fixture.movie.movie().tracks[0].media.samples.descriptions[0].data;
			world[12] = 0x7F;
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
		}

		// a description of another kind
		{
			TwoNodes fixture;
			fixture.build();
			fixture.movie.movie().tracks[0].media.samples.descriptions[0].format = MKTAG('t', 'e', 's', 't');
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
			TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrInvalidNodeType);
		}
	}

	// A movie that has no 'qtvr' track is not a world of the second format, whatever else it holds.
	void testNoWorldWithoutTheTrack() {
		QuickTimeVrDataTest::Movie movie(600);
		uint tiles = movie.addTrack(1, "vide");
		movie.addDescription(tiles, QuickTimeVrDataTest::tileDescription("raw ", 64, 48));
		movie.addSample(tiles, Bytes(), 300);
		movie.finish();

		QuickTime::Version version = QuickTime::kVersion5_02;
		int32 error = 0;
		TS_ASSERT(QuickTimeVr::World::tryOpen(movie, version, error) == nullptr);
		TS_ASSERT(QuickTimeVr::World::open(movie, version) == nullptr);
	}

	// The releases before 3.0 have no reader of the second format; the movie is not one of theirs
	void testTheOlderReleasesDoNotReadTheSecondFormat() {
		static const QuickTime::Version older[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12};
		for (uint i = 0; i < ARRAYSIZE(older); i++) {
			TwoNodes fixture;
			fixture.build();
			QuickTime::Version version = older[i];
			int32 error = 0;
			TS_ASSERT(QuickTimeVr::World::tryOpen(fixture.movie, version, error) == nullptr);
			TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrNoObjectPlayer);
		}
	}

	// The nodes follow the sync samples of the track of the world, which an edit list can move
	void testNodeTimesFollowTheEditsOfTheWorldTrack() {
		TwoNodes fixture;
		fixture.build();

		// an empty edit of 120 ticks before the media: the first node starts at 120
		Common::Array<QuickTime::EditEntry> edits;
		QuickTime::EditEntry gap;
		gap.duration = 120;
		gap.mediaTime = -1;
		edits.push_back(gap);
		QuickTime::EditEntry media;
		media.duration = 1200;
		media.mediaTime = 0;
		edits.push_back(media);
		fixture.movie.setEdits(0, edits);
		fixture.movie.movie().tracks[0].duration = 1320;

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 120);
		TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 720);
	}

	// The factors of the two ways to turn degrees into radians: the product with the two constants,
	// and the one folded constant of 5.02
	void testDegreesToRadians() {
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadians(180.0f, false), 3.14159274f);
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadians(180.0f, true), 3.14159274f);
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadians(0.0f, false), 0.0f);
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadians(-90.0f, true), -1.57079637f);
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadians(90.0f, false), 1.57079637f);

		// the two forms differ in the last bit of the double that is rounded to the float, so a
		// value exists that rounds differently
		uint differing = 0;
		for (int step = 1; step <= 20000; step++) {
			float degrees = (float)step * 0.0173f;
			if (QuickTimeVr::degreesToRadians(degrees, false) != QuickTimeVr::degreesToRadians(degrees, true))
				differing++;
		}
		TS_ASSERT(differing < 20);

		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadiansExact(180.0, false), 3.1415926535898 * 180.0 * 0.005555555555555556);
		TS_ASSERT_EQUALS(QuickTimeVr::degreesToRadiansExact(180.0, true), 180.0 * 0.017453292519943334);
	}

	// Links turn the angle with a division by 180 before 5.02
	void testLinkAnglesAreNotTurnedLikeTheOthers() {
		TS_ASSERT_EQUALS(QuickTimeVr::linkDegreesToRadians(180.0f, false), (float)(180.0 * 3.1415926535898 / 180.0));
		TS_ASSERT_EQUALS(QuickTimeVr::linkDegreesToRadians(180.0f, true), (float)(180.0 * 0.017453292519943334));
		TS_ASSERT_EQUALS(QuickTimeVr::linkDegreesToRadians(0.0f, false), 0.0f);
	}

	// Sixteen bit fixed point numbers, as the first file format writes its angles
	void testFixedPointNumbers() {
		TS_ASSERT_EQUALS(QuickTimeVr::fixedToDouble(0x10000), 1.0);
		TS_ASSERT_EQUALS(QuickTimeVr::fixedToDouble(-0x8000), -0.5);
		TS_ASSERT_EQUALS(QuickTimeVr::fixedToDouble(0x16800000), 5760.0);
		TS_ASSERT_EQUALS(QuickTimeVr::fixedToFloat(0x2D0000), 45.0f);
		TS_ASSERT_EQUALS(QuickTimeVr::fixedToFloat(1), 1.52587890625e-05f);
	}

	void testReadBackOfAnAngle() {
		// the first release to fold the constant reads back the same numbers as the ones that did
		// not for these angles
		for (uint folded = 0; folded < 2; folded++) {
			float radians = QuickTimeVr::degreesToRadians(5.0f, folded != 0);
			TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(radians, folded != 0), 327679.0f / 65536.0f);
		}
	}

	void testSwappedFloatBytes() {
		union {
			float value;
			uint32 bits;
		} one, swapped;
		one.value = 1.0f;
		swapped.value = QuickTimeVr::swapFloatBytes(one.value);
		TS_ASSERT_EQUALS(swapped.bits, 0x0000803Fu);
		TS_ASSERT_EQUALS(QuickTimeVr::swapFloatBytes(QuickTimeVr::swapFloatBytes(45.5f)), 45.5f);
		TS_ASSERT_EQUALS(QuickTimeVr::swapFloatBytes(0.0f), 0.0f);
	}
};
