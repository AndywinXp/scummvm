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

#include "common/fs.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/md5.h"
#include "common/memstream.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "video/quicktime/modern/movie.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

// The pictures of the effect movies played at high quality against the pictures that the original QuickTime made of the same
// movies, at the same times, releases and display depths. The folder that QUICKTIME_EFFECT_QUALITY_REFS names has the movies
// (movies/<name>.mov) and, for each release and depth, a list effects_quality_<release>_<depth>.txt with the MD5 sum of the red,
// green and blue bytes of the picture for every movie and time ('-' where the original shows no picture because it stops with an
// error). The test passes at once when the variable is not set.

namespace QuickTimeModernEffectsQualityTest {

// A picture that is not equal to the original's yet: the name of the movie, the release (3, 4 or 5) and the depth
struct Difference {
	const char *movie;
	int release;
	int depth;
};

const Difference kKnownDifferences[] = {
	{nullptr, 0, 0}
};

class System {
public:
	System() : _installed(false) {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		_installed = true;
#endif
	}

	~System() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_installed)
			Common::uninstall_null_g_system();
#endif
	}

private:
	bool _installed;
};

bool readFile(const Common::String &path, Common::Array<byte> &bytes) {
	Common::FSNode node{Common::Path(path)};
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return false;

	const int64 size = stream->size();
	bytes.resize((uint32)size);
	const uint32 got = size ? stream->read(bytes.data(), (uint32)size) : 0;
	delete stream;
	return got == (uint32)size;
}

// The picture as the bytes of red, green and blue, and their sum
Common::String sumOf(const Graphics::Surface &surface) {
	Common::Array<byte> rgb;
	rgb.resize(surface.w * surface.h * 3);
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			byte *out = &rgb[(y * surface.w + x) * 3];
			const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) :
				*(const uint16 *)surface.getBasePtr(x, y);
			surface.format.colorToRGB(pixel, out[0], out[1], out[2]);
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());
	return Common::computeStreamMD5AsString(stream);
}

bool splitLine(const Common::String &line, Common::String &movie, int32 &time, Common::String &sum) {
	const int first = line.findFirstOf('\t');
	const int second = line.findLastOf('\t');
	if (first < 0 || second <= first)
		return false;

	movie = line.substr(0, first);
	time = (int32)strtol(line.substr(first + 1, second - first - 1).c_str(), nullptr, 10);
	sum = line.substr(second + 1);
	return true;
}

QuickTime::Version versionOf(int release) {
	return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
}

bool isKnown(const Common::String &movie, int release, int depth) {
	for (uint i = 0; kKnownDifferences[i].movie; i++) {
		if (movie == kKnownDifferences[i].movie && release == kKnownDifferences[i].release && depth == kKnownDifferences[i].depth)
			return true;
	}

	return false;
}

} // End of namespace QuickTimeModernEffectsQualityTest

class QuickTimeModernEffectsQualityTestSuite : public CxxTest::TestSuite {
public:
	void test_the_pictures_at_high_quality_are_the_ones_of_the_original() {
		using namespace QuickTimeModernEffectsQualityTest;

		const char *text = getenv("QUICKTIME_EFFECT_QUALITY_REFS");
		if (!text || !*text)
			return;

		const Common::String refs(text);
		QuickTimeModernEffectsQualityTest::System system;
		const int depths[] = {32, 16, 8, 4, 2, 1};
		for (int release = 3; release <= 5; release++) {
			for (uint d = 0; d < ARRAYSIZE(depths); d++) {
				const int depth = depths[d];
				Common::Array<byte> bytes;
				if (!readFile(Common::String::format("%s/effects_quality_%d_%d.txt", refs.c_str(), release, depth), bytes))
					continue;

				Common::HashMap<Common::String, bool> equal;
				Common::Array<Common::String> order;
				// The 16 bit display of the original has 5-5-5 pixels
				QuickTimeModernMovieTest::Rig rig(versionOf(release), false, depth == 16 ? 15 : depth);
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
					if (!readFile(refs + "/movies/" + movie + ".mov", file))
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

					movieObject->setPlayHints(QuickTimeModern::kHintHighQuality, QuickTimeModern::kHintHighQuality);
					movieObject->setCurrentTime(time);
					const Graphics::Surface *surface = movieObject->render();
					if (!surface || sumOf(*surface) != sum)
						equal[movie] = false;
				}

				for (uint i = 0; i < order.size(); i++) {
					const bool known = isKnown(order[i], release, depth);
					if (!equal[order[i]] && !known)
						TS_FAIL(Common::String::format("%s differs from the original at %d, depth %d", order[i].c_str(), release, depth).c_str());
					else if (equal[order[i]] && known)
						TS_FAIL(Common::String::format("%s is equal to the original at %d, depth %d: take it out of the table", order[i].c_str(), release,
							depth).c_str());
				}
			}
		}
	}
};
