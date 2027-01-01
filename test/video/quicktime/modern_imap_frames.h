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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/md5.h"
#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The pictures of the movies whose tracks are modified by other tracks (tween tracks that give a
// matrix, a graphics mode or a clip to a track, or the properties and the images of the sprites of
// a sprite track) against the output of the original QuickTime for the same movies: the md5 of the
// PPM that the original writes for a movie at a time on a display of 32 bits.
//
// QUICKTIME_IMAP_REFS names the folder with imap_frames_300.tsv, imap_frames_412.tsv and
// imap_frames_502.tsv (one line for each movie and time: the movie, the release, the depth, the
// time, the status, the size and the md5). A movie of a name that starts with "imap/" is in the
// folder that QUICKTIME_IMAP_MOVIES names, one that starts with "original/" is in the folder of
// QUICKTIME_ORIGINAL_MOVIES and one that starts with "corpus/" is in the one of QUICKTIME_TEST_MOVIES.
// Without the variables the test passes at once.
//
// Some of the pictures are not the ones of the original yet, for a reason that is not the modifier:
// the table below names each movie, the releases and the reason. A movie of the table has to have a
// picture that differs (some of its times may be the same); the test fails when all of them are the
// ones of the original, so that the table is looked at again.

class QuickTimeModernImapFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

	struct Difference {
		const char *movie;       // The name of the movie in the references.
		int release;             // 300, 412 or 502; 0 for all.
		const char *reason;
	};

	static const Difference *differences(uint &count) {
		static const Difference table[] = {
			{"imap/imap_sprite_matrix_polygon.mov", 0, "the sprites are not drawn through a matrix with a perspective part"},
			{"imap/imap_sprite_static_perspective.mov", 0, "the sprites are not drawn through a matrix with a perspective part"},
			{"imap/imap_matrix_polygon_1.mov", 412, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_polygon_1.mov", 502, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_polygon_2.mov", 412, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_polygon_2.mov", 502, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_polygon_3.mov", 412, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_polygon_3.mov", 502, "a polygon of fewer than four points gives a degenerate matrix that is drawn a row off"},
			{"imap/imap_matrix_with_track_matrix.mov", 0, "the last column of a track that is scaled to a size that is not a whole number is a shade off"},
			{"imap/imap_samples_matrix.mov", 0, "a video track as the source of a matrix: the original draws the track as a flat colour"},
			{"imap/imap_sprite_video_image_scaled.mov", 0, "the picture of a video track that a sprite scales is smoothed here, the original repeats pixels"},
			{"original/qt3.0_cd_mac/Electrifier_Fire_28K.mov", 0, "the fire codec is not made"},
			{"original/qt3.0_cd_mac/myofficefire.mov", 300, "the fire codec is not made"},
			{"original/qt3.0_cd_mac/Electrifier_Ripples_33K.mov", 0, "the ripple codec is not made"},
			{"original/qt3.0_cd_mac/Pool_with_video.mov", 0, "the ripple codec is not made"},
			{"original/qt3.0_cd_mac/Electrifier_Apple_Spin_3K.mov", 0, "the curve codec draws no rotation"},
			{"original/qt3.0_cd_mac/Electrifier_Roadster_28K.mov", 0, "the curve codec draws only the fills of one colour"},
			{"original/qt3.0_cd_mac/Electrifier_1984_Video_211K.mov", 0,
				"a sprite scales the picture of a video track: smoothed here, repeated in the original"},
			{"original/qt3.0_cd_mac/Electrifier_3D_Truck_26K.mov", 0, "the 3D track is not made"}
		};

		count = ARRAYSIZE(table);
		return table;
	}

	static const char *knownReason(const Common::String &movie, int release) {
		uint count = 0;
		const Difference *table = differences(count);
		for (uint i = 0; i < count; i++) {
			if (movie == table[i].movie && (table[i].release == 0 || table[i].release == release))
				return table[i].reason;
		}

		return nullptr;
	}

	// The md5 of the PPM: P6, the size, 255, then red, green and blue of each pixel
	static Common::String ppmDigest(const Graphics::Surface &surface) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint32 pixel = 0;
				if (surface.format.bytesPerPixel == 4)
					pixel = *(const uint32 *)surface.getBasePtr(x, y);
				else
					pixel = *(const uint16 *)surface.getBasePtr(x, y);

				uint8 red, green, blue;
				surface.format.colorToRGB(pixel, red, green, blue);
				ppm.push_back(red);
				ppm.push_back(green);
				ppm.push_back(blue);
			}
		}

		Common::MemoryReadStream stream(ppm.data(), ppm.size());
		return Common::computeStreamMD5AsString(stream);
	}

	QuickTimeModernIcmTest::IcmWorld *_world;

public:
	void setUp() { _world = new QuickTimeModernIcmTest::IcmWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_the_modified_tracks_are_those_of_the_original() {
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		const Common::String generated = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_MOVIES");
		const Common::String original = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (references.empty() || generated.empty())
			return;

		static const struct {
			const char *file;
			int release;
			QuickTime::Version version;
		} releases[] = {{"imap_frames_300.tsv", 300, QuickTime::kVersion3_0}, {"imap_frames_412.tsv", 412, QuickTime::kVersion4_12},
			{"imap_frames_502.tsv", 502, QuickTime::kVersion5_02}};

		// What was found for each movie and release of the table: how many pictures differ
		struct Group {
			Common::String movie;
			int release;
			uint pictures;
			uint different;
		};

		Common::Array<Group> groups;
		Common::String report;
		uint compared = 0, equal = 0, expected = 0, differ = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + releases[r].file, bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			Rig rig(releases[r].version, false, 32);

			while (!text.empty()) {
				uint end = 0;
				while (end < text.size() && text[end] != '\n')
					end++;

				const Common::String line = text.substr(0, end);
				text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
				if (line.empty() || line[0] == '#')
					continue;

				char name[512], release[8], status[32], md5[64];
				int depth, time, width, height;
				if (sscanf(line.c_str(), "%511[^\t]\t%7s\t%d\t%d\t%31s\t%d\t%d\t%63s", name, release, &depth, &time, status, &width, &height, md5) != 8)
					continue;

				if (Common::String(status) != "ok")
					continue;

				const Common::String movieName(name);
				Common::String path;
				if (movieName.hasPrefix("imap/"))
					path = generated + "/" + (movieName.c_str() + 5);
				else if (movieName.hasPrefix("original/") && !original.empty())
					path = original + "/" + (movieName.c_str() + 9);
				else if (movieName.hasPrefix("corpus/") && !corpus.empty())
					path = corpus + "/" + (movieName.c_str() + 7);
				else
					continue;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(path, file))
					continue;

				ModernMovie *movie = rig.openFile(file);
				rig.runtime().getMoviesError();
				if (!movie) {
					report += Common::String::format("  %s release %d: not opened\n", name, releases[r].release);
					differ++;
					continue;
				}

				// the original puts a box that does not start at the origin there
				if (movie->box().left != 0 || movie->box().top != 0)
					movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

				movie->setCurrentTime(time);
				const Graphics::Surface *surface = movie->render();
				compared++;

				const bool same = surface && surface->w == width && surface->h == height && ppmDigest(*surface) == md5;
				const char *known = knownReason(movieName, releases[r].release);
				if (known) {
					uint place = 0;
					while (place < groups.size() && !(groups[place].movie == movieName && groups[place].release == releases[r].release))
						place++;

					if (place == groups.size()) {
						Group group;
						group.movie = movieName;
						group.release = releases[r].release;
						group.pictures = 0;
						group.different = 0;
						groups.push_back(group);
					}

					groups[place].pictures++;
					groups[place].different += same ? 0 : 1;
					expected += same ? 0 : 1;
					equal += same ? 1 : 0;
				} else if (same) {
					equal++;
				} else {
					differ++;
					if (differ < 40)
						report += Common::String::format("  %s release %d time %d: another picture\n", name, releases[r].release, time);
				}

				rig.runtime().closeMovie(movie);
			}
		}

		// A movie of the table that has no picture that differs is the picture of the original now
		for (uint i = 0; i < groups.size(); i++) {
			if (groups[i].different == 0) {
				report += Common::String::format("  %s release %d: now the pictures of the original (%s)\n", groups[i].movie.c_str(), groups[i].release,
					knownReason(groups[i].movie, groups[i].release));
				differ++;
			}
		}

		const Common::String summary = Common::String::format("%u pictures compared: %u equal, %u different as the table says, %u not as expected\n", compared,
			equal, expected, differ);
		TS_WARN((summary + report).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
		TS_ASSERT(compared > 0u);
	}
};
