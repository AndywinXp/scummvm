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

// Compares the frame schedule of the video track of every corpus movie with the sample index that
// the original engine builds. QUICKTIME_TEST_MOVIES names the corpus, QUICKTIME_SCHEDULE_REFS the
// dumps of the original engine: one file per release (r1, r2, r212) and movie, "<relative path with /
// as __>.txt", made with the index mode of the tool that drives the original engine: a line with
// the outcome (ok or failed), a line "entries duration timeScale" and a line "offset size time
// description flags" per record. Without both variables the tests pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "common/tokenizer.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/common/timemap.h"

class QuickTimeAtomsScheduleTestSuite : public CxxTest::TestSuite {
public:
	QuickTimeAtomsScheduleTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!QuickTimeAtomsFiles::corpusFolder().empty() && !QuickTimeAtomsFiles::environmentValue("QUICKTIME_SCHEDULE_REFS").empty()) {
			Common::install_null_g_system();
			_systemInstalled = true;
		}
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
		_systemInstalled = false;
	}

	struct Record {
		int64 offset;
		int64 size;
		int64 time;
		int64 description;
		int64 flags;
	};

	struct Dump {
		bool opened;
		int64 count;
		int64 duration;
		int64 timeScale;
		Common::Array<Record> records;
		Dump() : opened(false), count(0), duration(0), timeScale(0) {}
	};

	static bool readDump(const Common::String &path, Dump &dump) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::String text((const char *)bytes.data(), bytes.size());
		Common::StringTokenizer lines(text, "\n");
		bool first = true;
		bool second = true;

		while (!lines.empty()) {
			Common::String line = lines.nextToken();
			Common::StringTokenizer fields(line, " ");
			Common::Array<int64> values;
			Common::String firstField;

			while (!fields.empty()) {
				Common::String field = fields.nextToken();
				if (values.empty() && firstField.empty() && (field == "ok" || field == "failed" || field == "timeout" || field == "error"))
					firstField = field;
				else
					values.push_back(atoi64(field));
			}

			if (first) {
				dump.opened = firstField == "ok";
				first = false;
			} else if (second) {
				if (values.size() >= 3) {
					dump.count = values[0];
					dump.duration = values[1];
					dump.timeScale = values[2];
				}
				second = false;
			} else if (values.size() == 5) {
				Record r;
				r.offset = values[0];
				r.size = values[1];
				r.time = values[2];
				r.description = values[3];
				r.flags = values[4];
				dump.records.push_back(r);
			}
		}
		return true;
	}

	static int64 atoi64(const Common::String &text) {
		int64 value = 0;
		bool negative = false;
		for (uint i = 0; i < text.size(); i++) {
			if (text[i] == '-')
				negative = true;
			else if (text[i] >= '0' && text[i] <= '9')
				value = value * 10 + (text[i] - '0');
		}
		return negative ? -value : value;
	}

	// The flag bits of the original: 1.1 has key 1, closing 2 and hidden 4; from 2.01 on hidden is
	// 1, closing 2 and key 4.
	static uint8 mineFromOriginal(int64 flags, bool qt2) {
		bool hidden = (flags & (qt2 ? 1 : 4)) != 0;
		bool last = (flags & 2) != 0;
		bool key = (flags & (qt2 ? 4 : 1)) != 0;
		return (uint8)((hidden ? QuickTime::FrameSchedule::kHidden : 0) | (last ? QuickTime::FrameSchedule::kLast : 0) |
				(key ? QuickTime::FrameSchedule::kKey : 0));
	}

	void test_the_schedule_of_every_movie_is_the_one_of_the_original() {
		if (!_systemInstalled)
			return;

		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SCHEDULE_REFS");

		Common::Array<Common::String> paths;
		Common::Path folderPath(folder);
		Common::FSNode folderNode(folderPath);
		QuickTimeAtomsFiles::collect(folderNode, paths);
		TS_ASSERT(!paths.empty());

		static const struct {
			const char *tag;
			QuickTime::Version version;
		} releases[] = {{"r1", QuickTime::kVersion1_1}, {"r2", QuickTime::kVersion2_01}, {"r212", QuickTime::kVersion2_12}};

		uint compared = 0;
		uint recordsCompared = 0;
		uint noVideo = 0;
		uint refused = 0;
		Common::String report;
		uint problems = 0;

		for (uint m = 0; m < paths.size(); m++) {
			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(paths[m], bytes))
				continue;

			Common::String name = paths[m];
			if (name.size() > folder.size())
				name = Common::String(name.c_str() + folder.size() + 1);

			Common::String flat = name;
			for (uint i = 0; i < flat.size(); i++) {
				if (flat[i] == '/')
					flat.replace(i, 1, "__");
			}

			for (uint r = 0; r < 3; r++) {
				Dump dump;
				Common::String refPath = refs + "/" + releases[r].tag + "/" + flat + ".txt";
				if (!readDump(refPath, dump))
					continue;

				QuickTime::Version version = releases[r].version;
				QuickTime::MovieInfo info;
				Common::MemoryReadStream stream(bytes.data(), bytes.size());
				bool parsed = QuickTime::parse(&stream, version, info);

				QuickTime::TrackSelection selection;
				if (parsed)
					QuickTime::selectTracks(info, version, QuickTime::SelectionHints(), selection);

				Common::String label = Common::String(releases[r].tag) + " " + name;
				if (!dump.opened || dump.records.empty()) {
					// the original has no video track to show, or does not open the movie
					if (selection.video >= 0 && dump.opened)
						noVideo++;
					else
						refused++;
					continue;
				}

				if (selection.video < 0) {
					report += "  " + label + ": the original has a video track, the selection finds none\n";
					problems++;
					continue;
				}

				QuickTime::FrameSchedule schedule;
				if (!schedule.build(info, info.tracks[selection.video], version)) {
					report += "  " + label + ": no schedule\n";
					problems++;
					continue;
				}

				compared++;
				bool qt2 = releases[r].version >= QuickTime::kVersion2_01;
				Common::String first;

				if (schedule.count() != (uint)dump.count || dump.count != (int64)dump.records.size()) {
					first = Common::String::format("records %u, original %lld", schedule.count(), (long long)dump.count);
				} else if (schedule.movieDuration() != dump.duration) {
					first = Common::String::format("duration %d, original %lld", schedule.movieDuration(), (long long)dump.duration);
				}

				const QuickTime::SampleTable &table = info.tracks[selection.video].media.samples;
				for (uint i = 0; first.empty() && i < schedule.count(); i++) {
					const QuickTime::FrameSchedule::Record &mine = schedule.record(i);
					const Record &original = dump.records[i];
					recordsCompared++;

					if ((int64)(int32)mine.start != (int64)(int32)original.time)
						first = Common::String::format("record %u start %d, original %lld", i, mine.start, (long long)original.time);
					else if (mine.flags != mineFromOriginal(original.flags, qt2))
						first = Common::String::format("record %u flags %u, original %lld", i, mine.flags, (long long)original.flags);
					else if (mine.sample != QuickTime::FrameSchedule::kNoSample) {
						QuickTime::SampleLocation location;
						bool located = table.sampleLocation(mine.sample, location);
						if (!located)
							first = Common::String::format("record %u sample %u has no place", i, mine.sample);
						else if ((int64)(uint32)location.offset != original.offset || (int64)location.size != original.size ||
								(int64)(uint16)location.descriptionId != original.description)
							first = Common::String::format("record %u sample %u: offset %llu size %u description %u, original %lld %lld %lld", i, mine.sample,
									(unsigned long long)location.offset, location.size, location.descriptionId, (long long)original.offset,
									(long long)original.size, (long long)original.description);
					} else if (original.size != 0 && original.description != 0) {
						first = Common::String::format("record %u has no sample, the original has size %lld", i, (long long)original.size);
					}
				}

				if (!first.empty()) {
					report += "  " + label + ": " + first + "\n";
					problems++;
				}
			}
		}

		Common::String summary = Common::String::format("%u schedules compared (%u records), %u without video or refused, %u differ\n",
				compared, recordsCompared, refused + noVideo, problems);
		TS_WARN((summary + report).c_str());
		TS_ASSERT(compared > 0);
		TS_ASSERT_EQUALS(problems, 0u);
	}

private:
	bool _systemInstalled;
};
