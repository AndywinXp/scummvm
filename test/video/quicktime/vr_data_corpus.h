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

// The QuickTime VR movies of the corpus: every one of them opens, every node of every one loads,
// and the nodes hold what they should. QUICKTIME_VR_MOVIES names the folder of the real samples and
// QUICKTIME_TEST_MOVIES the one of the generated movies; the tests pass at once when they are not
// set.

#include <cxxtest/TestSuite.h>

#include "common/formats/json.h"
#include "common/hashmap.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/system.h"
#include "graphics/managed_surface.h"
#include "image/codecs/codec.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/source.h"
#include "video/quicktime/vr/tiles.h"
#include "video/quicktime/vr/world.h"

class QuickTimeVrDataCorpusTestSuite : public CxxTest::TestSuite {
	// Decodes the tiles of a movie of the corpus with the codecs of the image library, one codec
	// for each description of each track
	class CorpusTileDecoder : public QuickTimeVr::TileDecoder {
	public:
		explicit CorpusTileDecoder(QuickTimeVr::MovieSource &source) : _source(source), _missingCodec(false) {}

		/** True when a tile used a codec that the image library has not got. */
		bool missingCodec() const { return _missingCodec; }

		~CorpusTileDecoder() {
			for (uint i = 0; i < _codecs.size(); i++)
				delete _codecs[i].codec;
		}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			const QuickTime::TrackInfo *track = _source.info().trackById(trackId);
			QuickTime::ChunkInfo chunk;
			if (!track || !track->media.samples.chunkOfSample(sample, chunk))
				return false;

			const QuickTime::SampleDescription *description = track->media.samples.description(chunk.descriptionId);
			if (!description || description->kind != QuickTime::kMediaVideo)
				return false;

			Image::Codec *codec = codecFor(trackId, chunk.descriptionId, *description);
			Common::Array<byte> data;
			if (!codec || !_source.readSample(*track, sample, data))
				return false;

			Common::MemoryReadStream stream(data.data(), data.size());
			const Graphics::Surface *surface = codec->decodeFrame(stream);
			if (!surface || surface->w <= 0 || surface->h <= 0)
				return false;

			if (surface->format == format) {
				tile.create(surface->w, surface->h, format);
				for (int y = 0; y < surface->h; y++)
					memcpy(tile.getBasePtr(0, y), surface->getBasePtr(0, y), surface->w * format.bytesPerPixel);

				return true;
			}

			// An indexed picture that a true color layout asks for is shown through the palette of
			// its description
			byte palette[256 * 3];
			memset(palette, 0, sizeof(palette));
			const byte *use = nullptr;
			if (surface->format.bytesPerPixel == 1) {
				const QuickTime::ColorTable &table = description->video.colorTable;
				for (uint i = 0; i < table.entries.size() && i < 256; i++) {
					palette[i * 3] = (byte)(table.entries[i].red >> 8);
					palette[i * 3 + 1] = (byte)(table.entries[i].green >> 8);
					palette[i * 3 + 2] = (byte)(table.entries[i].blue >> 8);
				}

				use = codec->containsPalette() ? codec->getPalette() : palette;
			}

			Graphics::Surface *converted = surface->convertTo(format, use);
			if (!converted)
				return false;

			tile.create(converted->w, converted->h, format);
			for (int y = 0; y < converted->h; y++)
				memcpy(tile.getBasePtr(0, y), converted->getBasePtr(0, y), converted->w * format.bytesPerPixel);

			converted->free();
			delete converted;
			return true;
		}

	private:
		struct Entry {
			uint32 trackId;
			uint32 descriptionId;
			Image::Codec *codec;
		};

		static bool isIndependentOfTheScreen(uint32 format) {
			return format == MKTAG('j', 'p', 'e', 'g') || format == MKTAG('s', 'm', 'c', ' ') || format == MKTAG('r', 'l', 'e', ' ') ||
				format == MKTAG('r', 'a', 'w', ' ') || format == MKTAG('r', 'p', 'z', 'a');
		}

		Image::Codec *codecFor(uint32 trackId, uint32 descriptionId, const QuickTime::SampleDescription &description) {
			for (uint i = 0; i < _codecs.size(); i++) {
				if (_codecs[i].trackId == trackId && _codecs[i].descriptionId == descriptionId)
					return _codecs[i].codec;
			}

			Entry entry;
			entry.trackId = trackId;
			entry.descriptionId = descriptionId;

			// The codecs that work in YUV (Cinepak, Sorenson...) ask the system for its screen
			// format when they are created, which the null system of the tests does not answer; the
			// movies that use them are left out
			entry.codec = nullptr;
			if (isIndependentOfTheScreen(description.format))
				entry.codec = Image::createQuickTimeCodec(description.format, description.video.width, description.video.height, description.video.depth);

			if (!entry.codec)
				_missingCodec = true;

			_codecs.push_back(entry);
			return entry.codec;
		}

		QuickTimeVr::MovieSource &_source;
		Common::Array<Entry> _codecs;
		bool _missingCodec;
	};

	struct Corpus {
		Common::Array<byte> bytes;
		Common::ScopedPtr<Common::MemoryReadStream> stream;
		QuickTime::MovieInfo info;
		Common::ScopedPtr<QuickTimeVr::StreamMovieSource> source;
		QuickTimeVr::MovieFormat format;

		Corpus() : format(QuickTimeVr::kFormatNone) {}

		bool read(const Common::String &path) {
			if (!QuickTimeAtomsFiles::readWholeFile(path, bytes) || bytes.empty())
				return false;

			stream.reset(new Common::MemoryReadStream(bytes.data(), bytes.size()));
			QuickTime::Version parseVersion = QuickTime::kVersion2_12;
			if (!QuickTime::parse(stream.get(), parseVersion, info))
				return false;

			source.reset(new QuickTimeVr::StreamMovieSource(info, stream.get()));
			format = QuickTimeVr::detectFormat(info);
			return true;
		}
	};

	static Common::String nameOf(const Common::String &path) {
		const char *slash = strrchr(path.c_str(), '/');
		return slash ? Common::String(slash + 1) : path;
	}

	static bool angleIsSane(float value) {
		return value > -100.0f && value < 100.0f;
	}

	// Check what has to hold of any panorama node, and answer a line for each that does not
	static Common::String checkPanorama(const Corpus &movie, const QuickTimeVr::NodeData &data) {
		const QuickTimeVr::PanoramaSample &sample = data.panorama;
		Common::String problems;

		if (!(sample.minPan < sample.maxPan) || !(sample.minTilt <= sample.maxTilt) || !(sample.minFieldOfView > 0.0f) ||
		    !(sample.minFieldOfView <= sample.defaultFieldOfView) || !(sample.defaultFieldOfView <= sample.maxFieldOfView))
			problems += " ranges";

		if (!(sample.defaultPan >= sample.minPan) || !(sample.defaultPan <= sample.maxPan) || !(sample.defaultTilt >= sample.minTilt) ||
		    !(sample.defaultTilt <= sample.maxTilt))
			problems += " defaults";

		if (!angleIsSane(sample.minTilt) || !angleIsSane(sample.maxPan))
			problems += " magnitudes";

		const QuickTimeVr::TileSetInfo &scene = sample.scene;
		const QuickTime::TrackInfo *track = movie.info.trackById(scene.trackId);
		uint tiles = sample.cubic ? (uint)scene.tilesAcross : (uint)scene.tilesAcross * scene.tilesDown;
		if (!track || scene.firstSample + tiles > track->media.samples.sampleCount())
			problems += " tiles";

		if (scene.tileWidth == 0 || scene.tileHeight == 0)
			problems += " tilesize";

		const QuickTimeVr::TileSetInfo &hotSpots = sample.hotSpots;
		if (hotSpots.trackId) {
			const QuickTime::TrackInfo *hotTrack = movie.info.trackById(hotSpots.trackId);
			if (!hotTrack || hotSpots.firstSample + (uint)hotSpots.tilesAcross * hotSpots.tilesDown > hotTrack->media.samples.sampleCount())
				problems += " hotspottiles";
		}

		for (uint i = 0; i < data.hotSpots.size(); i++) {
			if (data.hotSpots[i].type == QuickTimeVr::kHotSpotLink && data.hotSpots[i].link.nodeId == 0)
				problems += " link";
		}

		return problems;
	}

	static Common::String checkObject(const Corpus &movie, const QuickTimeVr::NodeData &data) {
		const QuickTimeVr::ObjectSample &sample = data.object;
		Common::String problems;

		if (sample.columns == 0 || sample.rows == 0 || sample.viewStateCount == 0)
			problems += " grid";

		if (!(sample.minTilt <= sample.maxTilt) || !(sample.minPan <= sample.maxPan))
			problems += " ranges";

		if (!movie.info.trackById(sample.imageTrackId))
			problems += " image";

		if (sample.hotSpotTrackId && !movie.info.trackById(sample.hotSpotTrackId))
			problems += " hotspots";

		return problems;
	}

	// Open a movie with a release and load all its nodes; answers what went wrong, empty when
	// nothing did
	static Common::String openAndLoadAll(Corpus &movie, QuickTime::Version version, uint &nodes) {
		int32 error = 0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::tryOpen(*movie.source, version, error));
		if (!world)
			return Common::String::format("not opened (%d)", (int)error);

		Common::String problems;
		for (uint i = 0; i < world->nodeCount(); i++) {
			QuickTimeVr::NodeData data;
			int32 result = world->loadNode(world->nodeAt(i).id, data);
			if (result != QuickTimeVr::kErrNone) {
				problems += Common::String::format(" node %u: %d;", (unsigned)world->nodeAt(i).id, (int)result);
				continue;
			}

			Common::String found = world->nodeAt(i).type == QuickTimeVr::kNodePanorama ? checkPanorama(movie, data) : checkObject(movie, data);
			if (!found.empty())
				problems += Common::String::format(" node %u:%s;", (unsigned)world->nodeAt(i).id, found.c_str());

			nodes++;
		}

		if (world->findNode(world->defaultNodeId()) == nullptr)
			problems += " no default node;";

		return problems;
	}

	static void collectMovies(const Common::String &folder, Common::Array<Common::String> &paths) {
		if (folder.empty())
			return;

		Common::FSNode node((Common::Path(folder)));
		QuickTimeAtomsFiles::collect(node, paths);
	}

	// The movies of both folders that hold QuickTime VR, with the folders that the environment
	// names
	static void collectVrMovies(Common::Array<Common::String> &paths) {
		collectMovies(QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES"), paths);
		Common::String generated = QuickTimeAtomsFiles::corpusFolder();
		if (!generated.empty())
			collectMovies(generated + "/qtvr", paths);
	}

	// What the tiles of the node of a movie need to be: every one decoded, in the layout of the
	// first generation and in the one of the later ones
	static Common::String decodeAllTiles(Corpus &movie, QuickTime::Version version, QuickTime::CanvasLayout layout, uint &tilesDecoded, bool &skipped) {
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
		if (!world)
			return "not opened";

		Common::String problems;
		CorpusTileDecoder decoder(*movie.source);
		for (uint i = 0; i < world->nodeCount(); i++) {
			if (world->nodeAt(i).type != QuickTimeVr::kNodePanorama)
				continue;

			QuickTimeVr::NodeData data;
			if (world->loadNode(world->nodeAt(i).id, data) != QuickTimeVr::kErrNone) {
				problems += Common::String::format(" node %u not loaded;", (unsigned)world->nodeAt(i).id);
				continue;
			}

			const QuickTimeVr::PanoramaSample &sample = data.panorama;
			uint tiles = (uint)sample.scene.tilesAcross * sample.scene.tilesDown;
			QuickTimeVr::TileCanvas canvas;
			bool loaded = canvas.load(sample.scene, QuickTimeVr::kPixelBgra32, layout, decoder);
			if (decoder.missingCodec()) {
				skipped = true;
				return problems;
			}

			if (!loaded || canvas.decodedTiles() != tiles)
				problems += Common::String::format(" node %u: %u of %u tiles;", (unsigned)world->nodeAt(i).id, (unsigned)canvas.decodedTiles(), tiles);

			tilesDecoded += canvas.decodedTiles();
			if (sample.hotSpots.trackId == 0)
				continue;

			QuickTimeVr::TileCanvas hotSpotCanvas;
			uint hotSpotTiles = (uint)sample.hotSpots.tilesAcross * sample.hotSpots.tilesDown;
			loaded = hotSpotCanvas.load(sample.hotSpots, QuickTimeVr::kPixelIndexed8, layout, decoder);
			if (!decoder.missingCodec() && (!loaded || hotSpotCanvas.decodedTiles() != hotSpotTiles))
				problems += Common::String::format(" node %u: %u of %u hot spot tiles;", (unsigned)world->nodeAt(i).id,
					(unsigned)hotSpotCanvas.decodedTiles(), hotSpotTiles);
		}

		return problems;
	}

public:
	void testEveryRealMovieOpensAndEveryNodeLoads() {
		Common::Array<Common::String> paths;
		collectMovies(QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES"), paths);
		Common::String generated = QuickTimeAtomsFiles::corpusFolder();
		if (!generated.empty())
			collectMovies(generated + "/qtvr", paths);

		if (paths.empty())
			return;

		static const QuickTime::Version releases[] = {QuickTime::kVersion2_12, QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		uint movies = 0;
		uint nodes = 0;
		Common::String failures;

		for (uint i = 0; i < paths.size(); i++) {
			Corpus movie;
			if (!movie.read(paths[i]) || movie.format == QuickTimeVr::kFormatNone)
				continue;

			// the second format is the one of the releases from 3.0 on
			movies++;
			for (uint r = 0; r < ARRAYSIZE(releases); r++) {
				if (movie.format == QuickTimeVr::kFormatVr2 && releases[r] < QuickTime::kVersion3_0)
					continue;

				Common::String problems = openAndLoadAll(movie, releases[r], nodes);
				if (!problems.empty())
					failures += Common::String::format("%s at %d:%s\n", nameOf(paths[i]).c_str(), (int)releases[r], problems.c_str());
			}
		}

		if (!failures.empty())
			TS_WARN(failures.c_str());

		TS_ASSERT(failures.empty());
		TS_ASSERT(movies == 0 || nodes > 0);
	}

	// What is known of two movies, from their atoms: the panorama of the manual and the one of six
	// nodes
	void testTheRealPanoramas() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		Corpus single;
		if (single.read(folder + "/qt3.0_cd_mac/QTVR1.mov")) {
			QuickTime::Version version = QuickTime::kVersion3_0;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*single.source, version));
			TS_ASSERT(world);
			if (world) {
				TS_ASSERT_EQUALS(world->nodeCount(), 1u);
				QuickTimeVr::NodeData data;
				TS_ASSERT_EQUALS(world->loadNode(world->defaultNodeId(), data), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(data.hotSpots.size(), 15u);
				TS_ASSERT_EQUALS(data.name, "The Node!");
				TS_ASSERT_EQUALS(data.panorama.scene.tilesAcross, 1);
				TS_ASSERT_EQUALS(data.panorama.scene.tilesDown, 24);
				TS_ASSERT_EQUALS(data.panorama.hotSpots.tilesDown, 24);
				TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(data.panorama.maxTilt, false), 37.6269684f);
				TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(data.panorama.minTilt, false), -37.6269684f);
				TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(data.panorama.maxFieldOfView, false), 75.2539368f);
				TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(data.panorama.maxPan, false), 360.0f);
			}
		}

		Corpus several;
		if (several.read(folder + "/qt3.0_cd_mac/QTVR3.mov")) {
			QuickTime::Version version = QuickTime::kVersion4_12;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*several.source, version));
			TS_ASSERT(world);
			if (world) {
				TS_ASSERT_EQUALS(world->nodeCount(), 6u);
				for (uint i = 0; i < 6; i++) {
					TS_ASSERT_EQUALS(world->nodeAt(i).id, i + 1);
					TS_ASSERT_EQUALS(world->nodeAt(i).type, (uint32)(i < 5 ? QuickTimeVr::kNodePanorama : QuickTimeVr::kNodeObject));
				}

				// the nodes start one after the other, a node every 7200 ticks of the movie
				TS_ASSERT_EQUALS(world->nodeAt(0).startTime, 0);
				TS_ASSERT_EQUALS(world->nodeAt(1).startTime, 7200);
				TS_ASSERT_EQUALS(world->nodeAt(5).startTime, 36000);

				// the second image track serves the node of an edit that plays at three times the
				// speed
				QuickTimeVr::NodeData second;
				TS_ASSERT_EQUALS(world->loadNode(2, second), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(second.panorama.scene.firstSample, 12u);

				QuickTimeVr::NodeData first;
				TS_ASSERT_EQUALS(world->loadNode(1, first), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(first.hotSpots.size(), 2u);
				TS_ASSERT_EQUALS(first.hotSpots[0].id, 35u);
				TS_ASSERT_EQUALS(first.hotSpots[0].type, (uint32)QuickTimeVr::kHotSpotLink);
				TS_ASSERT_EQUALS(first.hotSpots[0].link.nodeId, 2u);
				TS_ASSERT_EQUALS(first.hotSpots[1].link.nodeId, 3u);
				TS_ASSERT_EQUALS(first.name, "Node 01");

				QuickTimeVr::NodeData object;
				TS_ASSERT_EQUALS(world->loadNode(6, object), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(object.object.columns, 1u);
				TS_ASSERT_EQUALS(object.object.viewDuration, 240u);
			}
		}
	}

	// The limits that the original engine answers for ten movies, the first node of each: the pan,
	// the tilt and the field of view as degrees that are cut to 1/65536. For a panorama the
	// smallest field of view is the one of its constraint, which is the one of the sample when the
	// node has no constraint atom of its own.
	void testTheLimitsOfTheOriginalEngine() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		static const struct {
			const char *path;
			uint32 node;
			bool object;
			uint hotSpots;
			float tilt;
			float tiltLow;
			float fieldOfViewLow;  // objects: the smallest field of view; panoramas: the smallest that the node says
			float fieldOfView;
		} movies[] = {
			{"/qt3.0_cd_mac/qtvr_example.mov", 1, false, 0, 47.5689087f, -47.5689087f, 14.2706757f, 95.1378326f},
			{"/qt3.0_cd_mac/QTVR1.mov", 1, false, 15, 37.6269684f, -37.6269684f, 7.52539062f, 75.2539368f},
			{"/qt3.0_cd_mac/QTVR3.mov", 1, false, 2, 25.0898438f, -25.0898438f, 4.99998474f, 50.1796875f},
			{"/qt3.0_cd_mac/Sir_Real.mov", 127, false, 3, 30.7138367f, -30.7138367f, 12.2855225f, 61.4276733f},
			{"/qt3.0_cd_mac/Tropical_Paradise.mov", 128, false, 2, 40.2423706f, -40.2423706f, 12.0727081f, 80.4847565f},
			{"/qt3.0_cd_mac/skull.mov", 1, true, 0, 79.9999847f, -79.9999847f, 7.99998474f, 63.9999847f},
			{"/qt3.0_cd_mac/jpi_interior_vr.mov", 129, false, 2, 44.0282898f, -44.0282898f, 4.40281677f, 88.0565948f},
			{"/qt2.12_qtvr32/interior.mov", 1, false, 0, 38.1460114f, -38.1460114f, 3.81459045f, 76.292038f},
			{"/qt2.12_qtvr32/chapel.mov", 1, true, 0, 90.0f, 0.0f, 22.5f, 360.0f},
			{"/qt2.12_qtvr32/The_Cube.mov", 1, true, 0, 0.0f, -360.0f, 7.99998474f, 63.9999847f}
		};

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(movies); i++) {
			Corpus movie;
			if (!movie.read(folder + movies[i].path))
				continue;

			for (uint r = 0; r < ARRAYSIZE(releases); r++) {
				const bool folded = releases[r] >= QuickTime::kVersion5_02;
				QuickTime::Version version = releases[r];
				Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
				TS_ASSERT(world);
				if (!world)
					continue;

				TS_ASSERT_EQUALS(world->defaultNodeId(), movies[i].node);
				QuickTimeVr::NodeData data;
				TS_ASSERT_EQUALS(world->loadNode(movies[i].node, data), (int32)QuickTimeVr::kErrNone);
				TS_ASSERT_EQUALS(data.hotSpots.size(), movies[i].hotSpots);

				if (movies[i].object) {
					const QuickTimeVr::ObjectSample &sample = data.object;
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.minPan, folded), 0.0f);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.maxPan, folded), 360.0f);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.minTilt, folded), movies[i].tiltLow);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.maxTilt, folded), movies[i].tilt);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.minFieldOfView, folded), movies[i].fieldOfViewLow);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.fieldOfView, folded), movies[i].fieldOfView);
				} else {
					const QuickTimeVr::PanoramaSample &sample = data.panorama;
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.minPan, folded), 0.0f);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.maxPan, folded), 360.0f);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.minTilt, folded), movies[i].tiltLow);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.maxTilt, folded), movies[i].tilt);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.maxFieldOfView, folded), movies[i].fieldOfView);
					TS_ASSERT_EQUALS(QuickTimeVr::radiansToDegrees(sample.constraintMin[2], folded), movies[i].fieldOfViewLow);
				}
			}
		}
	}

	void testTheTilesOfEveryPanoramaDecode() {
		if (!_systemInstalled)
			return;

		Common::Array<Common::String> paths;
		collectVrMovies(paths);
		uint tilesDecoded = 0;
		uint checked = 0;
		Common::String failures;

		for (uint i = 0; i < paths.size(); i++) {
			Corpus movie;
			if (!movie.read(paths[i]) || movie.format == QuickTimeVr::kFormatNone)
				continue;

			bool skipped = false;
			Common::String older = decodeAllTiles(movie, QuickTime::kVersion3_0, QuickTime::kCanvasRotated, tilesDecoded, skipped);
			Common::String newer, latest;
			if (!skipped)
				newer = decodeAllTiles(movie, QuickTime::kVersion4_12, QuickTime::kCanvasUpright, tilesDecoded, skipped);

			if (!skipped)
				latest = decodeAllTiles(movie, QuickTime::kVersion5_02, QuickTime::kCanvasUpright, tilesDecoded, skipped);

			if (skipped)
				continue;

			checked++;
			if (!older.empty() || !newer.empty() || !latest.empty())
				failures += Common::String::format("%s:%s%s%s\n", nameOf(paths[i]).c_str(), older.c_str(), newer.c_str(), latest.c_str());
		}

		if (!failures.empty())
			TS_WARN(failures.c_str());

		TS_ASSERT(failures.empty());
		TS_ASSERT(checked == 0 || tilesDecoded > 0);
	}

	void testTheHotSpotPicturesHoldTheIdsOfTheNode() {
		if (!_systemInstalled)
			return;

		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		// The ids that the picture of the first node of each movie holds; the one of QTVR3 holds
		// three more than its node lists (2, 21 and 30)
		static const struct {
			const char *path;
			uint32 node;
			uint count;
			uint inPicture;
		} movies[] = {
			{"/qt3.0_cd_mac/QTVR1.mov", 1, 15, 15}, {"/qt3.0_cd_mac/QTVR3.mov", 1, 2, 5}, {"/qt3.0_cd_mac/Sir_Real.mov", 127, 3, 3},
			{"/qt3.0_cd_mac/Tropical_Paradise.mov", 128, 2, 2}, {"/qt3.0_cd_mac/jpi_interior_vr.mov", 129, 2, 2}
		};

		for (uint i = 0; i < ARRAYSIZE(movies); i++) {
			Corpus movie;
			if (!movie.read(folder + movies[i].path))
				continue;

			QuickTime::Version version = QuickTime::kVersion3_0;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
			TS_ASSERT(world);
			if (!world)
				continue;

			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(world->loadNode(movies[i].node, data), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(data.hotSpots.size(), movies[i].count);

			CorpusTileDecoder decoder(*movie.source);
			QuickTimeVr::TileCanvas canvas;
			TS_ASSERT(canvas.load(data.panorama.hotSpots, QuickTimeVr::kPixelIndexed8, QuickTime::kCanvasUpright, decoder));
			if (decoder.missingCodec())
				continue;

			bool inPicture[256];
			memset(inPicture, 0, sizeof(inPicture));
			for (int y = 0; y < canvas.height(); y++) {
				const byte *row = canvas.pixels() + y * canvas.rowBytes();
				for (int x = 0; x < canvas.width(); x++)
					inPicture[row[x]] = true;
			}

			for (uint h = 0; h < data.hotSpots.size(); h++) {
				uint32 id = data.hotSpots[h].id;
				TS_ASSERT(id < 256 && inPicture[id]);
			}

			uint found = 0;
			Common::String ids;
			for (uint id = 1; id < 256; id++) {
				if (inPicture[id]) {
					found++;
					ids += Common::String::format(" %u", id);
				}
			}

			if (found != movies[i].inPicture)
				TS_WARN((Common::String(movies[i].path) + " holds" + ids).c_str());

			TS_ASSERT_EQUALS(found, movies[i].inPicture);
		}
	}

	void testTheNodesUseAllTheTilesOfTheirTracks() {
		Common::Array<Common::String> paths;
		collectVrMovies(paths);
		Common::String failures;

		for (uint i = 0; i < paths.size(); i++) {
			Corpus movie;
			if (!movie.read(paths[i]) || movie.format == QuickTimeVr::kFormatNone)
				continue;

			QuickTime::Version version = QuickTime::kVersion5_02;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
			if (!world)
				continue;

			Common::HashMap<uint32, uint32> used;
			for (uint n = 0; n < world->nodeCount(); n++) {
				QuickTimeVr::NodeData data;
				if (world->loadNode(world->nodeAt(n).id, data) != QuickTimeVr::kErrNone || world->nodeAt(n).type != QuickTimeVr::kNodePanorama)
					continue;

				const QuickTimeVr::TileSetInfo &scene = data.panorama.scene;
				used[scene.trackId] += (uint32)scene.tilesAcross * scene.tilesDown;
				if (data.panorama.hotSpots.trackId)
					used[data.panorama.hotSpots.trackId] += (uint32)data.panorama.hotSpots.tilesAcross * data.panorama.hotSpots.tilesDown;
			}

			for (Common::HashMap<uint32, uint32>::const_iterator it = used.begin(); it != used.end(); ++it) {
				const QuickTime::TrackInfo *track = movie.info.trackById(it->_key);
				if (track && track->media.samples.sampleCount() != it->_value)
					failures += Common::String::format("%s: track %u has %u samples, the nodes use %u\n", nameOf(paths[i]).c_str(), (unsigned)it->_key,
						(unsigned)track->media.samples.sampleCount(), (unsigned)it->_value);
			}
		}

		if (!failures.empty())
			TS_WARN(failures.c_str());

		TS_ASSERT(failures.empty());
	}

	// The cubes that the generator made: the sample that the loader reads is the one that the
	// generator wrote down next to the movie
	void testTheGeneratedCubes() {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		static const char *const names[] = {"cube_solid_faces", "cube_solid_faces_nocufa", "cube_solid_faces_permuted"};
		for (uint i = 0; i < ARRAYSIZE(names); i++) {
			Corpus movie;
			Common::Array<byte> sidecar;
			Common::String base = folder + "/qtvr/" + names[i];
			if (!movie.read(base + ".mov") || !QuickTimeAtomsFiles::readWholeFile(base + ".expected.json", sidecar) || sidecar.empty())
				continue;

			Common::String text((const char *)sidecar.data(), sidecar.size());
			Common::ScopedPtr<Common::JSONValue> json(Common::JSON::parse(text));
			TS_ASSERT(json && json->isObject());
			if (!json || !json->isObject() || !json->hasChild("parse_node_sample") || !json->hasChild("node") || !json->hasChild("faces"))
				continue;

			QuickTime::Version version = QuickTime::kVersion5_02;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
			TS_ASSERT(world);
			if (!world)
				continue;

			Common::JSONValue *node = json->child("node");
			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(world->loadNode((uint32)node->child("id")->asIntegerNumber(), data), (int32)QuickTimeVr::kErrNone);

			Common::JSONValue *parsed = json->child("parse_node_sample");
			Common::JSONValue *expected = parsed->child("sample");
			const QuickTimeVr::PanoramaSample &sample = data.panorama;
			TS_ASSERT_EQUALS(sample.cubic, parsed->child("cubic")->asBool());
			TS_ASSERT_EQUALS(sample.scene.tilesAcross, (int)parsed->child("faceCount")->asIntegerNumber());
			TS_ASSERT_EQUALS(sample.scene.tilesDown, 1);
			TS_ASSERT_EQUALS(!sample.faces.empty(), parsed->child("hasFaceOrientations")->asBool());
			TS_ASSERT_EQUALS((int)sample.constraintMask, (int)parsed->child("constraintFlags")->asIntegerNumber());
			TS_ASSERT_EQUALS(sample.hotSpots.trackId == 0, parsed->child("hotSpotRefTrackIndex")->asIntegerNumber() == 0);
			TS_ASSERT_DELTA(sample.minPan, expected->child("minPan")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.maxPan, expected->child("maxPan")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.minTilt, expected->child("minTilt")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.maxTilt, expected->child("maxTilt")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.minFieldOfView, expected->child("minFieldOfView")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.maxFieldOfView, expected->child("maxFieldOfView")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.defaultPan, expected->child("defaultPan")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.defaultTilt, expected->child("defaultTilt")->asNumber(), 1e-5);
			TS_ASSERT_DELTA(sample.defaultFieldOfView, expected->child("defaultFieldOfView")->asNumber(), 1e-5);

			// the degrees that the generator wrote for the node
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(sample.defaultFieldOfView, true), node->child("default_fov")->asNumber(), 1e-3);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(sample.minFieldOfView, true), node->child("fov_range")->asArray()[0]->asNumber(), 1e-3);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(sample.maxFieldOfView, true), node->child("fov_range")->asArray()[1]->asNumber(), 1e-3);

			// the faces, in the order of their tiles, when the file gives their orientation
			if (!sample.faces.empty()) {
				const Common::JSONArray &faces = json->child("faces")->asArray();
				TS_ASSERT_EQUALS(sample.faces.size(), faces.size());
				for (uint f = 0; f < sample.faces.size() && f < faces.size(); f++) {
					const Common::JSONArray &q = faces[f]->child("orientation_wxyz")->asArray();
					TS_ASSERT_DELTA(sample.faces[f].w, q[0]->asNumber(), 1e-6);
					TS_ASSERT_DELTA(sample.faces[f].x, q[1]->asNumber(), 1e-6);
					TS_ASSERT_DELTA(sample.faces[f].y, q[2]->asNumber(), 1e-6);
					TS_ASSERT_DELTA(sample.faces[f].z, q[3]->asNumber(), 1e-6);
				}
			}
		}
	}

	// The tiles of the solid cubes are the faces that the generator wrote down: sample by sample,
	// one colour each. The samples are raw 24-bit pictures, red first, so that they can be read
	// without a decoder.
	void testTheFacesOfTheSolidCubesHaveTheirColours() {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty())
			return;

		static const char *const names[] = {"cube_solid_faces", "cube_solid_faces_nocufa", "cube_solid_faces_permuted"};
		for (uint i = 0; i < ARRAYSIZE(names); i++) {
			Corpus movie;
			Common::Array<byte> sidecar;
			Common::String base = folder + "/qtvr/" + names[i];
			if (!movie.read(base + ".mov") || !QuickTimeAtomsFiles::readWholeFile(base + ".expected.json", sidecar) || sidecar.empty())
				continue;

			Common::String text((const char *)sidecar.data(), sidecar.size());
			Common::ScopedPtr<Common::JSONValue> json(Common::JSON::parse(text));
			if (!json || !json->isObject() || !json->hasChild("faces"))
				continue;

			QuickTime::Version version = QuickTime::kVersion5_02;
			Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
			TS_ASSERT(world);
			if (!world)
				continue;

			QuickTimeVr::NodeData data;
			TS_ASSERT_EQUALS(world->loadNode(world->defaultNodeId(), data), (int32)QuickTimeVr::kErrNone);
			const QuickTimeVr::TileSetInfo &scene = data.panorama.scene;
			const Common::JSONArray &faces = json->child("faces")->asArray();
			TS_ASSERT_EQUALS((size_t)scene.tilesAcross, faces.size());

			const QuickTime::TrackInfo *track = movie.info.trackById(scene.trackId);
			TS_ASSERT(track != nullptr);
			if (!track)
				continue;

			for (uint f = 0; f < faces.size(); f++) {
				const Common::JSONArray &colour = faces[f]->child("colour_rgb")->asArray();
				Common::Array<byte> pixels;
				TS_ASSERT(movie.source->readSample(*track, scene.firstSample + (uint32)faces[f]->child("sample")->asIntegerNumber(), pixels));
				TS_ASSERT_EQUALS(pixels.size(), (uint)scene.tileWidth * scene.tileHeight * 3);

				uint wrong = 0;
				for (uint p = 0; p + 2 < pixels.size(); p += 3) {
					if (pixels[p] != (byte)colour[0]->asIntegerNumber() || pixels[p + 1] != (byte)colour[1]->asIntegerNumber() ||
					    pixels[p + 2] != (byte)colour[2]->asIntegerNumber())
						wrong++;
				}

				TS_ASSERT_EQUALS(wrong, 0u);
			}
		}
	}

	// Bytes of the samples of the tracks that hold the nodes are overwritten, and the world is read
	// again: each node either loads or is refused, and nothing reads outside what the samples hold.
	// The values come from a fixed sequence so that a failure can be repeated.
	void testDamagedSamplesAreRefusedWithoutCrashing() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		static const char *const names[] = {"/qt3.0_cd_mac/QTVR3.mov", "/qt2.12_qtvr32/R37.MOV", "/qt3.0_cd_mac/Crane.mov", "/qt3.0_cd_mac/skull.mov"};
		uint32 state = 12345;
		for (uint m = 0; m < ARRAYSIZE(names); m++) {
			Corpus original;
			if (!original.read(folder + names[m]))
				continue;

			Common::Array<uint64> offsets;
			Common::Array<uint32> sizes;
			for (uint t = 0; t < original.info.tracks.size(); t++) {
				const QuickTime::TrackInfo &track = original.info.tracks[t];
				QuickTime::OSType type = track.media.type;
				if (type != MKTAG('q', 't', 'v', 'r') && type != MKTAG('p', 'a', 'n', 'o') && type != MKTAG('o', 'b', 'j', 'e') &&
				    type != MKTAG('S', 'T', 'p', 'n'))
					continue;

				for (uint32 sample = 0; sample < track.media.samples.sampleCount(); sample++) {
					QuickTime::SampleLocation location;
					if (track.media.samples.sampleLocation(sample, location) && location.size > 0 && location.offset + location.size <= original.bytes.size()) {
						offsets.push_back(location.offset);
						sizes.push_back(location.size);
					}
				}
			}

			if (offsets.empty())
				continue;

			for (uint round = 0; round < 150; round++) {
				Common::Array<byte> damaged = original.bytes;
				uint count = 1 + round % 4;
				for (uint k = 0; k < count; k++) {
					state = state * 1664525u + 1013904223u;
					uint which = (state >> 8) % offsets.size();
					state = state * 1664525u + 1013904223u;
					uint64 position = offsets[which] + (state >> 8) % sizes[which];
					state = state * 1664525u + 1013904223u;
					damaged[(uint)position] = (byte)(state >> 16);
				}

				Common::MemoryReadStream stream(damaged.data(), damaged.size());
				QuickTime::Version parseVersion = QuickTime::kVersion2_12;
				QuickTime::MovieInfo info;
				if (!QuickTime::parse(&stream, parseVersion, info))
					continue;

				QuickTimeVr::StreamMovieSource source(info, &stream);
				QuickTime::Version version = QuickTime::kVersion5_02;
				Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(source, version));
				for (uint n = 0; world && n < world->nodeCount(); n++) {
					QuickTimeVr::NodeData data;
					int32 error = world->loadNode(world->nodeAt(n).id, data);
					TS_ASSERT(error == QuickTimeVr::kErrNone || error == QuickTimeVr::kErrBadNodeData || error == QuickTimeVr::kErrInvalidNodeType);
				}
			}
		}
	}

	// The imaging settings that the real files carry: the engine answers the same values for the
	// static and the motion mode, whatever the order of the atoms (the atom with the id 1 is the
	// one of the motion mode in these files)
	void testTheImagingSettingsOfTheRealFiles() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		static const struct {
			const char *path;
			uint32 motionQuality;
		} movies[] = {
			{"/qt3.0_cd_mac/QTVR1.mov", 0x100}, {"/qt3.0_cd_mac/QTVR3.mov", 0x100}, {"/qt3.0_cd_mac/Dealey_Plaza.mov", 0x200}
		};

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint i = 0; i < ARRAYSIZE(movies); i++) {
			Corpus movie;
			if (!movie.read(folder + movies[i].path))
				continue;

			for (uint r = 0; r < ARRAYSIZE(releases); r++) {
				QuickTime::Version version = releases[r];
				Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
				TS_ASSERT(world);
				if (!world)
					continue;

				const QuickTimeVr::ImagingSettings &still = world->imaging(QuickTimeVr::kImagingStatic);
				TS_ASSERT(still.present);
				TS_ASSERT_EQUALS(still.validFlags, 7u);
				TS_ASSERT_EQUALS(still.correction, 2u);
				TS_ASSERT_EQUALS(still.quality, 0x300u);
				TS_ASSERT_EQUALS(still.directDraw, 0u);

				const QuickTimeVr::ImagingSettings &moving = world->imaging(QuickTimeVr::kImagingMotion);
				TS_ASSERT(moving.present);
				TS_ASSERT_EQUALS(moving.validFlags, 7u);
				TS_ASSERT_EQUALS(moving.correction, 2u);
				TS_ASSERT_EQUALS(moving.quality, movies[i].motionQuality);
				TS_ASSERT_EQUALS(moving.directDraw, 1u);
			}
		}
	}

	// A panorama of the first format with 24 nodes: the nodes in the order of their times and the
	// pictures of each
	void testTheOldPanoramaOf24Nodes() {
		Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (folder.empty())
			return;

		Corpus movie;
		if (!movie.read(folder + "/qt2.12_qtvr32/R37.MOV"))
			return;

		QuickTime::Version version = QuickTime::kVersion3_0;
		Common::ScopedPtr<QuickTimeVr::World> world(QuickTimeVr::World::open(*movie.source, version));
		TS_ASSERT(world);
		if (!world)
			return;

		TS_ASSERT_EQUALS(world->nodeCount(), 24u);
		TS_ASSERT_EQUALS(world->defaultNodeId(), 1u);
		for (uint i = 0; i < 24; i++) {
			TS_ASSERT_EQUALS(world->nodeAt(i).id, i + 1);
			TS_ASSERT_EQUALS(world->nodeAt(i).startTime, (int32)(i * 7200));
		}

		QuickTimeVr::NodeData data;
		TS_ASSERT_EQUALS(world->loadNode(3, data), (int32)QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(data.panorama.scene.firstSample, 48u);
		TS_ASSERT_EQUALS(data.panorama.scene.trackId, 1u);
		TS_ASSERT_EQUALS(data.panorama.scene.tilesDown, 24);
		TS_ASSERT_EQUALS(data.panorama.hotSpots.trackId, 3u);
		TS_ASSERT_EQUALS(data.panorama.hotSpots.firstSample, 48u);
	}

	void setUp() {
		_systemInstalled = false;
#if NULL_OSYSTEM_IS_AVAILABLE
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty() && QuickTimeAtomsFiles::corpusFolder().empty())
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

	QuickTimeVrDataCorpusTestSuite() : _systemInstalled(false) {}

private:
	bool _systemInstalled;
};
