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
#include "common/memstream.h"
#include "common/stream.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

// The pictures that the video tracks of the movies of the corpus give, at a time and a display depth, against the output of the original
// QuickTime engine for the same movie: the lists of MD5 of the PPM that it wrote, in the folders that QUICKTIME_REFERENCE_DIR and
// QUICKTIME_VIDEO_REFS name (the second may hold several folders, separated by colons). Every file frames_*.tsv or hashes_*.tsv has a line
// for each movie, depth and time: the movie, the release, the depth, the time, the status, then the width, the height and the MD5 or the
// MD5 alone, and the time scale and the duration. Only the movies of one video track are asked for: the folders of the video codecs, of
// the real content and of the video depths (QUICKTIME_VIDEO_SCOPE names other folders). A difference that is understood does not fail
// the test; the table below lists them (a movie pattern, the releases, the depths and the cause, separated by |), and
// QUICKTIME_VIDEO_KNOWN may name a file of more. QUICKTIME_VIDEO_DUMP, "movie|release|depth|time|file", writes the picture of that case
// to the file, and QUICKTIME_VIDEO_LIST lists every picture that differs. Without the corpus and a list the test does nothing.

namespace QuickTimeModernVideoFramesTest {

struct Row {
	Common::String movie;
	int release;
	uint depth;
	int32 time;
	int width;
	int height;
	Common::String md5;
};

/** The release that a list names: 3, 4 or 5. */
inline bool versionOfRelease(int release, QuickTime::Version &version) {
	switch (release) {
	case 3:
		version = QuickTime::kVersion3_0;
		return true;
	case 4:
		version = QuickTime::kVersion4_12;
		return true;
	case 5:
		version = QuickTime::kVersion5_02;
		return true;
	default:
		return false;
	}
}

/** What is known to differ from the original engine, and why. */
static const char *const kUnderstood[] = {
	"video_codecs/flc_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/h263_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/jpeg_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/mjpa_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/msvc_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/svq1.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/yuv2.mov|*|*|no decoder of the format is registered yet",
	"real_content/real_jpeg_*.mov|*|*|no decoder of the format is registered yet",
	"video_codecs/rpza_odd_161x121.mov|*|24|a picture whose width is not a multiple of 4 goes through the picture of the sequence, and the transfer of "
		"its 15 bit pixels to 24 bits makes a component of 5 bits 8 bits by repeating its top bits, where the original shifts it",
	"video_codecs/cvid_odd_162x122.mov|*|16|the picture of 164 by 124 is scaled to the track of 162 by 122 and drawn to 16 bits with dithering: the "
		"last column has the other phase of the pattern (98 pixels of 19764, by at most 9 levels of a component)"
};

/**
 * The movies that these tests are about: the folders of the video codecs, of the real content and of the video depths, or the ones that
 * QUICKTIME_VIDEO_SCOPE names (prefixes of the paths in the corpus, separated by commas).
 */
inline bool isInScope(const Common::String &movie) {
	const Common::String scope = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_SCOPE");
	if (scope.empty())
		return movie.hasPrefix("video_codecs/") || movie.hasPrefix("real_content/") || movie.hasPrefix("video_depth/");

	Common::StringTokenizer prefixes(scope, ",");
	while (!prefixes.empty()) {
		if (movie.hasPrefix(prefixes.nextToken()))
			return true;
	}

	return false;
}

inline Common::StringArray readLines(const Common::String &path) {
	Common::StringArray lines;
	Common::FSNode node(Common::Path(path, '/'));
	Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
	while (stream && !stream->eos()) {
		const Common::String line = stream->readLine();
		if (!line.empty() && line[0] != '#')
			lines.push_back(line);
	}

	return lines;
}

class MovieShower {
public:
	MovieShower(QuickTime::Version version, uint depth) : _runtime(nullptr) {
		_options.timeSource = &_clock;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));
	}

	~MovieShower() { delete _runtime; }

	/** The movie of a file; 0 when the runtime refuses it. */
	QuickTime::Movie *open(const Common::Array<byte> &file) {
		_runtime->getMoviesError();
		_file = file;
		QuickTime::Movie *movie = _runtime->openMovie(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::YES);
		_runtime->getMoviesError();
		return movie;
	}

	void close(QuickTime::Movie *movie) { _runtime->closeMovie(movie); }

	// The md5 of the PPM: P6, the size, 255, then red, green and blue of each pixel
	static Common::String ppmDigest(const Graphics::Surface &surface, Common::Array<byte> *keep = nullptr) {
		Common::Array<byte> ppm;
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			ppm.push_back((byte)header[i]);

		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				byte red, green, blue;
				surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
				ppm.push_back(red);
				ppm.push_back(green);
				ppm.push_back(blue);
			}
		}

		if (keep)
			*keep = ppm;

		Common::MemoryReadStream stream(ppm.data(), ppm.size());
		return Common::computeStreamMD5AsString(stream);
	}

private:
	QuickTime::Options _options;
	QuickTimeModern::ModernRuntime *_runtime;
	Common::Array<byte> _file;

	QuickTimeModernVideoTest::ManualClock _clock;
};

} // End of namespace QuickTimeModernVideoFramesTest

class QuickTimeModernVideoFramesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernVideoFramesTest::Row Row;

	QuickTimeModernVideoTest::VideoWorld *_world;

	static bool listHas(const Common::String &list, int value) {
		Common::StringTokenizer items(list, ",");
		while (!items.empty()) {
			if ((int)items.nextToken().asUint64() == value)
				return true;
		}

		return false;
	}

	// The line of the table of the differences that are understood which names the case, -1 for none
	static int knownLine(const Common::StringArray &known, const Row &row) {
		for (uint i = 0; i < known.size(); i++) {
			Common::StringTokenizer fields(known[i], "|");
			Common::StringArray values;
			while (!fields.empty())
				values.push_back(fields.nextToken());

			if (values.size() < 4)
				continue;

			if (!row.movie.matchString(values[0]) && row.movie != values[0])
				continue;

			if ((values[1] != "*" && !listHas(values[1], row.release)) || (values[2] != "*" && !listHas(values[2], (int)row.depth)))
				continue;

			return (int)i;
		}

		return -1;
	}

	// The rows of a list: the release is named 3, 4 or 5, or 300, 412 or 502
	static void readRows(const Common::String &path, Common::Array<Row> &rows) {
		const Common::StringArray lines = QuickTimeModernVideoFramesTest::readLines(path);
		for (uint i = 0; i < lines.size(); i++) {
			Common::StringTokenizer fields(lines[i], "\t");
			Common::StringArray values;
			while (!fields.empty())
				values.push_back(fields.nextToken());

			// movie, release, depth, time, status, then width, height and MD5 (a list of the original engine) or the MD5 alone
			if (values.size() < 6 || values[4] != "ok" || !QuickTimeModernVideoFramesTest::isInScope(values[0]))
				continue;

			Row row;
			row.movie = values[0];
			const uint release = (uint)values[1].asUint64();
			row.release = release == 300 ? 3 : release == 412 ? 4 : release == 502 ? 5 : (int)release;
			row.depth = (uint)values[2].asUint64();
			row.time = (int32)values[3].asUint64();
			if (values.size() >= 8 && values[7].size() == 32) {
				row.width = (int)values[5].asUint64();
				row.height = (int)values[6].asUint64();
				row.md5 = values[7];
			} else {
				row.width = row.height = 0;
				row.md5 = values[5];
			}

			if ((row.depth == 32 || row.depth == 24 || row.depth == 16) && row.release >= 3 && row.release <= 5)
				rows.push_back(row);
		}
	}

	static void readFolder(const Common::String &folder, Common::Array<Row> &rows) {
		Common::FSNode directory(Common::Path(folder, '/'));
		Common::FSList files;
		if (!directory.getChildren(files, Common::FSNode::kListFilesOnly))
			return;

		for (uint i = 0; i < files.size(); i++) {
			const Common::String name = files[i].getName();
			if ((name.hasPrefix("frames_") || name.hasPrefix("hashes_")) && name.hasSuffix(".tsv"))
				readRows(folder + "/" + name, rows);
		}
	}

	// QUICKTIME_VIDEO_DUMP = "movie|release|depth|time|file": the picture of that case goes to the file, to look at a difference
	static void dumpIfAsked(const Row &row, const Common::Array<byte> &ppm) {
		const char *request = getenv("QUICKTIME_VIDEO_DUMP");
		if (!request)
			return;

		Common::StringTokenizer fields(request, "|");
		Common::StringArray values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() != 5 || values[0] != row.movie || (int)values[1].asUint64() != row.release || (uint)values[2].asUint64() != row.depth ||
				(int32)values[3].asUint64() != row.time)
			return;

		Common::DumpFile file;
		if (file.open(Common::Path(values[4], '/'))) {
			file.write(ppm.data(), ppm.size());
			file.close();
		}
	}

public:
	QuickTimeModernVideoFramesTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_the_corpus_are_the_ones_of_the_original_engine() {
		using namespace QuickTimeModernVideoFramesTest;

		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (corpus.empty())
			return;

		Common::Array<Common::String> folders;
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		const Common::String extra = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_REFS");
		if (!references.empty())
			folders.push_back(references);

		Common::StringTokenizer places(extra, ":");
		while (!places.empty())
			folders.push_back(places.nextToken());

		const Common::String knownPath = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_KNOWN");
		Common::StringArray known = knownPath.empty() ? Common::StringArray() : readLines(knownPath);
		for (uint i = 0; i < ARRAYSIZE(kUnderstood); i++)
			known.push_back(kUnderstood[i]);

		Common::Array<Row> rows;
		for (uint f = 0; f < folders.size(); f++)
			readFolder(folders[f], rows);

		if (rows.empty())
			return;

		uint compared = 0, equal = 0, different = 0, understood = 0, notOpened = 0;
		Common::Array<uint> understoodBy(known.size());
		for (uint i = 0; i < understoodBy.size(); i++)
			understoodBy[i] = 0;

		const bool listAll = !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_LIST").empty();
		Common::String report;

		for (int release = 3; release <= 5; release++) {
			QuickTime::Version version;
			versionOfRelease(release, version);

			for (uint depthIndex = 0; depthIndex < 3; depthIndex++) {
				static const uint depths[] = {32, 24, 16};
				const uint depth = depths[depthIndex];

				// A display of 16 bits is the one of 5-5-5 words of the original
				MovieShower shower(version, depth == 16 ? 15 : depth);
				Common::StringArray done;

				for (uint i = 0; i < rows.size(); i++) {
					const Row &row = rows[i];
					if (row.release != release || row.depth != depth)
						continue;

					// A list that was made twice for the same case is asked once
					const Common::String key = Common::String::format("%s|%d", row.movie.c_str(), row.time);
					bool seen = false;
					for (uint d = 0; d < done.size(); d++)
						seen = seen || done[d] == key;

					if (seen)
						continue;

					done.push_back(key);

					Common::Array<byte> file;
					if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + row.movie, file))
						continue;

					QuickTime::Movie *movie = shower.open(file);
					if (!movie) {
						notOpened++;
						continue;
					}

					// The original puts a box that does not start at the origin there
					if (movie->box().left != 0 || movie->box().top != 0)
						movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

					movie->setCurrentTime(row.time);
					const Graphics::Surface *surface = movie->render();
					compared++;

					Common::Array<byte> ppm;
					Common::String digest;
					if (surface && (!row.width || (surface->w == row.width && surface->h == row.height)))
						digest = MovieShower::ppmDigest(*surface, &ppm);

					if (digest == row.md5) {
						equal++;
					} else {
						different++;
						const int line = knownLine(known, row);
						if (line >= 0) {
							understood++;
							understoodBy[line]++;
						}

						if ((line < 0 && different < 400) || listAll) {
							report += Common::String::format("\n  %s release %d depth %u time %d: %s%s", row.movie.c_str(), row.release, row.depth, row.time,
								digest.empty() ? "another size" : "another picture", line < 0 ? "" : " (understood)");
						}

						if (!ppm.empty())
							dumpIfAsked(row, ppm);
					}

					shower.close(movie);
				}
			}
		}

		Common::String causes;
		for (uint i = 0; i < understoodBy.size(); i++) {
			if (understoodBy[i])
				causes += Common::String::format("\n  %u of %s", understoodBy[i], known[i].c_str());
		}

		const Common::String summary = Common::String::format("%u pictures compared: %u equal, %u different (%u understood), %u movies not opened%s%s",
			compared, equal, different, understood, notOpened, causes.c_str(), report.c_str());
		if (different != understood)
			TS_FAIL(summary.c_str());
		else
			TS_WARN(summary.c_str());
	}
};

class QuickTimeModernVideoCorpusTestSuite : public CxxTest::TestSuite {
	QuickTimeModernVideoTest::VideoWorld *_world;

public:
	QuickTimeModernVideoCorpusTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	// Every movie of the corpus, damaged ones included, is opened and shown at three times by each release on displays of each depth: the
	// answer is what the engine makes of it, the test is that it does not crash or hang.
	void test_every_movie_of_the_corpus_is_shown_without_a_crash() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (corpus.empty())
			return;

		Common::Array<Common::String> paths;
		QuickTimeAtomsFiles::collect(Common::FSNode(Common::Path(corpus, '/')), paths);

		static const QuickTime::Version releases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const uint depths[] = {32, 15, 8, 4, 2, 1};
		uint opened = 0, refused = 0, shown = 0;

		for (uint pass = 0; pass < ARRAYSIZE(releases) * ARRAYSIZE(depths); pass++) {
			QuickTimeModernVideoFramesTest::MovieShower shower(releases[pass / ARRAYSIZE(depths)], depths[pass % ARRAYSIZE(depths)]);

			for (uint i = 0; i < paths.size(); i++) {
				// The media that are not video, or that the engine does not play, are not what this is about
				const Common::String &path = paths[i];
				if (path.contains("/qtvr/") || path.contains("/mpeg/") || path.contains("/qt4_internetextras/") || path.contains("/audio/") ||
						path.contains("/avi/") || path.contains("/handlers/"))
					continue;

				Common::Array<byte> file;
				if (!QuickTimeAtomsFiles::readWholeFile(path, file) || file.size() > 40 * 1024 * 1024)
					continue;

				QuickTime::Movie *movie = shower.open(file);
				if (!movie) {
					refused++;
					continue;
				}

				opened++;
				const QuickTime::TimeValue duration = movie->duration();
				const QuickTime::TimeValue times[3] = {0, duration / 2, duration > 0 ? duration - 1 : 0};
				for (uint t = 0; t < 3; t++) {
					movie->setCurrentTime(times[t]);
					const Graphics::Surface *surface = movie->render();
					if (surface)
						shown++;
				}

				shower.close(movie);
			}
		}

		const Common::String summary = Common::String::format("%u movies opened, %u refused, %u pictures", opened, refused, shown);
		TS_WARN(summary.c_str());
	}
};
