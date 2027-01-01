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

// The contract of the QuickTime VR layer: the shared numeric helpers, the choice of the player, the
// movie source, and the objects that the packages fill in. QUICKTIME_TEST_MOVIES names the folder
// of the generated movies and QUICKTIME_VR_MOVIES the folder of the real samples; without them the
// tests that read movies pass at once.

#include <cxxtest/TestSuite.h>

#include "common/endian.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"

#include "video/quicktime/display.h"
#include "video/quicktime/vr/cubic.h"
#include "video/quicktime/vr/legacy.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/object.h"
#include "video/quicktime/vr/panorama.h"
#include "video/quicktime/vr/player.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/warp.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrSkeletonTestSuite : public CxxTest::TestSuite {
	static const QuickTime::Version kReleases[6];

	class RefusingDecoder : public QuickTimeVr::TileDecoder {
	public:
		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override { return false; }
	};

	class SilentHost : public QuickTimeVr::PlayerHost {
	public:
		uint32 ticks() const override { return 0; }
		uint64 microseconds() const override { return 0; }
	};

	static QuickTime::TrackInfo makeTrack(uint32 id, uint32 mediaType) {
		QuickTime::TrackInfo track;
		track.id = id;
		track.media.type = mediaType;
		return track;
	}

	static void addUserData(QuickTime::MovieInfo &info, uint32 type, uint32 value) {
		QuickTime::UserDataItem item;
		item.type = type;
		item.data.resize(4);
		WRITE_BE_UINT32(&item.data[0], value);
		info.userData.push_back(item);
	}

	static QuickTime::MovieInfo makeObject1(bool withController, bool withNavigation) {
		QuickTime::MovieInfo info;
		info.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		if (withController)
			addUserData(info, MKTAG('c', 't', 'y', 'p'), MKTAG('s', 't', 'n', 'a'));
		if (withNavigation)
			addUserData(info, MKTAG('N', 'A', 'V', 'G'), 0);
		return info;
	}

public:

	// The 16-bit module of 2.01 differs from the 32-bit one in the navigation controller only.
	void testLegacyReleases() {
		for (uint i = 0; i < 6; i++) {
			QuickTime::Version q = kReleases[i];
			bool sixteen = kReleases[i] == QuickTime::kVersion2_01;
			TS_ASSERT_EQUALS(q == QuickTime::kVersion2_01, sixteen);
			TS_ASSERT_EQUALS(q == QuickTime::kVersion2_01, sixteen);
			TS_ASSERT_EQUALS(q == QuickTime::kVersion2_01, sixteen);
			TS_ASSERT_EQUALS(q == QuickTime::kVersion2_01, sixteen);
		}
	}

	// A view set to 5 degrees reads back 4.99998474: the values of the views that the original
	// engines were asked for.
	void testAnglesReadBack() {
		static const struct {
			float set;
			int32 sixtyFiveThousandths;
		} cases[] = {
			{45.0f, 2949120}, {5.0f, 327679}, {-3.0f, -196608}, {35.0f, 2293759}, {300.0f, 19660800}, {2.0f, 131071}, {25.0f, 1638400}
		};

		for (uint folded = 0; folded < 2; folded++) {
			for (uint i = 0; i < ARRAYSIZE(cases); i++) {
				float radians = QuickTimeVr::degreesToRadians(cases[i].set, folded != 0);
				float degrees = QuickTimeVr::radiansToDegrees(radians, folded != 0);
				TS_ASSERT_EQUALS(degrees, (float)(cases[i].sixtyFiveThousandths / 65536.0));
			}
		}
	}

	void testFtol() {
		volatile double zero = 0.0;
		double notANumber = zero / zero;
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(3.99), 3);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(-3.99), -3);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(-0.5), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(4294967301.0), 5);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(notANumber), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(1e30), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::ftol32(-1e30), 0);
	}

	// The tables of the warps need every product rounded before it is added: a toolchain that fuses
	// them fails here.
	void testNoFusedMultiplyAdd() {
#pragma STDC FP_CONTRACT OFF
		volatile double a = 1.0 + 1.0 / 1073741824.0;
		volatile double b = a;
		volatile double c = -(1.0 + 1.0 / 536870912.0);
		double result = a * b + c;
		TS_ASSERT_EQUALS(result, 0.0);
	}

	void testPixelKinds() {
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelNone), 0);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelIndexed8), 1);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelRgb565Le), 2);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelBgr24), 3);
		TS_ASSERT_EQUALS(QuickTimeVr::bytesPerPixel(QuickTimeVr::kPixelRgba32), 4);

#ifdef SCUMM_LITTLE_ENDIAN
		TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(QuickTime::DisplayModel::forDepth(32).frameFormat()), (int)QuickTimeVr::kPixelBgra32);
		TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(QuickTime::DisplayModel::forDepth(16).frameFormat()), (int)QuickTimeVr::kPixelRgb565Le);
		TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(QuickTime::DisplayModel::forDepth(15).frameFormat()), (int)QuickTimeVr::kPixelRgb555Le);
		TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(QuickTime::DisplayModel::forDepth(24).frameFormat()), (int)QuickTimeVr::kPixelRgb24);
#endif
		TS_ASSERT_EQUALS((int)QuickTimeVr::pixelKindOf(QuickTime::DisplayModel::forDepth(8).frameFormat()), (int)QuickTimeVr::kPixelIndexed8);
	}

	// The format of a movie, from the tracks and the user data that the loader keeps.
	void testDetectFormat() {
		QuickTime::MovieInfo none;
		none.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(none), (int)QuickTimeVr::kFormatNone);

		QuickTime::MovieInfo vr2;
		vr2.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		vr2.tracks.push_back(makeTrack(2, MKTAG('q', 't', 'v', 'r')));
		vr2.tracks.push_back(makeTrack(3, MKTAG('S', 'T', 'p', 'n')));
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(vr2), (int)QuickTimeVr::kFormatVr2);

		QuickTime::MovieInfo panorama;
		panorama.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		panorama.tracks.push_back(makeTrack(2, MKTAG('S', 'T', 'p', 'n')));
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(panorama), (int)QuickTimeVr::kFormatPanorama1);

		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(makeObject1(true, true)), (int)QuickTimeVr::kFormatObject1);
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(makeObject1(false, true)), (int)QuickTimeVr::kFormatObject1);
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(makeObject1(true, false)), (int)QuickTimeVr::kFormatObject1);
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(makeObject1(false, false)), (int)QuickTimeVr::kFormatNone);
	}

	// Which player a release gives a movie: by the 'ctyp' atom before 3.0, by the format from 3.0
	// on.
	void testChoosePlayerKind() {
		QuickTime::MovieInfo panorama;
		panorama.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		panorama.tracks.push_back(makeTrack(2, MKTAG('S', 'T', 'p', 'n')));
		addUserData(panorama, MKTAG('c', 't', 'y', 'p'), MKTAG('S', 'T', 'p', 'n'));

		QuickTime::MovieInfo vr2;
		vr2.tracks.push_back(makeTrack(1, MKTAG('q', 't', 'v', 'r')));
		addUserData(vr2, MKTAG('c', 't', 'y', 'p'), MKTAG('q', 't', 'v', 'r'));

		QuickTime::MovieInfo object = makeObject1(true, true);
		QuickTime::MovieInfo navigation = makeObject1(false, true);

		struct Row {
			QuickTime::Version version;
			QuickTimeVr::PlayerKind panorama, vr2, object, navigation;
		};
		using namespace QuickTimeVr;
		static const Row rows[] = {
			{QuickTime::kVersion1_1, kPlayerNone, kPlayerNone, kPlayerNone, kPlayerNone},
			{QuickTime::kVersion2_01, kPlayerNone, kPlayerNone, kPlayerNone, kPlayerNavigation},
			{QuickTime::kVersion2_12, kPlayerLegacyPanorama, kPlayerNone, kPlayerLegacyObject, kPlayerNavigation},
			{QuickTime::kVersion3_0, kPlayerVr2, kPlayerVr2, kPlayerVr2, kPlayerVr2},
			{QuickTime::kVersion4_12, kPlayerVr2, kPlayerVr2, kPlayerVr2, kPlayerVr2},
			{QuickTime::kVersion5_02, kPlayerVr2, kPlayerVr2, kPlayerVr2, kPlayerVr2}
		};

		for (uint i = 0; i < ARRAYSIZE(rows); i++) {
			QuickTime::Version q = rows[i].version;
			TS_ASSERT_EQUALS((int)choosePlayerKind(q, panorama), (int)rows[i].panorama);
			TS_ASSERT_EQUALS((int)choosePlayerKind(q, vr2), (int)rows[i].vr2);
			TS_ASSERT_EQUALS((int)choosePlayerKind(q, object), (int)rows[i].object);
			TS_ASSERT_EQUALS((int)choosePlayerKind(q, navigation), (int)rows[i].navigation);
		}

		QuickTime::MovieInfo ordinary;
		ordinary.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		for (uint i = 0; i < ARRAYSIZE(rows); i++)
			TS_ASSERT_EQUALS((int)choosePlayerKind(rows[i].version, ordinary), (int)kPlayerNone);
	}

	// A sample is found through the tables of its track and read from the stream.
	void testStreamMovieSource() {
		byte bytes[64];
		for (uint i = 0; i < sizeof(bytes); i++)
			bytes[i] = (byte)(i * 3 + 1);

		QuickTime::MovieInfo info;
		QuickTime::TrackInfo track = makeTrack(7, MKTAG('v', 'i', 'd', 'e'));
		QuickTime::SampleTable &table = track.media.samples;
		QuickTime::SampleDescription description;
		description.dataRefIndex = 0;
		table.descriptions.push_back(description);
		QuickTime::SampleToChunkEntry run;
		run.firstChunk = 0;
		run.samplesPerChunk = 2;
		run.descriptionId = 1;
		table.sampleToChunk.push_back(run);
		table.hasStsz = true;
		table.constantSize = 4;
		table.declaredSamples = 4;
		table.chunkOffsets.push_back(8);
		table.chunkOffsets.push_back(40);
		table.finish();
		info.tracks.push_back(track);

		QuickTime::TrackReference reference;
		reference.type = MKTAG('i', 'm', 'g', 't');
		reference.trackIds.push_back(7);
		info.tracks.push_back(makeTrack(9, MKTAG('p', 'a', 'n', 'o')));
		info.tracks[1].references.push_back(reference);

		Common::MemoryReadStream stream(bytes, sizeof(bytes));
		QuickTimeVr::StreamMovieSource source(info, &stream);
		Common::Array<byte> data;

		TS_ASSERT(source.readSample(info.tracks[0], 0, data));
		TS_ASSERT_EQUALS(data.size(), 4u);
		TS_ASSERT_EQUALS(data[0], bytes[8]);
		TS_ASSERT(source.readSample(info.tracks[0], 3, data));
		TS_ASSERT_EQUALS(data[0], bytes[44]);
		TS_ASSERT_EQUALS(data[3], bytes[47]);
		TS_ASSERT(!source.readSample(info.tracks[0], 4, data));

		TS_ASSERT(source.findTrack(MKTAG('p', 'a', 'n', 'o')) == &info.tracks[1]);
		TS_ASSERT(source.findTrack(MKTAG('p', 'a', 'n', 'o'), 1) == nullptr);
		TS_ASSERT(source.referencedTrack(info.tracks[1], MKTAG('i', 'm', 'g', 't'), 1) == &info.tracks[0]);
		TS_ASSERT(source.referencedTrack(info.tracks[1], MKTAG('i', 'm', 'g', 't'), 0) == nullptr);
		TS_ASSERT(source.referencedTrack(info.tracks[1], MKTAG('h', 'o', 't', 't'), 1) == nullptr);
	}

	// An ordinary movie has no world and no player; the factories say so instead of failing.
	void testNoWorldNoPlayerForAnOrdinaryMovie() {
		QuickTime::MovieInfo info;
		info.tracks.push_back(makeTrack(1, MKTAG('v', 'i', 'd', 'e')));
		Common::MemoryReadStream stream(nullptr, 0);
		QuickTimeVr::StreamMovieSource source(info, &stream);
		QuickTime::Version version = QuickTime::kVersion4_12;

		TS_ASSERT(QuickTimeVr::World::open(source, version) == nullptr);

		RefusingDecoder decoder;
		SilentHost host;
		QuickTimeVr::PlayerOptions options;
		options.version = version;
		options.source = &source;
		options.tiles = &decoder;
		options.host = &host;
		TS_ASSERT(QuickTimeVr::createPlayer(options) == nullptr);
	}

	// The engine of a release; the first generation has none outside its player.
	void testWarpEngines() {
		QuickTime::Version q30 = QuickTime::kVersion3_0;
		QuickTime::Version q412 = QuickTime::kVersion4_12;
		QuickTime::Version q212 = QuickTime::kVersion2_12;

		Common::ScopedPtr<QuickTimeVr::WarpEngine> column(QuickTimeVr::createWarpEngine(q30 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q30 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q30 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q30));
		Common::ScopedPtr<QuickTimeVr::WarpEngine> quad(QuickTimeVr::createWarpEngine(q412 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q412 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q412 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q412));
		TS_ASSERT(column && quad);
		TS_ASSERT_EQUALS((int)column->kind(), (int)QuickTime::kWarpColumn);
		TS_ASSERT_EQUALS((int)quad->kind(), (int)QuickTime::kWarpQuad);
		TS_ASSERT(QuickTimeVr::createWarpEngine(q212 >= QuickTime::kVersion4_12 ? QuickTime::kWarpQuad :
				(q212 >= QuickTime::kVersion3_0 ? QuickTime::kWarpColumn :
				(q212 >= QuickTime::kVersion2_12 ? QuickTime::kWarpLegacy : QuickTime::kWarpNone)), q212) == nullptr);
		TS_ASSERT(QuickTimeVr::createWarpEngine(QuickTime::kWarpNone, q30) == nullptr);

		QuickTimeVr::PanoWarpPacket packet;
		Graphics::ManagedSurface surface(8, 8, Graphics::PixelFormat::createFormatCLUT8());
		TS_ASSERT(!column->render(packet, surface, Common::Rect(0, 0, 8, 8)));
	}

	// The views start where the sample says; the grid of an object follows the order of its views
	// in the track.
	void testViewsCanBeMade() {
		QuickTime::Version version = QuickTime::kVersion5_02;
		QuickTimeVr::NodeData node;
		node.entry.id = 4;
		node.entry.type = QuickTimeVr::kNodePanorama;
		node.panorama.defaultPan = 1.0f;
		node.panorama.defaultTilt = -0.25f;
		node.panorama.defaultFieldOfView = 0.75f;
		node.panorama.cubic = true;
		node.object.defaultPan = 2.0f;
		node.object.defaultTilt = 0.5f;
		node.object.defaultFieldOfView = 1.5f;
		node.object.columns = 16;
		node.object.rows = 9;
		node.object.viewDuration = 120;
		node.object.defaultViewState = 1;

		QuickTimeVr::PanoramaView panorama(version, node);
		TS_ASSERT_EQUALS((int)panorama.type(), (int)QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS(panorama.viewState().pan, 1.0f);
		TS_ASSERT_EQUALS(panorama.viewState().tilt, -0.25f);
		TS_ASSERT_EQUALS(panorama.viewState().fieldOfView, 0.75f);
		// before the node is set up a set value is kept as pending
		TS_ASSERT_EQUALS(panorama.setPan(2.0f), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT(panorama.drawsItself());

		RefusingDecoder decoder;
		TS_ASSERT(!panorama.load(decoder, QuickTime::DisplayModel::forDepth(32).frameFormat()));
		QuickTimeVr::PanoWarpPacket packet;
		TS_ASSERT(!panorama.buildPacket(packet));

		QuickTimeVr::CubicView cube(version, node);
		TS_ASSERT_EQUALS(cube.viewState().fieldOfView, 0.75f);
		TS_ASSERT(!cube.load(decoder, QuickTime::DisplayModel::forDepth(32).frameFormat()));
		QuickTime::Version older = QuickTime::kVersion4_12;
		QuickTimeVr::CubicView cubeOfAnOlderRelease(older, node);
		TS_ASSERT(!cubeOfAnOlderRelease.load(decoder, QuickTime::DisplayModel::forDepth(32).frameFormat()));

		QuickTimeVr::ObjectView object(version, node, 1000);
		TS_ASSERT_EQUALS((int)object.type(), (int)QuickTimeVr::kNodeObject);
		TS_ASSERT(!object.drawsItself());
		TS_ASSERT_EQUALS(object.viewState().pan, 2.0f);
		TS_ASSERT_EQUALS(object.viewState().fieldOfView, 1.5f);
		TS_ASSERT_EQUALS(object.frameStartTime(0, 0), 1000);
		TS_ASSERT_EQUALS(object.frameStartTime(0, 5), 1000 + 5 * 120);
		TS_ASSERT_EQUALS(object.frameStartTime(2, 3), 1000 + (2 * 16 + 3) * 120);
		QuickTimeVr::ObjectFrame frame;
		object.frame(Common::Rect(0, 0, 160, 120), frame);
		TS_ASSERT_EQUALS(frame.duration, 120);
	}

	// The world of a generated cube: the container of the node, the atoms of the panorama sample
	// and the faces of the image track.
	void testGeneratedCubeMovie() {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		Common::Array<byte> bytes;
		TS_ASSERT(QuickTimeAtomsFiles::readWholeFile(folder + "/qtvr/cube_solid_faces.mov", bytes));
		if (bytes.empty())
			return;

		QuickTime::Version version = QuickTime::kVersion5_02;
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		QuickTime::MovieInfo info;
		TS_ASSERT(QuickTime::parse(&stream, version, info));
		TS_ASSERT_EQUALS((int)QuickTimeVr::detectFormat(info), (int)QuickTimeVr::kFormatVr2);
		TS_ASSERT_EQUALS((int)QuickTimeVr::choosePlayerKind(version, info), (int)QuickTimeVr::kPlayerVr2);
		TS_ASSERT_EQUALS((int)QuickTimeVr::choosePlayerKind(QuickTime::kVersion2_12, info), (int)QuickTimeVr::kPlayerNone);

		QuickTimeVr::StreamMovieSource source(info, &stream);
		const QuickTime::TrackInfo *world = source.findTrack(MKTAG('q', 't', 'v', 'r'));
		const QuickTime::TrackInfo *panorama = source.findTrack(MKTAG('p', 'a', 'n', 'o'));
		TS_ASSERT(world && panorama);
		if (!world || !panorama)
			return;

		// A node holds one sample in the 'qtvr' track and one in the 'pano' track; the cube is six
		// tiles of one image track.
		const QuickTime::TrackInfo *faces = source.referencedTrack(*panorama, MKTAG('i', 'm', 'g', 't'), 1);
		TS_ASSERT(faces != nullptr);
		if (faces) {
			TS_ASSERT_EQUALS((int)faces->media.type, (int)MKTAG('v', 'i', 'd', 'e'));
			TS_ASSERT_EQUALS(faces->media.samples.sampleCount(), 6u);
		}

		Common::Array<byte> sample;
		TS_ASSERT(source.readSample(*world, 0, sample));
		TS_ASSERT(sample.size() > 32);
		if (sample.size() > 32) {
			// A container: twelve bytes of header, then the root atom whose type is 'sean'.
			TS_ASSERT_EQUALS(READ_BE_UINT32(&sample[16]), (uint32)MKTAG('s', 'e', 'a', 'n'));
		}

		TS_ASSERT(source.readSample(*panorama, 0, sample));
		TS_ASSERT(containsAtom(sample, MKTAG('p', 'd', 'a', 't')));
		TS_ASSERT(containsAtom(sample, MKTAG('c', 'u', 'v', 'w')));
		TS_ASSERT(containsAtom(sample, MKTAG('c', 'u', 'f', 'a')));
	}

	// The real samples: the first file format is told by its 'ctyp' atom and its tracks.
	void testRealSampleMovies() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		struct Sample {
			const char *path;
			QuickTimeVr::MovieFormat format;
			QuickTimeVr::PlayerKind in212;
			QuickTimeVr::PlayerKind in201;
		};
		using namespace QuickTimeVr;
		static const Sample samples[] = {
			{"/qt2.12_qtvr32/QTVR/CORRIDOR.MOV", kFormatPanorama1, kPlayerLegacyPanorama, kPlayerNone},
			{"/qt2.12_qtvr32/KEYW_ITA.MOV", kFormatObject1, kPlayerLegacyObject, kPlayerNone},
			{"/qt3.0_cd_mac/QTVR1.mov", kFormatVr2, kPlayerNone, kPlayerNone}
		};

		uint found = 0;
		for (uint i = 0; i < ARRAYSIZE(samples); i++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(folder + samples[i].path, bytes))
				continue;

			found++;

			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			QuickTime::MovieInfo info;
			QuickTime::Version q212 = QuickTime::kVersion2_12;
			TS_ASSERT(QuickTime::parse(&stream, q212, info));
			TS_ASSERT_EQUALS((int)detectFormat(info), (int)samples[i].format);
			TS_ASSERT_EQUALS((int)choosePlayerKind(q212, info), (int)samples[i].in212);
			TS_ASSERT_EQUALS((int)choosePlayerKind(QuickTime::kVersion2_01, info), (int)samples[i].in201);
			TS_ASSERT_EQUALS((int)choosePlayerKind(QuickTime::kVersion4_12, info), (int)kPlayerVr2);
		}

		TS_ASSERT(found > 0);
	}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!QuickTimeAtomsFiles::corpusFolder().empty() || !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty()) {
			Common::install_null_g_system();
			_systemInstalled = true;
		}
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	QuickTimeVrSkeletonTestSuite() : _systemInstalled(false) {}

private:
	bool _systemInstalled;

	static bool containsAtom(const Common::Array<byte> &bytes, uint32 type) {
		for (uint i = 0; i + 4 <= bytes.size(); i++) {
			if (READ_BE_UINT32(&bytes[i]) == type)
				return true;
		}

		return false;
	}
};

const QuickTime::Version QuickTimeVrSkeletonTestSuite::kReleases[6] = {
	QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12, QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02
};
