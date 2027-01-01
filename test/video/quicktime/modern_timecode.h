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

#include "test/video/quicktime/modern_tween_support.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/timecode.h"

// The time code handler: the conversions between frame numbers and time codes against the output of
// QuickTime (a table of cases here, the whole grid in the folder that QUICKTIME_MTWEEN_REFS names),
// the reading of the description and of the media information of a track, the time code at a time
// of a track of known samples, and the time code of the movies of the corpus against QuickTime
// (QUICKTIME_TEST_MOVIES and QUICKTIME_MTWEEN_REFS).

class QuickTimeModernTimecodeTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModern::TimeCodeDef TimeCodeDef;
	typedef QuickTimeModern::TimeCodeRecord TimeCodeRecord;
	typedef QuickTimeModern::TimecodeMediaHandler TimecodeMediaHandler;

	// One case: the definition, a frame number, what QuickTime made of it (the hours, the minutes
	// with the sign in bit 7, the seconds and the frames, as a hexadecimal number), the frame
	// number that it gave back for that time code and the text
	struct Case {
		int32 flags;
		int fps;
		int32 frame;
		uint32 fields;
		int32 back;
		const char *text;
	};

	QuickTimeModernTweenTest::System *_system;

public:
	void setUp() { _system = new QuickTimeModernTweenTest::System(); }
	void tearDown() { delete _system; }

private:
	static TimeCodeDef definition(int32 flags, int fps) {
		TimeCodeDef def;
		def.flags = flags;
		def.numFrames = (uint8)fps;
		def.timeScale = 600;
		def.frameDuration = 20;
		return def;
	}

	static TimeCodeRecord recordOf(uint32 fields) {
		TimeCodeRecord record;
		record.hours = (uint8)(fields >> 24);
		record.minutes = (uint8)((fields >> 16) & 0x7F);
		record.negative = ((fields >> 16) & 0x80) != 0;
		record.seconds = (uint8)(fields >> 8);
		record.frames = (uint8)fields;
		return record;
	}

	static uint32 fieldsOf(const TimeCodeRecord &record) {
		return ((uint32)record.hours << 24) | ((uint32)(record.minutes | (record.negative ? 0x80 : 0)) << 16) | ((uint32)record.seconds << 8) | record.frames;
	}

	static Common::String check(const Case &c) {
		const TimeCodeDef def = definition(c.flags, c.fps);
		TimeCodeRecord record;
		QuickTimeModern::frameNumberToTimeCode(c.frame, def, record);
		if (c.flags & QuickTimeModern::kTimeCodeCounter) {
			if (record.counter != (int32)c.fields)
				return Common::String::format("counter of %d: %d, not %d", c.frame, record.counter, (int32)c.fields);
		} else if (fieldsOf(record) != c.fields) {
			return Common::String::format("flags %d, %d fps, frame %d: fields %08x, not %08x", c.flags, c.fps, c.frame, fieldsOf(record), c.fields);
		}

		const int32 back = QuickTimeModern::timeCodeToFrameNumber(def, record);
		if (back != c.back)
			return Common::String::format("flags %d, %d fps, frame %d: back to %d, not %d", c.flags, c.fps, c.frame, back, c.back);

		const Common::String text = QuickTimeModern::timeCodeToString(def, record);
		if (text != c.text)
			return Common::String::format("flags %d, %d fps, frame %d: text '%s', not '%s'", c.flags, c.fps, c.frame, text.c_str(), c.text);

		return Common::String();
	}

public:
	// Rows of the output of QuickTime for the definitions that matter: the drop frame numbers at
	// the minute and the ten minutes, the plain counting, the 24 hour wrap with and without
	// negative times, and the counter
	void testConversionsAgainstQuickTime() {
		static const Case cases[] = {
			{1, 30, 1798, 0x00003b1c, 1798, " 00:00:59;28"},
			{1, 30, 1799, 0x00003b1d, 1799, " 00:00:59;29"},
			{1, 30, 1800, 0x00010002, 1800, " 00:01:00;02"},
			{1, 30, -1800, 0x00810002, -1800, "-00:01:00;02"},
			{1, 30, 1801, 0x00010003, 1801, " 00:01:00;03"},
			{1, 30, 17981, 0x00093b1d, 17981, " 00:09:59;29"},
			{1, 30, 17982, 0x000a0000, 17982, " 00:10:00;00"},
			{1, 30, -17982, 0x008a0000, -17982, "-00:10:00;00"},
			{1, 30, 17983, 0x000a0001, 17983, " 00:10:00;01"},
			{1, 30, -17983, 0x008a0001, -17983, "-00:10:00;01"},
			{0, 30, 1800, 0x00010000, 1800, " 00:01:00:00"},
			{0, 30, -1800, 0x00810000, -1800, "-00:01:00:00"},
			{0, 25, 90000, 0x01000000, 90000, " 01:00:00:00"},
			{0, 25, 2000000, 0x160d1400, 2000000, " 22:13:20:00"},
			{2, 30, -5, 0x17000005, 2484005, " 23:00:00:05"},
			{2, 30, 5, 0x00000005, 5, " 00:00:00:05"},
			{3, 30, -5, 0x17000005, 2481521, " 23:00:00;05"},
			{6, 30, -6, 0x00800006, -6, "-00:00:00:06"},
			{6, 30, -5, 0x00800005, -5, "-00:00:00:05"},
			{7, 30, -5, 0x00800005, -5, "-00:00:00;05"},
			{8, 30, -1, 0, 0, "0"},
			{8, 30, 1, 0, 0, "0"},
			{8, 30, 2000000, 66666, 1999980, "66666"},
			{8, 24, -7, 0, 0, "0"}
		};

		for (uint i = 0; i < ARRAYSIZE(cases); i++) {
			const Common::String difference = check(cases[i]);
			TSM_ASSERT(difference.c_str(), difference.empty());
		}
	}

	// A definition with no frames a second has nothing to count with: the time is 0
	void testDefinitionWithoutFrames() {
		TimeCodeRecord record;
		record.hours = 9;
		QuickTimeModern::frameNumberToTimeCode(1000, definition(0, 0), record);
		TS_ASSERT_EQUALS(fieldsOf(record), 0u);
		TS_ASSERT_EQUALS(QuickTimeModern::timeCodeToFrameNumber(definition(0, 0), recordOf(0x01020304)), 0);
	}

	// The whole grid of QuickTime: the definitions with every combination of the flags and of the
	// frame rate, around the places where the arithmetic changes, in the three releases (QuickTime
	// answers alike in all of them)
	void testGridAgainstQuickTime() {
		const Common::String folder = QuickTimeModernTweenTest::refsFolder();
		if (folder.empty())
			return;

		const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(folder + "/tcgrid_3.txt");
		TS_ASSERT(lines.size() > 1000);
		uint failures = 0;

		for (uint i = 0; i < lines.size(); i++) {
			// <flags> <fps> <frame> <t|c|r> <fields> <back> <text>, or the counter for c
			const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(lines[i]);
			if (fields.size() < 7)
				continue;

			const int32 flags = atoi(fields[0].c_str());
			const int fps = atoi(fields[1].c_str());
			const int32 frame = atoi(fields[2].c_str());
			const char kind = fields[3][0];
			const TimeCodeDef def = definition(flags, fps);

			TimeCodeRecord record;
			if (kind == 'r') {
				record = recordOf(QuickTimeModernTweenTest::hexValue(fields[4]));
			} else {
				QuickTimeModern::frameNumberToTimeCode(frame, def, record);
				if (kind == 'c') {
					if (record.counter != atoi(fields[4].c_str())) {
						if (failures++ < 4)
							TS_FAIL(lines[i].c_str());
					}
				} else if (fieldsOf(record) != QuickTimeModernTweenTest::hexValue(fields[4])) {
					if (failures++ < 4)
						TS_FAIL(lines[i].c_str());
				}
			}

			const int32 back = QuickTimeModern::timeCodeToFrameNumber(def, record);
			// The text starts after the sixth space; a sign column makes the first character of the
			// text a space
			Common::String text = lines[i];
			uint start = 0;
			for (int spaces = 0; start < text.size() && spaces < 6; start++) {
				if (text[start] == ' ')
					spaces++;
			}

			if (back != atoi(fields[5].c_str()) || QuickTimeModern::timeCodeToString(def, record) != text.substr(start)) {
				if (failures++ < 4)
					TS_FAIL(lines[i].c_str());
			}
		}

		TS_ASSERT_EQUALS(failures, 0u);
	}

	// The bytes of the description of a track of the corpus: flags 1, the scale 2997, a frame of
	// 100 and 30 frames a second
	void testDescription() {
		static const byte description[] = {0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0x0b, 0xb5, 0, 0, 0, 100, 30, 0};
		TimeCodeDef def;
		Common::Array<byte> source;
		TS_ASSERT(QuickTimeModern::readTimeCodeDescription(description, sizeof(description), def, &source));
		TS_ASSERT_EQUALS(def.flags, 1);
		TS_ASSERT_EQUALS(def.timeScale, 2997);
		TS_ASSERT_EQUALS(def.frameDuration, 100);
		TS_ASSERT_EQUALS(def.numFrames, 30);
		TS_ASSERT(source.empty());
		TS_ASSERT(!QuickTimeModern::readTimeCodeDescription(description, 17, def, nullptr));

		// A source reference follows: a user data atom 'name' of 14 bytes and a few bytes that the
		// size of the atom leaves out
		Common::Array<byte> longer;
		for (uint i = 0; i < sizeof(description); i++)
			longer.push_back(description[i]);

		static const byte atom[] = {0, 0, 0, 14, 'n', 'a', 'm', 'e', 'T', 'a', 'p', 'e', '0', '1', 9, 9, 9};
		for (uint i = 0; i < sizeof(atom); i++)
			longer.push_back(atom[i]);

		TS_ASSERT(QuickTimeModern::readTimeCodeDescription(longer.data(), longer.size(), def, &source));
		TS_ASSERT_EQUALS(source.size(), 14u);
		TS_ASSERT_EQUALS(source[4], (byte)'n');
		TS_ASSERT_EQUALS(source[13], (byte)'1');
	}

private:
	// The description of a time code track: 30 frames a second of 20 ticks of the 600 of the media,
	// plus the flags
	static Common::Array<byte> trackDescription(int32 flags) {
		QuickTimeModernTweenTest::Bytes bytes;
		bytes.u32(0).u32((uint32)flags).u32(600).u32(20).u8(30).u8(0);
		return bytes.bytes();
	}

	static Common::Array<byte> counter(uint32 value) {
		QuickTimeModernTweenTest::Bytes bytes;
		bytes.u32(value);
		return bytes.bytes();
	}

	void makeTrack(QuickTimeModernTweenTest::Host &host, int32 flags, const Common::Array<byte> *mediaInfo = nullptr) {
		Common::Array<Common::Array<byte> > samples;
		Common::Array<uint32> durations;
		samples.push_back(counter(108000));
		durations.push_back(1200);
		samples.push_back(counter(0));
		durations.push_back(600);
		host.makeSamples(samples, durations, QuickTimeModern::kTimecodeMediaType, trackDescription(flags));
		if (mediaInfo) {
			QuickTime::UserDataItem item;
			item.type = QuickTimeModern::kTimecodeMediaType;
			item.data = *mediaInfo;
			host.track().media.mediaInfoAtoms.push_back(item);
		}
	}

	static QuickTime::ComponentResult startHandler(TimecodeMediaHandler &handler, QuickTimeModernTweenTest::Host &host) {
		QuickTimeModern::MediaInit init;
		init.movieTimeScale = host.movieTimeScale();
		init.mediaTimeScale = 600;
		init.movieDuration = host.movieDuration();
		init.trackDuration = host.movieDuration();
		init.mediaDuration = host.movieDuration();
		init.effectiveRate = 0x10000;
		init.width = 64 << 16;
		init.height = 48 << 16;
		QuickTime::matrixIdentity(init.displayMatrix);
		return handler.initialize(host, init);
	}

public:
	// The time code at times of the media: the number of the sample plus the frames that fit in the
	// time since its start (30 frames a second with a frame of 20 ticks), a time before 0 and a
	// time past the media
	void testTimeCodeAtTime() {
		QuickTimeModernTweenTest::Host host;
		makeTrack(host, 0);
		TimecodeMediaHandler handler;
		TS_ASSERT_EQUALS(startHandler(handler, host), QuickTime::kNoErr);

		int32 frame = -1;
		TimeCodeDef def;
		TimeCodeRecord record;
		Common::Array<byte> source;
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(0, frame, def, record, &source), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108000);
		TS_ASSERT_EQUALS(def.numFrames, 30);
		TS_ASSERT_EQUALS(fieldsOf(record), 0x01000000u);

		TS_ASSERT_EQUALS(handler.timeCodeAtTime(19, frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108000);
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(20, frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108001);
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(599, frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108029);
		TS_ASSERT_EQUALS(fieldsOf(record), 0x0100001du);
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(1200, frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 0);
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(1230, frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 1);

		TS_ASSERT_EQUALS(handler.timeCodeAtTime(-1, frame, def, record), QuickTimeModern::kInvalidTime);
		TS_ASSERT_EQUALS(handler.timeCodeAtTime(1800, frame, def, record), QuickTimeModern::kTimeNotInMedia);
	}

	// The time code of the movie: the time of the time base goes through the edits; at the end of a
	// movie as long as the track the last frame stays, and a time past the track has no time code
	void testCurrentTimeCode() {
		QuickTimeModernTweenTest::Host host;
		makeTrack(host, 0);
		TimecodeMediaHandler handler;
		TS_ASSERT_EQUALS(startHandler(handler, host), QuickTime::kNoErr);

		int32 frame = 0;
		TimeCodeDef def;
		TimeCodeRecord record;
		host._timeBase->setValue(0, 600);
		TS_ASSERT_EQUALS(handler.currentTimeCode(frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108000);

		host._timeBase->setValue(40, 600);
		TS_ASSERT_EQUALS(handler.currentTimeCode(frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 108002);

		host._timeBase->setValue(1799, 600);
		TS_ASSERT_EQUALS(handler.currentTimeCode(frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 29);

		// The movie ends where the track does: its last frame stays on show
		host._timeBase->setValue(1800, 600);
		TS_ASSERT_EQUALS(handler.currentTimeCode(frame, def, record), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(frame, 29);

		// A movie longer than the track shows nothing there
		host.setMovieDuration(3000);
		TS_ASSERT_EQUALS(handler.currentTimeCode(frame, def, record), QuickTimeModern::kInvalidTime);
	}

	// A track shows its time code only when the media information says so; showing it gives the
	// track a picture and a task at every time, hiding it takes both away
	void testDisplayFlags() {
		QuickTimeModernTweenTest::Host host;
		makeTrack(host, 0);
		TimecodeMediaHandler handler;
		TS_ASSERT_EQUALS(startHandler(handler, host), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(handler.timeCodeFlags(), 0u);
		TS_ASSERT(!handler.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));

		handler.setTimeCodeFlags(QuickTimeModern::kTimeCodeShowText, 0xFFFFFFFFu);
		TS_ASSERT_EQUALS(handler.timeCodeFlags(), 1u);
		TS_ASSERT(handler.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));

		handler.setTimeCodeFlags(0, 1);
		TS_ASSERT_EQUALS(handler.timeCodeFlags(), 0u);
		TS_ASSERT(!handler.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
	}

	// The media information atom of the track holds the flags and the text options
	void testMediaInformation() {
		QuickTimeModernTweenTest::Host host;
		// The atom of the movie of the corpus: version and flags, a font, a face, a size, a pad,
		// white on black and the name of the font
		QuickTimeModernTweenTest::Bytes info;
		info.u32(39).tag("tcmi").u32(0x00000001).u16(4).u16(1).u16(18).u16(0).u16(0xFFFF).u16(0xFFFF).u16(0xFFFF).u16(0).u16(0).u16(0).u8(6);
		info.tag("Mona").u8('c').u8('o');
		makeTrack(host, 0, &info.bytes());
		TimecodeMediaHandler handler;
		TS_ASSERT_EQUALS(startHandler(handler, host), QuickTime::kNoErr);

		TS_ASSERT_EQUALS(handler.timeCodeFlags(), 1u);
		TS_ASSERT_EQUALS(handler.displayOptions().font, 4);
		TS_ASSERT_EQUALS(handler.displayOptions().face, 1);
		TS_ASSERT_EQUALS(handler.displayOptions().size, 18);
		TS_ASSERT_EQUALS(handler.displayOptions().foreColor[1], 0xFFFFu);
		TS_ASSERT_EQUALS(handler.displayOptions().backColor[2], 0u);
		TS_ASSERT_EQUALS(handler.displayOptions().fontName, Common::String("Monaco"));
		TS_ASSERT(handler.hasCharacteristic(QuickTimeModern::kVisualCharacteristic));
	}

	// The time code on show is drawn into the layer of the track, and only when it changes or the
	// task forces it
	void testDrawing() {
		QuickTimeModernTweenTest::Host host;
		makeTrack(host, 0);
		TimecodeMediaHandler handler;
		TS_ASSERT_EQUALS(startHandler(handler, host), QuickTime::kNoErr);
		handler.setTimeCodeFlags(QuickTimeModern::kTimeCodeShowText, 0xFFFFFFFFu);
		handler.setActive(true);
		TS_ASSERT_EQUALS(handler.setActive(true), QuickTime::kNoErr);

		uint32 result = 0;
		host._timeBase->setValue(0, 600);
		TS_ASSERT_EQUALS(handler.task(0, 0, result), QuickTime::kNoErr);
		TS_ASSERT(result & QuickTimeModern::kResultDrew);

		// The same time code: nothing is drawn again
		TS_ASSERT_EQUALS(handler.task(0, 5, result), QuickTime::kNoErr);
		TS_ASSERT(!(result & QuickTimeModern::kResultDrew));

		// Another frame
		host._timeBase->setValue(20, 600);
		TS_ASSERT_EQUALS(handler.task(0, 20, result), QuickTime::kNoErr);
		TS_ASSERT(result & QuickTimeModern::kResultDrew);
	}

	// The time code of the two movies of the corpus at times of the movie, against what the
	// QuickTime handler answers through the movie
	void testCorpusMovies() {
		const Common::String movies = QuickTimeModernTweenTest::moviesFolder();
		const Common::String refs = QuickTimeModernTweenTest::refsFolder();
		if (movies.empty() || refs.empty())
			return;

		static const char *const names[] = {"tmcd_dropframe_2997", "tmcd_nondrop_15fps"};
		static const int releases[] = {3, 4, 5};
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Common::Array<byte> file;
			TS_ASSERT(QuickTimeModernTweenTest::readFile(movies + "/handlers/" + names[n] + ".mov", file));
			for (uint r = 0; r < ARRAYSIZE(releases); r++) {
				const Common::Array<Common::String> lines = QuickTimeModernTweenTest::readLines(
					Common::String::format("%s/tcmovie_%s_%d.txt", refs.c_str(), names[n], releases[r]));
				TS_ASSERT(lines.size() > 100);
				checkMovie(file, versions[r], lines, names[n]);
			}
		}
	}

private:
	void checkMovie(const Common::Array<byte> &file, QuickTime::Version version, const Common::Array<Common::String> &lines, const char *name) {
		QuickTimeModernMediaTest::ManualClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		TS_ASSERT(runtime);
		if (!runtime)
			return;

		QuickTimeModern::ModernMovie *movie = static_cast<QuickTimeModern::ModernMovie *>(
			runtime->openMovie(new Common::MemoryReadStream(file.data(), file.size()), DisposeAfterUse::YES));
		TS_ASSERT(movie);
		if (!movie)
			return;

		TimecodeMediaHandler *handler = nullptr;
		for (uint i = 0; i < movie->trackCount() && !handler; i++)
			handler = movie->trackAt(i) ? TimecodeMediaHandler::from(movie->trackAt(i)->handler()) : nullptr;

		TS_ASSERT(handler != nullptr);
		if (handler) {
			movie->setActive(true);
			uint failures = 0;
			for (uint i = 0; i < lines.size(); i++) {
				if (!compareLine(*movie, *handler, lines[i]) && failures++ < 4)
					TS_FAIL(Common::String::format("%s, release %d: %s", name, (int)version, lines[i].c_str()).c_str());
			}

			TS_ASSERT_EQUALS(failures, 0u);
		}

		runtime->closeMovie(movie);
	}

	// A line of QuickTime: "<time> frame=<n> def=<flags>,<scale>,<duration>,<frames> rec=<hex>
	// text=<text>", or "<time> error <code>"
	static bool compareLine(QuickTimeModern::ModernMovie &movie, TimecodeMediaHandler &handler, const Common::String &line) {
		const Common::Array<Common::String> fields = QuickTimeModernTweenTest::splitFields(line);
		if (fields.size() < 3 || fields[0].hasPrefix("scale="))
			return true;

		movie.setCurrentTime(atoi(fields[0].c_str()));
		int32 frame = 0;
		TimeCodeDef def;
		TimeCodeRecord record;
		const QuickTime::ComponentResult error = handler.currentTimeCode(frame, def, record);
		if (fields[1] == "error")
			return error != QuickTime::kNoErr;

		const Common::String expectedText = line.substr(line.find("text=") + 5);
		const Common::String expectedDef = Common::String::format("def=%d,%d,%d,%d", def.flags, def.timeScale, def.frameDuration, def.numFrames);
		return error == QuickTime::kNoErr && fields[1] == Common::String::format("frame=%d", frame) && fields[2] == expectedDef &&
			QuickTimeModern::timeCodeToString(def, record) == expectedText;
	}
};
