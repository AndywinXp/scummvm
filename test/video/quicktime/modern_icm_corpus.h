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
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/stream.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/modern_icm_support.h"
#include "video/quicktime/common/matrix.h"

namespace QuickTimeModernIcmCorpusTest {

using namespace QuickTime;
using namespace QuickTimeModern;
using namespace QuickTimeModernIcmTest;

/**
 * A line of a reference list: the frame of a movie at a time and a depth, as
 * the MD5 of its PPM.
 */
struct ReferenceRow {
	Common::String movie;
	int release;
	uint depth;
	int32 time;        // In the time scale of the movie.
	Common::String md5;
	int32 timeScale;
	int32 duration;

	ReferenceRow() : release(0), depth(0), timeScale(0), duration(0) {
		time = 0;
	}
};

/** The release that a reference list names: 3, 4 or 5. */
bool versionOfRelease(int release, Version &version) {
	switch (release) {
	case 3:
		version = kVersion3_0;
		return true;
	case 4:
		version = kVersion4_12;
		return true;
	case 5:
		version = kVersion5_02;
		return true;
	default:
		return false;
	}
}

/** A time in another time scale, cut to a whole unit. */
int32 convertTime(int32 value, int32 from, int32 to) {
	if (from <= 0 || from == to)
		return value;

	return (int32)(((int64)value * to) / from);
}

/**
 * The decoded picture of a movie of one video track, sample after sample
 * through a sequence of the ICM into the picture of a display of a depth.
 */
class MoviePictures {
public:
	MoviePictures(Version version, uint depth) : _version(version), _depth(depth) {}

	/**
	 * Open a movie of the corpus; false for one that is not a movie of a single
	 * video track at the origin.
	 */
	bool open(const Common::String &path) {
		Common::FSNode node(Common::Path(path, '/'));
		_stream.reset(node.createReadStream());
		if (!_stream || !QuickTime::parse(_stream.get(), _version, _info))
			return false;

		_track = nullptr;
		for (uint i = 0; i < _info.tracks.size(); i++) {
			const TrackInfo &track = _info.tracks[i];
			if (track.media.kind != kMediaVideo)
				continue;

			if (_track)
				return false;

			_track = &track;
		}

		if (!_track || !_track->media.samples.hasStsd || _track->media.samples.sampleCount() == 0)
			return false;

		// the picture of the original is the track, at the origin, unscaled
		const Matrix &matrix = _track->matrix;
		if (matrix.m[0][0] != 0x10000 || matrix.m[1][1] != 0x10000 || matrix.m[0][1] || matrix.m[1][0] || matrix.m[2][0] || matrix.m[2][1])
			return false;

		if (_track->hasEditList) {
			if (_track->edits.size() != 1 || _track->edits[0].mediaTime != 0 || _track->edits[0].rate != 0x10000)
				return false;
		}

		_width = (_track->width + 0x8000) >> 16;
		_height = (_track->height + 0x8000) >> 16;
		return _width > 0 && _height > 0;
	}

	int32 movieTimeScale() const { return _info.timeScale; }
	uint32 sampleCount() const { return _track->media.samples.sampleCount(); }

	uint32 sampleAt(int32 movieTime) const {
		int32 mediaTime = convertTime(movieTime, _info.timeScale, _track->media.timeScale);
		if (mediaTime >= (int32)_track->media.duration)
			mediaTime = (int32)_track->media.duration - 1;

		return _track->media.samples.sampleAtTime(MAX<int32>(mediaTime, 0));
	}

	/**
	 * Start over with a new picture; the sequence is made by the first sample.
	 */
	void begin() {
		// the sequence belongs to the environment that it was made in; a depth of 16 is the display of
		// 5-5-5 words of the original, 565 the one of 5-6-5 words
		_sequence.reset();
		_sequenceDescription = 0;
		_env.reset(new IcmEnv(_version, _depth == 16 ? 15 : (_depth == 565 ? 16 : _depth), _width, _height));
		registerModernCodecs(_env->components, _env->version, _env->capabilities);

		// a movie shows white where nothing was drawn
		Compositor &compositor = _env->compositor;
		const bool indexed = compositor.surface().format.bytesPerPixel == 1;
		compositor.setBackground(indexed ? 0 : compositor.surface().format.RGBToColor(255, 255, 255));
		compositor.setBox(Common::Rect(_width, _height));
	}

	bool isSync(uint32 sample) const { return _track->media.samples.isSyncSample(sample); }

	/**
	 * The sample to start from to show another one: the last one that stands
	 * alone at or before it.
	 */
	uint32 startFor(uint32 sample) const {
		uint32 sync = 0;
		return _track->media.samples.syncSampleAtOrBefore(sample, sync) ? sync : 0;
	}

	ComponentResult decode(uint32 sample, uint32 flags) {
		SampleLocation location;
		if (!_track->media.samples.sampleLocation(sample, location))
			return kEndOfDataReached;

		const SampleDescription *description = _track->media.samples.description(location.descriptionId);
		if (!description)
			return kBadImageDescription;

		if (!_sequence || _sequenceDescription != location.descriptionId) {
			_sequence.reset();
			ComponentResult error = kNoErr;
			_sequence.reset(_env->icm.beginSequence(*description, _env->destination(), _env->compositor, error));
			if (!_sequence)
				return error;

			// a video track draws with the graphics mode of its media header; an empty header makes
			// it a dithering copy
			GraphicsMode mode;
			mode.mode = _track->media.graphicsMode;
			for (uint i = 0; i < 3; i++)
				mode.opColor[i] = _track->media.opColor[i];

			if (mode.mode == 0 && !mode.opColor[0] && !mode.opColor[1] && !mode.opColor[2]) {
				mode.mode = kModeDitherCopy;
				mode.opColor[0] = mode.opColor[1] = mode.opColor[2] = 0x8000;
			}

			_sequence->setTransferMode(mode);

			// the picture of a description is scaled to the size of the track, as the video media
			// of a movie does
			Matrix matrix;
			matrixFromRects(matrix, Common::Rect(description->video.width, description->video.height), Common::Rect(_width, _height));
			_sequence->setMatrix(matrix);

			_sequenceDescription = location.descriptionId;
		}

		Common::Array<byte> data;
		data.resize(location.size);
		if (!_stream->seek(location.offset) || _stream->read(data.data(), location.size) != location.size)
			return kEndOfDataReached;

		FrameOutcome outcome;
		return _sequence->decompressFrame(data.data(), data.size(), flags, outcome);
	}

	/** The PPM that the output of the original holds for the picture. */
	void ppm(Common::Array<byte> &bytes) {
		const Graphics::Surface &surface = *_env->compositor.surface().surfacePtr();
		bytes.clear();
		const Common::String header = Common::String::format("P6\n%d %d\n255\n", surface.w, surface.h);
		for (uint i = 0; i < header.size(); i++)
			bytes.push_back((byte)header[i]);

		// an indexed picture shows the colours of the table of its display
		const byte *palette = _env->compositor.palette();
		for (int y = 0; y < surface.h; y++) {
			for (int x = 0; x < surface.w; x++) {
				byte r, g, b;
				if (surface.format.bytesPerPixel == 1) {
					const uint32 index = surface.getPixel(x, y);
					r = palette[index * 3];
					g = palette[index * 3 + 1];
					b = palette[index * 3 + 2];
				} else {
					surface.format.colorToRGB(surface.getPixel(x, y), r, g, b);
				}

				bytes.push_back(r);
				bytes.push_back(g);
				bytes.push_back(b);
			}
		}
	}

	Common::String md5() {
		Common::Array<byte> bytes;
		ppm(bytes);
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		return Common::computeStreamMD5AsString(stream);
	}

	IcmEnv *env() { return _env.get(); }
	uint width() const { return _width; }
	uint height() const { return _height; }

private:
	Version _version;
	uint _depth;
	Common::ScopedPtr<Common::SeekableReadStream> _stream;
	MovieInfo _info;
	const TrackInfo *_track;
	uint _width;
	uint _height;
	Common::ScopedPtr<IcmEnv> _env;
	Common::ScopedPtr<DecompressionSequence> _sequence;
	uint32 _sequenceDescription;
};

} // End of namespace QuickTimeModernIcmCorpusTest

/**
 * The frames that the ICM draws for the movies of a corpus of test movies,
 * against the output of the original QuickTime engine for the same movie,
 * release, time and display depth: for each of them a list holds the MD5 of the
 * PPM that the engine wrote.
 *
 * QUICKTIME_TEST_MOVIES names the folder of the movies and QUICKTIME_MICM_REFS
 * the folder of the lists (hashes_*.tsv: movie, release, depth, time, status,
 * MD5, time scale and duration) and of known.txt (a movie pattern, the
 * releases, the depths and the cause, separated by |: the differences that are
 * understood). Without the variables the test does nothing.
 */
class QuickTimeModernIcmCorpusTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_world.reset(new QuickTimeModernIcmTest::IcmWorld());
	}

	void tearDown() {
		_world.reset();
	}

	void test_frames_against_the_reference_output() {
		using namespace QuickTimeModernIcmCorpusTest;
		const char *movies = getenv("QUICKTIME_TEST_MOVIES");
		const char *refs = getenv("QUICKTIME_MICM_REFS");
		if (!movies || !refs)
			return;

		Common::FSNode directory(Common::Path(refs, '/'));
		Common::FSList files;
		if (!directory.getChildren(files, Common::FSNode::kListFilesOnly))
			return;

		Common::StringArray known = readLines(Common::String(refs) + "/known.txt");
		Common::StringArray rows;
		for (uint i = 0; i < files.size(); i++) {
			const Common::String name = files[i].getName();
			if (name.hasPrefix("hashes_") && name.hasSuffix(".tsv"))
				rows.push_back(Common::String(refs) + "/" + name);
		}

		uint equal = 0, different = 0, understood = 0, skipped = 0, refused = 0;
		Common::Array<uint> causes;
		causes.resize(known.size());
		for (uint i = 0; i < causes.size(); i++)
			causes[i] = 0;

		Common::String report;
		for (uint i = 0; i < rows.size(); i++)
			run(Common::String(movies), readRows(rows[i]), known, causes, equal, different, understood, skipped, refused, report);

		// how many of the understood differences each line of the list of causes took
		Common::String shares;
		for (uint i = 0; i < causes.size(); i++)
			shares += Common::String::format(i ? ", %u" : "%u", causes[i]);

		const Common::String summary = Common::String::format("%u frames equal, %u different (%u understood: %s), %u not tried, %u refused by the "
			"reference engine%s", equal, different, understood, shares.c_str(), skipped, refused, report.c_str());
		if (different != understood)
			TS_FAIL(summary.c_str());
		else
			TS_WARN(summary.c_str());
	}

	void test_the_matte_of_a_track_of_the_corpus_is_decoded_to_its_light() {
		using namespace QuickTimeModernIcmCorpusTest;
		const char *movies = getenv("QUICKTIME_TEST_MOVIES");
		if (!movies)
			return;

		Common::FSNode node(Common::Path(Common::String(movies) + "/composition/matte_soft_circle.mov", '/'));
		Common::ScopedPtr<Common::SeekableReadStream> stream(node.createReadStream());
		if (!stream)
			return;

		const Version version = kVersion3_0;
		MovieInfo info;
		TS_ASSERT(QuickTime::parse(stream.get(), version, info));
		const TrackInfo *track = nullptr;
		for (uint i = 0; i < info.tracks.size() && !track; i++) {
			if (!info.tracks[i].matte.empty())
				track = &info.tracks[i];
		}

		TS_ASSERT(track);
		if (!track)
			return;

		// a gray picture of 160 by 120 pixels, light in the middle and fading out to the corners:
		// 255 at the centre, 159 halfway to the edge, 0 in the corners
		IcmEnv env(kVersion3_0);
		registerModernCodecs(env.components, env.version, env.capabilities);
		Matte matte;
		TS_ASSERT_EQUALS(env.icm.decodeMatte(track->matte, matte), kNoErr);
		TS_ASSERT(matte.bounds == Common::Rect(160, 120));
		TS_ASSERT_EQUALS(matte.alpha.size(), 160u * 120u);
		if (matte.alpha.size() != 160u * 120u)
			return;

		TS_ASSERT_EQUALS((uint)matte.alpha[60 * 160 + 80], 255u);
		TS_ASSERT_EQUALS((uint)matte.alpha[0], 0u);
		TS_ASSERT_EQUALS((uint)matte.alpha[119 * 160 + 159], 0u);
		const uint halfway = matte.alpha[60 * 160 + 120];
		TS_ASSERT(halfway >= 158 && halfway <= 160);
	}

private:
	// QUICKTIME_MICM_DUMP = "movie|release|depth|time|file": write the picture of that case to the
	// file, to look at a difference
	static void dumpIfAsked(QuickTimeModernIcmCorpusTest::MoviePictures &movie, const QuickTimeModernIcmCorpusTest::ReferenceRow &row) {
		const char *request = getenv("QUICKTIME_MICM_DUMP");
		if (!request)
			return;

		Common::StringTokenizer fields(request, "|");
		Common::StringArray values;
		while (!fields.empty())
			values.push_back(fields.nextToken());

		if (values.size() != 5 || values[0] != row.movie || (int)values[1].asUint64() != row.release || (uint)values[2].asUint64() != row.depth ||
				(int32)values[3].asUint64() != row.time)
			return;

		Common::Array<byte> bytes;
		movie.ppm(bytes);
		Common::DumpFile file;
		if (file.open(Common::Path(values[4], '/'))) {
			file.write(bytes.data(), bytes.size());
			file.close();
		}
	}

	static Common::StringArray readLines(const Common::String &path) {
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

	static Common::Array<QuickTimeModernIcmCorpusTest::ReferenceRow> readRows(const Common::String &path) {
		Common::Array<QuickTimeModernIcmCorpusTest::ReferenceRow> out;
		const Common::StringArray lines = readLines(path);
		for (uint i = 0; i < lines.size(); i++) {
			Common::StringTokenizer fields(lines[i], "\t");
			Common::StringArray values;
			while (!fields.empty())
				values.push_back(fields.nextToken());

			if (values.size() < 8 || values[4] != "ok")
				continue;

			QuickTimeModernIcmCorpusTest::ReferenceRow row;
			row.movie = values[0];
			row.release = (int)values[1].asUint64();
			row.depth = (uint)values[2].asUint64();
			row.time = (int32)values[3].asUint64();
			row.md5 = values[5];
			row.timeScale = (int32)values[6].asUint64();
			row.duration = (int32)values[7].asUint64();
			out.push_back(row);
		}

		return out;
	}

	static int knownIndex(const Common::StringArray &known, const QuickTimeModernIcmCorpusTest::ReferenceRow &row) {
		for (uint i = 0; i < known.size(); i++) {
			Common::StringTokenizer fields(known[i], "|");
			Common::StringArray values;
			while (!fields.empty())
				values.push_back(fields.nextToken());

			if (values.size() < 4)
				continue;

			if (!row.movie.matchString(values[0]) && row.movie != values[0])
				continue;

			if (values[1] != "*" && !listHas(values[1], row.release))
				continue;

			if (values[2] != "*" && !listHas(values[2], (int)row.depth))
				continue;

			return (int)i;
		}

		return -1;
	}

	static bool listHas(const Common::String &list, int value) {
		Common::StringTokenizer items(list, ",");
		while (!items.empty()) {
			if ((int)items.nextToken().asUint64() == value)
				return true;
		}

		return false;
	}

	void run(const Common::String &movies, const Common::Array<QuickTimeModernIcmCorpusTest::ReferenceRow> &rows, const Common::StringArray &known,
			Common::Array<uint> &causes, uint &equal,
			uint &different, uint &understood, uint &skipped, uint &refused, Common::String &report) {
		using namespace QuickTimeModernIcmCorpusTest;

		// the rows of one movie, release and depth share one pass over the samples
		Common::Array<bool> done;
		done.resize(rows.size());
		for (uint i = 0; i < rows.size(); i++)
			done[i] = false;

		for (uint first = 0; first < rows.size(); first++) {
			if (done[first])
				continue;

			Version version;
			if (!versionOfRelease(rows[first].release, version)) {
				done[first] = true;
				skipped++;
				continue;
			}

			Common::Array<uint> group;
			for (uint i = first; i < rows.size(); i++) {
				if (!done[i] && rows[i].movie == rows[first].movie && rows[i].release == rows[first].release && rows[i].depth == rows[first].depth) {
					group.push_back(i);
					done[i] = true;
				}
			}

			MoviePictures movie(version, rows[first].depth);
			if (!movie.open(movies + "/" + rows[first].movie)) {
				skipped += group.size();
				continue;
			}

			Common::Array<Common::String> hashes;
			hashes.resize(group.size());
			bool failed = false;
			Common::String reason;
			for (uint g = 0; g < group.size() && !failed; g++) {
				// a picture is shown as the movie shows it after a jump: a sample that stands alone
				// is drawn by itself, any other from the sample that stands alone before it, the
				// ones in between only decoded and the last one decoded into the buffer of the
				// picture
				const uint32 target = movie.sampleAt(rows[group[g]].time);
				const uint32 start = movie.startFor(target);

				movie.begin();
				for (uint32 sample = start; sample <= target; sample++) {
					const uint32 catchUp = kFrameNoScreenUpdate | kFrameCatchUp;
					const uint32 flags = start == target ? 0 : (sample < target ? catchUp : (uint32)kFrameUseImageBuffer);
					// a sample that the codec refuses leaves the picture as it was, as it does when
					// the movie plays
					const ComponentResult result = movie.decode(sample, flags);
					if (result != kNoErr && result != kCodecNothingToBlitErr && result != kCodecBadDataErr) {
						failed = true;
						reason = Common::String::format(" (sample %u: error %d)", sample, (int)result);
						break;
					}
				}

				if (!failed) {
					hashes[g] = movie.md5();
					dumpIfAsked(movie, rows[group[g]]);
				}
			}

			uint differing = 0;
			for (uint g = 0; g < group.size(); g++) {
				const ReferenceRow &row = rows[group[g]];
				if (failed || hashes[g].empty()) {
					refused++;
					differing++;
				} else if (hashes[g] == row.md5) {
					equal++;
				} else if (knownIndex(known, row) >= 0) {
					different++;
					understood++;
					causes[knownIndex(known, row)]++;
				} else {
					different++;
					differing++;
				}
			}

			if (differing)
				report += Common::String::format("\n  %s release %d depth %u: %u of %u rows%s", rows[first].movie.c_str(), rows[first].release,
					rows[first].depth, differing, group.size(), failed ? reason.c_str() : "");
		}
	}

	Common::ScopedPtr<QuickTimeModernIcmTest::IcmWorld> _world;
};
