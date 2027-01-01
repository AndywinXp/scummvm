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
// time, the status, the size and the md5), and with the files of the same lines that
// imap_frames_past_<release>.tsv (times after the end of the movie), imap_frames_c_<release>.tsv
// (movies with a video track that gives a matrix or a graphics mode, with a picture as the region
// of a tween and with a text track that has inputs), imap_frames_d_<release>.tsv (video tracks
// and sprite images of the codecs, scaled), imap_frames_d1_<release>.tsv (images of one bit and of fewer bits, run length
// codes and component video), imap_frames_p_<release>.tsv (pictures of the curve codec) and imap_frames_f_<release>.tsv (video tracks that
// give their pictures to sprites, whose size is not a multiple of four pixels or whose frames depend on the ones
// before) hold. A movie of a name that starts with "imap/" is in the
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
			{"imap/b2_vsource_x2_svq1.mov", 502, "Sorenson Video 1 as a sprite image of 5.02: two columns of a block are another colour in the original"},
			{"imap/b2_small_svq1.mov", 412, "Sorenson Video 1 as a sprite image that is made smaller: the original converts and scales its planes in one step"},
			{"imap/b2_small_svq1.mov", 502, "Sorenson Video 1 as a sprite image that is made smaller: the original converts and scales its planes in one step"},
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
	static Common::String ppmDigest(const Graphics::Surface &surface, const byte *palette) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint32 pixel = 0;
				if (surface.format.bytesPerPixel == 1 && palette) {
					const byte index = *(const byte *)surface.getBasePtr(x, y);
					ppm.push_back(palette[index * 3]);
					ppm.push_back(palette[index * 3 + 1]);
					ppm.push_back(palette[index * 3 + 2]);
					continue;
				}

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

		// For each release: the pictures at the times of the movies, at a time after their end, and of
		// the movies with a video track that gives a matrix or a mode, a picture as the region of a
		// tween and a text track that has the inputs of QuickTime 5
		static const struct {
			const char *files[7];
			int release;
			QuickTime::Version version;
		} releases[] = {{{"imap_frames_300.tsv", "imap_frames_past_300.tsv", "imap_frames_c_300.tsv", "imap_frames_d_300.tsv", "imap_frames_d1_300.tsv",
				"imap_frames_f_300.tsv", "imap_frames_p_300.tsv"}, 300, QuickTime::kVersion3_0},
			{{"imap_frames_412.tsv", "imap_frames_past_412.tsv", "imap_frames_c_412.tsv", "imap_frames_d_412.tsv", "imap_frames_d1_412.tsv",
				"imap_frames_f_412.tsv", "imap_frames_p_412.tsv"}, 412, QuickTime::kVersion4_12},
			{{"imap_frames_502.tsv", "imap_frames_past_502.tsv", "imap_frames_c_502.tsv", "imap_frames_d_502.tsv", "imap_frames_d1_502.tsv",
				"imap_frames_f_502.tsv", "imap_frames_p_502.tsv"}, 502, QuickTime::kVersion5_02}};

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

		for (int pass = 0; pass < 21; pass++) {
			const int r = pass / 7;
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + releases[r].files[pass % 7], bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());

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

				// the display of 16 bits of the original has words of 15 bits
				Rig rig(releases[r].version, false, depth == 16 ? 15 : (uint)depth);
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

				const bool same = surface && surface->w == width && surface->h == height && ppmDigest(*surface, movie->palette()) == md5;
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
