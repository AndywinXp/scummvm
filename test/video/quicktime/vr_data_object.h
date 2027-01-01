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

// The objects of both file formats: the 'obji' atom of the second and the navigation atom of the
// first, and the tracks that their pictures are in.

#include <cxxtest/TestSuite.h>

#include "common/ptr.h"

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataObjectTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrDataTest::Atom Atom;
	typedef QuickTimeVrDataTest::Bytes Bytes;
	typedef QuickTimeVrDataTest::Writer Writer;

	// What an object sample says, with the values of a plain object unless a test sets others
	struct ObjectSpec {
		uint32 major;
		uint32 minor;
		uint32 interface;
		uint32 viewStates;
		uint32 defaultState;
		uint32 mouseDownState;
		uint32 viewDuration;
		uint32 columns;
		uint32 rows;
		float scale;
		float minPan, maxPan, defaultPan;
		float firstTilt, lastTilt, defaultTilt; // as the file gives them: the first row first
		float minFov, fov, defaultFov;
		float centerX, centerY;
		float viewRate, frameRate;
		uint32 animation;
		uint32 control;

		ObjectSpec() : major(2), minor(0), interface(1), viewStates(1), defaultState(1), mouseDownState(1), viewDuration(240), columns(16), rows(3),
			scale(180.0f), minPan(0.0f), maxPan(360.0f), defaultPan(90.0f), firstTilt(60.0f), lastTilt(-60.0f), defaultTilt(10.0f), minFov(10.0f),
			fov(90.0f), defaultFov(60.0f), centerX(160.0f), centerY(120.0f), viewRate(1.5f), frameRate(12.0f), animation(3), control(5) {}

		Atom atom() const {
			Writer w;
			w.u16(major).u16(minor).u16(interface).u16(viewStates).u16(defaultState).u16(mouseDownState).u32(viewDuration).u32(columns).u32(rows);
			w.f32(scale).f32(minPan).f32(maxPan).f32(defaultPan).f32(firstTilt).f32(lastTilt).f32(defaultTilt).f32(minFov).f32(fov).f32(defaultFov);
			w.f32(centerX).f32(centerY).f32(viewRate).f32(frameRate).u32(animation).u32(control);
			return Atom("obji", 1, w.data());
		}
	};

	// A movie of the second format with an object node (id 5) at time 0, or at time 600 behind a
	// panorama node (id 4) when the flag is set
	struct ObjectMovie {
		QuickTimeVrDataTest::Movie movie;
		ObjectSpec spec;
		Atom extra;                 // atoms after 'obji': the track references of the sample
		Common::Array<QuickTime::EditEntry> hotSpotEdits; // the edits of the hot spot track, none for all of it
		bool afterPanorama;
		bool withReference;

		ObjectMovie() : movie(600), afterPanorama(false), withReference(true) {}

		void build() {
			Atom nodes("vrnp", 1);
			if (afterPanorama)
				nodes.add(QuickTimeVrDataTest::nodeAtom(4, "pano"));

			nodes.add(QuickTimeVrDataTest::nodeAtom(5, "obje"));
			Atom world = QuickTimeVrDataTest::root();
			world.add(QuickTimeVrDataTest::worldHeaderAtom(5)).add(nodes);

			uint qtvr = movie.addTrack(1, "qtvr");
			movie.addDataDescription(qtvr, "qtvr", QuickTimeVrDataTest::containerImage(world));
			Atom info = QuickTimeVrDataTest::root();
			info.add(QuickTimeVrDataTest::stringAtom(1, "Vase")).add(QuickTimeVrDataTest::nodeHeaderAtom("obje", 5, 1));
			if (afterPanorama)
				movie.addSample(qtvr, QuickTimeVrDataTest::containerImage(info), 600);

			movie.addSample(qtvr, QuickTimeVrDataTest::containerImage(info), 600);
			if (withReference)
				movie.addReference(qtvr, "obje", 2);

			// the track of the object: the sample is the one of the node, and an empty edit puts it
			// after the panorama
			uint object = movie.addTrack(2, "obje");
			movie.addDataDescription(object, "\0\0\0\0", Bytes());
			Atom sample = QuickTimeVrDataTest::root();
			sample.add(spec.atom());
			for (uint i = 0; i < extra.children.size(); i++)
				sample.add(extra.children[i]);

			movie.addSample(object, QuickTimeVrDataTest::containerImage(sample), 600);
			movie.addReference(object, "imgt", 3);
			movie.addReference(object, "imgt", 5);
			movie.addReference(object, "hott", 4);

			if (afterPanorama) {
				Common::Array<QuickTime::EditEntry> edits;
				QuickTime::EditEntry gap;
				gap.duration = 600;
				gap.mediaTime = -1;
				edits.push_back(gap);
				QuickTime::EditEntry shown;
				shown.duration = 600;
				shown.mediaTime = 0;
				edits.push_back(shown);
				movie.setEdits(object, edits);
			}

			uint images = movie.addTrack(3, "vide");
			movie.addDescription(images, QuickTimeVrDataTest::tileDescription("raw ", 64, 48));
			movie.addSample(images, Bytes(), 600);
			uint hotSpots = movie.addTrack(4, "vide");
			movie.addDescription(hotSpots, QuickTimeVrDataTest::tileDescription("smc ", 64, 48));
			movie.addSample(hotSpots, Bytes(), 600);
			if (!hotSpotEdits.empty())
				movie.setEdits(hotSpots, hotSpotEdits);

			uint others = movie.addTrack(5, "vide");
			movie.addDescription(others, QuickTimeVrDataTest::tileDescription("raw ", 64, 48));
			movie.addSample(others, Bytes(), 600);
			movie.finish();
		}
	};

	static int32 load(ObjectMovie &fixture, QuickTime::Version version, QuickTimeVr::NodeData &data) {
		fixture.build();

		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		if (!world)
			return QuickTimeVr::kErrBadNodeData;

		return world->loadNode(5, data);
	}

	static Atom trackReference(const char *atom, const char *type, uint32 resolution, uint32 index) {
		return Atom(atom, 1, Writer().tag(type).u16(resolution).u32(index).data());
	}

	static float radians(float degrees, QuickTime::Version version) {
		return QuickTimeVr::degreesToRadians(degrees, version >= QuickTime::kVersion5_02);
	}

public:
	void testAnObjectSample() {
		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			ObjectMovie fixture;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, releases[i], data), (int32)QuickTimeVr::kErrNone);

			const QuickTimeVr::ObjectSample &sample = data.object;
			TS_ASSERT_EQUALS(sample.interface, 1);
			TS_ASSERT_EQUALS(sample.viewStateCount, 1);
			TS_ASSERT_EQUALS(sample.defaultViewState, 1);
			TS_ASSERT_EQUALS(sample.mouseDownViewState, 1);
			TS_ASSERT_EQUALS(sample.viewDuration, 240u);
			TS_ASSERT_EQUALS(sample.columns, 16u);
			TS_ASSERT_EQUALS(sample.rows, 3u);
			TS_ASSERT_EQUALS(sample.mouseMotionScale, 180.0f);
			TS_ASSERT_EQUALS(sample.minPan, radians(0.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.maxPan, radians(360.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultPan, radians(90.0f, releases[i]));

			// the tilt of the first row is the largest
			TS_ASSERT_EQUALS(sample.minTilt, radians(-60.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.maxTilt, radians(60.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultTilt, radians(10.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.minFieldOfView, radians(10.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.fieldOfView, radians(90.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultFieldOfView, radians(60.0f, releases[i]));
			TS_ASSERT_EQUALS(sample.defaultCenterX, 160.0f);
			TS_ASSERT_EQUALS(sample.defaultCenterY, 120.0f);
			TS_ASSERT_EQUALS(sample.viewRate, 1.5f);
			TS_ASSERT_EQUALS(sample.frameRate, 12.0f);
			TS_ASSERT_EQUALS(sample.animationSettings, 3u);
			TS_ASSERT_EQUALS(sample.controlSettings, 5u);
			TS_ASSERT_EQUALS(sample.imageTrackId, 3u);
			TS_ASSERT_EQUALS(sample.hotSpotTrackId, 4u);
			TS_ASSERT_EQUALS(data.name, "Vase");
		}
	}

	// The node of an object that follows a panorama is read from the time of the node, past the
	// empty edit of its track
	void testAnObjectAfterAPanorama() {
		ObjectMovie fixture;
		fixture.afterPanorama = true;
		QuickTime::Version version = QuickTime::kVersion3_0;
		fixture.build();
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeCount(), 2u);
		TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 600);

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(5, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.columns, 16u);
		TS_ASSERT_EQUALS(data.entry.startTime, 600);
	}

	// A view state that does not exist is the first one for the default and the last one for a
	// press
	void testViewStates() {
		ObjectMovie fixture;
		fixture.spec.viewStates = 4;
		fixture.spec.defaultState = 9;
		fixture.spec.mouseDownState = 0;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.viewStateCount, 4);
		TS_ASSERT_EQUALS(data.object.defaultViewState, 1);
		TS_ASSERT_EQUALS(data.object.mouseDownViewState, 4);

		ObjectMovie inside;
		inside.spec.viewStates = 4;
		inside.spec.defaultState = 3;
		inside.spec.mouseDownState = 2;
		TS_ASSERT_EQUALS(load(inside, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.defaultViewState, 3);
		TS_ASSERT_EQUALS(data.object.mouseDownViewState, 2);
	}

	void testTheColumnsAndRowsAreSixteenBits() {
		ObjectMovie fixture;
		fixture.spec.columns = 0x10005;
		fixture.spec.rows = 7;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.columns, 5u);
		TS_ASSERT_EQUALS(data.object.rows, 7u);
	}

	// The sample may name the tracks of its pictures; it names them by the place of the reference
	// of the track of the object
	void testTheTracksThatTheSampleNames() {
		ObjectMovie fixture;
		fixture.extra.add(trackReference("imtr", "imgt", 0, 2));
		fixture.extra.add(trackReference("hstr", "hott", 0, 0));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.imageTrackId, 5u);

		// a reference of 0 leaves the first one
		TS_ASSERT_EQUALS(data.object.hotSpotTrackId, 4u);
	}

	// 5.0.2 leaves out the hot spot track whose first picture starts after the first sample of the object, unless the sample
	// names the track
	void testAHotSpotTrackThatStartsAfterTheObjectSample() {
		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			for (int named = 0; named < 2; named++) {
				ObjectMovie fixture;
				QuickTime::EditEntry gap;
				gap.duration = 700;
				gap.mediaTime = -1;
				QuickTime::EditEntry shown;
				shown.duration = 600;
				shown.mediaTime = 0;
				fixture.hotSpotEdits.push_back(gap);
				fixture.hotSpotEdits.push_back(shown);

				if (named)
					fixture.extra.add(trackReference("hstr", "hott", 0, 1));

				QuickTimeVr::NodeData data;
				TS_ASSERT_EQUALS(load(fixture, releases[i], data), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(data.object.hotSpotTrackId, (releases[i] >= QuickTime::kVersion5_02 && !named) ? 0u : 4u);
			}
		}
	}

	void testAReferenceOfTheWrongKindFailsTheNode() {
		ObjectMovie wrongImage;
		wrongImage.extra.add(trackReference("imtr", "hott", 0, 1));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(wrongImage, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		ObjectMovie wrongHotSpot;
		wrongHotSpot.extra.add(trackReference("hstr", "imgt", 0, 1));
		TS_ASSERT_EQUALS(load(wrongHotSpot, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		ObjectMovie tooShort;
		tooShort.extra.add(Atom("imtr", 1, Writer().tag("imgt").u16(0).data()));
		TS_ASSERT_EQUALS(load(tooShort, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrBadNodeData);

		ObjectMovie nowhere;
		nowhere.extra.add(trackReference("imtr", "imgt", 0, 1));
		nowhere.build();
		nowhere.movie.movie().tracks[1].references.clear();
		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(nowhere.movie, version));
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->loadNode(5, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	void testOnlyVersion2OfTheFormatIsRead() {
		static const struct {
			uint32 major;
			uint32 minor;
		} versions[] = {{1, 0}, {2, 1}, {3, 0}, {0, 2}};

		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			ObjectMovie fixture;
			fixture.spec.major = versions[i].major;
			fixture.spec.minor = versions[i].minor;
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, data), (int32)QuickTimeVr::kErrBadNodeData);
			TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion5_02, data), (int32)QuickTimeVr::kErrBadNodeData);
		}
	}

	void testAnObjectWithoutItsTrackFails() {
		ObjectMovie fixture;
		fixture.build();
		fixture.movie.movie().tracks[1].media.type = QuickTimeVrDataTest::fourCC("text");
		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(5, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The track of the object is the first of its kind, whether the track of the world refers to it
	// or not
	void testTheTrackOfTheObjectIsFoundByItsKind() {
		ObjectMovie fixture;
		fixture.withReference = false;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.columns, 16u);
	}

	// What the first format gives an object: a record in the user data, big endian
	static Bytes navigationRecord(uint32 version, uint32 columns, uint32 rows, uint32 frames, uint32 duration, uint32 mode, double scale,
		double minPan, double maxPan, double minTilt, double maxTilt, double defaultPan, double defaultTilt) {
		Writer w;
		w.u16(version).u16(columns).u16(rows).u16(0).u16(frames).u16(duration).u16(mode).u16(0);
		w.fixed(scale).fixed(minPan).fixed(maxPan).fixed(minTilt).fixed(maxTilt).fixed(defaultPan).fixed(defaultTilt).u32(0);
		return w.data();
	}

	// A movie of the first format with a navigation record: a video track of the pictures and one
	// that is not enabled for the hot spots
	static void buildOldObject(QuickTimeVrDataTest::Movie &movie, const Bytes &record, uint32 width = 320, uint32 height = 240) {
		uint images = movie.addTrack(1, "vide", true);
		movie.addDescription(images, QuickTimeVrDataTest::tileDescription("cvid", 160, 120));
		movie.addSample(images, Bytes(), 30);
		movie.addSample(images, Bytes(), 30);
		movie.movie().tracks[images].width = width << 16;
		movie.movie().tracks[images].height = height << 16;
		uint hotSpots = movie.addTrack(2, "vide", false);
		movie.addDescription(hotSpots, QuickTimeVrDataTest::tileDescription("smc ", 160, 120));
		movie.addSample(hotSpots, Bytes(), 30);

		movie.addUserData("NAVG", record);
		movie.addUserData("ctyp", Writer().tag("stna").data());
		movie.finish();
	}

	void testAnObjectOfTheFirstFormat() {
		QuickTimeVrDataTest::Movie movie(600);
		buildOldObject(movie, navigationRecord(1, 10, 7, 3, 20, 3, 128.0, 0.0, 360.0, -60.0, 60.0, 90.0, 10.0));

		QuickTime::Version version = QuickTime::kVersion3_0;
		int32 error = 0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::tryOpen(movie, version, error));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS((int)world->format(), (int)QuickTimeVr::kFormatObject1);
		TS_ASSERT_EQUALS(world->nodeCount(), 1u);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 1u);
		TS_ASSERT_EQUALS(world->nodeAt(0).id, 1u);
		TS_ASSERT_EQUALS(world->nodeAt(0).type, (uint32)QuickTimeVr::kNodeObject);
		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrNone);
		const QuickTimeVr::ObjectSample &sample = data.object;
		TS_ASSERT_EQUALS(sample.columns, 10u);
		TS_ASSERT_EQUALS(sample.rows, 7u);
		TS_ASSERT_EQUALS(sample.interface, 3);
		TS_ASSERT_EQUALS(sample.viewDuration, 60u);
		TS_ASSERT_EQUALS(sample.mouseMotionScale, 128.0f);
		TS_ASSERT_EQUALS(sample.minPan, QuickTimeVr::degreesToRadians(0.0f, false));
		TS_ASSERT_EQUALS(sample.maxPan, QuickTimeVr::degreesToRadians(360.0f, false));
		TS_ASSERT_EQUALS(sample.minTilt, QuickTimeVr::degreesToRadians(-60.0f, false));
		TS_ASSERT_EQUALS(sample.maxTilt, QuickTimeVr::degreesToRadians(60.0f, false));
		TS_ASSERT_EQUALS(sample.defaultPan, QuickTimeVr::degreesToRadians(90.0f, false));
		TS_ASSERT_EQUALS(sample.defaultTilt, QuickTimeVr::degreesToRadians(10.0f, false));
		TS_ASSERT_EQUALS(sample.viewStateCount, 1);
		TS_ASSERT_EQUALS(sample.defaultViewState, 1);
		TS_ASSERT_EQUALS(sample.mouseDownViewState, 1);
		TS_ASSERT_EQUALS(sample.frameRate, 1.0f);
		TS_ASSERT_EQUALS(sample.viewRate, 0.0f);
		TS_ASSERT_EQUALS(sample.animationSettings, (uint32)QuickTimeVr::kAnimateViewFrames);

		// pan wraps, tilt does not; zoom and translation are on; the joystick kind reverses both
		// controls
		const uint32 expected = QuickTimeVr::kWrapPan | QuickTimeVr::kCanZoom | QuickTimeVr::kTranslation | QuickTimeVr::kReverseHorizontal |
			QuickTimeVr::kReverseVertical;
		TS_ASSERT_EQUALS(sample.controlSettings, expected);

		// the field of view range is the one of the first format: 16 to 128 degrees, starting at
		// the widest
		TS_ASSERT_DELTA(sample.minFieldOfView, 0.2792527f, 0.000001f);
		TS_ASSERT_DELTA(sample.fieldOfView, 2.2340214f, 0.000001f);
		TS_ASSERT_EQUALS(sample.defaultFieldOfView, sample.fieldOfView);

		// the view is centred on the box of the pictures
		TS_ASSERT_EQUALS(sample.defaultCenterX, 160.0f);
		TS_ASSERT_EQUALS(sample.defaultCenterY, 120.0f);
		TS_ASSERT_EQUALS(sample.imageTrackId, 1u);
		TS_ASSERT_EQUALS(sample.hotSpotTrackId, 2u);
	}

	void testTheRangesOfAnOldObjectAreSortedAndTheDefaultsKept() {
		QuickTimeVrDataTest::Movie movie(600);
		buildOldObject(movie, navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 90.0, 10.0, 40.0, -40.0, 200.0, -70.0));

		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrNone);
		const QuickTimeVr::ObjectSample &sample = data.object;
		TS_ASSERT_EQUALS(sample.minPan, QuickTimeVr::degreesToRadians(10.0f, false));
		TS_ASSERT_EQUALS(sample.maxPan, QuickTimeVr::degreesToRadians(90.0f, false));
		TS_ASSERT_EQUALS(sample.minTilt, QuickTimeVr::degreesToRadians(-40.0f, false));
		TS_ASSERT_EQUALS(sample.maxTilt, QuickTimeVr::degreesToRadians(40.0f, false));

		// the defaults come into the ranges
		TS_ASSERT_EQUALS(sample.defaultPan, sample.maxPan);
		TS_ASSERT_EQUALS(sample.defaultTilt, sample.minTilt);

		// one frame in a view: no animation, a frame rate of 0, and the pan range is not a turn
		TS_ASSERT_EQUALS(sample.animationSettings, 0u);
		TS_ASSERT_EQUALS(sample.frameRate, 0.0f);
		TS_ASSERT_EQUALS(sample.controlSettings & QuickTimeVr::kWrapPan, 0u);
		TS_ASSERT_EQUALS(sample.controlSettings & QuickTimeVr::kReverseHorizontal, 0u);
	}

	// The centre of the pictures is rounded as the release rounds it: to the half before 5.02, down
	// from then on
	void testTheCentreOfAnOldObject() {
		QuickTimeVrDataTest::Movie older(600);
		buildOldObject(older, navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0), 321, 241);
		QuickTime::Version version = QuickTime::kVersion4_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(older, version));
		QuickTimeVr::NodeData data;
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.defaultCenterX, 160.5f);
		TS_ASSERT_EQUALS(data.object.defaultCenterY, 120.5f);

		QuickTimeVrDataTest::Movie newer(600);
		buildOldObject(newer, navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0), 321, 241);
		QuickTime::Version latest = QuickTime::kVersion5_02;
		Common::ScopedPtr<QuickTimeVr::World> latestWorld(QuickTimeVr::World::open(newer, latest));
		TS_ASSERT(latestWorld);
		if (!latestWorld)
			return;

		TS_ASSERT_EQUALS(latestWorld->loadNode(1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.object.defaultCenterX, 160.0f);
		TS_ASSERT_EQUALS(data.object.defaultCenterY, 120.0f);
	}

	void testAnOldObjectWithABadRecordFails() {
		QuickTime::Version version = QuickTime::kVersion3_0;

		// another version of the record: not read
		QuickTimeVrDataTest::Movie otherVersion(600);
		buildOldObject(otherVersion, navigationRecord(0, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0));
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(otherVersion, version));
		QuickTimeVr::NodeData data;
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrBadNodeData);

		// no column or no row
		QuickTimeVrDataTest::Movie noColumns(600);
		buildOldObject(noColumns, navigationRecord(1, 0, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0));
		world.reset(QuickTimeVr::World::open(noColumns, version));
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrBadNodeData);

		// a record that is cut short
		QuickTimeVrDataTest::Movie cut(600);
		Bytes record = navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0);
		record.resize(30);
		buildOldObject(cut, record);
		world.reset(QuickTimeVr::World::open(cut, version));
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrBadNodeData);

		// the item is not there: an object of the first format that is found by its 'ctyp' atom
		// alone has no record to read
		QuickTimeVrDataTest::Movie none(600);
		uint images = none.addTrack(1, "vide", true);
		none.addDescription(images, QuickTimeVrDataTest::tileDescription("cvid", 160, 120));
		none.addSample(images, Bytes(), 30);
		none.addUserData("ctyp", Writer().tag("stna").data());
		none.finish();
		world.reset(QuickTimeVr::World::open(none, version));
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->loadNode(1, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The releases that have a player for the object read it; the first one has none
	void testWhichReleasesReadAnOldObject() {
		static const struct {
			QuickTime::Version version;
			bool reads;
		} releases[] = {
			{QuickTime::kVersion1_1, false}, {QuickTime::kVersion2_01, true}, {QuickTime::kVersion2_12, true},
			{QuickTime::kVersion3_0, true}, {QuickTime::kVersion5_02, true}
		};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			QuickTimeVrDataTest::Movie movie(600);
			buildOldObject(movie, navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0));
			QuickTime::Version version = releases[i].version;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(movie, version));
			TS_ASSERT_EQUALS(world.get() != nullptr, releases[i].reads);
		}
	}

	// A video track that is not enabled holds the hot spots, and a movie with only such tracks has
	// no pictures
	void testAnOldObjectNeedsAnEnabledVideoTrack() {
		QuickTimeVrDataTest::Movie movie(600);
		uint hidden = movie.addTrack(1, "vide", false);
		movie.addDescription(hidden, QuickTimeVrDataTest::tileDescription("cvid", 160, 120));
		movie.addSample(hidden, Bytes(), 30);
		movie.addUserData("NAVG", navigationRecord(1, 4, 2, 1, 30, 1, 180.0, 0.0, 360.0, -40.0, 40.0, 0.0, 0.0));
		movie.finish();

		QuickTime::Version version = QuickTime::kVersion3_0;
		TS_ASSERT(QuickTimeVr::World::open(movie, version) == nullptr);
	}
};
