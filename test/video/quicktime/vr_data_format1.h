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

// The panoramas of the first file format: the nodes that the information atom of the track lists,
// the geometry in the sample description, the views, hot spots and links in the sample of every
// node.

#include <cxxtest/TestSuite.h>

#include "common/ptr.h"

#include "test/video/quicktime/vr_data_support.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataFormat1TestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrDataTest::Bytes Bytes;
	typedef QuickTimeVrDataTest::Writer Writer;

	static void put32(Bytes &bytes, uint32 offset, uint32 value) {
		bytes[offset] = (byte)(value >> 24);
		bytes[offset + 1] = (byte)(value >> 16);
		bytes[offset + 2] = (byte)(value >> 8);
		bytes[offset + 3] = (byte)value;
	}

	static void put16(Bytes &bytes, uint32 offset, uint32 value) {
		bytes[offset] = (byte)(value >> 8);
		bytes[offset + 1] = (byte)value;
	}

	static int32 fixed(double value) { return (int32)(value * 65536.0); }

	static Bytes chunk(const char *type, const Bytes &content) {
		Writer w;
		w.u32(content.size() + 8).tag(type).bytes(content);
		return w.data();
	}

	// The view atom of a node: 64 bytes whose angles are 16.16 numbers
	struct HeaderSpec {
		uint32 nodeId;
		double defaultPan, defaultTilt, defaultFov;
		double minPan, minTilt, minFov, maxPan, maxTilt, maxFov;
		uint32 nameOffset;
		uint32 size;

		HeaderSpec() : nodeId(1), defaultPan(0), defaultTilt(0), defaultFov(0), minPan(0), minTilt(0), minFov(0), maxPan(0), maxTilt(0), maxFov(0),
			nameOffset(0), size(64) {}

		Bytes chunkBytes() const {
			Writer w;
			w.u32(nodeId).fixed(defaultPan).fixed(defaultTilt).fixed(defaultFov);
			w.fixed(minPan).fixed(minTilt).fixed(minFov).fixed(maxPan).fixed(maxTilt).fixed(maxFov);
			w.zeros(8).u32(nameOffset).u32(0);
			Bytes content = w.data();
			Bytes result = chunk("pHdr", content);
			result.resize(size);
			return result;
		}
	};

	// The movie of one or more nodes. Tracks: 1 pictures, 2 half size pictures, 3 hot spot pictures
	// (not enabled), 4 the track of the panorama.
	struct OldPanorama {
		QuickTimeVrDataTest::Movie movie;
		Bytes description;           // what follows the 16 bytes of the header of the sample description
		Common::Array<Bytes> nodes;  // the sample of each node
		Bytes information;           // the 'STpn' atom of the generic header of the track, when there is one
		uint32 nodeDuration;
		uint16 tileWidth;
		uint16 tileHeight;
		uint32 tilesPerNode;

		OldPanorama() : movie(600), nodeDuration(600), tileWidth(64), tileHeight(48), tilesPerNode(2) {
			description.resize(136);
			put32(description, 20 - 16, 1);
			put32(description, 24 - 16, 2);
			put32(description, 52 - 16, 3);
			put32(description, 92 - 16, fixed(0.0));
			put32(description, 96 - 16, fixed(360.0));
			put32(description, 100 - 16, fixed(30.0));
			put32(description, 104 - 16, fixed(-30.0));
			put32(description, 116 - 16, 64);
			put32(description, 120 - 16, 96);
			put16(description, 130 - 16, 1);
			put16(description, 132 - 16, 2);
			put32(description, 136 - 16, 64);
			put32(description, 140 - 16, 96);
			put16(description, 146 - 16, 1);
			put16(description, 148 - 16, 2);
			nodes.push_back(HeaderSpec().chunkBytes());
		}

		void build(bool withHotSpotTrack = true) {
			uint images = movie.addTrack(1, "vide");
			movie.addDescription(images, QuickTimeVrDataTest::tileDescription("cvid", tileWidth, tileHeight));
			uint half = movie.addTrack(2, "vide");
			movie.addDescription(half, QuickTimeVrDataTest::tileDescription("cvid", tileWidth / 2, tileHeight / 2));
			uint hot = movie.addTrack(3, "vide", false);
			movie.addDescription(hot, QuickTimeVrDataTest::tileDescription("smc ", tileWidth, tileHeight));
			uint panorama = movie.addTrack(4, "STpn");
			movie.addDataDescription(panorama, "pano", description);

			for (uint node = 0; node < nodes.size(); node++) {
				for (uint32 tile = 0; tile < tilesPerNode; tile++) {
					movie.addSample(images, Bytes(), nodeDuration / tilesPerNode);
					movie.addSample(half, Bytes(), nodeDuration / tilesPerNode);
					if (withHotSpotTrack)
						movie.addSample(hot, Bytes(), nodeDuration / tilesPerNode);
				}

				movie.addSample(panorama, nodes[node], nodeDuration);
			}

			if (!information.empty())
				movie.addMediaInfoAtom(panorama, "STpn", information);

			movie.finish();
		}
	};

	// The information atom of the track: an atom 'pInf' with a name, the default node and the nodes
	// with their times
	static Bytes trackInformation(uint32 defaultNode, const uint32 *ids, const int32 *times, uint count) {
		Writer w;
		w.u32(56 + 8 * count).tag("pInf").pascal("Place", 32).u32(defaultNode).u32(0).zeros(6).u16(count);
		for (uint i = 0; i < count; i++)
			w.u32(ids[i]).i32(times[i]);

		return w.data();
	}

	// An entry of the hot spots, 56 bytes
	static Bytes hotSpotEntry(uint32 id, const char *type, uint32 link, double pan, double tilt, double fov, int16 top, int16 left, int16 bottom, int16 right,
		int32 cursor0, int32 cursor1, int32 cursor2, uint32 nameOffset) {
		Writer w;
		w.u16(id).u16(0).tag(type).u32(link).fixed(pan).fixed(tilt).fixed(fov);
		w.u16((uint16)top).u16((uint16)left).u16((uint16)bottom).u16((uint16)right);
		w.i32(cursor0).i32(cursor1).i32(cursor2).u32(0).u32(nameOffset).u32(0);
		return w.data();
	}

	// An entry of the links, 56 bytes
	static Bytes linkEntry(uint32 id, uint32 toNode, double pan, double tilt, double fov) {
		Writer w;
		w.u16(id).zeros(10).u32(toNode).zeros(12).fixed(pan).fixed(tilt).fixed(fov).zeros(16);
		return w.data();
	}

	static Bytes entries(const char *type, const Common::Array<Bytes> &list) {
		Writer w;
		w.u16(0).u16(list.size());
		for (uint i = 0; i < list.size(); i++)
			w.bytes(list[i]);

		return chunk(type, w.data());
	}

	static Bytes join(const Bytes &a, const Bytes &b) {
		Writer w;
		w.bytes(a).bytes(b);
		return w.data();
	}

	static int32 load(OldPanorama &fixture, QuickTime::Version version, uint32 id, QuickTimeVr::NodeData &data) {
		fixture.build();

		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		if (!world)
			return QuickTimeVr::kErrBadNodeData;

		return world->loadNode(id, data);
	}

	static float radians(float degrees, QuickTime::Version version) {
		return QuickTimeVr::degreesToRadians(degrees, version >= QuickTime::kVersion5_02);
	}

public:
	// Without the information atom the movie is one node, whose id is 1
	void testOneNodeWithoutTheInformationAtom() {
		OldPanorama fixture;
		fixture.build();
		QuickTime::Version version = QuickTime::kVersion3_0;
		int32 error = 1;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::tryOpen(fixture.movie, version, error));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(error, (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS((int)world->format(), (int)QuickTimeVr::kFormatPanorama1);
		TS_ASSERT_EQUALS(world->nodeCount(), 1u);
		TS_ASSERT_EQUALS(world->nodeAt(0).id, 1u);
		TS_ASSERT_EQUALS(world->nodeAt(0).type, (uint32)QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 1u);
		TS_ASSERT(!world->imaging(QuickTimeVr::kImagingStatic).present);
	}

	// The nodes follow each other in the order of their times, whatever the order of the list; they
	// take the times of the samples in turn
	void testTheNodesAreInTheOrderOfTheirTimes() {
		OldPanorama fixture;
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		static const uint32 ids[] = {5, 3, 9};
		static const int32 times[] = {600, 0, 1200};
		fixture.information = trackInformation(9, ids, times, 3);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeCount(), 3u);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 9u);
		TS_ASSERT_EQUALS(world->nodeAt(0).id, 3u);
		TS_ASSERT_EQUALS(world->nodeAt(1).id, 5u);
		TS_ASSERT_EQUALS(world->nodeAt(2).id, 9u);
		TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);
		TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 600);
		TS_ASSERT_EQUALS(world->nodeAt(2).startTime, 1200);
	}

	// A node with a time below 0 is not a node, and an id of 0 is 9999
	void testNodesWithoutAnIdOrATime() {
		OldPanorama fixture;
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		static const uint32 ids[] = {0, 7, 8};
		static const int32 times[] = {0, -1, 600};
		fixture.information = trackInformation(0, ids, times, 3);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeCount(), 2u);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 9999u);
		TS_ASSERT_EQUALS(world->nodeAt(0).id, 9999u);
		TS_ASSERT_EQUALS(world->nodeAt(1).id, 8u);
		TS_ASSERT(world->findNode(7) == nullptr);
	}

	void testNodesWithTheSameTimeKeepTheirOrder() {
		OldPanorama fixture;
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		static const uint32 ids[] = {4, 2};
		static const int32 times[] = {0, 0};
		fixture.information = trackInformation(2, ids, times, 2);
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion2_12;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeAt(0).id, 4u);
		TS_ASSERT_EQUALS(world->nodeAt(1).id, 2u);
	}

	void testAListThatIsCutShort() {
		OldPanorama fixture;
		static const uint32 ids[] = {1, 2, 3};
		static const int32 times[] = {0, 600, 1200};
		fixture.information = trackInformation(1, ids, times, 3);
		fixture.information.resize(56 + 8 * 2 + 3);
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		fixture.build();

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
		TS_ASSERT(world);
		if (world)
			TS_ASSERT_EQUALS(world->nodeCount(), 2u);
	}

	// The geometry that all the nodes share, and the images of the node at its time
	void testTheGeometryOfAPanorama() {
		OldPanorama fixture;
		fixture.nodes.push_back(HeaderSpec().chunkBytes());
		static const uint32 ids[] = {1, 2};
		static const int32 times[] = {0, 600};
		fixture.information = trackInformation(1, ids, times, 2);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, 2, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::PanoramaSample &sample = data.panorama;
		TS_ASSERT_EQUALS(sample.minPan, radians(0.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.maxPan, radians(360.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.minTilt, radians(-30.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.maxTilt, radians(30.0f, QuickTime::kVersion3_0));

		// the field of view comes from the tilt, and the node starts looking at the middle
		TS_ASSERT_EQUALS(sample.maxFieldOfView, radians(60.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.minFieldOfView, radians((float)(60.0 * (double)0.05f), QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.defaultFieldOfView, radians((float)(60.0 * (double)0.75f), QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.defaultPan, 0.0f);
		TS_ASSERT_EQUALS(sample.defaultTilt, 0.0f);
		TS_ASSERT_EQUALS(sample.constraintMask, 0);
		TS_ASSERT(!sample.cubic);

		// the tiles of the second node are the ones from the second sample on
		TS_ASSERT_EQUALS(sample.scene.trackId, 1u);
		TS_ASSERT_EQUALS(sample.scene.firstSample, 2u);
		TS_ASSERT_EQUALS(sample.scene.imageWidth, 64u);
		TS_ASSERT_EQUALS(sample.scene.imageHeight, 96u);
		TS_ASSERT_EQUALS(sample.scene.tileWidth, 64);
		TS_ASSERT_EQUALS(sample.scene.tileHeight, 48);
		TS_ASSERT_EQUALS(sample.scene.tilesAcross, 1);
		TS_ASSERT_EQUALS(sample.scene.tilesDown, 2);
		TS_ASSERT(sample.scene.verticalLayout);
		TS_ASSERT_EQUALS(sample.hotSpots.trackId, 3u);
		TS_ASSERT_EQUALS(sample.hotSpots.firstSample, 2u);
		TS_ASSERT_EQUALS(sample.hotSpots.tilesDown, 2);
	}

	// 5.02 gives the panoramas of the first format the type of a cylinder that is stored turned
	void testThePanoramaTypeOfAnOldPanorama() {
		OldPanorama later;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(later, QuickTime::kVersion5_02, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.panoramaType, (uint32)MKTAG('v', 'c', 'y', 'l'));

		OldPanorama earlier;
		TS_ASSERT_EQUALS(load(earlier, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.panoramaType, 0u);
	}

	// The tilt that the description gives backwards is swapped, and a panorama that spans more than
	// 180 degrees of tilt is refused
	void testTheTiltOfTheDescription() {
		OldPanorama swapped;
		put32(swapped.description, 100 - 16, fixed(-20.0));
		put32(swapped.description, 104 - 16, fixed(40.0));
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(swapped, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.minTilt, radians(-20.0f, QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(data.panorama.maxTilt, radians(40.0f, QuickTime::kVersion4_12));

		OldPanorama exact;
		put32(exact.description, 100 - 16, fixed(90.0));
		put32(exact.description, 104 - 16, fixed(-90.0));
		TS_ASSERT_EQUALS(load(exact, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);

		OldPanorama toomuch;
		put32(toomuch.description, 100 - 16, fixed(90.5));
		put32(toomuch.description, 104 - 16, fixed(-90.0));
		TS_ASSERT_EQUALS(load(toomuch, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	void testADescriptionThatIsDamagedFailsTheNode() {
		QuickTimeVr::NodeData data;

		OldPanorama noSize;
		put32(noSize.description, 116 - 16, 0);
		TS_ASSERT_EQUALS(load(noSize, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);

		OldPanorama noFrames;
		put16(noFrames.description, 132 - 16, 0);
		TS_ASSERT_EQUALS(load(noFrames, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);

		OldPanorama noPictures;
		put32(noPictures.description, 20 - 16, 9);
		TS_ASSERT_EQUALS(load(noPictures, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);

		OldPanorama tooShort;
		tooShort.description.resize(100);
		TS_ASSERT_EQUALS(load(tooShort, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	// The view of the node: where it starts and which ranges it narrows
	void testTheViewOfANode() {
		OldPanorama fixture;
		HeaderSpec header;
		header.defaultPan = 45.0;
		header.defaultTilt = 5.0;
		header.defaultFov = 40.0;
		header.minPan = 10.0;
		header.maxPan = 100.0;
		header.minTilt = -10.0;
		header.maxTilt = 12.0;
		header.minFov = 8.0;
		header.maxFov = 50.0;
		fixture.nodes[0] = header.chunkBytes();
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);

		const QuickTimeVr::PanoramaSample &sample = data.panorama;
		TS_ASSERT_EQUALS(sample.defaultPan, radians(45.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.defaultTilt, radians(5.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.defaultFieldOfView, radians(40.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMask, 7);
		TS_ASSERT_EQUALS(sample.constraintMin[0], radians(10.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMax[0], radians(100.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMin[1], radians(-10.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMax[1], radians(12.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMin[2], radians(8.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.constraintMax[2], radians(50.0f, QuickTime::kVersion3_0));

		// the ranges of the sample are those of the description
		TS_ASSERT_EQUALS(sample.minTilt, radians(-30.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(sample.maxTilt, radians(30.0f, QuickTime::kVersion3_0));
	}

	// A range of which only some limits are given still narrows its axis; the others stay the range
	// of the sample
	void testOnlyTheRangesThatTheNodeGivesNarrowTheLimits() {
		OldPanorama fixture;
		HeaderSpec header;
		header.minTilt = -5.0;
		header.maxTilt = 15.0;
		fixture.nodes[0] = header.chunkBytes();
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.constraintMask, 2);
		TS_ASSERT_EQUALS(data.panorama.constraintMin[0], data.panorama.minPan);
		TS_ASSERT_EQUALS(data.panorama.constraintMax[0], data.panorama.maxPan);
		TS_ASSERT_EQUALS(data.panorama.constraintMin[1], radians(-5.0f, QuickTime::kVersion4_12));
		TS_ASSERT_EQUALS(data.panorama.constraintMax[1], radians(15.0f, QuickTime::kVersion4_12));
	}

	// A field of view limit that has no end is worked out from numbers that mean nothing, as the
	// original works it out: it is tiny
	void testAFieldOfViewLimitWithoutAnEnd() {
		OldPanorama fixture;
		HeaderSpec header;
		header.minFov = 20.0;
		fixture.nodes[0] = header.chunkBytes();
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.constraintMask, 4);
		TS_ASSERT_EQUALS(data.panorama.constraintMin[2], radians(20.0f, QuickTime::kVersion4_12));
		TS_ASSERT_DELTA(data.panorama.constraintMax[2], 0.0f, 0.000001f);
	}

	// The default field of view that the node does not give is made from the largest of the
	// description, byte swapped: with a largest of 0 it is 0
	void testTheDefaultFieldOfViewOfANodeThatGivesNone() {
		OldPanorama zero;
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(zero, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.defaultFieldOfView, radians((float)(60.0 * (double)0.75f), QuickTime::kVersion3_0));

		// with a largest that is not 0 the product is a number so small that the default falls to
		// the smallest field of view
		OldPanorama given;
		put32(given.description, 112 - 16, fixed(60.0));
		TS_ASSERT_EQUALS(load(given, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.maxFieldOfView, radians(60.0f, QuickTime::kVersion3_0));
		TS_ASSERT_EQUALS(data.panorama.defaultFieldOfView, data.panorama.minFieldOfView);
	}

	void testAViewAtomThatIsTooShortFailsTheNode() {
		OldPanorama fixture;
		HeaderSpec header;
		header.size = 40;
		fixture.nodes[0] = header.chunkBytes();
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrBadNodeData);
	}

	void testANodeWithoutAViewAtomStartsInTheMiddle() {
		OldPanorama fixture;
		fixture.nodes[0] = Bytes();
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.defaultPan, 0.0f);
		TS_ASSERT_EQUALS(data.panorama.constraintMask, 0);
		TS_ASSERT(data.hotSpots.empty());
	}

	// Hot spots, the links that they refer to, and the strings of their names
	Bytes sampleWithHotSpots(uint32 nameOffsetOfNode) {
		Writer nameBytes;
		nameBytes.u8(0).pascal("Hall", 5).pascal("The Door", 9).pascal("Window", 7);

		// offsets from the start of the chunk: its 8 bytes of header, then a zero byte, then the
		// nameBytes
		Common::Array<Bytes> spots;
		spots.push_back(hotSpotEntry(10, "link", 3, 12.5, -3.0, 40.0, 20, 30, 120, 230, 130, 131, 132, 14));
		spots.push_back(hotSpotEntry(11, "navg", 4, 0.0, 0.0, 0.0, 1, 2, 3, 4, 0, 0, 0, 0));
		spots.push_back(hotSpotEntry(12, "link", 77, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 0, 23));
		spots.push_back(hotSpotEntry(13, "link", 5, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 0, 0));

		Common::Array<Bytes> links;
		links.push_back(linkEntry(3, 2, 270.0, -5.0, 0.0));
		links.push_back(linkEntry(5, 0, 90.0, 10.0, 35.0));

		HeaderSpec header;
		header.nameOffset = nameOffsetOfNode;
		Bytes sample = header.chunkBytes();
		sample = join(sample, entries("pHot", spots));
		sample = join(sample, entries("pLnk", links));
		return join(sample, chunk("strT", nameBytes.data()));
	}

	void testTheHotSpotsAndTheirLinks() {
		OldPanorama fixture;
		fixture.nodes[0] = sampleWithHotSpots(9);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 4u);
		if (data.hotSpots.size() != 4)
			return;

		// the library of the second format lists them the other way round: the last one of the file
		// is the first
		TS_ASSERT_EQUALS(data.hotSpots[0].id, 13u);
		TS_ASSERT_EQUALS(data.hotSpots[1].id, 12u);
		TS_ASSERT_EQUALS(data.hotSpots[2].id, 11u);
		const QuickTimeVr::HotSpot &door = data.hotSpots[3];
		TS_ASSERT_EQUALS(door.id, 10u);
		TS_ASSERT_EQUALS(door.type, (uint32)QuickTimeVr::kHotSpotLink);
		TS_ASSERT(door.bounds == Common::Rect(30, 20, 230, 120));
		TS_ASSERT_EQUALS(door.cursorIds[0], 130);
		TS_ASSERT_EQUALS(door.cursorIds[1], 131);
		TS_ASSERT_EQUALS(door.cursorIds[2], 132);
		TS_ASSERT_EQUALS(door.bestPan, QuickTimeVr::degreesToRadians(12.5f, false));
		TS_ASSERT_EQUALS(door.bestTilt, QuickTimeVr::degreesToRadians(-3.0f, false));
		TS_ASSERT_EQUALS(door.bestFieldOfView, QuickTimeVr::degreesToRadians(40.0f, false));

		// the link: node 2, the view that it gives; no field of view in the record, so it keeps the
		// one of the view and sets it
		TS_ASSERT_EQUALS(door.link.nodeId, 2u);
		TS_ASSERT_EQUALS(door.link.validMask, 7u);
		TS_ASSERT_EQUALS(door.link.pan, QuickTimeVr::linkDegreesToRadians(270.0f, false));
		TS_ASSERT_EQUALS(door.link.tilt, QuickTimeVr::linkDegreesToRadians(-5.0f, false));
		TS_ASSERT_EQUALS(door.link.fieldOfView, 0.0f);

		// a hot spot of another kind has no link; one whose link is not in the list goes nowhere
		TS_ASSERT_EQUALS(data.hotSpots[2].type, (uint32)QuickTimeVr::kHotSpotNavigation);
		TS_ASSERT_EQUALS(data.hotSpots[2].link.nodeId, 0u);
		TS_ASSERT_EQUALS(data.hotSpots[1].link.nodeId, 0u);

		// a link to the node 0 goes to the node 9999, with a field of view of its own
		TS_ASSERT_EQUALS(data.hotSpots[0].link.nodeId, 9999u);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.validMask, 7u);
		TS_ASSERT_EQUALS(data.hotSpots[0].link.fieldOfView, QuickTimeVr::linkDegreesToRadians(35.0f, false));
	}

	// The earlier releases list the hot spots as the file does
	void testTheOrderOfTheHotSpotsDependsOnTheRelease() {
		OldPanorama earlier;
		earlier.nodes[0] = sampleWithHotSpots(9);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(earlier, QuickTime::kVersion2_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 4u);
		if (data.hotSpots.size() != 4)
			return;

		for (uint i = 0; i < 4; i++)
			TS_ASSERT_EQUALS(data.hotSpots[i].id, 10 + i);

		// the sides of a hot spot that crosses the seam are as the file has them
		OldPanorama wrapping;
		Common::Array<Bytes> spots;
		spots.push_back(hotSpotEntry(7, "undf", 0, 0.0, 0.0, 0.0, 51, 2260, 460, 618, 0, 0, 0, 0));
		wrapping.nodes[0] = join(HeaderSpec().chunkBytes(), entries("pHot", spots));
		TS_ASSERT_EQUALS(load(wrapping, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
		if (data.hotSpots.empty())
			return;

		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.left, 2260);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.right, 618);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.top, 51);
		TS_ASSERT_EQUALS(data.hotSpots[0].bounds.bottom, 460);
	}

	// The library of the second format drops the names of the hot spots of a movie of the first;
	// the older releases keep them. The node is named in both.
	void testTheNamesOfTheHotSpotsDependOnTheRelease() {
		OldPanorama later;
		later.nodes[0] = sampleWithHotSpots(9);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(later, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.name, "Hall");
		TS_ASSERT(data.hotSpots[0].name.empty());
		TS_ASSERT(data.hotSpots[2].name.empty());

		OldPanorama earlier;
		earlier.nodes[0] = sampleWithHotSpots(9);
		TS_ASSERT_EQUALS(load(earlier, QuickTime::kVersion2_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.name, "Hall");
		TS_ASSERT_EQUALS(data.hotSpots[0].name, "The Door");
		TS_ASSERT_EQUALS(data.hotSpots[2].name, "Window");
		TS_ASSERT(data.hotSpots[1].name.empty());
	}

	void testANameOutsideTheTable() {
		OldPanorama fixture;
		fixture.nodes[0] = sampleWithHotSpots(900);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion3_0, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(data.name.empty());
	}

	// The 2.12 release reads this format with its own player: the world is the same, the movie is
	// read for that release
	void testWhichReleasesReadAnOldPanorama() {
		static const struct {
			QuickTime::Version version;
			bool reads;
		} releases[] = {
			{QuickTime::kVersion1_1, false}, {QuickTime::kVersion2_01, false}, {QuickTime::kVersion2_12, true}, {QuickTime::kVersion3_0, true},
			{QuickTime::kVersion4_12, true}, {QuickTime::kVersion5_02, true}
		};

		for (uint i = 0; i < ARRAYSIZE(releases); i++) {
			OldPanorama fixture;
			fixture.build();
			QuickTime::Version version = releases[i].version;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(fixture.movie, version));
			TS_ASSERT_EQUALS(world.get() != nullptr, releases[i].reads);
		}
	}

	void testALinkCountThatDoesNotFitTheChunkIsCut() {
		OldPanorama fixture;
		Common::Array<Bytes> spots;
		spots.push_back(hotSpotEntry(10, "link", 3, 0.0, 0.0, 0.0, 0, 0, 0, 0, 0, 0, 0, 0));
		Bytes hotSpots = entries("pHot", spots);
		hotSpots[11] = 9;
		fixture.nodes[0] = join(HeaderSpec().chunkBytes(), hotSpots);
		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(load(fixture, QuickTime::kVersion4_12, 1, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.hotSpots.size(), 1u);
	}
};
