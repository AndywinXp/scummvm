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

#include "test/video/quicktime/atoms_builder.h"
#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/legacy_timemath_reference.h"
#include "video/quicktime/common/atoms.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/timeline.h"

// The frame calls of the legacy toolbox over a frame schedule. The schedules of the small tests are
// built here; the model of the original that the random schedules are compared with is written down
// in this file as the original counts (1-based sample ids, flags hidden 1 and last 2, the shown
// records counted per block of 128). The corpus test reads the files timeline_<release>.tsv of
// QUICKTIME_REFERENCE_DIR (the answers of the original engines for every movie of
// QUICKTIME_TEST_MOVIES) and passes at once when either folder is not set.
class QuickTimeLegacyTimelineTestSuite : public CxxTest::TestSuite {
	typedef QuickTime::FrameSchedule Schedule;

	static QuickTime::SampleTable makeSamples(const Common::Array<uint32> &durations, uint32 keyEvery) {
		QuickTime::SampleTable table;
		table.hasStsz = true;
		table.hasStts = true;
		table.constantSize = 10;
		table.declaredSamples = durations.size();
		for (uint i = 0; i < durations.size(); i++) {
			QuickTime::TimeToSampleEntry entry;
			entry.count = 1;
			entry.duration = durations[i];
			table.timeToSample.push_back(entry);
		}

		if (keyEvery) {
			table.hasStss = true;
			for (uint32 i = 0; i < durations.size(); i += keyEvery)
				table.syncSamples.push_back(i);
		}

		table.finish();
		return table;
	}

	static Common::Array<uint32> uniform(uint32 count, uint32 duration) {
		Common::Array<uint32> durations;
		for (uint32 i = 0; i < count; i++)
			durations.push_back(duration);
		return durations;
	}

	static QuickTime::EditSegment edit(QuickTime::TimeValue movieStart, QuickTime::TimeValue duration, QuickTime::TimeValue mediaTime) {
		QuickTime::EditSegment segment;
		segment.movieStart = movieStart;
		segment.duration = duration;
		segment.mediaTime = mediaTime;
		segment.rate = 0x10000;
		return segment;
	}

	// The whole movie in one edit: n samples of the given duration, the time scale of the media
	// being that of the movie
	static bool plainSchedule(Schedule &schedule, uint32 count, uint32 duration) {
		QuickTime::SampleTable table = makeSamples(uniform(count, duration), 0);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(edit(0, count * duration, 0));
		return schedule.build(table, edits, 100, count * duration, 100, count * duration, true, QuickTime::kVersion2_12);
	}

	// The original's tables of a schedule: the start times, the flag words, the number of shown
	// records of every block of 128
	struct Model {
		Common::Array<int32> start;
		Common::Array<uint16> flags;
		Common::Array<int32> blocks;
		int32 entries;
		int32 shown;
		const Schedule *schedule;

		explicit Model(const Schedule &s) : entries(s.count()), shown(0), schedule(&s) {
			for (uint32 i = 0; i < s.count(); i++) {
				start.push_back(s.record(i).start);
				flags.push_back((s.isHidden(i) ? 1 : 0) | (s.isLast(i) ? 2 : 0));
			}

			int32 inBlock = 0;
			int32 shownInBlock = 0;
			for (int32 i = 0; i < entries - 1; i++) {
				if ((flags[i] & 1) == 0)
					shownInBlock++;

				if (++inBlock >= 128) {
					blocks.push_back(shownInBlock);
					shown += shownInBlock;
					shownInBlock = 0;
					inBlock = 0;
				}
			}

			if (inBlock) {
				blocks.push_back(shownInBlock);
				shown += shownInBlock;
			}
		}

		int32 sampleIdAt(int32 time) const { return (int32)schedule->recordAtTime(time) + 1; }

		// the counting of the original after it found the sample of the time
		int32 framesBefore(int32 time) const {
			int32 sampleId = sampleIdAt(time);
			if (shown + 1 >= entries)
				return sampleId;

			int32 count = 0;
			while (sampleId % 128 != 0) {
				if ((flags[sampleId - 1] & 1) == 0)
					count++;

				sampleId--;
			}

			for (int32 block = 0; block < sampleId / 128; block++)
				count += blocks[block];

			return count;
		}

		int32 framesInRange(int32 time, int32 duration, int32 movieDuration, int32 &error) const {
			error = 0;
			if (time == -1)
				return shown;

			if (time < 0 || time > movieDuration) {
				error = QuickTimeLegacy::kInvalidTime;
				return -1;
			}

			int32 endTime = duration + time;
			if (duration < 0 || duration > movieDuration || endTime > movieDuration) {
				error = QuickTimeLegacy::kInvalidDuration;
				return -1;
			}

			if (time == endTime) {
				if (endTime < movieDuration)
					return 0;
			} else if (endTime < movieDuration) {
				endTime--;
			}

			int32 first = sampleIdAt(time);
			int32 last = sampleIdAt(endTime);
			int32 entry = first - 1;
			bool startsBefore = start[entry] < time;

			if (start[entry] == time) {
				do {
					if (first <= 1)
						break;

					entry--;
					first--;
				} while (start[entry] == time);

				startsBefore = start[entry] < time;
			}

			if (startsBefore) {
				do {
					if (last < first)
						break;

					entry++;
					first++;
				} while (start[entry] < time);
			}

			if (shown + 1 >= entries)
				return last - first + 1;

			int32 count = 0;
			if ((first - 1) % 128 != 0) {
				int32 previous;
				do {
					if (last < first)
						break;

					if ((flags[entry] & 1) == 0)
						count++;

					previous = first++;
					entry++;
				} while (previous % 128 != 0);
			}

			int32 lastEntry = last - 1;
			bool lastBeforeFirst;
			if (last % 128 != 0) {
				for (;;) {
					lastBeforeFirst = last <= first;
					if (last < first)
						break;

					if ((flags[lastEntry] & 1) == 0)
						count++;

					last--;
					lastEntry--;
					if (last % 128 == 0) {
						lastBeforeFirst = last <= first;
						break;
					}
				}
			} else {
				lastBeforeFirst = last <= first;
			}

			if (lastBeforeFirst)
				return count;

			int32 firstBlock = (first - 1) / 128;
			for (int32 block = firstBlock; block < last / 128; block++)
				count += blocks[block];

			return count;
		}
	};

	// The times worth asking about: before, at and after every record, and beyond both ends
	static Common::Array<int32> probeTimes(const Schedule &schedule, int32 movieDuration) {
		Common::Array<int32> times;
		const int32 fixed[] = {-100, -1, 0, 1, movieDuration - 1, movieDuration, movieDuration + 1, movieDuration + 100};
		for (uint i = 0; i < ARRAYSIZE(fixed); i++)
			times.push_back(fixed[i]);

		uint step = schedule.count() > 60 ? schedule.count() / 60 : 1;
		for (uint32 i = 0; i < schedule.count(); i += step) {
			int32 start = schedule.record(i).start;
			times.push_back(start - 1);
			times.push_back(start);
			times.push_back(start + 1);
		}

		return times;
	}

	void compareWithTheModel(const Schedule &schedule, int32 movieDuration) {
		Model model(schedule);
		Common::Array<int32> times = probeTimes(schedule, movieDuration);

		for (uint i = 0; i < times.size(); i++) {
			TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, times[i]), model.framesBefore(times[i]));

			for (uint j = 0; j < times.size(); j += 1 + (times.size() / 12)) {
				int32 duration = times[j];
				int32 expectedError;
				int32 error;
				int32 expected = model.framesInRange(times[i], duration, movieDuration, expectedError);
				int32 frames = QuickTimeLegacy::framesInRange(schedule, times[i], duration, movieDuration, error);
				TS_ASSERT_EQUALS(frames, expected);
				TS_ASSERT_EQUALS(error, expectedError);
			}
		}
	}

public:
	void test_the_frame_number_of_a_time() {
		Schedule schedule;
		TS_ASSERT(plainSchedule(schedule, 10, 40));

		// ten frames of 40 units: the frame that is current at a time is numbered from 1
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, -5), 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 0), 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 39), 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 40), 2);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 399), 10);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 400), 10);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 99999), 10);
	}

	void test_a_schedule_that_was_not_built_has_no_frames() {
		Schedule schedule;
		int32 error = 1;

		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 0), 0);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 10, 100, error), 0);
		TS_ASSERT_EQUALS(error, 0);
	}

	void test_the_frames_that_start_in_a_range() {
		Schedule schedule;
		TS_ASSERT(plainSchedule(schedule, 10, 40));
		int32 error = 1;

		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, -1, 0, 400, error), 10); // -1 counts the whole track
		TS_ASSERT_EQUALS(error, 0);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 400, 400, error), 10);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 200, 400, error), 5);  // starts 0, 40, 80, 120, 160
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 160, 400, error), 4);  // the end of the range is not part of it
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 161, 400, error), 5);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 20, 100, 400, error), 2); // starts 40 and 80
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 40, 40, 400, error), 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 41, 38, 400, error), 0);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 100, 0, 400, error), 0);  // an empty range
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 400, 0, 400, error), 0);  // at the end of the movie
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 360, 40, 400, error), 1);
		TS_ASSERT_EQUALS(error, 0);
	}

	void test_a_range_outside_the_movie_is_an_error() {
		Schedule schedule;
		TS_ASSERT(plainSchedule(schedule, 10, 40));
		int32 error = 0;

		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, -5, 10, 400, error), -1);
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidTime);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 401, 0, 400, error), -1);
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidTime);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, -1, 400, error), -1);
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidDuration);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 401, 400, error), -1);
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidDuration);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 100, 301, 400, error), -1);
		TS_ASSERT_EQUALS(error, QuickTimeLegacy::kInvalidDuration);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 10, 400, error), 1);
		TS_ASSERT_EQUALS(error, 0);
	}

	void test_hidden_records_are_not_frames() {
		// twelve frames of 100 units with a key frame every four; the edit starts at frame 6, so
		// the decoder starts from frame 4: two hidden records
		QuickTime::SampleTable table = makeSamples(uniform(12, 100), 4);
		Common::Array<QuickTime::EditSegment> edits;
		edits.push_back(edit(0, 400, 600));
		Schedule schedule;
		TS_ASSERT(schedule.build(table, edits, 100, 1200, 100, 400, true, QuickTime::kVersion2_12));

		uint hidden = 0;
		for (uint32 i = 0; i < schedule.count(); i++)
			hidden += schedule.isHidden(i) ? 1 : 0;
		TS_ASSERT_EQUALS(hidden, 2u);

		int32 error = 0;
		int32 frames = (int32)schedule.count() - 1 - (int32)hidden;
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 0), 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, -1, 0, 400, error), frames);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, 0, 400, 400, error), frames);
		// the frame at the end of the edit starts at the duration of the movie
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 399), frames - 1);
		TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 400), frames);
		compareWithTheModel(schedule, 400);
	}

	void test_the_original_counts_alike_on_schedules_of_every_shape() {
		QuickTimeTestAtoms::Random generator(0x51EDu);
		const uint32 counts[] = {1, 2, 5, 126, 127, 128, 129, 130, 255, 256, 257, 300, 383, 384, 385, 520};

		for (uint round = 0; round < 90; round++) {
			uint32 count = counts[round % ARRAYSIZE(counts)];
			Common::Array<uint32> durations;
			for (uint32 i = 0; i < count; i++)
				durations.push_back(generator.below(6) == 0 ? 0 : 1 + generator.below(60));

			uint32 total = 0;
			for (uint32 i = 0; i < count; i++)
				total += durations[i];

			if (total == 0)
				continue;

			// all frames are key frames, or one every few
			uint32 keyEvery = round % 3 == 0 ? 0 : 2 + generator.below(40);
			QuickTime::SampleTable table = makeSamples(durations, keyEvery);

			// the movie plays the media in one edit, or in several that skip, repeat and leave gaps
			Common::Array<QuickTime::EditSegment> edits;
			int32 movieTime = 0;
			if (round % 2 == 0) {
				edits.push_back(edit(0, (int32)total, 0));
				movieTime = (int32)total;
			} else {
				uint pieces = 1 + generator.below(5);
				for (uint p = 0; p < pieces; p++) {
					int32 length = 1 + (int32)generator.below(total);
					bool empty = generator.below(5) == 0;
					edits.push_back(edit(movieTime, length, empty ? -1 : (int32)generator.below(total)));
					movieTime += length;
				}
			}

			int32 movieDuration = movieTime + (round % 5 == 4 ? (int32)generator.below(40) : 0);
			Schedule schedule;
			if (!schedule.build(table, edits, 100, (int32)total, 100, movieDuration, true, QuickTime::kVersion2_12))
				continue;

			compareWithTheModel(schedule, movieDuration);
		}
	}

	void test_a_movie_of_no_duration_counts_the_closing_record_as_the_original_does() {
		// every record starts at 0, so the time 0 finds the closing record; with 127 samples its
		// number is 128, the end of a block of the original
		const uint32 counts[] = {1, 2, 5, 127, 128, 129, 255};

		for (uint i = 0; i < ARRAYSIZE(counts); i++) {
			QuickTime::SampleTable table = makeSamples(uniform(counts[i], 0), 0);
			Common::Array<QuickTime::EditSegment> edits;
			edits.push_back(edit(0, 0, 0));
			Schedule schedule;
			if (!schedule.build(table, edits, 100, 0, 100, 0, true, QuickTime::kVersion2_12))
				continue;

			TS_ASSERT_EQUALS(schedule.recordAtTime(0), counts[i]);
			TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, 0), (int32)counts[i] + 1);
			compareWithTheModel(schedule, 0);
		}

		// the same with hidden records: the decoder starts at a key frame before the first one that
		// is shown, and the closing record is counted like a shown one except where it is the last
		// record of a block
		const uint32 keyIntervals[] = {7, 1000};
		uint hiddenSeen = 0;
		for (uint k = 0; k < ARRAYSIZE(keyIntervals); k++) {
			for (uint32 count = 1; count < 300; count++) {
				QuickTime::SampleTable table = makeSamples(uniform(count, 0), keyIntervals[k]);
				Common::Array<QuickTime::EditSegment> edits;
				edits.push_back(edit(0, 0, 5));
				Schedule schedule;
				if (!schedule.build(table, edits, 100, 0, 100, 0, true, QuickTime::kVersion2_12))
					continue;

				for (uint32 i = 0; i < schedule.count(); i++)
					hiddenSeen += schedule.isHidden(i) ? 1 : 0;

				compareWithTheModel(schedule, 0);
			}
		}

		TS_ASSERT(hiddenSeen > 0);
	}

	void test_the_corpus_against_the_reference_files() {
		Common::String folder = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty() || !QuickTimeLegacyReference::available())
			return;

		QuickTimeLegacyReference::System system;
		struct Release {
			const char *name;
			const char *file;
			QuickTime::Version version;
		};

		const Release releases[] = {
			{"1.1", "timeline_11.tsv", QuickTime::kVersion1_1},
			{"2.01", "timeline_201.tsv", QuickTime::kVersion2_01},
			{"2.12", "timeline_212.tsv", QuickTime::kVersion2_12}
		};

		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			QuickTimeLegacyReference::Table table;
			if (!table.open(releases[r].file))
				continue;

			QuickTime::Version version = releases[r].version;
			Common::String current;
			bool usable = false;
			Schedule schedule;
			int32 movieDuration = 0;
			uint movies = 0;
			uint answers = 0;

			while (table.next()) {
				if (table.text(0) != current) {
					current = table.text(0);
					usable = false;
				}

				if (table.is(1, "status")) {
					usable = table.is(2, "ok") && loadSchedule(folder + "/" + current, version, schedule, movieDuration);
					movies += usable ? 1 : 0;
					continue;
				}

				if (!usable)
					continue;

				answers++;
				if (table.is(1, "movie")) {
					TS_ASSERT_EQUALS((int32)schedule.count(), table.number32(4));
				} else if (table.is(1, "rec")) {
					uint index = (uint)table.number(2);
					if (index < schedule.count()) {
						TS_ASSERT_EQUALS(schedule.record(index).start, table.number32(3));
						TS_ASSERT_EQUALS(schedule.isHidden(index), isHiddenIn(table.number(4), releases[r].version));
						TS_ASSERT_EQUALS(schedule.isLast(index), (table.number(4) & 2) != 0);
					} else {
						TS_FAIL("a record of the original that the schedule does not have");
					}
				} else if (table.is(1, "fn")) {
					TS_ASSERT_EQUALS(QuickTimeLegacy::framesBefore(schedule, table.number32(2)), table.number32(3));
				} else if (table.is(1, "nf")) {
					int32 error = 0;
					TS_ASSERT_EQUALS(QuickTimeLegacy::framesInRange(schedule, table.number32(2), table.number32(3), movieDuration, error), table.number32(4));
					TS_ASSERT_EQUALS(error, table.number32(5));
				} else if (table.is(1, "kf")) {
					TS_ASSERT_EQUALS(schedule.timeAfterKeyFrameStep(table.number32(2), table.number32(3)), table.number32(4));
				} else if (table.is(1, "nx")) {
					TS_ASSERT_EQUALS(schedule.timeAfterFrameStep(table.number32(2), table.number32(3)), table.number32(4));
				}
			}

			TS_ASSERT(movies > 0);
			TS_ASSERT(answers > 0);
		}
	}

private:
	// The flag word of a record of the original: 1.1 hides a record with 4 (and has 1 for a key
	// frame), the 2.x releases with 1
	static bool isHiddenIn(int64 flags, QuickTime::Version version) {
		return (flags & (version == QuickTime::kVersion1_1 ? 4 : 1)) != 0;
	}

	static bool loadSchedule(const Common::String &path, QuickTime::Version version, Schedule &schedule, int32 &movieDuration) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		QuickTime::MovieInfo info;
		if (!QuickTime::parse(&stream, version, info))
			return false;

		QuickTime::TrackSelection selection;
		QuickTime::selectTracks(info, version, QuickTime::SelectionHints(), selection);
		if (selection.video < 0)
			return false;

		movieDuration = (int32)info.duration;
		return schedule.build(info, info.tracks[selection.video], version);
	}
};
