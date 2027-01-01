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

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/memstream.h"
#include "graphics/managed_surface.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/vr_cubic_reference_support.h"
#include "test/video/quicktime/vr_cubic_refs.h"

#include "video/quicktime/common/atom_container.h"
#include "video/quicktime/vr/cubic.h"
#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/source.h"

// The cubic panoramas of the corpus of movies, drawn through the view. The solid cubes have a
// colour for every face, so the colour of a pixel says which face the view takes it from; the cubes
// made from a panorama are compared with a hash of what the original engine drew for the same
// views. The tests pass at once when the corpus is not there.
class QuickTimeVrCubicMoviesTestSuite : public CxxTest::TestSuite {
	// Reads the faces from the samples of the image track, which hold raw pixels of 24 bits.
	class RawFaces : public QuickTimeVr::TileDecoder {
	public:
		explicit RawFaces(QuickTimeVr::MovieSource &source) : _source(source) {}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			const QuickTime::TrackInfo *track = nullptr;

			for (uint i = 0; i < _source.info().tracks.size(); i++) {
				if (_source.info().tracks[i].id == trackId)
					track = &_source.info().tracks[i];
			}

			if (!track || format.bytesPerPixel != 4 || track->media.samples.descriptions.empty())
				return false;

			const QuickTime::VideoFields &video = track->media.samples.descriptions[0].video;
			Common::Array<byte> data;
			uint width = video.width;
			uint height = video.height;

			if (!_source.readSample(*track, sample, data) || data.size() < width * height * 3)
				return false;

			tile.create(width, height, format);
			for (uint y = 0; y < height; y++) {
				for (uint x = 0; x < width; x++) {
					const byte *rgb = &data[(y * width + x) * 3];

					*(uint32 *)tile.getBasePtr(x, y) = format.RGBToColor(rgb[0], rgb[1], rgb[2]);
				}
			}

			return true;
		}

	private:
		QuickTimeVr::MovieSource &_source;
	};

	struct Movie {
		QuickTime::MovieInfo info;
		Common::Array<byte> bytes;
		QuickTimeVr::NodeData node;
		Common::ScopedPtr<Common::MemoryReadStream> stream;
		Common::ScopedPtr<QuickTimeVr::StreamMovieSource> source;
	};

	static float readFloat(const byte *bytes) {
		uint32 bits = READ_BE_UINT32(bytes);
		float value;

		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	static float radians(float degrees) {
		return QuickTimeVr::degreesToRadians(degrees, true);
	}

	// Read the movie, and make the node as the loader does for a cube: the angles of the 'cuvw'
	// atom in radians, the faces of the 'cufa' atom.
	static bool open(const char *name, Movie &movie) {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();

		if (folder.empty() || !QuickTimeAtomsFiles::readWholeFile(folder + "/qtvr/" + name, movie.bytes))
			return false;

		QuickTime::Version version = QuickTime::kVersion5_02;

		movie.stream.reset(new Common::MemoryReadStream(movie.bytes.data(), movie.bytes.size()));
		if (!QuickTime::parse(movie.stream.get(), version, movie.info))
			return false;

		movie.source.reset(new QuickTimeVr::StreamMovieSource(movie.info, movie.stream.get()));

		const QuickTime::TrackInfo *panorama = movie.source->findTrack(MKTAG('p', 'a', 'n', 'o'));
		const QuickTime::TrackInfo *faces = panorama ? movie.source->referencedTrack(*panorama, MKTAG('i', 'm', 'g', 't'), 1) : nullptr;
		Common::Array<byte> sample;

		if (!faces || !movie.source->readSample(*panorama, 0, sample))
			return false;

		QuickTime::AtomContainer container;
		uint32 size = 0;

		if (!container.load(sample.data(), sample.size()))
			return false;

		const byte *view = container.dataOf(container.findChildById(0, MKTAG('c', 'u', 'v', 'w'), 1), size);

		if (!view || size < 36)
			return false;

		QuickTimeVr::PanoramaSample &cube = movie.node.panorama;

		cube.cubic = true;
		cube.panoramaType = MKTAG('c', 'u', 'b', 'e');
		cube.minPan = radians(readFloat(view));
		cube.maxPan = radians(readFloat(view + 4));
		cube.minTilt = radians(readFloat(view + 8));
		cube.maxTilt = radians(readFloat(view + 12));
		cube.minFieldOfView = radians(readFloat(view + 16));
		cube.maxFieldOfView = radians(readFloat(view + 20));
		cube.defaultPan = radians(readFloat(view + 24));
		cube.defaultTilt = radians(readFloat(view + 28));
		cube.defaultFieldOfView = radians(readFloat(view + 32));
		cube.scene.trackId = faces->id;
		cube.scene.firstSample = 0;
		cube.scene.tileWidth = faces->media.samples.descriptions[0].video.width;
		cube.scene.tileHeight = faces->media.samples.descriptions[0].video.height;

		const byte *orientations = container.dataOf(container.findChildById(0, MKTAG('c', 'u', 'f', 'a'), 1), size);

		for (uint32 offset = 0; orientations && offset + 32 <= size; offset += 32) {
			QuickTimeVr::CubicFace face;

			face.w = readFloat(orientations + offset);
			face.x = readFloat(orientations + offset + 4);
			face.y = readFloat(orientations + offset + 8);
			face.z = readFloat(orientations + offset + 12);
			face.centerX = readFloat(orientations + offset + 16);
			face.centerY = readFloat(orientations + offset + 20);
			face.aspect = readFloat(orientations + offset + 24);
			face.skew = readFloat(orientations + offset + 28);
			cube.faces.push_back(face);
		}

		return true;
	}

	static Graphics::PixelFormat pictureFormat() {
		return Graphics::PixelFormat(4, 8, 8, 8, 8, 16, 8, 0, 24);
	}

public:
	// A node of solid faces: the colour at the points of every view is the one of the face that the
	// view looks at.
	void testSolidCubesShowTheirFaces() {
		static const char *const names[] = {"cube_solid_faces.mov", "cube_solid_faces_permuted.mov", "cube_solid_faces_nocufa.mov"};

		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		for (uint m = 0; m < ARRAYSIZE(names); m++) {
			Movie movie;
			bool opened = open(names[m], movie);

			TS_ASSERT(opened);
			if (!opened)
				continue;

			QuickTime::Version version = QuickTime::kVersion5_02;
			QuickTimeVr::CubicView view(version, movie.node);
			RawFaces decoder(*movie.source);
			Graphics::ManagedSurface picture(128, 128, pictureFormat());

			TS_ASSERT(view.load(decoder, pictureFormat()));
			view.setViewSize(128, 128);

			// the node starts as its file says, and may be moved in the ranges of the file
			QuickTimeVr::ViewState start = view.viewState();
			float minimum;
			float maximum;

			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(start.pan, true), 0.0f, 0.01f);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(start.tilt, true), 0.0f, 0.01f);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(start.fieldOfView, true), 90.0f, 0.01f);
			TS_ASSERT_EQUALS(view.getConstraints(QuickTimeVr::kViewPan, minimum, maximum), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(minimum, true), 0.0f, 0.01f);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(maximum, true), 360.0f, 0.01f);
			TS_ASSERT_EQUALS(view.getConstraints(QuickTimeVr::kViewTilt, minimum, maximum), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(minimum, true), -90.0f, 0.01f);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(maximum, true), 90.0f, 0.01f);
			TS_ASSERT_EQUALS(view.getConstraints(QuickTimeVr::kViewFieldOfView, minimum, maximum), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(minimum, true), 5.0f, 0.01f);
			TS_ASSERT_DELTA(QuickTimeVr::radiansToDegrees(maximum, true), 120.0f, 0.01f);

			for (uint v = 0; v < ARRAYSIZE(QuickTimeVrCubicRefs::kSolidViews); v++) {
				const QuickTimeVrCubicRefs::SolidView &expected = QuickTimeVrCubicRefs::kSolidViews[v];

				view.setPan(radians((float)expected.pan));
				view.setTilt(radians((float)expected.tilt));
				view.setFieldOfView(radians((float)expected.fieldOfView));
				TS_ASSERT(view.draw(picture, Common::Rect(0, 0, 128, 128), QuickTimeVr::kImagingStatic));

				for (int p = 0; p < expected.count; p++) {
					const QuickTimeVrCubicRefs::SolidPoint &point = expected.points[p];
					const byte *pixel = (const byte *)picture.getBasePtr(point.x, point.y);

					// the bytes of a pixel are blue, green, red and alpha
					TS_ASSERT_LESS_THAN(abs((int)pixel[2] - point.red), 7);
					TS_ASSERT_LESS_THAN(abs((int)pixel[1] - point.green), 7);
					TS_ASSERT_LESS_THAN(abs((int)pixel[0] - point.blue), 7);
				}
			}
		}
	}

	void testPanoramaCubesAreTheOnesOfTheOriginal() {
		static const char *const names[] = {"cube_pano_synthetic.mov", "cube_pano_abandoned_parking.mov"};
		const uint64 *const hashes[] = {QuickTimeVrCubicRefs::kSyntheticHashes, QuickTimeVrCubicRefs::kParkingHashes};

		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		for (uint m = 0; m < ARRAYSIZE(names); m++) {
			Movie movie;
			bool opened = open(names[m], movie);

			TS_ASSERT(opened);
			if (!opened)
				continue;

			QuickTime::Version version = QuickTime::kVersion5_02;
			QuickTimeVr::CubicView view(version, movie.node);
			RawFaces decoder(*movie.source);
			Graphics::ManagedSurface picture(512, 512, pictureFormat());

			TS_ASSERT(view.load(decoder, pictureFormat()));
			view.setViewSize(512, 512);
			for (uint v = 0; v < ARRAYSIZE(QuickTimeVrCubicRefs::kPanoramaViews); v++) {
				const int *angles = QuickTimeVrCubicRefs::kPanoramaViews[v];

				view.setPan(radians((float)angles[0]));
				view.setTilt(radians((float)angles[1]));
				view.setFieldOfView(radians((float)angles[2]));
				TS_ASSERT(view.draw(picture, Common::Rect(0, 0, 512, 512), QuickTimeVr::kImagingStatic));

				uint64 hash = 0xcbf29ce484222325ull;

				for (int y = 0; y < 512; y++) {
					const byte *row = (const byte *)picture.getBasePtr(0, y);

					for (int x = 0; x < 512; x++)
						hash = QuickTimeVrCubicTest::hashBytes(row + x * 4, 3, hash);
				}

				TS_ASSERT_EQUALS(hash, hashes[m][v]);
			}
		}
	}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!QuickTimeAtomsFiles::corpusFolder().empty()) {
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

	QuickTimeVrCubicMoviesTestSuite() : _systemInstalled(false) {}

private:
	bool _systemInstalled;
};
