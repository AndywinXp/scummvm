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

#include "common/memstream.h"

#include "test/video/quicktime/modern_music_support.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/music.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timebase.h"

// The music handler on a track of known tunes: the segments that the track is cut into, the
// messages that it sends to the device as the movie time goes (a start, a jump, a stop, the volume
// of the track), a track with no device, and the music tracks of the corpus.

class QuickTimeModernMusicHandlerTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMusicTest::RecordingOutput RecordingOutput;
	typedef QuickTimeModernMusicTest::TuneBuilder TuneBuilder;
	typedef QuickTimeModernTweenTest::Bytes Bytes;

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	struct Rig {
		QuickTimeModernTweenTest::Host host;
		RecordingOutput output;
		Common::SharedPtr<QuickTimeModern::GeneralMidiSynth> synth;
		QuickTimeModern::MusicMediaHandler handler;
		int32 now;

		explicit Rig(bool withDevice = true, QuickTime::Version version = QuickTime::kVersion3_0)
			: host(version), synth(withDevice ? new QuickTimeModern::GeneralMidiSynth(&output) : nullptr), handler(synth), now(0) {
			output.setClock(&now);
		}
	};

	// The tune of the track: a note of 300 at the start and one of 200 at 600 (a tick is a 600th of
	// a second)
	static TuneBuilder tune(uint pitchFirst = 60, uint pitchSecond = 64) {
		TuneBuilder builder;
		builder.note(1, pitchFirst, 100, 300).rest(600).note(1, pitchSecond, 100, 200).rest(600).endMarker();
		return builder;
	}

	// The description of the track: the flags of the music, then the header of its parts
	static Common::Array<byte> description(uint instrument = 20) {
		TuneBuilder header;
		header.noteRequest(1, instrument).endMarker();
		Bytes bytes;
		bytes.u32(0);
		bytes.append(header.bytes());
		return bytes.bytes();
	}

	static void begin(Rig &rig, int16 volume) {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = 600;
		init.mediaTimeScale = 600;
		init.movieDuration = rig.host.movieDuration();
		init.trackDuration = rig.host.movieDuration();
		init.mediaDuration = rig.host.movieDuration();
		init.effectiveRate = 0x10000;
		init.volume = volume;
		TS_ASSERT_EQUALS(rig.handler.initialize(rig.host, init), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.handler.setActive(true), QuickTime::kNoErr);
	}

	static void start(Rig &rig, const Common::Array<Common::Array<byte> > &samples, const Common::Array<uint32> &durations, int16 volume = 0x100) {
		rig.host.makeSamples(samples, durations, QuickTimeModern::kMusicMediaType, description());
		begin(rig, volume);
	}

	static void run(Rig &rig, int32 time) {
		rig.now = time;
		rig.host._timeBase->setValue(time, 600);
		uint32 result = 0;
		TS_ASSERT_EQUALS(rig.handler.task(0, time, result), QuickTime::kNoErr);
	}

	// The notes in the messages that were sent, as "time status pitch velocity" lines
	static Common::String notes(const RecordingOutput &output) {
		Common::String text;
		for (uint i = 0; i < output.messages.size(); i++) {
			if (output.messages[i].text.hasPrefix("9"))
				text += Common::String::format("%d %s\n", output.messages[i].time, output.messages[i].text.c_str());
		}

		return text;
	}

	static void makeOneTune(Rig &rig, int16 volume = 0x100) {
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(tune().bytes());
		durations.push_back(1200);
		start(rig, samples, durations, volume);
	}

public:
	// The track is cut at the start of its second sample, and what each piece plays is the tune of
	// the sample that it is in
	void testSegments() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(tune().bytes());
		durations.push_back(1200);
		samples.push_back(tune(65, 67).bytes());
		durations.push_back(800);
		start(rig, samples, durations);

		const Common::Array<QuickTimeModern::MusicMediaHandler::Segment> &segments = rig.handler.segments();
		TS_ASSERT_EQUALS(segments.size(), 2u);
		if (segments.size() != 2)
			return;

		TS_ASSERT_EQUALS(segments[0].movieStart, 0);
		TS_ASSERT_EQUALS(segments[0].movieDuration, 1200);
		TS_ASSERT_EQUALS(segments[0].mediaStart, 0);
		TS_ASSERT_EQUALS(segments[0].mediaEnd, 1200);
		TS_ASSERT_EQUALS(segments[0].mediaEditEnd, 2000);
		TS_ASSERT_EQUALS(segments[0].tuneTime, 0);
		TS_ASSERT_EQUALS(segments[0].tuneDuration, 1200);
		TS_ASSERT_EQUALS(segments[0].sampleDescription, 1u);
		TS_ASSERT_EQUALS(segments[0].rate, 0x10000);
		TS_ASSERT_EQUALS(segments[0].queueFlags, (uint32)QuickTimeModern::kTunePlayDifference);
		TS_ASSERT_EQUALS(segments[1].movieStart, 1200);
		TS_ASSERT_EQUALS(segments[1].movieDuration, 800);
		TS_ASSERT_EQUALS(segments[1].mediaStart, 1200);
		TS_ASSERT_EQUALS(segments[1].tuneTime, 1200);
		TS_ASSERT_EQUALS(segments[1].queueFlags, 0u);
	}

	// The notes come when their time does, in the order of the tune, and a note ends at its time
	void testPlays() {
		Rig rig;
		makeOneTune(rig);
		rig.handler.setRate(0x10000);

		for (int32 time = 0; time <= 1500; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(notes(rig.output), "0 90 3c 64\n300 90 3c 00\n600 90 40 64\n800 90 40 00\n");

		// The device was set up: the first instrument is 20, on the first channel
		TS_ASSERT(rig.output.text().contains("c0 13\n"));
		TS_ASSERT_EQUALS(rig.synth->openChannelCount(), 1u);
	}

	// A jump into the middle of a note: the notes that sound are cut off, and the rest of the note
	// plays from the time that was jumped to
	void testJump() {
		Rig rig;
		makeOneTune(rig);
		rig.handler.setRate(0x10000);
		run(rig, 0);
		run(rig, 100);
		rig.output.clear();

		// Into the second note, 50 ticks after it started
		rig.now = 650;
		rig.host._timeBase->setValue(650, 600);
		rig.handler.timeJumped();
		for (int32 time = 650; time <= 900; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(notes(rig.output), "650 90 40 64\n800 90 40 00\n");

		// The channel was reset on the way
		TS_ASSERT(rig.output.messages[0].text.hasPrefix("b0 78 00"));
	}

	// The movie stops: the notes are cut off, and nothing is sent until it goes on, from where it
	// was
	void testStopAndGoOn() {
		Rig rig;
		makeOneTune(rig);
		rig.handler.setRate(0x10000);
		for (int32 time = 0; time <= 100; time += 50)
			run(rig, time);

		rig.output.clear();
		rig.handler.setRate(0);
		TS_ASSERT(rig.output.text().hasPrefix("b0 78 00"));
		const uint cutOff = rig.output.messages.size();
		for (int32 time = 150; time <= 700; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(rig.output.messages.size(), cutOff);

		// It plays on from the time it stopped at: the first note is long over
		rig.host._timeBase->setValue(600, 600);
		rig.now = 600;
		rig.output.clear();
		rig.handler.setRate(0x10000);
		for (int32 time = 600; time <= 900; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(notes(rig.output), "600 90 40 64\n800 90 40 00\n");
	}

	// The edits of the track decide what plays when: the first part of the media, a stretch of
	// silence, and the second part
	void testEdits() {
		Rig rig;
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(tune().bytes());
		durations.push_back(1200);
		rig.host.makeSamples(samples, durations, QuickTimeModern::kMusicMediaType, description());
		rig.host.addEdit(600, 0);
		rig.host.addEdit(300, -1);
		rig.host.addEdit(600, 600);
		rig.host.buildEdits(true);
		rig.host.setMovieDuration(1500);
		begin(rig, 0x100);

		const Common::Array<QuickTimeModern::MusicMediaHandler::Segment> &segments = rig.handler.segments();
		TS_ASSERT_EQUALS(segments.size(), 3u);
		if (segments.size() == 3) {
			TS_ASSERT_EQUALS(segments[0].movieStart, 0);
			TS_ASSERT_EQUALS(segments[0].movieDuration, 600);
			TS_ASSERT_EQUALS(segments[0].mediaEditEnd, 600);
			TS_ASSERT_EQUALS(segments[0].tuneTime, 0);
			TS_ASSERT_EQUALS(segments[1].movieStart, 600);
			TS_ASSERT_EQUALS(segments[1].movieDuration, 300);
			TS_ASSERT_EQUALS(segments[1].tuneTime, -1);
			TS_ASSERT_EQUALS(segments[2].movieStart, 900);
			TS_ASSERT_EQUALS(segments[2].movieDuration, 600);
			TS_ASSERT_EQUALS(segments[2].mediaStart, 600);
			TS_ASSERT_EQUALS(segments[2].mediaEditEnd, 1200);
			TS_ASSERT_EQUALS(segments[2].queueFlags, (uint32)QuickTimeModern::kTunePlayDifference);
		}

		rig.handler.setRate(0x10000);
		for (int32 time = 0; time <= 1700; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(notes(rig.output), "0 90 3c 64\n300 90 3c 00\n900 90 40 64\n1100 90 40 00\n");
	}

	// The notes that sound are ended one by one when the part is reset from 4.1.2; before, the
	// reset alone silences them
	void testStopEndsTheNotesFromFourOneTwo() {
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Rig rig(true, versions[v]);
			makeOneTune(rig);
			rig.handler.setRate(0x10000);
			run(rig, 0);
			run(rig, 100);
			rig.output.clear();
			rig.handler.setRate(0);

			const bool ends = versions[v] != QuickTime::kVersion3_0;
			TS_ASSERT_EQUALS(rig.output.text().hasPrefix("90 3c 00\nb0 78 00\n"), ends);
			TS_ASSERT_EQUALS(rig.output.text().hasPrefix("b0 78 00\n"), !ends);
		}
	}

	// The volume of the track goes to the controller of the volume of each channel; a track with no
	// volume is silent but plays on
	void testTrackVolume() {
		Rig muted;
		makeOneTune(muted, 0);
		muted.handler.setRate(0x10000);
		run(muted, 0);
		TS_ASSERT(muted.output.text().contains("b0 07 00\nb0 27 00\n"));
		TS_ASSERT(muted.output.text().contains("90 3c 64\n"));

		Rig loud;
		makeOneTune(loud);
		loud.handler.setRate(0x10000);
		run(loud, 0);
		TS_ASSERT(loud.output.text().contains("b0 07 7f\nb0 27 7f\n"));

		// Half the volume
		loud.output.clear();
		loud.handler.setVolume(0x80);
		TS_ASSERT(loud.output.text().hasPrefix("b0 07 40\nb0 27 "));
	}

	// Without a device the track plays nothing and costs nothing
	void testNoDevice() {
		Rig rig(false);
		makeOneTune(rig);
		rig.handler.setRate(0x10000);
		for (int32 time = 0; time <= 1500; time += 50)
			run(rig, time);

		TS_ASSERT_EQUALS(rig.output.messages.size(), 0u);
		TS_ASSERT(rig.handler.hasCharacteristic(MKTAG('e', 'a', 'r', 's')));
		TS_ASSERT(!rig.handler.hasCharacteristic(MKTAG('v', 'i', 's', 'u')));
	}

	// One note message of a movie or of a tune, and the time it is due
	struct Note {
		int32 time;
		Common::String message;
	};

	// Play a movie to its end on a device of a test, and answer the note messages that it got and
	// the duration of the movie
	static void playMovie(const Common::String &path, QuickTime::Version version, Common::Array<Note> &notes, int32 &duration) {
		Common::Array<byte> file;
		TS_ASSERT(QuickTimeModernTweenTest::readFile(path, file));

		RecordingOutput output;
		QuickTimeModernMediaTest::ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		QuickTime::ComponentInfo info;
		info.name = "Test Music";
		runtime->components().registerComponent(QuickTimeModern::describeMediaHandler(QuickTimeModern::kMusicMediaType), info,
			new QuickTimeModern::MusicHandlerComponent(&output), QuickTime::kRegisterOwned);

		QuickTime::Movie *movie = runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		duration = movie->duration();
		int32 time = 0;
		output.setClock(&time);
		movie->setActive(true);
		movie->setRate(0x10000);
		for (clock._now = 0; clock._now <= (uint32)duration * 10 / 6 + 1000; clock._now += 10) {
			time = (int32)(clock._now * 6 / 10);
			runtime->task();
		}

		runtime->closeMovie(movie);
		for (uint i = 0; i < output.messages.size(); i++) {
			if (output.messages[i].text.hasPrefix("9")) {
				Note note;
				note.time = output.messages[i].time;
				note.message = output.messages[i].text;
				notes.push_back(note);
			}
		}
	}

	// What QuickTime played of each tune from its start: the note messages, with the channel that
	// its part has on the device (the two parts of the drums share the tenth channel, so that the
	// second is not played, and the others come in order from the first)
	static void tuneNotes(const Common::String &path, Common::Array<Note> *expected) {
		const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(path);
		int tune = -1;
		for (uint i = 0; i < lines.size(); i++) {
			const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
			if (fields.empty())
				continue;

			if (fields[0] == "Q") {
				tune = (fields[2] == "0" && fields[3] == "4294967295") ? atoi(fields[1].c_str()) : -1;
			} else if (fields[0] == "N" && tune >= 0) {
				const int token = atoi(fields[2].c_str());
				if (token == 2)
					continue;

				const uint channel = token == 1 ? 10 : token - 2;
				Note note;
				note.time = atoi(fields[1].c_str());
				note.message = Common::String::format("%02x %02x %02x", 0x90 + channel - 1, atoi(fields[3].c_str()) & 0x7F, atoi(fields[4].c_str()));
				expected[tune].push_back(note);
			}
		}
	}

public:
	// The two tunes of the corpus track play the notes that QuickTime played, in the same order, at
	// the times that its player played them
	void testCorpusTrack() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (movies.empty() || folder.empty())
			return;

		Common::Array<Note> expected[2];
		tuneNotes(folder + "/tunes_3.txt", expected);
		TS_ASSERT(expected[0].size() > 100);
		TS_ASSERT(expected[1].size() > 100);

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			Common::Array<Note> got;
			int32 duration = 0;
			playMovie(movies + "/handlers/music_only_from_quentin.mov", versions[v], got, duration);
			TS_ASSERT_EQUALS(duration, 13807);
			TS_ASSERT_EQUALS(got.size(), expected[0].size() + expected[1].size());
			if (got.size() != expected[0].size() + expected[1].size())
				continue;

			// The second tune starts where the first ends, at the same shift for all its notes; the
			// notes of the first that were still on go on, so that the two come mixed in the order
			// of their times, those of the first before the others at the same time
			uint first = 0;
			while (first < got.size() && !(got[first].message == expected[1][0].message && got[first].time > 7400))
				first++;

			TS_ASSERT(first < got.size());
			if (first >= got.size())
				continue;

			const int32 shift = got[first].time - expected[1][0].time;
			TS_ASSERT(shift > 7400 && shift < 7700);

			Common::Array<Note> merged;
			uint a = 0;
			uint b = 0;
			while (a < expected[0].size() || b < expected[1].size()) {
				Note next;
				if (b >= expected[1].size() || (a < expected[0].size() && expected[0][a].time <= expected[1][b].time + shift)) {
					next = expected[0][a++];
				} else {
					next = expected[1][b++];
					next.time += shift;
				}

				merged.push_back(next);
			}

			uint failures = 0;
			for (uint i = 0; i < got.size(); i++) {
				// A note is on time to the task that comes after it; the end of a note that is due
				// after the end of the movie comes when the movie ends
				const bool late = merged[i].time > duration;
				const bool onTime = late ? got[i].time >= duration - 7 : (got[i].time >= merged[i].time - 7 && got[i].time <= merged[i].time + 7);
				if ((got[i].message != merged[i].message || !onTime) && failures++ < 5)
					TS_FAIL(Common::String::format("release %d, message %u: %s at %d, expected %s at %d", (int)versions[v], i, got[i].message.c_str(),
						got[i].time, merged[i].message.c_str(), merged[i].time).c_str());
			}

			TS_ASSERT_EQUALS(failures, 0u);
		}
	}

	// The track of the movie that has a picture too plays the first tune, and stops with the movie
	void testCorpusTrackWithVideo() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (movies.empty() || folder.empty())
			return;

		Common::Array<Note> expected[2];
		tuneNotes(folder + "/tunes_3.txt", expected);

		Common::Array<Note> got;
		int32 duration = 0;
		playMovie(movies + "/handlers/music_with_video.mov", QuickTime::kVersion3_0, got, duration);
		TS_ASSERT_EQUALS(duration, 7600);

		// What the tune plays before the end of the track (the sample ends at 7563, a little before
		// the movie does) comes at its time
		uint due = 0;
		while (due < expected[0].size() && expected[0][due].time < 7563)
			due++;

		TS_ASSERT(due > 100);
		TS_ASSERT(got.size() >= due);
		uint failures = 0;
		for (uint i = 0; i < due && i < got.size(); i++) {
			if ((got[i].message != expected[0][i].message || got[i].time < expected[0][i].time - 7 || got[i].time > expected[0][i].time + 7) && failures++ < 5)
				TS_FAIL(Common::String::format("message %u: %s at %d, expected %s at %d", i, got[i].message.c_str(), got[i].time,
					expected[0][i].message.c_str(), expected[0][i].time).c_str());
		}

		TS_ASSERT_EQUALS(failures, 0u);
	}

	void testBackwardIsSilent() {
		Rig rig;
		makeOneTune(rig);
		rig.handler.setRate(-0x10000);
		for (int32 time = 1200; time >= 0; time -= 50)
			run(rig, time);

		TS_ASSERT_EQUALS(notes(rig.output), "");
	}
};
