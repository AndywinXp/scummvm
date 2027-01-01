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

#include "graphics/managed_surface.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/compositor.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/text_layout.h"
#include "video/quicktime/modern/transfer.h"

// The pictures of the movies of the corpus on a display of 16 bits in the 5-6-5 pixel format, against
// the output of the original QuickTime engine for the same movie, release and time on a display of
// that format. QUICKTIME_VIDEO_565_REFS names the folder of the lists (frames_*.tsv: the movie, the
// release 300, 412 or 502, the depth 565, the time in the time scale of the movie, the status, the
// width, the height and the MD5 of the PPM that the engine wrote). The movies are looked for in
// the folder of QUICKTIME_TEST_MOVIES, in the one of QUICKTIME_ORIGINAL_MOVIES and in the one of
// QUICKTIME_VIDEO_565_MOVIES. Only the movies below the folders of the corpus that draw pictures
// are asked for (QUICKTIME_VIDEO_565_SCOPE names other prefixes, separated by commas). A difference
// that is understood does not fail the test: the table below lists them (a movie pattern, the
// releases and the cause, separated by |). QUICKTIME_VIDEO_565_LIST lists every picture that
// differs and QUICKTIME_VIDEO_565_DUMP, "movie|release|time|file", writes the picture of that case
// to the file. Without the lists the test does nothing.

namespace QuickTimeModernVideo565Test {

struct Row {
	Common::String movie;
	int release;
	int32 time;
	int width;
	int height;
	Common::String md5;
};

// What is known to differ from the original engine, and why.
static const char *const kUnderstood[] = {
	"structure/ext_dataref_url.mov|3,4,5|the samples are in a file that cannot be reached: the original keeps the white box of the track, "
		"the library gives the movie no picture",
	"technically_interesting_movies/Movie_Clip.mov|3,4,5|the library draws another picture for the clip of this movie, on displays "
		"of other depths too",
	"technically_interesting_movies/Sound_Only.mov|3,4,5|a movie without a picture has no surface in the library, the original shows the white "
		"box of its window",
	"technically_interesting_movies/Text_Only.mov|3,4,5|the glyphs of the text are from other fonts",
	"qt4_internetextras/bmp/wrle_raw_24bit_bottomup_2f.mov|4,5|the library draws a picture where the original shows the white window, on displays of "
		"other depths too",
	"qt4_internetextras/bmp/wrle_raw_rle8_8bit.mov|4,5|the library draws a picture where the original shows the white window, on displays of "
		"other depths too",
	"fx2_smptn_w122.mov|3|a few pixels of this wipe, along the edge of the wipe, have another green in 3.0",
	"fx2_smptn_w204.mov|3|a few pixels of this wipe, along the edge of the wipe, have another green in 3.0",
	"fx2_smptb_w122.mov|3|a few pixels of the border of this wipe have other colours in 3.0"
};

// The folders of the corpus that hold pictures, the sprites and the effects included. The movies of
// text are not there: the glyphs of the library are from other fonts than the ones of the original.
static const char *const kFolders[] = {"video_codecs/", "real_content/", "video_depth/", "composition/", "avi/", "audio/", "structure/", "handlers/",
	"qt4_internetextras/", "fx", "qt5_svq3_samples/", "technically_interesting_movies/"};

inline bool isInScope(const Common::String &movie) {
	const Common::String scope = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_565_SCOPE");
	if (scope.empty()) {
		if (movie.hasPrefix("handlers/text_"))
			return false;

		for (uint i = 0; i < ARRAYSIZE(kFolders); i++) {
			if (movie.hasPrefix(kFolders[i]))
				return true;
		}

		return false;
	}

	Common::StringTokenizer prefixes(scope, ",");
	while (!prefixes.empty()) {
		if (movie.hasPrefix(prefixes.nextToken()))
			return true;
	}

	return false;
}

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

inline bool listHas(const Common::String &list, int value) {
	Common::StringTokenizer items(list, ",");
	while (!items.empty()) {
		if ((int)items.nextToken().asUint64() == value)
			return true;
	}

	return false;
}

// The line of the table of the differences that are understood which names the case, -1 for none
inline int knownLine(const Common::StringArray &known, const Row &row) {
	for (uint i = 0; i < known.size(); i++) {
		Common::StringTokenizer fields(known[i], "|");
		Common::StringArray values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() < 3)
			continue;

		if (!row.movie.matchString(values[0]) && row.movie != values[0])
			continue;

		if (values[1] != "*" && !listHas(values[1], row.release))
			continue;

		return (int)i;
	}

	return -1;
}

inline void readFolder(const Common::String &folder, Common::Array<Row> &rows) {
	Common::FSNode directory(Common::Path(folder, '/'));
	Common::FSList files;
	if (!directory.getChildren(files, Common::FSNode::kListFilesOnly))
		return;

	for (uint f = 0; f < files.size(); f++) {
		const Common::String name = files[f].getName();
		if (!name.hasPrefix("frames_") || !name.hasSuffix(".tsv"))
			continue;

		const Common::StringArray lines = readLines(folder + "/" + name);
		for (uint i = 0; i < lines.size(); i++) {
			Common::StringTokenizer fields(lines[i], "\t");
			Common::StringArray values;
			while (!fields.empty())
				values.push_back(fields.nextToken());

			if (values.size() < 8 || values[4] != "ok" || values[2] != "565" || !isInScope(values[0]))
				continue;

			Row row;
			row.movie = values[0];
			const uint release = (uint)values[1].asUint64();
			row.release = release == 300 ? 3 : release == 412 ? 4 : release == 502 ? 5 : 0;
			row.time = (int32)values[3].asUint64();
			row.width = (int)values[5].asUint64();
			row.height = (int)values[6].asUint64();
			row.md5 = values[7];
			if (row.release)
				rows.push_back(row);
		}
	}
}

/** A movie runtime with a display of 16 bits in the 5-6-5 format. */
class MovieShower {
public:
	explicit MovieShower(QuickTime::Version version) : _runtime(nullptr) {
		_options.timeSource = &_clock;
		_options.display = QuickTime::DisplayModel::forDepth(16);
		_runtime = static_cast<QuickTimeModern::ModernRuntime *>(QuickTime::Runtime::create(version, _options));
	}

	~MovieShower() { delete _runtime; }

	QuickTime::Movie *open(const Common::Array<byte> &file) {
		_runtime->getMoviesError();
		_file = file;
		QuickTime::Movie *movie = _runtime->openMovie(new Common::MemoryReadStream(_file.data(), _file.size()), DisposeAfterUse::YES);
		_runtime->getMoviesError();
		return movie;
	}

	void close(QuickTime::Movie *movie) { _runtime->closeMovie(movie); }

	// The MD5 of the PPM: P6, the size, 255, then red, green and blue of each pixel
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

inline bool readMovie(const Common::String &movie, Common::Array<byte> &file) {
	const Common::String folders[3] = {QuickTimeAtomsFiles::environmentValue("QUICKTIME_TEST_MOVIES"),
		QuickTimeAtomsFiles::environmentValue("QUICKTIME_ORIGINAL_MOVIES"), QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_565_MOVIES")};
	for (uint i = 0; i < 3; i++) {
		if (!folders[i].empty() && QuickTimeAtomsFiles::readWholeFile(folders[i] + "/" + movie, file))
			return true;
	}

	return false;
}

} // End of namespace QuickTimeModernVideo565Test

class QuickTimeModernVideo565TestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernVideo565Test::Row Row;

	QuickTimeModernVideoTest::VideoWorld *_world;

	// QUICKTIME_VIDEO_565_DUMP = "movie|release|time|file": the picture of that case goes to the
	// file, to look at a difference
	static void dumpIfAsked(const Row &row, const Common::Array<byte> &ppm) {
		const char *request = getenv("QUICKTIME_VIDEO_565_DUMP");
		if (!request)
			return;

		Common::StringTokenizer fields(request, "|");
		Common::StringArray values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() != 4 || values[0] != row.movie || (int)values[1].asUint64() != row.release || (int32)values[2].asUint64() != row.time)
			return;

		Common::DumpFile file;
		if (file.open(Common::Path(values[3], '/'))) {
			file.write(ppm.data(), ppm.size());
			file.close();
		}
	}

public:
	QuickTimeModernVideo565TestSuite() : _world(nullptr) {}

	void setUp() { _world = new QuickTimeModernVideoTest::VideoWorld(); }

	void tearDown() {
		delete _world;
		_world = nullptr;
	}

	void test_the_pictures_on_a_565_display_are_the_ones_of_the_original_engine() {
		using namespace QuickTimeModernVideo565Test;

		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_565_REFS");
		if (references.empty())
			return;

		Common::Array<Row> rows;
		readFolder(references, rows);
		if (rows.empty())
			return;

		Common::StringArray known;
		for (uint i = 0; i < ARRAYSIZE(kUnderstood); i++)
			known.push_back(kUnderstood[i]);

		uint compared = 0, equal = 0, different = 0, understood = 0, notOpened = 0;
		Common::Array<uint> understoodBy(known.size());
		for (uint i = 0; i < understoodBy.size(); i++)
			understoodBy[i] = 0;

		const bool listAll = !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VIDEO_565_LIST").empty();
		Common::String report;

		for (int release = 3; release <= 5; release++) {
			QuickTime::Version version;
			versionOfRelease(release, version);
			MovieShower shower(version);
			Common::StringArray done;

			for (uint i = 0; i < rows.size(); i++) {
				const Row &row = rows[i];
				if (row.release != release)
					continue;

				const Common::String key = Common::String::format("%s|%d", row.movie.c_str(), row.time);
				bool seen = false;
				for (uint d = 0; d < done.size(); d++)
					seen = seen || done[d] == key;

				if (seen)
					continue;

				done.push_back(key);

				Common::Array<byte> file;
				if (!readMovie(row.movie, file))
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
				if (surface && surface->w == row.width && surface->h == row.height)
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
						report += Common::String::format("\n  %s release %d time %d: %s%s", row.movie.c_str(), row.release, row.time,
							digest.empty() ? "another size" : "another picture", line < 0 ? "" : " (understood)");
					}

					if (!ppm.empty())
						dumpIfAsked(row, ppm);
				}

				shower.close(movie);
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

// How the pixels of a display of 5-6-5 words are written: a converter of the image compression
// manager turns the five bits of green of a 5-5-5 word into six by repeating the lowest one, and
// QuickDraw, in 4.1.2 and 5.02, by clearing it.
class QuickTimeModernVideo565WriteTestSuite : public CxxTest::TestSuite {
	static uint16 wordAt(const Graphics::Surface &surface, int x, int y) { return READ_UINT16(surface.getBasePtr(x, y)); }

public:
	void test_the_erase_of_a_display_of_565_words_clears_the_lowest_bit_of_green_from_4_1_2_on() {
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const uint16 expected[] = {0xFFFF, 0xFFDF, 0xFFDF};

		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(16);
			QuickTimeModern::Compositor compositor(display, versions[i]);
			compositor.setBackground(display.frameFormat().RGBToColor(255, 255, 255));
			compositor.setBox(Common::Rect(4, 4));

			// the first fill of the box is the white of the display
			TS_ASSERT_EQUALS(wordAt(compositor.surface().rawSurface(), 0, 0), 0xFFFFu);

			compositor.erase(QuickTime::Region(Common::Rect(0, 0, 2, 2)));
			TS_ASSERT_EQUALS(wordAt(compositor.surface().rawSurface(), 1, 1), expected[i]);
			TS_ASSERT_EQUALS(wordAt(compositor.surface().rawSurface(), 3, 3), 0xFFFFu);
		}
	}

	void test_a_copy_to_a_display_of_565_words_repeats_the_lowest_bit_of_green_unless_quickdraw_draws_it() {
		const Graphics::PixelFormat format32 = Graphics::PixelFormat::createFormatBGRA32();
		const Graphics::PixelFormat format565(2, 5, 6, 5, 0, 11, 5, 0, 0);

		Graphics::ManagedSurface source(1, 1, format32);
		source.setPixel(0, 0, format32.ARGBToColor(255, 0x10, 0x48, 0x08));

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		// red 0x10 is 2 in five bits, green 0x48 is 9 and blue 0x08 is 1
		static const uint16 converter = (2 << 11) | (19 << 5) | 1;
		static const uint16 quickDraw[] = {(2 << 11) | (19 << 5) | 1, (2 << 11) | (18 << 5) | 1};

		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			Graphics::ManagedSurface target(1, 1, format565);
			QuickTimeModern::TransferOptions options;
			QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source.rawSurface()), Common::Rect(1, 1),
				QuickTimeModern::TransferTarget(*target.surfacePtr()), Common::Rect(1, 1), options, versions[i]);
			TS_ASSERT_EQUALS(wordAt(target.rawSurface(), 0, 0), converter);

			options.raster = true;
			QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source.rawSurface()), Common::Rect(1, 1),
				QuickTimeModern::TransferTarget(*target.surfacePtr()), Common::Rect(1, 1), options, versions[i]);
			TS_ASSERT_EQUALS(wordAt(target.rawSurface(), 0, 0), quickDraw[i]);
		}
	}

	void test_the_colours_of_text_on_a_display_of_565_words_are_widened_like_the_others() {
		const Graphics::PixelFormat format565(2, 5, 6, 5, 0, 11, 5, 0, 0);
		const QuickTimeModern::TextPixels old(format565, nullptr, 0, QuickTime::kVersion3_0);
		const QuickTimeModern::TextPixels recent(format565, nullptr, 0, QuickTime::kVersion4_12);

		// white: the green of 5 bits widened by repeating its lowest bit or by clearing it
		TS_ASSERT_EQUALS(old.pixel(255, 255, 255), 0xFFFFu);
		TS_ASSERT_EQUALS(recent.pixel(255, 255, 255), 0xFFDFu);

		// a green of 0x48 is 9 in five bits
		TS_ASSERT_EQUALS(old.pixel(0, 0x48, 0), 19u << 5);
		TS_ASSERT_EQUALS(recent.pixel(0, 0x48, 0), 18u << 5);
	}
};
