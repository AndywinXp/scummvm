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

#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/md5.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_text_refs.h"
#include "video/quicktime/modern/movie.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

// The pictures of the effect movies against the pictures that the original QuickTime made of the same movie, at the same
// times and depths. The files effects_<release>_<depth>.txt of the folder that QUICKTIME_EFFECT_REFS names list, for each movie
// and time, the MD5 sum of the bytes of red, green and blue of the picture ('-' where the original shows no picture: it
// stops with an error). 3.0 reads the rows of a source of 24 bits as rows of 32 bit pixels, so that the last row of the source goes past
// the end of its data and shows what is in memory there: the right quarter of every row is left out of both pictures. The movies are in the folder of
// QUICKTIME_TEST_MOVIES. It passes at once when the folder or the movies are not there.

class QuickTimeModernEffectsFramesTestSuite : public CxxTest::TestSuite {
	static QuickTime::Version versionOf(int release) {
		return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
	}

	static Common::String refsFolder() {
		const char *text = getenv("QUICKTIME_EFFECT_REFS");
		return text && *text ? Common::String(text) : Common::String();
	}

	// The picture as the bytes of red, green and blue, and their sum
	static Common::String sumOf(const Graphics::Surface &surface, bool leaveOutRightQuarter) {
		Common::Array<byte> rgb;
		rgb.resize(surface.w * surface.h * 3);
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				byte *out = &rgb[(y * surface.w + x) * 3];
				if (leaveOutRightQuarter && x >= surface.w * 3 / 4) {
					out[0] = out[1] = out[2] = 0;
					continue;
				}

				const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
				if (surface.format.bytesPerPixel == 4) {
					surface.format.colorToRGB(pixel, out[0], out[1], out[2]);
				} else {
					// Five bits of each channel go to the top of a byte and their top bits are repeated below
					const uint r = (pixel >> 10) & 0x1F, g = (pixel >> 5) & 0x1F, b = pixel & 0x1F;
					out[0] = (byte)((r << 3) | (r >> 2));
					out[1] = (byte)((g << 3) | (g >> 2));
					out[2] = (byte)((b << 3) | (b >> 2));
				}
			}
		}

		Common::MemoryReadStream stream(rgb.data(), rgb.size());
		return Common::computeStreamMD5AsString(stream);
	}

	static bool splitLine(const Common::String &line, Common::String &movie, int32 &time, Common::String &sum) {
		const int first = line.findFirstOf('\t');
		const int second = line.findLastOf('\t');
		if (first < 0 || second <= first)
			return false;

		movie = line.substr(0, first);
		time = (int32)strtol(line.substr(first + 1, second - first - 1).c_str(), nullptr, 10);
		sum = line.substr(second + 1);
		return true;
	}

public:
	void test_the_pictures_of_the_effects_are_the_ones_of_the_original() {
		QuickTimeModernTextRefs::System system;
		const Common::String corpus = QuickTimeModernTextRefs::corpusFolder();
		const Common::String refs = refsFolder();
		if (corpus.empty() || refs.empty())
			return;

		for (int release = 3; release <= 5; release++) {
			for (int depth = 32; depth >= 16; depth -= 16) {
				Common::Array<byte> bytes;
				if (!QuickTimeModernTextRefs::readFile(Common::String::format("%s/effects_%d_%d.txt", refs.c_str(), release, depth), bytes))
					continue;

				Common::HashMap<Common::String, bool> equal;
				Common::Array<Common::String> order;
				QuickTimeModernMovieTest::Rig rig(versionOf(release), false, depth == 32 ? 32 : 15);
				uint start = 0;
				for (uint i = 0; i <= bytes.size(); i++) {
					if (i < bytes.size() && bytes[i] != '\n')
						continue;

					Common::String movie, sum;
					int32 time = 0;
					const Common::String line((const char *)bytes.data() + start, i - start);
					start = i + 1;
					if (!splitLine(line, movie, time, sum) || sum == "-")
						continue;

					Common::Array<byte> file;
					if (!QuickTimeModernTextRefs::readFile(corpus + "/qt4_internetextras/effects/" + movie + ".mov", file))
						continue;

					if (!equal.contains(movie)) {
						equal[movie] = true;
						order.push_back(movie);
					}

					QuickTimeModern::ModernMovie *movieObject = rig.openFile(file);
					if (!movieObject) {
						equal[movie] = false;
						continue;
					}

					movieObject->setCurrentTime(time);
					const Graphics::Surface *surface = movieObject->render();
					if (!surface || sumOf(*surface, release == 3) != sum)
						equal[movie] = false;
				}

				for (uint i = 0; i < order.size(); i++) {
					if (!equal[order[i]])
						TS_FAIL(Common::String::format("%s at %d differs from the original", order[i].c_str(), release).c_str());
				}
			}
		}
	}

	// A movie that plays shows the picture that a movie that stands shows at the time that the first one has reached
	void test_a_playing_effect_shows_the_picture_of_the_time_it_reached() {
		QuickTimeModernTextRefs::System system;
		const Common::String corpus = QuickTimeModernTextRefs::corpusFolder();
		if (corpus.empty())
			return;

		const char *names[] = {"fx_dslv_full", "fx_push_full", "fx_slid_overlap"};
		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Common::Array<byte> file;
			if (!QuickTimeModernTextRefs::readFile(corpus + "/qt4_internetextras/effects/" + names[n] + ".mov", file))
				continue;

			for (int release = 3; release <= 5; release++) {
				QuickTimeModernMovieTest::Rig playing(versionOf(release));
				QuickTimeModern::ModernMovie *movie = playing.openFile(file);
				TS_ASSERT(movie != nullptr);
				if (!movie)
					continue;

				movie->start();
				for (int step = 0; step < 8; step++) {
					playing.clock.advance(100);
					playing.runtime().task();
				}

				const Graphics::Surface *shown = movie->render();
				TS_ASSERT(shown != nullptr);
				const int32 reached = movie->getCurrentTime();
				TS_ASSERT(reached > 0);
				if (!shown || reached <= 0)
					continue;

				const Common::String played = sumOf(*shown, release == 3);

				QuickTimeModernMovieTest::Rig still(versionOf(release));
				QuickTimeModern::ModernMovie *same = still.openFile(file);
				TS_ASSERT(same != nullptr);
				if (!same)
					continue;

				same->setCurrentTime(reached);
				const Graphics::Surface *expected = same->render();
				TS_ASSERT(expected != nullptr);
				if (expected)
					TS_ASSERT_EQUALS(played, sumOf(*expected, release == 3));
			}
		}
	}
};
