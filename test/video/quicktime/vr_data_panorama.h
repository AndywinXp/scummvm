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

// The panorama nodes of the second file format: the angles of a sample after the rules of the
// loader, the constraints, the geometry of the images, the cubes of 5.02, and what differs between
// the releases in how a sample is read.

#include <cxxtest/TestSuite.h>

#include "common/ptr.h"

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataPanoramaTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrDataTest::Atom Atom;
	typedef QuickTimeVrDataTest::Bytes Bytes;
	typedef QuickTimeVrDataTest::Writer Writer;
	typedef QuickTimeVrDataTest::PanoramaMovie PanoramaMovie;

	static int32 load(PanoramaMovie &fixture, QuickTime::Version version, QuickTimeVr::NodeData &data) {
		fixture.build();

		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		if (!world)
			return QuickTimeVr::kErrBadNodeData;

		return world->loadNode(7, data);
	}

	static float radians(float degrees, QuickTime::Version version) {
		return QuickTimeVr::degreesToRadians(degrees, version >= QuickTime::kVersion5_02);
	}

public:
	void testTheAnglesOfAPlainSample() {
		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			PanoramaMovie fixture;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, releases[i], data), (int32)QuickTimeVr::kErrNone);

			const QuickTimeVr::PanoramaSample &sample = data.panorama;
			TS_ASSERT_EQUALS(sample.minPan, radians(0.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.maxPan, radians(360.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.minTilt, radians(-30.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.maxTilt, radians(30.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.minFieldOfView, radians(5.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.maxFieldOfView, radians(60.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultPan, radians(10.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultTilt, radians(0.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultFieldOfView, radians(45.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.constraintMask, 0);
			TS_ASSERT(!sample.cubic);
			TS_ASSERT_EQUALS(data.name, "Hall");
			TS_ASSERT_EQUALS(data.entry.id, 7u);
		}
	}

	// The two releases that fold the constant turn the same degrees into slightly different floats:
	// the loader keeps what its release gives
	void testTheConstantOfTheReleaseIsApplied() {
		PanoramaMovie older;
		older.spec.maxTilt = 41.3f;
		older.spec.minTilt = -41.3f;
		QuickTimeVr::NodeData oldData;
		TS_ASSERT_EQUALS(load(older, QuickTime::kVersion4_12, oldData), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(oldData.panorama.maxTilt, (float)((double)41.3f * 3.1415926535898 * 0.005555555555555556));

		PanoramaMovie newer;
		newer.spec.maxTilt = 41.3f;
		newer.spec.minTilt = -41.3f;
		QuickTimeVr::NodeData newData;
		TS_ASSERT_EQUALS(load(newer, QuickTime::kVersion5_02, newData), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(newData.panorama.maxTilt, (float)((double)41.3f * 0.017453292519943334));
	}

	// A pan that does not end after it starts goes once around, twice when once is not enough
	void testAPanThatEndsBeforeItStartsGoesAround() {
		static const struct {
			float minPan, maxPan, expectedMax;
		} cases[] = {
			{0.0f, 360.0f, 360.0f}, {350.0f, 10.0f, 370.0f}, {100.0f, 100.0f, 460.0f}, {0.0f, 0.0f, 360.0f}, {700.0f, 10.0f, 730.0f}, {-20.0f, 20.0f, 20.0f}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			PanoramaMovie fixture;
			fixture.spec.minPan = cases[i].minPan;
			fixture.spec.maxPan = cases[i].maxPan;
			fixture.spec.defaultPan = cases[i].minPan;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(data.panorama.minPan, radians(cases[i].minPan, QuickTime::kVersion4_12));
			TS_ASSERT_EQUALS(data.panorama.maxPan, radians(cases[i].expectedMax, QuickTime::kVersion4_12));
		}
	}

	void testATiltGivenTheWrongWayRoundIsSwapped() {
		PanoramaMovie fixture;
		fixture.spec.minTilt = 40.0f;
		fixture.spec.maxTilt = -20.0f;
		fixture.spec.defaultTilt = 0.0f;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.minTilt, radians(-20.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(data.panorama.maxTilt, radians(40.0f, QuickTime::kVersion3_0));
	}

	// A field of view that is not above 0 is what the range allows: the tilt span, a twentieth of
	// it, three quarters of it
	void testFieldsOfViewThatAreNotGivenComeFromTheTiltRange() {
		PanoramaMovie fixture;
		fixture.spec.maxFov = 0.0f;
		fixture.spec.minFov = 0.0f;
		fixture.spec.defaultFov = -3.0f;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);

		float span = 60.0f;
		float smallest = (float)((double)span * (double)0.05f);
		float standard = (float)((double)span * (double)0.75f);
		TS_ASSERT_EQUALS(data.panorama.maxFieldOfView, radians(span, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(data.panorama.minFieldOfView, radians(smallest, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(data.panorama.defaultFieldOfView, radians(standard, QuickTime::kVersion3_0));
	}

	void testTheDefaultViewIsBroughtIntoTheRanges() {
		static const struct {
			float pan, tilt, fov, expectedPan, expectedTilt, expectedFov;
		} cases[] = {
			{400.0f, -50.0f, 100.0f, 360.0f, -30.0f, 60.0f}, {-10.0f, 50.0f, 1.0f, 0.0f, 30.0f, 5.0f}, {180.0f, 12.0f, 33.0f, 180.0f, 12.0f, 33.0f}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			PanoramaMovie fixture;
			fixture.spec.defaultPan = cases[i].pan;
			fixture.spec.defaultTilt = cases[i].tilt;
			fixture.spec.defaultFov = cases[i].fov;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(data.panorama.defaultPan, radians(cases[i].expectedPan, QuickTime::kVersion4_12));
			TS_ASSERT_EQUALS(data.panorama.defaultTilt, radians(cases[i].expectedTilt, QuickTime::kVersion4_12));
			TS_ASSERT_EQUALS(data.panorama.defaultFieldOfView, radians(cases[i].expectedFov, QuickTime::kVersion4_12));
		}
	}

	// A number that is not a number fails the node, not the movie
	void testAnAngleThatIsNotANumberFailsTheNode() {
		PanoramaMovie fixture;
		volatile float zero = 0.0f;
		fixture.spec.defaultTilt = zero / zero;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The constraint atoms narrow the limits; a range that is not there is the range of the sample
	void testConstraints() {
		PanoramaMovie fixture;
		fixture.extraAtoms.add(QuickTimeVrDataTest::limitAtom("pcon", 20.0f, 200.0f));
		fixture.extraAtoms.add(QuickTimeVrDataTest::limitAtom("fcon", 10.0f, 50.0f));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::PanoramaSample &sample = data.panorama;
		TS_ASSERT_EQUALS(sample.constraintMask, 1 | 4);
		TS_ASSERT_EQUALS(sample.constraintMin[0], radians(20.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMax[0], radians(200.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMin[1], sample.minTilt);
		TS_ASSERT_EQUALS(sample.constraintMax[1], sample.maxTilt);
		TS_ASSERT_EQUALS(sample.constraintMin[2], radians(10.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMax[2], radians(50.0f, QuickTime::kVersion3_0));
	}

	void testATiltConstraintAtom() {
		PanoramaMovie fixture;
		fixture.extraAtoms.add(QuickTimeVrDataTest::limitAtom("tcon", -12.5f, 12.5f));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.constraintMask, 2);
		TS_ASSERT_EQUALS(data.panorama.constraintMin[1], radians(-12.5f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(data.panorama.constraintMax[1], radians(12.5f, QuickTime::kVersion5_02));
	}

	// With the later model of limits a field of view range that starts above its end is brought to
	// a single value; the first model keeps it
	void testAFieldOfViewConstraintThatStartsAboveItsEnd() {
		PanoramaMovie older;
		older.extraAtoms.add(QuickTimeVrDataTest::limitAtom("fcon", 50.0f, 10.0f));
		QuickTimeVr::NodeData oldData;
		TS_ASSERT_EQUALS(load(older, QuickTime::kVersion3_0, oldData), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(oldData.panorama.constraintMin[2], radians(50.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(oldData.panorama.constraintMax[2], radians(10.0f, QuickTime::kVersion3_0));

		PanoramaMovie newer;
		newer.extraAtoms.add(QuickTimeVrDataTest::limitAtom("fcon", 50.0f, 10.0f));
		QuickTimeVr::NodeData newData;
		TS_ASSERT_EQUALS(load(newer, QuickTime::kVersion4_12, newData), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(newData.panorama.constraintMin[2], radians(10.0f, QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(newData.panorama.constraintMax[2], radians(10.0f, QuickTime::kVersion4_12));
	}

	void testAShortConstraintAtomIsIgnored() {
		PanoramaMovie fixture;
		fixture.extraAtoms.add(QuickTimeVrDataTest::Atom("pcon", 1, Writer().f32(1.0f).data()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.constraintMask, 0);
	}

	// The image: the tile that the track holds at the node, the sizes, and how many tiles there are
	// across and down
	void testTheGeometryOfTheImage() {
		PanoramaMovie fixture;
		fixture.tileCount = 6;
		fixture.spec.imageWidth = 128;
		fixture.spec.imageHeight = 144;
		fixture.tileWidth = 64;
		fixture.tileHeight = 48;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::TileSetInfo &scene = data.panorama.scene;
		TS_ASSERT_EQUALS(scene.trackId, 3u);
		TS_ASSERT_EQUALS(scene.firstSample, 0u);
		TS_ASSERT_EQUALS(scene.imageWidth, 128u);
		TS_ASSERT_EQUALS(scene.imageHeight, 144u);
		TS_ASSERT_EQUALS(scene.tileWidth, 64);
		TS_ASSERT_EQUALS(scene.tileHeight, 48);
		TS_ASSERT_EQUALS(scene.tilesAcross, 2);
		TS_ASSERT_EQUALS(scene.tilesDown, 3);
		TS_ASSERT(scene.verticalLayout);
		TS_ASSERT_EQUALS(data.panorama.hotSpots.trackId, 0u);
	}

	void testTheHotSpotImage() {
		PanoramaMovie fixture;
		fixture.withHotSpotTrack = true;
		fixture.spec.hotSpotReference = 1;
		fixture.spec.hotSpotWidth = 64;
		fixture.spec.hotSpotHeight = 96;
		fixture.hotSpotTileWidth = 32;
		fixture.hotSpotTileHeight = 24;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::TileSetInfo &hotSpots = data.panorama.hotSpots;
		TS_ASSERT_EQUALS(hotSpots.trackId, 4u);
		TS_ASSERT_EQUALS(hotSpots.firstSample, 0u);
		TS_ASSERT_EQUALS(hotSpots.imageWidth, 64u);
		TS_ASSERT_EQUALS(hotSpots.imageHeight, 96u);
		TS_ASSERT_EQUALS(hotSpots.tileWidth, 32);
		TS_ASSERT_EQUALS(hotSpots.tileHeight, 24);
		TS_ASSERT_EQUALS(hotSpots.tilesAcross, 2);
		TS_ASSERT_EQUALS(hotSpots.tilesDown, 4);
	}

	// A hot spot image that cannot be read leaves the node without one; the node still loads
	void testAHotSpotImageThatCannotBeReadDoesNotFailTheNode() {
		PanoramaMovie fixture;
		fixture.withHotSpotTrack = true;
		fixture.spec.hotSpotReference = 1;
		fixture.spec.hotSpotWidth = 64;
		fixture.spec.hotSpotHeight = 96;
		fixture.hotSpotTileWidth = 0;
		fixture.hotSpotTileHeight = 0;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.hotSpots.trackId, 0u);
		TS_ASSERT_EQUALS(data.panorama.scene.trackId, 3u);
	}

	void testANodeWithoutAnImageFails() {
		PanoramaMovie noReference;
		noReference.withImageReference = false;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(noReference, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		PanoramaMovie pointsNowhere;
		pointsNowhere.spec.imageReference = 5;
		TS_ASSERT_EQUALS(load(pointsNowhere, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		PanoramaMovie zeroIndex;
		zeroIndex.spec.imageReference = 0;
		TS_ASSERT_EQUALS(load(zeroIndex, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		// an image that is smaller than a tile cannot be cut into tiles
		PanoramaMovie tiny;
		tiny.spec.imageWidth = 10;
		TS_ASSERT_EQUALS(load(tiny, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// A sample that is damaged fails its node; the world is still there
	void testADamagedSampleFailsTheNodeOnly() {
		PanoramaMovie fixture;
		fixture.spec.truncateTo = 60;
		fixture.build();
		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(7, data), (int32)QuickTimeVr::kErrBadNodeData);
		TS_ASSERT_EQUALS(world->nodeCount(), 1u);
	}

	void testADamagedContainerFailsTheNode() {
		PanoramaMovie fixture;
		fixture.build();
		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		fixture.movie.corruptSample(1, 0, 12, 0x7F);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(7, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The releases differ in the file that they read: 3.0 turns a panorama that is stored along the
	// pan away, the later ones read it
	void testHorizontalPanoramas() {
		PanoramaMovie old;
		old.spec.flags = 1;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(old, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrBadNodeData);

		PanoramaMovie later;
		later.spec.flags = 1;
		TS_ASSERT_EQUALS(load(later, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(!data.panorama.scene.verticalLayout);
		TS_ASSERT_EQUALS(data.panorama.panoramaType, 0u);

		PanoramaMovie vertical;
		TS_ASSERT_EQUALS(load(vertical, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.panorama.scene.verticalLayout);
	}

	// 5.02 names the way the image is stored: the type wins over the flag, and the flag is read
	// when there is no type
	void testThePanoramaTypeOf502() {
		static const struct {
			uint32 type;
			uint32 flags;
			bool vertical;
		} cases[] = {
			{MKTAG('v', 'c', 'y', 'l'), 0, true}, {MKTAG('v', 'c', 'y', 'l'), 1, true},
			{MKTAG('h', 'c', 'y', 'l'), 0, false}, {MKTAG('h', 'c', 'y', 'l'), 1, false},
			{0, 0, true}, {0, 1, false}, {MKTAG('z', 'z', 'z', 'z'), 0, false}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			PanoramaMovie fixture;
			fixture.spec.type = cases[i].type;
			fixture.spec.flags = cases[i].flags;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(data.panorama.scene.verticalLayout, cases[i].vertical);
			TS_ASSERT_EQUALS(data.panorama.panoramaType, cases[i].type);
			TS_ASSERT(!data.panorama.cubic);
		}
	}

	void testTheTypeIsIgnoredBeforeIt() {
		PanoramaMovie fixture;
		fixture.spec.type = MKTAG('h', 'c', 'y', 'l');
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.panorama.scene.verticalLayout);
		TS_ASSERT_EQUALS(data.panorama.panoramaType, 0u);
	}

	// A cube of 5.02: the faces are the tiles, the angles are those of the view atom
	void testACube() {
		PanoramaMovie fixture;
		fixture.spec.type = MKTAG('c', 'u', 'b', 'e');
		fixture.tileCount = 6;
		fixture.tileWidth = 32;
		fixture.tileHeight = 32;
		fixture.spec.imageWidth = 32;
		fixture.spec.imageHeight = 32;
		fixture.spec.minPan = 10.0f;
		fixture.spec.maxPan = 350.0f;

		Writer faces;
		for (uint i = 0; i < 6; i++)
			faces.f32(1.0f).f32((float)i).f32(0.0f).f32(0.0f).f32(0.5f).f32(-0.5f).f32(2.0f).f32(0.25f);

		fixture.extraAtoms.add(QuickTimeVrDataTest::Atom("cufa", 1, faces.data()));
		Writer view;
		view.f32(0.0f).f32(360.0f).f32(-90.0f).f32(90.0f).f32(5.0f).f32(120.0f).f32(30.0f).f32(-10.0f).f32(90.0f);
		fixture.extraAtoms.add(QuickTimeVrDataTest::Atom("cuvw", 1, view.data()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::PanoramaSample &sample = data.panorama;
		TS_ASSERT(sample.cubic);
		TS_ASSERT_EQUALS(sample.panoramaType, (uint32)MKTAG('c', 'u', 'b', 'e'));
		TS_ASSERT_EQUALS(sample.faces.size(), 6u);
		TS_ASSERT_EQUALS(sample.faces[3].x, 3.0f);
		TS_ASSERT_EQUALS(sample.faces[3].w, 1.0f);
		TS_ASSERT_EQUALS(sample.faces[3].centerX, 0.5f);
		TS_ASSERT_EQUALS(sample.faces[3].centerY, -0.5f);
		TS_ASSERT_EQUALS(sample.faces[3].aspect, 2.0f);
		TS_ASSERT_EQUALS(sample.faces[3].skew, 0.25f);

		// the angles of the view atom, not the decoys of the sample atom
		TS_ASSERT_EQUALS(sample.minPan, radians(0.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.maxPan, radians(360.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.minTilt, radians(-90.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.maxTilt, radians(90.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.minFieldOfView, radians(5.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.maxFieldOfView, radians(120.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.defaultPan, radians(30.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.defaultTilt, radians(-10.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(sample.defaultFieldOfView, radians(90.0f, QuickTime::kVersion5_02));

		// one tile for each face
		TS_ASSERT_EQUALS(sample.scene.trackId, 3u);
		TS_ASSERT_EQUALS(sample.scene.tilesAcross, 6);
		TS_ASSERT_EQUALS(sample.scene.tilesDown, 1);
		TS_ASSERT_EQUALS(sample.scene.tileWidth, 32);
		TS_ASSERT_EQUALS(sample.scene.tileHeight, 32);
	}

	// A cube without face atoms has the six standard faces, and without a view atom the tilt spans
	// the whole sphere
	void testACubeWithoutFacesOrView() {
		PanoramaMovie fixture;
		fixture.spec.flags = 2;
		fixture.tileCount = 6;
		fixture.spec.minTilt = 20.0f;
		fixture.spec.maxTilt = -20.0f;
		fixture.spec.defaultTilt = 100.0f;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrNone);

		TS_ASSERT(data.panorama.cubic);
		TS_ASSERT(data.panorama.faces.empty());
		TS_ASSERT_EQUALS(data.panorama.scene.tilesAcross, 6);
		TS_ASSERT_EQUALS(data.panorama.minTilt, radians(-90.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(data.panorama.maxTilt, radians(90.0f, QuickTime::kVersion5_02));
		TS_ASSERT_EQUALS(data.panorama.defaultTilt, radians(90.0f, QuickTime::kVersion5_02));
	}

	// Before 5.02 a node of the cube type is read as the cylinder that its sample says it is
	void testCubesAreOf502Only() {
		PanoramaMovie fixture;
		fixture.spec.type = MKTAG('c', 'u', 'b', 'e');
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(!data.panorama.cubic);
		TS_ASSERT(data.panorama.faces.empty());
	}

	void testADamagedCubeFails() {
		PanoramaMovie noFaces;
		noFaces.spec.type = MKTAG('c', 'u', 'b', 'e');
		noFaces.extraAtoms.add(QuickTimeVrDataTest::Atom("cufa", 1, Writer().f32(1.0f).data()));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(noFaces, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrBadNodeData);

		PanoramaMovie shortView;
		shortView.spec.type = MKTAG('c', 'u', 'b', 'e');
		shortView.extraAtoms.add(QuickTimeVrDataTest::Atom("cuvw", 1, Writer().f32(1.0f).f32(2.0f).data()));
		TS_ASSERT_EQUALS(load(shortView, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrBadNodeData);
	}
};
