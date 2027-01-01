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

#include "common/file.h"
#include "common/md5.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

// The pictures of movies with a track of sprites against the output of the original QuickTime
// engine for the same movie: the md5 of the PPM that it wrote for the movie at a time, on a display
// of 32 or 16 bits. The movies are in the folder that QUICKTIME_SPRITE_MOVIES names, the lists
// (frames_sprite_300.txt, frames_sprite_412.txt and frames_sprite_502.txt: movie, release, depth,
// time, size and md5, separated by tabs) in QUICKTIME_SPRITE_REFERENCE. A line that ends with a tab
// and the word known is a picture that is known to differ, because of something that the drawing of
// the library does differently from the original and that is not in the sprites: it is drawn and
// counted, and does not fail the test. The test passes at once when either folder is not there.

class QuickTimeModernSpriteFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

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

	// The picture as a PPM file, for looking at it when it is not the original's
	static void dump(const Graphics::Surface &surface, const char *path) {
		Common::DumpFile file;
		if (!file.open(Common::Path(Common::String(path))))
			return;

		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		file.write(header.c_str(), header.size());
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
				uint8 rgb[3];
				surface.format.colorToRGB(pixel, rgb[0], rgb[1], rgb[2]);
				file.write(rgb, 3);
			}
		}
	}

	static void run(QuickTime::Version version, const char *release, const char *list) {
		// a single release can be asked for, by the first number of its name
		const char *releaseOnly = getenv("QUICKTIME_SPRITE_RELEASE");
		if (releaseOnly && *releaseOnly && releaseOnly[0] != release[0])
			return;

		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SPRITE_MOVIES");
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SPRITE_REFERENCE");
		if (movies.empty() || references.empty())
			return;

		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + list, bytes))
			return;

		Common::Array<Common::SharedPtr<Rig> > rigs;
		rigs.push_back(Common::SharedPtr<Rig>(new Rig(version, false, 32)));
		rigs.push_back(Common::SharedPtr<Rig>(new Rig(version, false, 15)));

		const char *only = getenv("QUICKTIME_SPRITE_ONLY");
		Common::String text((const char *)bytes.data(), bytes.size());
		Common::String report;
		uint compared = 0, equal = 0, differ = 0, notOpened = 0, knownDiffer = 0, knownEqual = 0;

		while (!text.empty()) {
			uint end = 0;
			while (end < text.size() && text[end] != '\n')
				end++;

			const Common::String line = text.substr(0, end);
			text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
			if (line.empty() || line[0] == '#')
				continue;

			char name[256], size[32], md5[64];
			int code, depth, time;
			if (sscanf(line.c_str(), "%255[^\t]\t%d\t%d\t%d\t%31s\t%63s", name, &code, &depth, &time, size, md5) != 6)
				continue;

			if ((depth != 32 && depth != 16) || Common::String(md5) == "-" || (only && *only && !Common::String(name).contains(only)))
				continue;

			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + name, file))
				continue;

			const bool known = line.contains("\tknown");
			Rig &rig = *rigs[depth == 32 ? 0 : 1];
			ModernMovie *movie = rig.openFile(file);
			rig.runtime().getMoviesError();
			if (!movie) {
				notOpened++;
				continue;
			}

			if (movie->box().left != 0 || movie->box().top != 0)
				movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

			movie->setCurrentTime(time);
			const Graphics::Surface *surface = movie->render();
			compared++;

			const char *dumpTo = getenv("QUICKTIME_SPRITE_DUMP");
			const char *dumpTime = getenv("QUICKTIME_SPRITE_TIME");
			if (surface && dumpTo && *dumpTo && only && *only && Common::String(name).contains(only) && time == atoi(dumpTime ? dumpTime : "0"))
				dump(*surface, Common::String::format("%s_%d_%d.ppm", dumpTo, depth, time).c_str());

			const Common::String picture = surface ? Common::String::format("%dx%d", surface->w, surface->h) : Common::String("none");
			const bool same = surface && picture == size && ppmDigest(*surface) == md5;
			if (known) {
				if (same)
					knownEqual++;
				else
					knownDiffer++;
			} else if (same) {
				equal++;
			} else {
				differ++;
				report += Common::String::format("  %s depth %d time %d: %s\n", name, depth, time, picture == size ? "another picture" : "another size");
			}

			rig.runtime().closeMovie(movie);
		}

		const Common::String summary = Common::String::format(
			"%s: %u pictures compared: %u equal, %u different, %u movies not opened; known to differ: %u differ, %u equal\n", release, compared, equal, differ,
			notOpened, knownDiffer, knownEqual);
		TS_WARN((summary + report).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_pictures_of_sprite_movies_of_3_0_are_the_ones_of_the_original() { run(QuickTime::kVersion3_0, "3.0", "frames_sprite_300.txt"); }
	void test_the_pictures_of_sprite_movies_of_4_1_2_are_the_ones_of_the_original() { run(QuickTime::kVersion4_12, "4.1.2", "frames_sprite_412.txt"); }
	void test_the_pictures_of_sprite_movies_of_5_02_are_the_ones_of_the_original() { run(QuickTime::kVersion5_02, "5.02", "frames_sprite_502.txt"); }
};
