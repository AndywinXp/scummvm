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

#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/decoder_corpus_support.h"
#include "test/video/quicktime/modern_movie_fakes.h"

// The times at which the picture of a movie changes, which a host walks to make the frames of a
// video: the first time of the movie that shows another sample than the time that it asked from,
// through the edits of the track and in the time scale of the movie, where the start of a sample is
// mostly between two units. The movies here have a handler that finds a frame at the start of every
// sample.

class QuickTimeModernMovieTimesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::ModernMovie ModernMovie;
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernMovieTest::Tracks Tracks;
	typedef QuickTimeTestAtoms::TrackSpec TrackSpec;
	typedef QuickTimeTestAtoms::EditSpec EditSpec;
	typedef QuickTime::TimeValue TimeValue;

	static const int32 kForward = 0x10000;
	static const int32 kBackward = -0x10000;

	/**
	 * A track of samples that last as long as each other, in a media time scale of its own; the
	 * handler finds a frame at the start of every sample.
	 */
	static TrackSpec samplesOf(uint32 count, uint32 sampleDuration, uint32 mediaScale, uint32 movieDuration) {
		TrackSpec track = QuickTimeTestAtoms::videoTrack(count, sampleDuration, mediaScale);
		track.id = 1;
		track.mediaType = "fake";
		track.duration = movieDuration;
		track.volume = 0x100;
		return track;
	}

	static Tracks one(const TrackSpec &track) {
		Tracks tracks;
		tracks.push_back(track);
		return tracks;
	}

	/**
	 * The times that a host lists: from the start with the edge allowed, then from every answer;
	 * the end of the list is the first answer that is not.
	 */
	static Common::Array<TimeValue> walk(const ModernMovie *movie) {
		Common::Array<TimeValue> times;
		TimeValue time = movie->nextInterestingTime(QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeEdgeOK, 0, kForward, nullptr);
		while (time >= 0 && times.size() < 5000) {
			times.push_back(time);
			time = movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, time, kForward, nullptr);
		}

		return times;
	}

	static Common::String text(const Common::Array<TimeValue> &times) {
		Common::String result;
		for (uint i = 0; i < times.size(); i++)
			result += Common::String::format(i ? " %d" : "%d", (int)times[i]);

		return result;
	}

public:
	// The start of a sample that is between two units of the time scale of the movie

	void test_a_sample_that_starts_between_two_units_is_listed_at_the_first_unit_that_shows_it() {
		// 24000 units a second and 1001 to a sample against 600: a sample starts every 25.025 units
		Rig rig;
		rig.env.knobs[1].frameStep = 1001;
		ModernMovie *movie = rig.open(one(samplesOf(40, 1001, 24000, 1001)), 1001);
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);
		TS_ASSERT_EQUALS(track->duration(), 1001);

		// the start of the sample k is 25.025 k units: the first unit that shows it is above
		const Common::Array<TimeValue> times = walk(movie);
		TS_ASSERT_EQUALS(times.size(), 40u);
		const TimeValue first[] = {0, 26, 51, 76, 101, 126, 151, 176, 201, 226, 251, 276};
		for (uint i = 0; i < ARRAYSIZE(first); i++)
			TS_ASSERT_EQUALS(times[i], first[i]);

		TS_ASSERT_EQUALS(times[39], 976);

		// the time listed is the first at which the movie shows the sample, and the one before it
		// shows the sample before
		for (uint i = 1; i < times.size(); i++) {
			TS_ASSERT_EQUALS(track->sampleShownAt(times[i]), (int32)i);
			TS_ASSERT_EQUALS(track->sampleShownAt(times[i] - 1), (int32)i - 1);
		}
	}

	void test_a_search_does_not_answer_the_time_that_it_started_from() {
		Rig rig;
		rig.env.knobs[1].frameStep = 1001;
		ModernMovie *movie = rig.open(one(samplesOf(40, 1001, 24000, 1001)), 1001);
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);

		// from every time of the movie: the first time that shows another sample, going forward
		for (TimeValue from = 0; from < 1001; from++) {
			const TimeValue found = movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, from, kForward, nullptr);
			const int32 shown = track->sampleShownAt(from);
			if (shown == 39) {
				TS_ASSERT_EQUALS(found, -1);
				continue;
			}

			TS_ASSERT(found > from);
			TS_ASSERT_EQUALS(track->sampleShownAt(found), shown + 1);
			TS_ASSERT_EQUALS(track->sampleShownAt(found - 1), shown);
		}
	}

	void test_going_backward_the_answer_is_the_first_time_of_the_sample_before() {
		Rig rig;
		rig.env.knobs[1].frameStep = 1001;
		ModernMovie *movie = rig.open(one(samplesOf(40, 1001, 24000, 1001)), 1001);
		QuickTimeModern::ModernTrack *track = movie->trackAt(0);

		for (TimeValue from = 0; from < 1001; from++) {
			const TimeValue found = movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, from, kBackward, nullptr);
			const int32 shown = track->sampleShownAt(from);
			if (shown == 0) {
				TS_ASSERT_EQUALS(found, -1);
				continue;
			}

			TS_ASSERT(found < from);
			TS_ASSERT_EQUALS(track->sampleShownAt(found), shown - 1);
			TS_ASSERT(found == 0 || track->sampleShownAt(found - 1) == shown - 2);
		}
	}

	void test_the_edge_finds_the_start_of_a_sample_where_the_time_is_at_it() {
		Rig rig;
		rig.env.knobs[1].frameStep = 1001;
		ModernMovie *movie = rig.open(one(samplesOf(40, 1001, 24000, 1001)), 1001);
		const uint32 edge = QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeEdgeOK;

		// the frame at the start
		TS_ASSERT_EQUALS(movie->nextInterestingTime(edge, 0, kForward, nullptr), 0);

		// the search that allows the edge finds the unit where the start of the next sample is,
		// which still shows the sample before it
		TS_ASSERT_EQUALS(movie->nextInterestingTime(edge, 1, kForward, nullptr), 25);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(edge, 26, kForward, nullptr), 50);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 25, kForward, nullptr), 26);
	}

	void test_the_length_of_an_answer_is_the_distance_to_the_next_sample_that_starts() {
		Rig rig;
		rig.env.knobs[1].frameStep = 1001;
		ModernMovie *movie = rig.open(one(samplesOf(40, 1001, 24000, 1001)), 1001);
		TimeValue length = -1;

		// the next one is looked for from the unit after, where the start is not rounded up
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, kForward, &length), 26);
		TS_ASSERT_EQUALS(length, 24);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 26, kForward, &length), 51);
		TS_ASSERT_EQUALS(length, 24);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 51, kForward, &length), 76);
		TS_ASSERT_EQUALS(length, 24);

		// the last picture lasts until the end of the movie
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 951, kForward, &length), 976);
		TS_ASSERT_EQUALS(length, 25);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 976, kForward, &length), -1);
		TS_ASSERT_EQUALS(length, 0);

		// backward: from inside the sample 3 (shown from 76), the sample 2 starts at 51
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 100, kBackward, &length), 51);
		TS_ASSERT_EQUALS(length, 25);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 51, kBackward, &length), 26);
		TS_ASSERT_EQUALS(length, 26);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 50, kBackward, &length), 0);
		TS_ASSERT_EQUALS(length, 0);
	}

	// The edits of a track: the media that a later edit plays again

	void test_a_media_that_a_later_edit_plays_again_is_listed_in_its_second_playing() {
		// 100 units to a sample: the same three samples twice
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		TrackSpec track = samplesOf(3, 100, 600, 600);
		track.hasEdits = true;
		track.edits.push_back(EditSpec(300, 0));
		track.edits.push_back(EditSpec(300, 0));
		ModernMovie *movie = rig.open(one(track), 600);

		TS_ASSERT_EQUALS(text(walk(movie)), "0 100 200 300 400 500");
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 200, kForward, nullptr), 300);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 500, kForward, nullptr), -1);

		// and backward through both
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 450, kBackward, nullptr), 300);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 350, kBackward, nullptr), 200);
	}

	void test_the_media_in_another_order_is_listed_in_the_order_of_the_movie() {
		// the last two samples first, then the first
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		TrackSpec track = samplesOf(3, 100, 600, 300);
		track.hasEdits = true;
		track.edits.push_back(EditSpec(200, 100));
		track.edits.push_back(EditSpec(100, 0));
		ModernMovie *movie = rig.open(one(track), 300);

		TS_ASSERT_EQUALS(text(walk(movie)), "0 100 200");
		QuickTimeModern::ModernTrack *shown = movie->trackAt(0);
		TS_ASSERT_EQUALS(shown->sampleShownAt(50), 1);
		TS_ASSERT_EQUALS(shown->sampleShownAt(150), 2);
		TS_ASSERT_EQUALS(shown->sampleShownAt(250), 0);
	}

	void test_the_edit_that_starts_inside_a_sample_shows_it_from_the_start_of_the_edit() {
		// the edit takes the media from 50, the middle of the first sample: its picture shows from
		// the start of the edit and the next sample comes 50 units later
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		TrackSpec track = samplesOf(3, 100, 600, 250);
		track.hasEdits = true;
		track.edits.push_back(EditSpec(250, 50));
		ModernMovie *movie = rig.open(one(track), 250);

		TS_ASSERT_EQUALS(text(walk(movie)), "0 50 150");
	}

	// The active segment cuts what the movie answers

	void test_the_first_answer_in_the_active_segment_is_its_start_when_a_picture_goes_on_into_it() {
		Rig rig;
		rig.env.knobs[1].frameStep = 100;
		ModernMovie *movie = rig.open(one(samplesOf(12, 100, 600, 1200)), 1200);
		movie->setActiveSegment(250, 400);
		TimeValue length = -1;

		// the picture that starts at 200 is on show at 250
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 0, kForward, &length), 250);
		TS_ASSERT_EQUALS(length, 50);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 250, kForward, &length), 300);
		TS_ASSERT_EQUALS(length, 100);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 500, kForward, &length), 600);

		// nothing after the end of the segment, unless the segment is ignored
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample, 600, kForward, nullptr), -1);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeIgnoreActiveSegment, 600, kForward, nullptr),
			700);
		TS_ASSERT_EQUALS(movie->nextInterestingTime(QuickTime::kNextTimeMediaSample | QuickTime::kNextTimeIgnoreActiveSegment, 0, kForward, nullptr),
			100);
	}

	// The time of the movie right after a task

	static QuickTime::Fixed rateOne() { return 0x10000; }

	void test_the_time_of_the_movie_is_read_from_the_time_base_every_time() {
		// a movie with sound takes its time from the sound clock, which answers a microsecond later
		// every time that it is asked: in a time scale of microseconds that is another time for
		// each reading, also right after a task and while the clock of the host stands
		Rig rig;
		const QuickTime::OSType clockType = MKTAG('c', 'l', 'o', 'k');
		rig.env.clockOffer = rig.runtime().components().findNext(0, QuickTime::ComponentDescription(clockType, MKTAG('s', 'o', 'u', 'n'), 0));
		TS_ASSERT(rig.env.clockOffer != 0);

		ModernMovie *movie = rig.openFile(microsecondFile());
		TS_ASSERT(movie != nullptr);
		movie->setActive(true);
		movie->setRate(rateOne());
		rig.clock.advance(100);

		const TimeValue first = movie->getCurrentTime();
		TS_ASSERT(movie->getCurrentTime() > first);

		rig.runtime().task();
		const TimeValue task = taskTime(rig, 1);
		TS_ASSERT(movie->getCurrentTime() > task);
		const TimeValue after = movie->getCurrentTime();
		TS_ASSERT(movie->getCurrentTime() > after);

		// time passes: the clock of the host moves, and so does the movie
		rig.clock.advance(1);
		TS_ASSERT(movie->getCurrentTime() > after + 900);

		// a time that is set, or a rate, is a new time
		movie->setCurrentTime(500000);
		const TimeValue set = movie->getCurrentTime();
		TS_ASSERT(set >= 500000 && set < 500010);
		movie->setRate(0);
		TS_ASSERT(movie->getCurrentTime() > set);
	}

	void test_the_picture_time_is_the_time_of_the_last_task_until_the_movie_moves() {
		Rig rig;
		const QuickTime::OSType clockType = MKTAG('c', 'l', 'o', 'k');
		rig.env.clockOffer = rig.runtime().components().findNext(0, QuickTime::ComponentDescription(clockType, MKTAG('s', 'o', 'u', 'n'), 0));
		TS_ASSERT(rig.env.clockOffer != 0);

		ModernMovie *movie = rig.openFile(microsecondFile());
		TS_ASSERT(movie != nullptr);
		movie->setActive(true);
		movie->setRate(rateOne());
		rig.clock.advance(100);

		// before a task there is no picture of a task: the time is the one of the time base
		const TimeValue first = movie->pictureTime();
		TS_ASSERT(movie->pictureTime() > first);

		// after it the picture stays at the time of the task, while the time of the movie goes on
		rig.runtime().taskMovie(movie);
		const TimeValue task = taskTime(rig, 1);
		TS_ASSERT(movie->getCurrentTime() > task);
		TS_ASSERT_EQUALS(movie->pictureTime(), task);
		rig.clock.advance(5);
		TS_ASSERT_EQUALS(movie->pictureTime(), task);
		TS_ASSERT(movie->getCurrentTime() > task + 4000);

		// a time that is set takes the picture time back to the time base
		movie->setCurrentTime(500000);
		const TimeValue set = movie->pictureTime();
		TS_ASSERT(set >= 500000 && set < 500010);
		TS_ASSERT(movie->pictureTime() > set);

		// a movie that stands has one time
		movie->setRate(0);
		TS_ASSERT_EQUALS(movie->pictureTime(), movie->getCurrentTime());
	}

private:
	// The movie time that the handler was last given by a task of the movie
	static TimeValue taskTime(Rig &rig, uint32 track) {
		const Common::String line = rig.env.log.only(Common::String::format("t%u.task(", track));
		uint start = line.size();
		for (uint i = 0; i < line.size(); i++) {
			if (line[i] == '(')
				start = i;
		}

		const char *p = line.c_str() + start;
		while (*p && *p != ',')
			p++;

		return *p ? (TimeValue)atoi(p + 2) : -1;
	}

	static QuickTimeTestAtoms::Bytes microsecondFile() {
		using namespace QuickTimeTestAtoms;
		TrackSpec track = QuickTimeModernMovieTest::fakeTrack(1, 100000000);
		track.mediaTimeScale = 1000000;
		track.mediaDuration = 100000000;
		track.times.clear();
		track.times.push_back(RunSpec(1, 100000000));

		Writer w;
		w.u32(0).u32(0xD0000000).u32(0xD0000001).u32(1000000).u32(100000000).u32(0x10000).u16(0x100).zeros(10);
		const uint32 matrix[9] = {0x10000, 0, 0, 0, 0x10000, 0, 0, 0, 0x40000000};
		for (int i = 0; i < 9; i++)
			w.u32(matrix[i]);
		w.u32(0).u32(0).u32(0).u32(0).u32(0).u32(0).u32(100);
		return join(atom("mdat", Writer().zeros(64).data()), atom("moov", join(atom("mvhd", w.data()), trak(track))));
	}
};

// The answers of the original QuickTime engine for the movies of the corpus: for each movie, groups
// of questions (the flags and the direction, with the active segment of the movie or without) with
// the hash of the answers, one for each time that the question was asked from.
// QUICKTIME_MTIMES_REFS names the folder of the lists (times_300.tsv, times_412.tsv and
// times_502.tsv: movie, group, the number of answers and the md5 of the lines "from, answer,
// duration" ended by a line feed, where a time that the original refuses is the answer -1 with a
// duration of 0) and QUICKTIME_TEST_MOVIES the corpus. Without both the tests pass at once.
// QUICKTIME_MTIMES_ONLY limits a run to the movies whose name contains the text.

class QuickTimeModernMovieTimesCorpusTestSuite : public CxxTest::TestSuite {
	typedef QuickTime::TimeValue TimeValue;

	struct Group {
		Common::String tag;
		uint count;
		Common::String md5;
		Group() : count(0) {}
	};

	struct Movie {
		Common::String name;
		Common::Array<Group> groups;
	};

	static void split(const Common::String &text, char separator, Common::Array<Common::String> &parts) {
		Common::String current;
		for (uint i = 0; i <= text.size(); i++) {
			if (i == text.size() || text[i] == separator) {
				parts.push_back(current);
				current.clear();
			} else {
				current += text[i];
			}
		}
	}

	static bool readList(const Common::String &path, Common::Array<Movie> &movies) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
			return false;

		Common::Array<Common::String> lines;
		split(Common::String((const char *)bytes.data(), bytes.size()), '\n', lines);
		for (uint i = 0; i < lines.size(); i++) {
			Common::Array<Common::String> fields;
			split(lines[i], '\t', fields);
			if (fields.size() != 4 || fields[1] == "CRASH")
				continue;

			if (movies.empty() || movies.back().name != fields[0]) {
				movies.push_back(Movie());
				movies.back().name = fields[0];
			}

			Group group;
			group.tag = fields[1];
			group.count = (uint)atoi(fields[2].c_str());
			group.md5 = fields[3];
			movies.back().groups.push_back(group);
		}

		return true;
	}

	// The times that the questions start from: every time of a short movie, a stride over a long
	// one, and the edges
	static void startTimes(TimeValue duration, Common::Array<TimeValue> &times) {
		const TimeValue limit = 1500;
		const TimeValue stride = duration > limit ? duration / limit + 1 : 1;
		for (TimeValue t = 0; t <= duration + 2; t += stride)
			times.push_back(t);

		times.push_back(-1);
		times.push_back(duration - 1);
		times.push_back(duration);
		times.push_back(duration + 1);
		times.push_back(duration + 1000);
	}

	// The movies whose answers are not compared. The pictures of a QuickTime VR movie are made by
	// the tracks of its player, which are the player's to answer for. A media that has the time
	// scale 0 is converted through a division by zero, which the original answers with the largest
	// time and this library with 0.
	static bool notCompared(const Common::String &name) {
		return name.hasPrefix("qtvr/") || name == "robustness/mdhd_timescale_zero.mov";
	}

	// The group of a tag, "Q4001_-65536": its flags and its direction, and whether the movie has
	// its active segment then
	static bool parseTag(const Common::String &tag, bool &segment, uint32 &flags, int32 &rate) {
		if (tag.size() < 4 || (tag[0] != 'Q' && tag[0] != 'S'))
			return false;

		segment = tag[0] == 'S';
		uint underscore = 1;
		while (underscore < tag.size() && tag[underscore] != '_')
			underscore++;

		if (underscore >= tag.size())
			return false;

		flags = 0;
		for (uint i = 1; i < underscore; i++) {
			const char c = tag[i];
			flags = flags * 16 + (uint32)(c <= '9' ? c - '0' : c - 'a' + 10);
		}

		rate = atoi(tag.c_str() + underscore + 1);
		return true;
	}

	void checkRelease(uint release, const char *file) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MTIMES_REFS");
		const Common::String only = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MTIMES_ONLY");
		if (corpus.empty() || refs.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;
		Common::Array<Movie> movies;
		if (!readList(refs + "/" + file, movies))
			return;

		uint compared = 0;
		uint different = 0;
		uint opened = 0;
		Common::String report;

		for (uint m = 0; m < movies.size(); m++) {
			if (!only.empty() && !movies[m].name.contains(only))
				continue;

			if (notCompared(movies[m].name))
				continue;

			Common::Array<byte> bytes;
			if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + movies[m].name, bytes))
				continue;

			QuickTimeDecoderCorpusTest::RuntimeOwner owner(world.os, release);
			Common::MemoryReadStream stream(bytes.data(), bytes.size());
			QuickTime::Movie *movie = owner.runtime()->openMovie(&stream, DisposeAfterUse::NO);
			if (!movie)
				continue;

			opened++;
			Common::Array<TimeValue> times;
			startTimes(movie->duration(), times);
			bool segmentSet = false;

			for (uint g = 0; g < movies[m].groups.size(); g++) {
				bool segment;
				uint32 flags;
				int32 rate;
				if (!parseTag(movies[m].groups[g].tag, segment, flags, rate))
					continue;

				if (segment && !segmentSet) {
					if (movie->duration() >= 8)
						movie->setActiveSegment(movie->duration() / 4, movie->duration() / 2);

					segmentSet = true;
				}

				Common::String answers;
				for (uint i = 0; i < times.size(); i++) {
					TimeValue length = 0;
					const TimeValue found = movie->nextInterestingTime(flags, times[i], rate, &length);
					answers += Common::String::format("%d\t%d\t%d\n", (int)times[i], (int)found, (int)(found == -1 ? 0 : length));
				}

				Common::MemoryReadStream hashed((const byte *)answers.c_str(), answers.size());
				compared++;
				if (Common::computeStreamMD5AsString(hashed) != movies[m].groups[g].md5 || times.size() != movies[m].groups[g].count) {
					different++;
					if (different <= 40)
						report += Common::String::format("  %s %s\n", movies[m].name.c_str(), movies[m].groups[g].tag.c_str());
				}
			}

			owner.runtime()->closeMovie(movie);
		}

		TS_WARN(Common::String::format("release %u: %u movies opened, %u groups of answers compared, %u differ\n%s", release, opened, compared, different,
			report.c_str()).c_str());
		if (different != 0) {
			TS_FAIL(Common::String::format("release %u: %u groups of answers differ from the original:\n%s", release, different, report.c_str()).c_str());
		}
	}

public:
	void test_the_interesting_times_of_the_corpus_in_release_3_0() { checkRelease(3, "times_300.tsv"); }
	void test_the_interesting_times_of_the_corpus_in_release_4_1_2() { checkRelease(4, "times_412.tsv"); }
	void test_the_interesting_times_of_the_corpus_in_release_5_0_2() { checkRelease(5, "times_502.tsv"); }
};
