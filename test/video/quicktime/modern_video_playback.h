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
#define FORBIDDEN_SYMBOL_EXCEPTION_strtoul
#define FORBIDDEN_SYMBOL_EXCEPTION_atoi

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_icm_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The pictures that a movie shows while a script of calls plays it, against the pictures that the
// original QuickTime shows for the same movie and the same calls. QUICKTIME_PLAYBACK_REFS names a
// folder with a file playback_<release>.tsv for each release (300, 412 and 502); each line holds
// the name of a movie of the folder that QUICKTIME_IMAP_MOVIES names, a script, and the pictures
// that the original showed one after the other, as a hash of the red, green and blue bytes of the
// picture of the movie in the order of the rows, the same hash again after it is shown being left
// out. The script is a list of calls separated by ';': a:<0|1> makes the movie active, c:<hex>
// prepares the movie for a rate (16.16 in hexadecimal) from the time that it is at and sets the
// rate, r:<hex> sets the rate, t:<n> sets the time, g:<n> sets the time and runs one task and w:<ms>
// runs a task every 5 ms of the clock for that long. Without the variables the test passes at once.

namespace QuickTimeModernVideoPlaybackTest {

uint32 hashOfPicture(const Graphics::Surface &surface) {
	uint32 hash = 2166136261u;
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			uint32 pixel = 0;
			if (surface.format.bytesPerPixel == 4)
				pixel = *(const uint32 *)surface.getBasePtr(x, y);
			else if (surface.format.bytesPerPixel == 2)
				pixel = *(const uint16 *)surface.getBasePtr(x, y);
			else
				pixel = *(const byte *)surface.getBasePtr(x, y);

			uint8 rgb[3];
			surface.format.colorToRGB(pixel, rgb[0], rgb[1], rgb[2]);
			for (int i = 0; i < 3; i++)
				hash = (hash ^ rgb[i]) * 16777619u;
		}
	}

	return hash;
}

// The text up to the next separator, which is taken off the text
Common::String takeField(Common::String &text, char separator) {
	uint end = 0;
	while (end < text.size() && text[end] != separator)
		end++;

	const Common::String field = text.substr(0, end);
	text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();
	return field;
}

// Plays the script and gives the hashes of the pictures that the movie showed, one for each change
Common::Array<uint32> play(QuickTimeModernMovieTest::Rig &rig, QuickTimeModern::ModernMovie *movie, Common::String script) {
	Common::Array<uint32> pictures;
	while (!script.empty()) {
		const Common::String call = takeField(script, ';');
		if (call.size() < 3)
			continue;

		const char *argument = call.c_str() + 2;
		bool tasks = false;
		switch (call[0]) {
		case 'a':
			movie->setActive(atoi(argument) != 0);
			break;
		case 'c':
			movie->preroll(movie->getCurrentTime(), (QuickTime::Fixed)(int32)strtoul(argument, nullptr, 16));
			movie->setRate((QuickTime::Fixed)(int32)strtoul(argument, nullptr, 16));
			break;
		case 'r':
			movie->setRate((QuickTime::Fixed)(int32)strtoul(argument, nullptr, 16));
			break;
		case 't':
			movie->setCurrentTime((QuickTime::TimeValue)strtoul(argument, nullptr, 10));
			break;
		case 'g':
			movie->setCurrentTime((QuickTime::TimeValue)strtoul(argument, nullptr, 10));
			rig.runtime().taskMovie(movie);
			break;
		case 'w':
			tasks = true;
			break;
		default:
			break;
		}

		if (tasks) {
			const uint32 until = rig.clock.millis() + (uint32)strtoul(argument, nullptr, 10);
			while (rig.clock.millis() < until) {
				rig.runtime().taskMovie(movie);
				const uint32 hash = hashOfPicture(movie->compositor().surface().rawSurface());
				if (pictures.empty() || pictures.back() != hash)
					pictures.push_back(hash);

				rig.clock.advance(5);
			}
		} else {
			const uint32 hash = hashOfPicture(movie->compositor().surface().rawSurface());
			if (pictures.empty() || pictures.back() != hash)
				pictures.push_back(hash);
		}
	}

	return pictures;
}

} // End of namespace QuickTimeModernVideoPlaybackTest

class QuickTimeModernVideoPlaybackTestSuite : public CxxTest::TestSuite {
public:
	void test_the_pictures_of_a_played_movie_are_the_ones_of_the_original() {
		using namespace QuickTimeModernVideoPlaybackTest;

		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_PLAYBACK_REFS");
		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_IMAP_MOVIES");
		if (references.empty() || movies.empty())
			return;

		QuickTimeModernIcmTest::IcmWorld world;

		static const struct {
			int release;
			QuickTime::Version version;
		} releases[] = {{300, QuickTime::kVersion3_0}, {412, QuickTime::kVersion4_12}, {502, QuickTime::kVersion5_02}};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(Common::String::format("%s/playback_%d.tsv", references.c_str(), releases[r].release), bytes))
				continue;

			Common::String text((const char *)bytes.data(), bytes.size());
			while (!text.empty()) {
				const Common::String line = takeField(text, '\n');
				if (line.empty() || line[0] == '#')
					continue;

				Common::String rest = line;
				const Common::String name = takeField(rest, '\t');
				const Common::String script = takeField(rest, '\t');

				Common::Array<uint32> expected;
				while (!rest.empty()) {
					const Common::String hash = takeField(rest, ' ');
					if (!hash.empty())
						expected.push_back((uint32)strtoul(hash.c_str(), nullptr, 16));
				}

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + name, file))
					continue;

				QuickTimeModernMovieTest::Rig rig(releases[r].version, false, 32);
				QuickTimeModern::ModernMovie *movie = rig.openFile(file);
				if (!movie) {
					TS_FAIL(Common::String::format("%s does not open at %d", name.c_str(), releases[r].release).c_str());
					continue;
				}

				const Common::Array<uint32> shown = play(rig, movie, script);
				if (shown != expected)
					TS_FAIL(Common::String::format("%s at %d shows %u pictures where the original shows %u for the calls %s", name.c_str(),
						releases[r].release, shown.size(), expected.size(), script.c_str()).c_str());

				rig.runtime().closeMovie(movie);
			}
		}
	}
};
