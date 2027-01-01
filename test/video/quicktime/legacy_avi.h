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

#include "video/quicktime/legacy/avi_import.h"
#include "video/quicktime/legacy/errors.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/avi_support.h"

// The AVI importer of QuickTime 2.01 and 2.12. The expected values of the small files are worked
// out from the rules of the original; the files of the corpus and the damaged ones are compared
// with the answers of the original QuickTime engine for the same file, which QUICKTIME_AVI_REFS
// names (avi_201.tsv and avi_212.tsv: the name, whether the movie opens, its time scale, duration,
// box, the size of the pictures that the file says and the first six frames of the video as offset,
// size, time, description and flags). QUICKTIME_TEST_MOVIES names the corpus and
// QUICKTIME_AVI_VARIANTS the folder of the damaged files of the references.
class QuickTimeLegacyAviTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeAviTest::Bytes Bytes;
	typedef QuickTimeAviTest::StreamSpec StreamSpec;
	typedef QuickTimeAviTest::DataChunk DataChunk;
	typedef QuickTimeAviTest::Layout Layout;

	struct Imported {
		QuickTime::ComponentResult result;
		QuickTime::MovieInfo info;
		Imported() : result(-1) {}
	};

	static bool importFile(QuickTime::Version version, const Bytes &file, Imported &out) {
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeLegacy::createAviImporter(version));
		if (!importer)
			return false;

		Common::MemoryReadStream stream(file.data(), file.size());
		out.result = importer->import(&stream, out.info);
		return true;
	}

	static DataChunk video(uint32 size, bool key = true) {
		DataChunk c;
		c.stream = 0;
		c.kind = "dc";
		c.data = QuickTimeAviTest::filled(size, 0x11);
		c.key = key;
		return c;
	}

	static DataChunk sound(uint32 size) {
		DataChunk c;
		c.stream = 1;
		c.kind = "wb";
		c.data = QuickTimeAviTest::filled(size, 0x22);
		return c;
	}

	static Bytes sampleFile(uint32 frames, uint32 frameSize, uint32 soundSize, const StreamSpec &audio = StreamSpec::pcmStream(22050, 1, 16)) {
		Common::Array<StreamSpec> streams;
		streams.push_back(StreamSpec::videoStream("cvid", 160, 120, 24));
		streams[0].length = frames;
		streams.push_back(audio);

		Common::Array<DataChunk> chunks;
		for (uint32 i = 0; i < frames; i++) {
			chunks.push_back(video(frameSize, i == 0));
			chunks.push_back(sound(soundSize));
		}

		Layout layout;
		layout.totalFrames = frames;
		return QuickTimeAviTest::buildFile(streams, chunks, layout);
	}

	struct SampleRow {
		uint32 offset, size;
		int32 time;
		int desc;
		uint32 flags;
	};

	struct Row {
		Common::String name;
		bool opens, crash;
		int timeScale, duration, bottom, right, width, height;
		Common::Array<SampleRow> samples;
		Row() : opens(false), crash(false), timeScale(0), duration(0), bottom(0), right(0), width(0), height(0) {}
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
			if (lines[i].empty() || lines[i][0] == '#' || fields.size() < 11)
				continue;

			Row row;
			row.name = fields[0];
			row.opens = fields[1] == "ok";
			row.crash = fields[1] == "crash";
			row.timeScale = atoi(fields[2].c_str());
			row.duration = atoi(fields[3].c_str());
			row.bottom = atoi(fields[6].c_str());
			row.right = atoi(fields[7].c_str());
			row.width = atoi(fields[8].c_str());
			row.height = atoi(fields[9].c_str());

			Common::Array<Common::String> samples;
			split(fields[10], ';', samples);
			for (uint s = 0; s < samples.size(); s++) {
				Common::Array<Common::String> numbers;
				split(samples[s], ',', numbers);
				if (numbers.size() != 5)
					continue;

				SampleRow sample;
				sample.offset = (uint32)numbers[0].asUint64();
				sample.size = (uint32)numbers[1].asUint64();
				sample.time = atoi(numbers[2].c_str());
				sample.desc = atoi(numbers[3].c_str());
				sample.flags = (uint32)strtoul(numbers[4].c_str(), nullptr, 16);
				row.samples.push_back(sample);
			}

			rows.push_back(row);
		}

		return true;
	}

	// The differences between the movie of the importer and the row of the original, as text; empty
	// when there are none
	static Common::String compare(const Row &row, const Imported &imported) {
		if (!row.opens)
			return imported.result == 0 ? Common::String(" the original refuses the file") : Common::String();

		if (imported.result != 0)
			return Common::String::format(" the original opens the file, the importer answers %d", (int)imported.result);

		const QuickTime::MovieInfo &info = imported.info;
		Common::String what;
		if (info.timeScale != row.timeScale)
			what += Common::String::format(" time scale %d (%d)", info.timeScale, row.timeScale);

		if ((int)info.duration != row.duration)
			what += Common::String::format(" duration %d (%d)", (int)info.duration, row.duration);

		const QuickTime::TrackInfo *video = nullptr;
		for (uint t = 0; t < info.tracks.size() && !video; t++) {
			if (info.tracks[t].media.kind == QuickTime::kMediaVideo)
				video = &info.tracks[t];
		}

		if (!video) {
			// a file without video: the original has a box from the main header that the movie here
			// does not show
			return what;
		}

		const int bottom = video->height >> 16;
		const int right = video->width >> 16;
		if (bottom != row.bottom || right != row.right)
			what += Common::String::format(" box %d,%d (%d,%d)", bottom, right, row.bottom, row.right);

		const QuickTime::SampleTable &table = video->media.samples;
		const QuickTime::SampleDescription *description = table.description(1);
		if (!description || description->video.width != row.width || description->video.height != row.height)
			what += Common::String::format(" encoded size %dx%d (%dx%d)", description ? description->video.width : 0,
				description ? description->video.height : 0, row.width, row.height);

		for (uint s = 0; s < row.samples.size() && s < table.sampleCount(); s++) {
			QuickTime::SampleLocation location;
			uint64 start = 0;
			uint32 duration = 0;
			if (!table.sampleLocation(s, location) || !table.sampleTiming(s, start, duration)) {
				what += Common::String::format(" sample %u missing", s + 1);
				continue;
			}

			const SampleRow &expected = row.samples[s];
			const bool key = table.isSyncSample(s);
			if (location.offset != expected.offset || location.size != expected.size || (int32)start != expected.time || ((expected.flags & 4) != 0) != key)
				what += Common::String::format(" sample %u: %u,%u,%d,%d (%u,%u,%d,%u)", s + 1, (uint)location.offset, location.size, (int)start, key ? 1 : 0,
					expected.offset, expected.size, expected.time, expected.flags);
		}

		return what;
	}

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

	void test_the_release_that_reads_every_file_as_a_quicktime_movie_has_no_importer() {
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeLegacy::createAviImporter(QuickTime::kVersion1_1));
		TS_ASSERT(!importer);
	}

	void test_a_video_and_a_sound_stream_become_two_tracks_of_a_movie_of_time_scale_600() {
		Imported imported;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, sampleFile(12, 100, 4096), imported));
		TS_ASSERT_EQUALS(imported.result, 0);
		TS_ASSERT_EQUALS(imported.info.timeScale, 600);
		TS_ASSERT_EQUALS(imported.info.preferredVolume, 256);
		TS_ASSERT_EQUALS(imported.info.tracks.size(), 2u);
		if (imported.info.tracks.size() != 2)
			return;

		const QuickTime::TrackInfo &video = imported.info.tracks[0];
		TS_ASSERT_EQUALS(video.media.type, (uint32)MKTAG('v', 'i', 'd', 'e'));
		TS_ASSERT_EQUALS(video.media.samples.sampleCount(), 12u);
		TS_ASSERT_EQUALS(video.width, (QuickTime::Fixed)(160 << 16));
		TS_ASSERT_EQUALS(video.height, (QuickTime::Fixed)(120 << 16));
		TS_ASSERT(video.media.samples.description(1) && video.media.samples.description(1)->format == MKTAG('c', 'v', 'i', 'd'));

		// each frame starts a frame time after the one before it, in ticks of 600 a second, rounded
		uint64 start = 0;
		uint32 duration = 0;
		TS_ASSERT(video.media.samples.sampleTiming(11, start, duration));
		TS_ASSERT_EQUALS(start, 440u);
		TS_ASSERT_EQUALS(video.media.duration, 480u);

		const QuickTime::TrackInfo &audio = imported.info.tracks[1];
		TS_ASSERT_EQUALS(audio.media.type, (uint32)MKTAG('s', 'o', 'u', 'n'));
		TS_ASSERT_EQUALS(audio.media.samples.sampleCount(), 12u * 2048);
		TS_ASSERT_EQUALS(audio.media.samples.constantSize, 2u);
		TS_ASSERT_EQUALS(audio.media.samples.chunkCount(), 12u);
	}

	void test_the_duration_is_the_one_of_the_header_in_2_01_and_the_longer_track_in_2_12() {
		// the header says 12 frames of 66666 microseconds; the sound lasts 3 s of 600
		Common::Array<StreamSpec> streams;
		streams.push_back(StreamSpec::videoStream("cvid", 160, 120, 24));
		streams[0].length = 12;
		streams.push_back(StreamSpec::pcmStream(22050, 1, 16));
		Common::Array<DataChunk> chunks;
		for (uint32 i = 0; i < 12; i++) {
			chunks.push_back(video(100, i == 0));
			chunks.push_back(sound(8192));
		}

		Layout layout;
		layout.totalFrames = 12;
		const Bytes file = QuickTimeAviTest::buildFile(streams, chunks, layout);

		Imported old, newer;
		TS_ASSERT(importFile(QuickTime::kVersion2_01, file, old));
		TS_ASSERT(importFile(QuickTime::kVersion2_12, file, newer));
		TS_ASSERT_EQUALS(old.info.duration, 480u);
		TS_ASSERT_EQUALS(newer.info.duration, (uint32)(12 * 4096 * 600 / 22050));
	}

	void test_the_sound_of_the_second_release_plays_and_the_one_of_the_first_stays_disabled() {
		Imported old, newer;
		TS_ASSERT(importFile(QuickTime::kVersion2_01, sampleFile(4, 100, 4096), old));
		TS_ASSERT(importFile(QuickTime::kVersion2_12, sampleFile(4, 100, 4096), newer));
		TS_ASSERT_EQUALS(old.info.tracks.size(), 1u);
		TS_ASSERT_EQUALS(newer.info.tracks.size(), 2u);
	}

	void test_the_sound_is_played_as_it_is_whatever_its_format_says() {
		// a u-law stream of 8 bits at 8000 Hz is played as unsigned 8 bit samples
		StreamSpec ulaw = StreamSpec::pcmStream(8000, 1, 8);
		ulaw.formatTag = 7;
		Imported imported;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, sampleFile(4, 100, 800, ulaw), imported));
		TS_ASSERT_EQUALS(imported.info.tracks.size(), 2u);
		if (imported.info.tracks.size() != 2)
			return;

		const QuickTime::SoundFields &sound = imported.info.tracks[1].media.samples.description(1)->sound;
		TS_ASSERT_EQUALS(sound.channels, 1u);
		TS_ASSERT_EQUALS(sound.sampleSize, 8u);
		TS_ASSERT_EQUALS(sound.sampleRate >> 16, 8000u);
		TS_ASSERT_EQUALS(imported.info.tracks[1].media.samples.sampleCount(), 4u * 800);

		// a format of 4 bits has no frame: no sound track is made
		StreamSpec adpcm = StreamSpec::pcmStream(22050, 1, 4);
		adpcm.formatTag = 0x11;
		Imported silent;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, sampleFile(4, 100, 1024, adpcm), silent));
		TS_ASSERT_EQUALS(silent.result, 0);
		TS_ASSERT_EQUALS(silent.info.tracks.size(), 1u);
	}

	void test_the_code_of_the_decompressor_is_the_one_of_the_stream_header_in_lower_case() {
		Common::Array<StreamSpec> streams;
		StreamSpec spec = StreamSpec::videoStream("CRAM", 160, 120, 16);
		spec.handler = "MSVC";
		streams.push_back(spec);
		Common::Array<DataChunk> chunks;
		chunks.push_back(video(100));
		Layout layout;
		layout.totalFrames = 1;

		Imported imported;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, QuickTimeAviTest::buildFile(streams, chunks, layout), imported));
		TS_ASSERT_EQUALS(imported.result, 0);
		if (imported.info.tracks.size() != 1)
			return;

		const QuickTime::SampleDescription *description = imported.info.tracks[0].media.samples.description(1);
		TS_ASSERT(description && description->format == MKTAG('m', 's', 'v', 'c'));
		TS_ASSERT(description && description->video.compressorName == "Microsoft AVI (msvc)");

		// without a colour table of its own the picture takes the standard one of its depth
		TS_ASSERT(description && description->video.clutId == 16 && !description->video.hasColorTable);
	}

	void test_a_file_without_an_index_or_without_streams_is_an_invalid_movie() {
		Imported imported;
		Common::Array<StreamSpec> streams;
		streams.push_back(StreamSpec::videoStream("cvid", 160, 120, 24));
		Common::Array<DataChunk> chunks;
		chunks.push_back(video(100));

		Layout layout;
		layout.totalFrames = 1;
		layout.mainFlags = 0x900;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, QuickTimeAviTest::buildFile(streams, chunks, layout), imported));
		TS_ASSERT_EQUALS(imported.result, QuickTimeLegacy::kInvalidMovie);

		layout.mainFlags = 0x910;
		layout.withIndex = false;
		Imported noIndex;
		TS_ASSERT(importFile(QuickTime::kVersion2_12, QuickTimeAviTest::buildFile(streams, chunks, layout), noIndex));
		TS_ASSERT_EQUALS(noIndex.result, QuickTimeLegacy::kInvalidMovie);
	}

	void test_the_corpus_files_are_made_into_the_movies_of_2_01() {
		compareWithReferences(QuickTime::kVersion2_01, "avi_201.tsv", "avi/", QuickTimeAtomsFiles::corpusFolder() + "/avi");
	}

	void test_the_corpus_files_are_made_into_the_movies_of_2_12() {
		compareWithReferences(QuickTime::kVersion2_12, "avi_212.tsv", "avi/", QuickTimeAtomsFiles::corpusFolder() + "/avi");
	}

	void test_the_damaged_files_are_answered_as_the_original_does_in_2_01() {
		compareWithReferences(QuickTime::kVersion2_01, "avi_201.tsv", "damaged/", QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_VARIANTS"));
	}

	void test_the_damaged_files_are_answered_as_the_original_does_in_2_12() {
		compareWithReferences(QuickTime::kVersion2_12, "avi_212.tsv", "damaged/", QuickTimeAtomsFiles::environmentValue("QUICKTIME_AVI_VARIANTS"));
	}
};
