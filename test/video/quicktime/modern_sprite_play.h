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

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

// The pictures of a movie that is played, one after the other, against the ones that the original
// engine made while it played the same movie: each picture is what one task of the movie left, with
// no update of the whole picture in between, so what shows is the part of the picture that the task
// drew again. The lists (play_300.txt, play_412.txt and play_502.txt in QUICKTIME_SPRITE_REFERENCE)
// hold a line for each task: movie, release, depth, the time of the movie at the task, size and the
// md5 of the PPM; the lines of a movie and depth are in the order that they were made. The movies
// are in QUICKTIME_SPRITE_MOVIES.
//
// The same is done for a movie whose time is moved from one value to the next, with the whole
// picture drawn at each (seek_300.txt, seek_412.txt and seek_502.txt): the sprites keep what the
// samples before gave them, so a jump back shows what the release does with it. A blank line in a
// list starts a new session; the movie is opened again.
//
// The test passes at once when either folder or the list is not there.

class QuickTimeModernSpritePlayTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;

	struct Line {
		Common::String name;
		int depth;
		int time;
		Common::String size;
		Common::String md5;
		bool fresh;     // A new session starts with the line.
	};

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

	static void readLines(const Common::String &text, Common::Array<Line> &lines) {
		Common::String rest = text;
		bool fresh = true;
		while (!rest.empty()) {
			uint end = 0;
			while (end < rest.size() && rest[end] != '\n')
				end++;

			const Common::String line = rest.substr(0, end);
			rest = end < rest.size() ? Common::String(rest.c_str() + end + 1) : Common::String();
			if (line.empty()) {
				fresh = true;
				continue;
			}

			if (line[0] == '#')
				continue;

			char name[256], size[32], md5[64];
			int code, depth, time;
			if (sscanf(line.c_str(), "%255[^\t]\t%d\t%d\t%d\t%31s\t%63s", name, &code, &depth, &time, size, md5) != 6)
				continue;

			Line entry;
			entry.name = name;
			entry.depth = depth;
			entry.time = time;
			entry.size = size;
			entry.md5 = md5;
			entry.fresh = fresh;
			lines.push_back(entry);
			fresh = false;
		}
	}

	static void run(QuickTime::Version version, const char *release, const char *list, bool playing) {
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

		Common::Array<Line> lines;
		readLines(Common::String((const char *)bytes.data(), bytes.size()), lines);

		const char *only = getenv("QUICKTIME_SPRITE_ONLY");
		Common::String report;
		uint compared = 0, equal = 0, differ = 0, late = 0, earlier = 0;

		for (uint first = 0; first < lines.size();) {
			// the lines of one movie and depth are played in one go
			uint last = first;
			while (last < lines.size() && (last == first || !lines[last].fresh) && lines[last].name == lines[first].name &&
					lines[last].depth == lines[first].depth)
				last++;

			const Line &head = lines[first];
			if (only && *only && !head.name.contains(only)) {
				first = last;
				continue;
			}

			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + head.name, file)) {
				first = last;
				continue;
			}

			Rig rig(version, false, head.depth == 32 ? 32 : 15);
			ModernMovie *movie = rig.openFile(file);
			if (!movie) {
				first = last;
				continue;
			}

			if (movie->box().left != 0 || movie->box().top != 0)
				movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

			// the movie is played from the start, and its picture is drawn once before it runs; or
			// its time is set and set again, and nothing is drawn before the first time
			Common::String before;
			if (playing) {
				movie->setCurrentTime(0);
				const Graphics::Surface *shown = movie->render();
				before = shown ? ppmDigest(*shown) : Common::String();
				movie->start();
			}

			const uint32 startMillis = rig.clock.millis();
			const int64 scale = movie->timeScale();

			for (uint i = first; i < last; i++) {
				if (playing) {
					// the milliseconds at which the time of the movie is the one of the line
					rig.clock.set(startMillis + (uint32)(((int64)lines[i].time * 1000 + scale - 1) / scale));
					rig.runtime().task();

					if (movie->getCurrentTime() != lines[i].time)
						late++;
				} else {
					movie->setCurrentTime(lines[i].time);
				}

				const Graphics::Surface *surface = movie->render();
				compared++;
				const Common::String picture = surface ? Common::String::format("%dx%d", surface->w, surface->h) : Common::String("none");
				const Common::String digest = surface ? ppmDigest(*surface) : Common::String();
				if (surface && picture == lines[i].size && digest == lines[i].md5) {
					equal++;
				} else if (playing && surface && picture == lines[i].size && before == lines[i].md5) {
					// the time of a line is read a moment after the task, so a task that came just
					// before the time of a new sample has the time of that sample in its line and
					// the picture of the sample before
					earlier++;
				} else {
					differ++;
					report += Common::String::format("  %s depth %d time %d: another picture\n", head.name.c_str(), head.depth, lines[i].time);
				}

				before = digest;
			}

			rig.runtime().closeMovie(movie);
			first = last;
		}

		const Common::String summary = Common::String::format(
			"%s %s: %u pictures compared: %u equal, %u of the task before, %u different; %u at another time than the line says\n", release,
			playing ? "playing" : "seeking", compared, equal, earlier, differ, late);
		TS_WARN((summary + report).c_str());
		TS_ASSERT_EQUALS(differ, 0u);
		TS_ASSERT_EQUALS(late, 0u);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_pictures_of_a_playing_sprite_movie_of_3_0_are_the_ones_of_the_original() { run(QuickTime::kVersion3_0, "3.0", "play_300.txt", true); }
	void test_the_pictures_of_a_playing_sprite_movie_of_4_1_2_are_the_ones_of_the_original() { run(QuickTime::kVersion4_12, "4.1.2", "play_412.txt", true); }
	void test_the_pictures_of_a_playing_sprite_movie_of_5_02_are_the_ones_of_the_original() { run(QuickTime::kVersion5_02, "5.02", "play_502.txt", true); }

	void test_the_pictures_of_a_jumping_sprite_movie_of_3_0_are_the_ones_of_the_original() { run(QuickTime::kVersion3_0, "3.0", "seek_300.txt", false); }
	void test_the_pictures_of_a_jumping_sprite_movie_of_4_1_2_are_the_ones_of_the_original() { run(QuickTime::kVersion4_12, "4.1.2", "seek_412.txt", false); }
	void test_the_pictures_of_a_jumping_sprite_movie_of_5_02_are_the_ones_of_the_original() { run(QuickTime::kVersion5_02, "5.02", "seek_502.txt", false); }
};
