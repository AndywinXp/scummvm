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

// The pictures of movies that draw vector pictures (the curve codec of the sprite and video tracks), rotated, scaled and cut by the edge
// of the movie, on displays of 8, 16 and 32 bits, against the output of the original QuickTime for the same movies: the md5 of the PPM
// that the original writes for a movie at a time on a display.
//
// QUICKTIME_IMAP_REFS names the folder with imap_frames_p_300.tsv, imap_frames_p_412.tsv and imap_frames_p_502.tsv (one line for each
// movie, time and display: the movie, the release, the depth, the time, the status, the size and the md5). A movie of a name that starts
// with "imap/" is in the folder that QUICKTIME_IMAP_MOVIES names, one that starts with "original/" is in the folder of
// QUICKTIME_ORIGINAL_MOVIES and one that starts with "corpus/" is in the one of QUICKTIME_TEST_MOVIES. The display of 16 bits of the
// original keeps 5 bits for each colour. Without the variables the test passes at once.

class QuickTimeModernCurveFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

	// The md5 of the PPM: P6, the size, 255, then red, green and blue of each pixel
	static Common::String ppmDigest(const Graphics::Surface &surface, const byte *palette) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint8 red, green, blue;
				if (surface.format.bytesPerPixel == 1 && palette) {
					const byte index = *static_cast<const byte *>(surface.getBasePtr(x, y));
					red = palette[index * 3];
					green = palette[index * 3 + 1];
					blue = palette[index * 3 + 2];
				} else {
					const uint32 pixel = surface.format.bytesPerPixel == 4 ? *static_cast<const uint32 *>(surface.getBasePtr(x, y)) :
						*static_cast<const uint16 *>(surface.getBasePtr(x, y));
					surface.format.colorToRGB(pixel, red, green, blue);
				}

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

	void test_the_pictures_of_the_vector_movies_are_those_of_the_original() {
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_REFS");
		const Common::String generated = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_MOVIES");
		const Common::String original = QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (references.empty())
			return;

		static const struct {
			const char *file;
			int release;
			QuickTime::Version version;
		} releases[] = {{"imap_frames_p_300.tsv", 300, QuickTime::kVersion3_0}, {"imap_frames_p_412.tsv", 412, QuickTime::kVersion4_12},
			{"imap_frames_p_502.tsv", 502, QuickTime::kVersion5_02}};

		Common::String report;
		uint compared = 0, differ = 0;

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + releases[r].file, bytes))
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
				if (movieName.hasPrefix("imap/") && !generated.empty())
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

				// The display of 16 bits of the original has 5 bits for each colour
				Rig rig(releases[r].version, false, depth == 16 ? 15 : depth);
				ModernMovie *movie = rig.openFile(file);
				rig.runtime().getMoviesError();
				compared++;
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
				if (!surface || surface->w != width || surface->h != height || ppmDigest(*surface, movie->palette()) != md5) {
					differ++;
					if (differ < 40)
						report += Common::String::format("  %s release %d depth %d time %d: another picture\n", name, releases[r].release, depth, time);
				}

				rig.runtime().closeMovie(movie);
			}
		}

		const Common::String summary = Common::String::format("%u pictures compared, %u not as the original\n", compared, differ);
		TS_WARN((summary + report).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
	}
};
