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

#include "common/md5.h"
#include "common/stream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The pictures of the wired action movies of the corpus, played with the controller on, against the ones that the original engine made while it
// played the same movies. The movies (QUICKTIME_WIRED_MOVIES) are the ones that the movie generator/gen_wired.py makes; the lists
// (play_300.txt, play_412.txt and play_502.txt in QUICKTIME_WIRED_REFERENCE) hold a line for each picture of the original:
//
//   movie <TAB> 0 <TAB> depth <TAB> movie time <TAB> width x height <TAB> md5 of the PPM <TAB> tick
//
// the picture is the rectangle of the movie (the controller bar below it is not in it), the time is the movie time that the original had when the
// picture was taken, the tick is the pass of its loop (one pass is 1/30 of a second). A line "# movie pass" says that the movie is compared
// at equal ticks (QuickTime VR movies, whose movie time follows the view, and movies that jump in time); the others are compared at equal movie
// times: the movie plays in passes of 33 ms until its time is the one of the line or later. The test says how many pictures are equal, how many
// are not and at which movie time the library was when it took them; it passes at once when a folder or a list is not there.
//
// QUICKTIME_WIRED_ONLY (a part of a movie name) asks for one movie, QUICKTIME_WIRED_RELEASE (the first number of 3.0, 4.1.2 or 5.02) for one release.

class QuickTimeModernWiredCorpusTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

	struct Line {
		Common::String name;
		int depth;
		int time;
		int width;
		int height;
		Common::String md5;
		int tick;
		bool byTicks;
	};

	static Common::String rectDigest(const Graphics::Surface &surface, int width, int height) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", width, height);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < height; y++) {
			for (int x = 0; x < width; x++) {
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

	static void readLines(const Common::String &text, Common::Array<Line> &lines) {
		Common::String rest = text;
		Common::Array<Common::String> byTicks;
		while (!rest.empty()) {
			uint end = 0;
			while (end < rest.size() && rest[end] != '\n')
				end++;

			const Common::String line = rest.substr(0, end);
			rest = end < rest.size() ? Common::String(rest.c_str() + end + 1) : Common::String();
			if (line.empty())
				continue;

			if (line[0] == '#') {
				char name[256], mode[16];
				if (sscanf(line.c_str(), "# %255s %15s", name, mode) == 2 && Common::String(mode) == "pass")
					byTicks.push_back(name);

				continue;
			}

			char name[256], size[32], md5[64];
			int code, depth, time, tick;
			if (sscanf(line.c_str(), "%255[^\t]\t%d\t%d\t%d\t%31s\t%63s\t%d", name, &code, &depth, &time, size, md5, &tick) != 7)
				continue;

			Line entry;
			entry.name = name;
			entry.depth = depth;
			entry.time = time;
			const Common::String dimensions(size);
			const uint cross = dimensions.find('x');
			entry.width = atoi(size);
			entry.height = cross == Common::String::npos ? 0 : atoi(dimensions.c_str() + cross + 1);
			entry.md5 = md5;
			entry.tick = tick;
			entry.byTicks = false;
			for (uint i = 0; i < byTicks.size(); i++) {
				if (byTicks[i] == entry.name)
					entry.byTicks = true;
			}

			lines.push_back(entry);
		}
	}

	static void run(QuickTime::Version version, const char *release, const char *list) {
		const Common::String releaseOnly = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WIRED_RELEASE");
		if (!releaseOnly.empty() && releaseOnly[0] != release[0])
			return;

		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WIRED_MOVIES");
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WIRED_REFERENCE");
		if (movies.empty() || references.empty())
			return;

		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(references + "/" + list, bytes))
			return;

		Common::Array<Line> lines;
		readLines(Common::String((const char *)bytes.data(), bytes.size()), lines);

		const Common::String only = QuickTimeAtomsFiles::environmentValue("QUICKTIME_WIRED_ONLY");
		Common::String report;
		uint compared = 0, equal = 0, differ = 0, missing = 0;

		for (uint first = 0; first < lines.size();) {
			uint last = first;
			while (last < lines.size() && lines[last].name == lines[first].name && lines[last].depth == lines[first].depth)
				last++;

			const Line &head = lines[first];
			if (!only.empty() && !head.name.contains(only)) {
				first = last;
				continue;
			}

			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + head.name, file)) {
				first = last;
				continue;
			}

			// a movie that needs input events (<movie>.events beside it) is played by the harness of the events, not here
			Common::Array<byte> events;
			if (QuickTimeAtomsFiles::readWholeFile(movies + "/" + head.name.substr(0, head.name.size() - 4) + ".events", events)) {
				first = last;
				continue;
			}

			Rig rig(version, false, head.depth >= 24 ? 32 : 15);
			ModernMovie *movie = rig.openFile(file);
			if (!movie) {
				first = last;
				continue;
			}

			if (movie->box().left != 0 || movie->box().top != 0)
				movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

			movie->setControllerVisible(true);
			movie->setActive(true);
			movie->setRate(0x10000);

			uint passes = 0;
			for (uint i = first; i < last; i++) {
				const Line &line = lines[i];
				bool reached = false;
				while (passes < 4000) {
					if (line.byTicks ? (int)passes > line.tick : movie->getCurrentTime() >= line.time) {
						reached = true;
						break;
					}

					rig.clock.advance(33);
					rig.runtime().task();
					passes++;
				}

				if (!reached) {
					missing++;
					report += Common::String::format("  %s time %d: not reached\n", head.name.c_str(), line.time);
					continue;
				}

				const Graphics::Surface *surface = movie->render();
				compared++;
				if (surface && surface->w >= line.width && surface->h >= line.height && rectDigest(*surface, line.width, line.height) == line.md5) {
					equal++;
				} else {
					differ++;
					report += Common::String::format("  %s tick %d time %d (library time %d): another picture\n", head.name.c_str(), line.tick, line.time,
						(int)movie->getCurrentTime());
				}
			}

			rig.runtime().closeMovie(movie);
			first = last;
		}

		const Common::String summary = Common::String::format("%s: %u pictures compared: %u equal, %u different; %u times not reached\n", release,
			compared, equal, differ, missing);
		TS_WARN((summary + report).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
		TS_ASSERT_EQUALS(missing, 0u);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_pictures_of_the_wired_movies_of_3_0_are_the_ones_of_the_original() { run(QuickTime::kVersion3_0, "3.0", "play_300.txt"); }
	void test_the_pictures_of_the_wired_movies_of_4_1_2_are_the_ones_of_the_original() { run(QuickTime::kVersion4_12, "4.1.2", "play_412.txt"); }
	void test_the_pictures_of_the_wired_movies_of_5_02_are_the_ones_of_the_original() { run(QuickTime::kVersion5_02, "5.02", "play_502.txt"); }
};
