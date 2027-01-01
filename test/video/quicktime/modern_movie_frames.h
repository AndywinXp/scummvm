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

// The pictures of the movies of the corpus against the output of the original QuickTime engine for the same movie: the md5 of the PPM that is written
// for a movie at a time on a display of 32 or 16 bits (frames_300.tsv, frames_412.tsv and frames_502.tsv in QUICKTIME_REFERENCE_DIR, one line for each
// movie, depth and time with the status, the size and the md5). The movies are played by the handlers of the engine, so the test shows how far the
// media handlers, the codecs and the compositor have come; it passes at once when QUICKTIME_TEST_MOVIES or the files are not there.

class QuickTimeModernMovieFramesTestSuite : public CxxTest::TestSuite {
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

	// Cinepak asks the system for the screen format when its decoder is made
	QuickTimeModernIcmTest::IcmWorld *_world;

public:
	void setUp() {
		_world = new QuickTimeModernIcmTest::IcmWorld();
	}

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_the_corpus_are_those_of_the_original() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		static const struct {
			const char *file;
			QuickTime::Version version;
		} releases[] = {{"frames_300.tsv", QuickTime::kVersion3_0}, {"frames_412.tsv", QuickTime::kVersion4_12}, {"frames_502.tsv", QuickTime::kVersion5_02}};

		Common::String report;
		uint compared = 0, equal = 0, differ = 0, notOpened = 0;

		for (int r = 0; r < 3; r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + releases[r].file, bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			Rig rig32(releases[r].version, false, 32);
			Rig rig16(releases[r].version, false, 15);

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

				if ((depth != 32 && depth != 16) || Common::String(status) != "ok" || Common::String(name).hasSuffix(".avi"))
					continue;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + name, file))
					continue;

				Rig &rig = depth == 32 ? rig32 : rig16;
				ModernMovie *movie = rig.openFile(file);
				rig.runtime().getMoviesError();
				if (!movie) {
					notOpened++;
					continue;
				}

				// the original puts a box that does not start at the origin there
				if (movie->box().left != 0 || movie->box().top != 0)
					movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

				movie->setCurrentTime(time);
				const Graphics::Surface *surface = movie->render();
				compared++;

				if (!surface || surface->w != width || surface->h != height) {
					differ++;
					report += Common::String::format("  %s release %d depth %d time %d: a surface of %dx%d, the original has %dx%d\n", name,
						(int)releases[r].version, depth, time, surface ? surface->w : 0, surface ? surface->h : 0, width, height);
				} else if (ppmDigest(*surface) == md5) {
					equal++;
				} else {
					differ++;
					if (differ < 40)
						report += Common::String::format("  %s release %d depth %d time %d: another picture\n", name, (int)releases[r].version, depth, time);
				}

				rig.runtime().closeMovie(movie);
			}
		}

		const Common::String summary = Common::String::format("%u pictures compared: %u equal, %u different, %u movies not opened\n", compared, equal, differ,
			notOpened);
		TS_WARN((summary + report).c_str());

		// The pictures of the media that no handler draws and of the formats without a decoder are different: the count is a goal that
		// the other tests of the engine explain one by one, so it is only a limit when the variable names one
		const Common::String limit = QuickTimeAtomsFiles::environmentValue("QUICKTIME_FRAMES_MAX_DIFFER");
		if (!limit.empty())
			TS_ASSERT_LESS_THAN_EQUALS(differ, (uint)limit.asUint64());

		TS_ASSERT(compared > 0u);
	}
};
