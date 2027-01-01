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

#include "common/memstream.h"

#include "video/quicktime/modern/avi_import.h"
#include "video/quicktime/modern/errors.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/avi_support.h"

// The AVI importer of QuickTime 4.1.2 and 5.02: the movie that it makes of the streams and chunks
// of a file. The expected values of the small files are worked out from the rules of the original;
// the files of the corpus and the damaged ones are compared with the answers of the original
// QuickTime engine for the same file, which QUICKTIME_AVI_REFS names (avi_412.tsv and avi_502.tsv:
// the name, whether the movie opens, its time scale, duration, box and tracks, and for each track
// the samples, descriptions, media time scale and media duration). QUICKTIME_TEST_MOVIES names the
// corpus and QUICKTIME_AVI_VARIANTS the folder of the damaged files of the references.
class QuickTimeModernAviTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeAviTest::Bytes Bytes;
	typedef QuickTimeAviTest::StreamSpec StreamSpec;
	typedef QuickTimeAviTest::DataChunk DataChunk;
	typedef QuickTimeAviTest::Layout Layout;

	struct Imported {
		QuickTime::ComponentResult result;
		QuickTime::MovieInfo info;
		Imported() : result(-1) {}
	};

	static void importFile(QuickTime::Version version, const Bytes &file, Imported &out) {
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeModern::createAviImporter(version));
		Common::MemoryReadStream stream(file.data(), file.size());
		out.result = importer->import(&stream, out.info);
	}

	static DataChunk video(uint32 stream, uint32 size, bool key = true) {
		DataChunk c;
		c.stream = stream;
		c.kind = "dc";
		// the first byte of a frame of Cinepak says in its lowest bit that the frame depends on the
		// one before it
		c.data = QuickTimeAviTest::filled(size, key ? 0x10 : 0x11);
		c.key = key;
		return c;
	}

	static DataChunk sound(uint32 stream, uint32 size) {
		DataChunk c;
		c.stream = stream;
		c.kind = "wb";
		c.data = QuickTimeAviTest::filled(size, 0x22);
		return c;
	}

	// as the files of the corpus have them: a frame, then the sound of the frame
	static Bytes sampleFile(const Layout &layout, uint32 frames, uint32 frameSize, uint32 soundSize) {
		Common::Array<StreamSpec> streams;
		streams.push_back(StreamSpec::videoStream("cvid", 160, 120, 24));
		streams.push_back(StreamSpec::pcmStream(22050, 1, 16));

		Common::Array<DataChunk> chunks;
		for (uint32 i = 0; i < frames; i++) {
			chunks.push_back(video(0, frameSize, i == 0));
			chunks.push_back(sound(1, soundSize));
		}

		return QuickTimeAviTest::buildFile(streams, chunks, layout);
	}


	struct TrackRow {
		int samples, descriptions, mediaScale, mediaDuration;
	};

	struct Row {
		Common::String name;
		bool opens, crash;
		int timeScale, duration, top, left, bottom, right;
		Common::Array<TrackRow> tracks;
		Row() : opens(false), crash(false), timeScale(0), duration(0), top(0), left(0), bottom(0), right(0) {}
	};

	static void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
		Common::String current;
		for (uint i = 0; i < text.size(); i++) {
			if (text[i] == separator) {
				parts.push_back(current);
				current.clear();
			} else {
				current += text[i];
			}
		}

		parts.push_back(current);
	}

	static bool readRows(const Common::String &path, Common::Array<Row> &rows) {
		Bytes bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			if (lines[i].empty() || lines[i][0] == '#' || fields.size() < 10)
				continue;

			Row row;
			row.name = fields[0];
			row.opens = fields[1] == "ok";
			row.crash = fields[1] == "crash";
			row.timeScale = atoi(fields[2].c_str());
			row.duration = atoi(fields[3].c_str());
			row.top = atoi(fields[4].c_str());
			row.left = atoi(fields[5].c_str());
			row.bottom = atoi(fields[6].c_str());
			row.right = atoi(fields[7].c_str());

			Common::Array<Common::String> tracks;
			split(fields[9], ';', tracks);
			for (uint t = 0; t < tracks.size(); t++) {
				Common::Array<Common::String> numbers;
				split(tracks[t], ':', numbers);
				if (numbers.size() != 4)
					continue;

				TrackRow track;
				track.samples = atoi(numbers[0].c_str());
				track.descriptions = atoi(numbers[1].c_str());
				track.mediaScale = atoi(numbers[2].c_str());
				track.mediaDuration = atoi(numbers[3].c_str());
				row.tracks.push_back(track);
			}

			rows.push_back(row);
		}

		return true;
	}

	// The differences between the movie of the importer and the row of the original, as text; empty
	// when there are none
	static Common::String compare(const Row &row, const Imported &imported) {
		Common::String what;
		if (!row.opens) {
			if (imported.result == 0)
				what += " the original refuses the file";

			return what;
		}

		if (imported.result != 0)
			return Common::String::format(" the original opens the file, the importer answers %d", (int)imported.result);

		const QuickTime::MovieInfo &info = imported.info;
		if (info.timeScale != row.timeScale)
			what += Common::String::format(" time scale %d (%d)", info.timeScale, row.timeScale);

		if ((int)info.duration != row.duration)
			what += Common::String::format(" duration %d (%d)", (int)info.duration, row.duration);

		int bottom = 0, right = 0;
		for (uint t = 0; t < info.tracks.size(); t++) {
			if (info.tracks[t].media.kind == QuickTime::kMediaVideo) {
				bottom = info.tracks[t].height >> 16;
				right = info.tracks[t].width >> 16;
			}
		}

		if (bottom != row.bottom || right != row.right)
			what += Common::String::format(" box %d,%d (%d,%d)", bottom, right, row.bottom, row.right);

		if (info.tracks.size() != row.tracks.size())
			return what + Common::String::format(" tracks %u (%u)", info.tracks.size(), row.tracks.size());

		for (uint t = 0; t < row.tracks.size(); t++) {
			const QuickTime::MediaInfo &media = info.tracks[t].media;
			const TrackRow &expected = row.tracks[t];
			if ((int)media.samples.sampleCount() != expected.samples || (int)media.samples.descriptions.size() != expected.descriptions ||
					media.timeScale != expected.mediaScale || (int)media.duration != expected.mediaDuration)
				what += Common::String::format(" track %u: %u:%u:%d:%u (%d:%d:%d:%d)", t + 1, media.samples.sampleCount(), media.samples.descriptions.size(),
					media.timeScale, media.duration, expected.samples, expected.descriptions, expected.mediaScale, expected.mediaDuration);
		}

		return what;
	}

	// The files of the references, compared release by release: the corpus ("avi/...") and the
	// damaged files ("damaged/...")
	void compareWithReferences(QuickTime::Version version, const char *file, const char *prefix, const Common::String &folder) {
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_REFS");
		if (refs.empty() || folder.empty())
			return;

		Common::Array<Row> rows;
		if (!readRows(refs + "/" + file, rows)) {
			TS_FAIL(("cannot read " + refs + "/" + file).c_str());
			return;
		}

		uint compared = 0;
		Common::String report;
		for (uint i = 0; i < rows.size(); i++) {
			// a file on which the tool of the original died has no answer to compare with
			if (!rows[i].name.hasPrefix(prefix) || rows[i].crash)
				continue;

			Bytes bytes;
			const Common::String name = rows[i].name.substr(Common::String(prefix).size());
			if (!QuickTimeAtomsFiles::readWholeFile(folder + "/" + name + ".avi", bytes))
				continue;

			Imported imported;
			importFile(version, bytes, imported);
			compared++;

			const Common::String what = compare(rows[i], imported);
			if (!what.empty())
				report += "  " + rows[i].name + ":" + what + "\n";
		}

		TSM_ASSERT(file, compared > 0);
		TSM_ASSERT_EQUALS(("differences from the original in " + Common::String(file) + ":\n" + report).c_str(), report, "");
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_file_that_starts_as_an_avi_is_recognized() {
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeModern::createAviImporter(QuickTime::kVersion4_12));
		const Bytes file = sampleFile(Layout(), 2, 100, 40);
		Common::MemoryReadStream stream(file.data(), file.size());
		TS_ASSERT(importer->recognizes(&stream));

		Bytes other = file;
		other[8] = 'W';
		Common::MemoryReadStream wave(other.data(), other.size());
		TS_ASSERT(!importer->recognizes(&wave));

		const Bytes tiny(file.data(), 11);
		Common::MemoryReadStream cut(tiny.data(), tiny.size());
		TS_ASSERT(!importer->recognizes(&cut));
	}

	void test_the_video_and_the_sound_become_two_tracks_of_a_movie_of_time_scale_600() {
		Layout layout;
		layout.totalFrames = 12;
		Imported imported;
		importFile(QuickTime::kVersion4_12, sampleFile(layout, 12, 100, 40), imported);

		TS_ASSERT_EQUALS(imported.result, 0);
		TS_ASSERT_EQUALS(imported.info.timeScale, 600);

		// a movie that is made empty has the volume of a new movie, a hair under full volume
		TS_ASSERT_EQUALS(imported.info.preferredVolume, 255);
		TS_ASSERT_EQUALS(imported.info.preferredRate, (QuickTime::Fixed)0x10000);
		TS_ASSERT_EQUALS(imported.info.tracks.size(), 2u);
		if (imported.info.tracks.size() != 2)
			return;

		const QuickTime::TrackInfo &video = imported.info.tracks[0];
		TS_ASSERT_EQUALS(video.media.type, (uint32)MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT_EQUALS(video.media.timeScale, 600);
		TS_ASSERT_EQUALS(video.media.duration, 12u * 40);
		TS_ASSERT_EQUALS(video.media.samples.sampleCount(), 12u);
		TS_ASSERT_EQUALS(video.width, (QuickTime::Fixed)(160 << 16));
		TS_ASSERT_EQUALS(video.height, (QuickTime::Fixed)(120 << 16));
		TS_ASSERT_EQUALS(video.duration, 12u * 40);
		TS_ASSERT(video.media.dataRefs.size() == 1 && video.media.dataRefs[0].selfContained());

		const QuickTime::TrackInfo &audio = imported.info.tracks[1];
		TS_ASSERT_EQUALS(audio.media.type, (uint32)MKTAG('s', 'o', 'u', 'n'));
		TS_ASSERT_EQUALS(audio.media.timeScale, 22050);
		TS_ASSERT_EQUALS(audio.media.duration, 12u * 20);
		TS_ASSERT_EQUALS(audio.media.samples.sampleCount(), 12u * 20);
		TS_ASSERT_EQUALS(audio.volume, 0x100);
		TS_ASSERT_EQUALS(audio.duration, (uint32)(12 * 20 * 600 / 22050));

		TS_ASSERT_EQUALS(imported.info.duration, MAX(video.duration, audio.duration));
	}

	void test_every_video_sample_is_a_chunk_that_the_index_names() {
		Layout layout;
		layout.totalFrames = 3;
		Imported imported;
		importFile(QuickTime::kVersion4_12, sampleFile(layout, 3, 100, 40), imported);
		TS_ASSERT_EQUALS(imported.result, 0);
		if (imported.info.tracks.size() != 2)
			return;

		// the headers take 12 + the list of headers, then 'LIST', its size and 'movi'; each frame
		// is 8 + 100 bytes, the sound 8 + 40
		const QuickTime::SampleTable &table = imported.info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(table.sampleCount(), 3u);
		QuickTime::SampleLocation first, second;
		TS_ASSERT(table.sampleLocation(0, first));
		TS_ASSERT(table.sampleLocation(1, second));
		TS_ASSERT_EQUALS(first.size, 100u);
		TS_ASSERT_EQUALS(second.offset - first.offset, (uint64)(108 + 48));

		// only the first frame is a key frame, so the table says which ones are
		TS_ASSERT(table.isSyncSample(0));
		TS_ASSERT(!table.isSyncSample(1));
		TS_ASSERT(!table.isSyncSample(2));
	}

	void test_the_samples_of_the_sound_are_frames_and_the_chunks_are_the_chunks_of_the_file() {
		Layout layout;
		layout.totalFrames = 3;
		Imported imported;
		importFile(QuickTime::kVersion4_12, sampleFile(layout, 3, 100, 40), imported);
		if (imported.info.tracks.size() != 2)
			return;

		const QuickTime::SampleTable &table = imported.info.tracks[1].media.samples;
		TS_ASSERT_EQUALS(table.constantSize, 2u);
		TS_ASSERT_EQUALS(table.sampleCount(), 60u);
		TS_ASSERT_EQUALS(table.chunkCount(), 3u);

		QuickTime::ChunkInfo chunk;
		TS_ASSERT(table.chunk(1, chunk));
		TS_ASSERT_EQUALS(chunk.firstSample, 20u);
		TS_ASSERT_EQUALS(chunk.sampleCount, 20u);
	}

	void test_a_frame_of_no_size_prolongs_the_frame_before_it() {
		Common::Array<StreamSpec> streams;
		streams.push_back(StreamSpec::videoStream("cvid", 160, 120, 24));
		Common::Array<DataChunk> chunks;
		chunks.push_back(video(0, 100));
		chunks.push_back(video(0, 100, false));
		chunks.push_back(video(0, 0, false));
		chunks.push_back(video(0, 0, false));
		chunks.push_back(video(0, 100, false));

		Imported imported;
		importFile(QuickTime::kVersion4_12, QuickTimeAviTest::buildFile(streams, chunks, Layout()), imported);
		TS_ASSERT_EQUALS(imported.result, 0);
		if (imported.info.tracks.size() != 1)
			return;

		const QuickTime::SampleTable &table = imported.info.tracks[0].media.samples;
		TS_ASSERT_EQUALS(table.sampleCount(), 3u);
		uint64 start;
		uint32 duration;
		TS_ASSERT(table.sampleTiming(1, start, duration));
		TS_ASSERT_EQUALS(start, 40u);
		TS_ASSERT_EQUALS(duration, 120u);
		TS_ASSERT_EQUALS(imported.info.tracks[0].media.duration, 200u);
	}

	void test_a_file_with_no_index_is_read_from_its_movie_list() {
		Layout layout;
		layout.withIndex = false;
		Imported imported;
		importFile(QuickTime::kVersion4_12, sampleFile(layout, 4, 100, 40), imported);
		TS_ASSERT_EQUALS(imported.result, 0);
		TS_ASSERT_EQUALS(imported.info.tracks.size(), 2u);
		if (imported.info.tracks.size() == 2) {
			TS_ASSERT_EQUALS(imported.info.tracks[0].media.samples.sampleCount(), 4u);

			// Cinepak says by the first bytes of a frame whether it depends on the frame before:
			// the first one does not, the others do
			const QuickTime::SampleTable &table = imported.info.tracks[0].media.samples;
			TS_ASSERT(table.isSyncSample(0));
			TS_ASSERT(!table.isSyncSample(1));
			TS_ASSERT(!table.isSyncSample(3));
		}
	}

	void test_offsets_that_start_at_the_file_are_told_from_the_first_entry() {
		Layout layout;
		layout.absoluteOffsets = true;
		Imported absolute;
		importFile(QuickTime::kVersion4_12, sampleFile(layout, 3, 100, 40), absolute);

		Imported relative;
		importFile(QuickTime::kVersion4_12, sampleFile(Layout(), 3, 100, 40), relative);
		TS_ASSERT_EQUALS(absolute.result, 0);
		if (absolute.info.tracks.size() != 2 || relative.info.tracks.size() != 2)
			return;

		QuickTime::SampleLocation a, b;
		TS_ASSERT(absolute.info.tracks[0].media.samples.sampleLocation(2, a));
		TS_ASSERT(relative.info.tracks[0].media.samples.sampleLocation(2, b));
		TS_ASSERT_EQUALS(a.offset, b.offset);
	}

	void test_a_file_that_is_not_an_avi_is_refused_with_the_error_of_the_part_that_is_wrong() {
		Imported imported;
		Bytes file = sampleFile(Layout(), 2, 100, 40);
		file[0] = 'X';
		importFile(QuickTime::kVersion4_12, file, imported);
		TS_ASSERT_EQUALS(imported.result, -50);

		file = sampleFile(Layout(), 2, 100, 40);
		importFile(QuickTime::kVersion4_12, Bytes(file.data(), 9), imported);
		TS_ASSERT_EQUALS(imported.result, -39);
	}

	void test_the_corpus_files_are_made_into_the_movies_of_4_1_2() {
		compareWithReferences(QuickTime::kVersion4_12, "avi_412.tsv", "avi/", QuickTimeAtomsFiles::corpusFolder() + "/avi");
	}

	void test_the_corpus_files_are_made_into_the_movies_of_5_02() {
		compareWithReferences(QuickTime::kVersion5_02, "avi_502.tsv", "avi/", QuickTimeAtomsFiles::corpusFolder() + "/avi");
	}

	void test_the_damaged_files_are_answered_as_the_original_does_in_4_1_2() {
		compareWithReferences(QuickTime::kVersion4_12, "avi_412.tsv", "damaged/", QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_VARIANTS"));
	}

	void test_the_damaged_files_are_answered_as_the_original_does_in_5_02() {
		compareWithReferences(QuickTime::kVersion5_02, "avi_502.tsv", "damaged/", QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_VARIANTS"));
	}
};
