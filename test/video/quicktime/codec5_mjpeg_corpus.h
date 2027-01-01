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

#include "common/file.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

// The pictures that the movies of Motion-JPEG A and B give, against the pictures of the original
// QuickTime engine for the same movies. The movies are in the folder that QUICKTIME_MJPEG_MOVIES
// names, and the lists of what the original drew in the folder of QUICKTIME_MJPEG_REFS: files
// hashes_*.tsv with a line for each movie, release, depth and time (the movie without its
// extension, the release 3, 4 or 5, the depth of the display, the time, the word ok, the size of
// the picture and the MD5 of its PPM). A movie named name@WIDTHxHEIGHT is shown with its box set to
// that size, as the original shows a scaled movie. Without the folders the test does nothing.

namespace QuickTimeCodec5MjpegCorpusTest {

struct Row {
	Common::String movie;
	int release;
	uint depth;
	int32 time;
	int width;
	int height;
	Common::String md5;
};

inline bool releaseVersion(int release, QuickTime::Version &version) {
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

inline void readRows(const Common::String &path, Common::Array<Row> &rows) {
	const Common::StringArray lines = readLines(path);
	for (uint i = 0; i < lines.size(); i++) {
		Common::StringTokenizer fields(lines[i], "\t");
		Common::StringArray values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() < 8 || values[4] != "ok")
			continue;

		Row row;
		row.movie = values[0];
		row.release = (int)values[1].asUint64();
		row.depth = (uint)values[2].asUint64();
		row.time = (int32)values[3].asUint64();
		row.width = (int)values[5].asUint64();
		row.height = (int)values[6].asUint64();
		row.md5 = values[7];
		rows.push_back(row);
	}
}

inline Common::String ppmDigest(const Graphics::Surface &surface, const byte *palette, Common::Array<byte> *keep = nullptr) {
	Common::Array<byte> ppm;
	const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
	for (uint i = 0; i < header.size(); i++)
		ppm.push_back((byte)header[i]);

	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
			byte red, green, blue;
			if (surface.format.bytesPerPixel == 1 && palette) {
				const byte *entry = palette + surface.getPixel(x, y) * 3;
				red = entry[0];
				green = entry[1];
				blue = entry[2];
			} else {
				surface.format.colorToRGB(surface.getPixel(x, y), red, green, blue);
			}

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

/**
 * QUICKTIME_MJPEG_DUMP, "movie|release|depth|time|file", writes the picture of
 * that case to the file, to look at a difference.
 */
inline void dumpIfAsked(const Row &row, const Common::Array<byte> &ppm) {
	const Common::String request = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MJPEG_DUMP");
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

/**
 * The runtime of a release on a display of a depth, which draws the movies of
 * the corpus.
 */
class Shower {
public:
	Shower(QuickTime::Version version, uint depth) : _runtime(nullptr) {
		_options.timeSource = &_clock;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));
	}

	~Shower() { delete _runtime; }

	QuickTime::Movie *open(const Common::Array<byte> &file) {
		_runtime->getMoviesError();
		_file = file;
		QuickTime::Movie *movie = _runtime->openMovie(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::YES);
		_runtime->getMoviesError();
		return movie;
	}

	void close(QuickTime::Movie *movie) { _runtime->closeMovie(movie); }

private:
	QuickTime::Options _options;
	QuickTimeModern::ModernRuntime *_runtime;
	Common::Array<byte> _file;
	QuickTimeModernVideoTest::ManualClock _clock;
};

} // End of namespace QuickTimeCodec5MjpegCorpusTest

class QuickTimeCodec5MjpegCorpusTestSuite : public CxxTest::TestSuite {
	QuickTimeModernVideoTest::VideoWorld *_world;

public:
	QuickTimeCodec5MjpegCorpusTestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_of_the_movies_of_motion_jpeg_are_the_ones_of_the_original_engine() {
		using namespace QuickTimeCodec5MjpegCorpusTest;

		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MJPEG_MOVIES");
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MJPEG_REFS");
		if (movies.empty() || refs.empty())
			return;

		Common::Array<Row> rows;
		Common::FSNode folder(Common::Path(refs, '/'));
		Common::FSList files;
		if (folder.getChildren(files, Common::FSNode::kListFilesOnly)) {
			for (uint i = 0; i < files.size(); i++) {
				const Common::String name = files[i].getName();
				if (name.hasPrefix("hashes_") && name.hasSuffix(".tsv"))
					readRows(refs + "/" + name, rows);
			}
		}

		if (rows.empty())
			return;

		uint compared = 0, equal = 0, different = 0, notOpened = 0;
		const bool listAll = !QuickTimeAtomsFiles::environmentValue("QUICKTIME_MJPEG_LIST").empty();
		Common::String report;
		for (int release = 3; release <= 5; release++) {
			QuickTime::Version version;
			releaseVersion(release, version);
			static const uint kDepths[7] = {32, 24, 16, 8, 4, 2, 1};
			for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
				// a display of 16 bits is the one of 5-5-5 words of the original
				Shower shower(version, kDepths[d] == 16 ? 15 : kDepths[d]);
				for (uint i = 0; i < rows.size(); i++) {
					const Row &row = rows[i];
					if (row.release != release || row.depth != kDepths[d])
						continue;

					Common::String name = row.movie;
					Common::String size;
					const int at = name.findFirstOf('@');
					if (at != -1) {
						size = name.substr(at + 1);
						name = name.substr(0, at);
					}

					Common::Array<byte> file;
					if (!QuickTimeAtomsFiles::readWholeFile(movies + "/" + name + ".mov", file))
						continue;

					QuickTime::Movie *movie = shower.open(file);
					if (!movie) {
						notOpened++;
						continue;
					}

					const int cross = size.findFirstOf('x');
					if (cross != -1)
						movie->setBox(Common::Rect((int16)size.substr(0, cross).asUint64(), (int16)size.substr(cross + 1).asUint64()));
					else if (movie->box().left != 0 || movie->box().top != 0)
						movie->setBox(Common::Rect(movie->box().width(), movie->box().height()));

					movie->setCurrentTime(row.time);
					const Graphics::Surface *surface = movie->render();
					compared++;

					Common::String digest;
					Common::Array<byte> ppm;
					if (surface && surface->w == row.width && surface->h == row.height)
						digest = ppmDigest(*surface, movie->palette(), &ppm);

					if (digest == row.md5) {
						equal++;
					} else {
						different++;
						if (!ppm.empty())
							dumpIfAsked(row, ppm);

						if (different < 200 || listAll) {
							report += Common::String::format("\n  %s release %d depth %u time %d: %s", row.movie.c_str(), row.release, row.depth, row.time,
								digest.empty() ? "another size" : "another picture");
						}
					}

					shower.close(movie);
				}
			}
		}

		const Common::String summary = Common::String::format("%u pictures compared: %u equal, %u different, %u movies not opened%s", compared, equal,
			different, notOpened, report.c_str());
		if (different != 0)
			TS_FAIL(summary.c_str());
		else
			TS_WARN(summary.c_str());
	}
};
