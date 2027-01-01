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
#define FORBIDDEN_SYMBOL_EXCEPTION_strtoul

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"
#include "common/tokenizer.h"
#include "common/textconsole.h"

#include "test/video/quicktime/legacy_sound_whole_support.h"

// getenv is poisoned by common/forbidden.h unless it was first included here
#undef getenv

// Scripts of the calls that a host makes on a movie (rate, reverse, stop, go to a time,
// preroll) are played by the runtime of a release on a clock that only the test moves. The
// bytes that the sound track hands to its output are compared with those that the original
// engine handed to its wave device for the same calls: their md5 and size, in the file named
// by QUICKTIME_LEGACY_SEQUENCES. The test passes without the file or
// the movies.
//
// Operations of a script, separated by ';':
//   a:<0|1>          SetMovieActive
//   r:<hex>          SetMovieRate, 16.16 in hexadecimal (10000 is 1.0, -10000 reverse,
//                    20000 double, 8000 half, 0 stop)
//   t:<ticks>        SetMovieTime
//   g:<ticks>        SetMovieTime, then a task (the slider of the controller)
//   p:<ticks>:<hex>  PrerollMovie at a time and a rate
//   P:<hex>          PrerollMovie at the time of the movie
//   c:<hex>          the play button of the controller: preroll at the time of the movie,
//                    then SetMovieRate
//   w:<ms>           a task every 5 ms of the clock for that long, the output taking what
//                    it plays
//
// A line of the file: release (11, 201, 212), root (corpus: QUICKTIME_TEST_MOVIES, real:
// QUICKTIME_REAL_MOVIES, original: QUICKTIME_ORIGINAL_MOVIES), movie, script, status, bytes,
// md5, note. "equal" lines hold the bytes of the original; "known" lines hold a difference
// that is understood: the md5 is the library's and the note holds the original's, which must
// stay different.
class QuickTimeLegacySoundScriptsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacySoundWholeTest::Bytes Bytes;

	struct Script {
		const char *name;
		const char *text;
	};

	// Times are in ticks of 600 a second.
	static const Script *scripts(uint &count) {
		static const Script kScripts[] = {
			{"rates", "a:1;t:600;c:10000;w:250;c:20000;w:250;c:-10000;w:250;c:8000;w:250;c:-8000;w:250;c:-20000;w:250;c:10000;w:250"},
			{"seeks", "a:1;c:10000;w:300;r:0;g:1200;c:10000;w:300;r:0;g:600;c:-10000;w:300;r:0;g:900;c:10000;w:300"},
			{"quick", "a:1;t:900;r:10000;w:150;r:-10000;w:150;r:20000;w:120;r:-20000;w:120;r:10000;w:200;r:0;w:100;r:8000;w:200;r:-8000;w:200"},
			{"playseek", "a:1;t:300;c:10000;w:300;t:1500;w:300;t:200;w:300;c:-10000;w:200;t:1700;w:300"},
			{"asset_rates", "a:1;t:20000;r:10000;w:800;r:-10000;w:800;r:10000;w:800;r:20000;w:600;r:8000;w:600;r:-20000;w:600;r:-8000;w:600;r:10000;w:400"},
			{"asset_seeks", "a:1;c:10000;w:600;r:0;g:30000;c:10000;w:600;r:0;g:5000;c:-10000;w:600;r:0;g:30000;c:10000;w:600"},
			{"asset_playseek", "a:1;t:300;c:10000;w:500;t:25000;w:500;t:200;w:500;t:40000;w:300"}
		};

		count = ARRAYSIZE(kScripts);
		return kScripts;
	}

	static Common::String environment(const char *name) {
		const char *value = getenv(name);
		return value ? Common::String(value) : Common::String();
	}

	static bool readFile(const Common::String &path, Bytes &bytes) {
		Common::FSNode node{Common::Path(path)};
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		bytes.resize(stream->size());
		const bool ok = bytes.empty() || stream->read(bytes.data(), bytes.size()) == bytes.size();
		delete stream;
		return ok;
	}

	/**
	 * 2.12 reads the position of its device when it releases the output, which
	 * takes 2 ms inside the call: the clock pays them at its next reading.
	 */
	class ScriptClock : public QuickTimeLegacySoundWholeTest::StepClock {
	public:
		ScriptClock() : sound(nullptr), latency(0), seen(0) {}

		uint32 millis() override {
			if (sound && sound->outputReleases() != seen) {
				_now += latency * (sound->outputReleases() - seen);
				seen = sound->outputReleases();
			}
			return _now;
		}

		const QuickTimeLegacy::SoundMedia *sound;
		uint32 latency;
		uint32 seen;
	};

	class Capture : public QuickTimeLegacySoundWholeTest::Capture {
	public:
		Capture() : flushed(false) {}
		bool flush() override {
			flushed = true;
			return true;
		}

		bool flushed;
	};

	struct Output {
		bool opened;
		bool hasSound;
		uint32 bytes;
		Common::String md5;

		Output() : opened(false), hasSound(false), bytes(0) {}
	};

	/** The caller holds a QuickTimeDecoderCorpusTest::World. */
	static Output play(QuickTime::Version version, const Bytes &file, const Common::String &script) {
		Output output;
		ScriptClock clock;
		QuickTime::Options options;
		options.timeSource = &clock;
		options.display = QuickTime::DisplayModel::forDepth(32);
		options.ini.soundDisableAutoRateAdjust = version != QuickTime::kVersion2_01;

		Common::ScopedPtr<QuickTime::Runtime> runtime(QuickTime::Runtime::create(version, options));
		Common::MemoryReadStream stream(file.data(), file.size());
		QuickTime::Movie *movie = runtime->openMovie(&stream, DisposeAfterUse::NO);
		if (!movie)
			return output;

		output.opened = true;
		QuickTimeLegacy::LegacyMovie *legacy = static_cast<QuickTimeLegacy::LegacyMovie *>(movie);
		QuickTimeLegacy::SoundMedia *sound = nullptr;
		for (uint i = 0; i < legacy->trackCount() && !sound; i++) {
			QuickTimeLegacy::LegacyTrack *track = static_cast<QuickTimeLegacy::LegacyTrack *>(legacy->track(i));
			if (track->sound() && track->enabled())
				sound = track->sound();
		}

		if (!sound) {
			runtime->closeMovie(movie);
			return output;
		}

		output.hasSound = true;
		Capture capture;
		sound->setCapture(&capture);

		clock.sound = sound;
		clock.latency = version == QuickTime::kVersion2_12 ? 2 : 0;
		clock.seen = sound->outputReleases();
		uint32 credit = 0;
		bool leadPending = true;

		Common::StringTokenizer operations(script, ";");
		while (!operations.empty()) {
			const Common::String operation = operations.nextToken();
			const char *arguments = operation.c_str() + 2;

			switch (operation[0]) {
			case 'a':
				movie->setActive(arguments[0] != '0');
				break;
			case 'r':
				movie->setRate((QuickTime::Fixed)(int32)strtoul(arguments, nullptr, 16));
				break;
			case 't':
				movie->setCurrentTime((QuickTime::TimeValue)strtoul(arguments, nullptr, 10));
				break;
			case 'g':
				movie->setCurrentTime((QuickTime::TimeValue)strtoul(arguments, nullptr, 10));
				runtime->task();
				break;
			case 'p': {
				char *end = nullptr;
				const unsigned long time = strtoul(arguments, &end, 10);
				const unsigned long rate = strtoul(end + 1, nullptr, 16);
				movie->preroll((QuickTime::TimeValue)time, (QuickTime::Fixed)(int32)rate);
				break;
			}
			case 'P':
				movie->preroll(movie->getCurrentTime(), (QuickTime::Fixed)(int32)strtoul(arguments, nullptr, 16));
				break;
			case 'c':
				movie->preroll(movie->getCurrentTime(), (QuickTime::Fixed)(int32)strtoul(arguments, nullptr, 16));
				movie->setRate((QuickTime::Fixed)(int32)strtoul(arguments, nullptr, 16));
				break;
			case 'w': {
				const uint32 until = clock._now + (uint32)strtoul(arguments, nullptr, 10);
				while (clock._now < until) {
					runtime->task();
					if (capture.flushed) {
						leadPending = true;
						capture.flushed = false;
					}
					takeWhatPlays(sound, credit, leadPending);
					clock._now += 5;
				}
				break;
			}
			default:
				break;
			}

		}

		Common::MemoryReadStream view(capture.data(), capture.size());
		output.bytes = capture.size();
		output.md5 = Common::computeStreamMD5AsString(view);
		runtime->closeMovie(movie);
		return output;
	}

	// The output takes what it plays in a step; a piece counts as played 5 ms early, so after a
	// reset or a dry output it takes 5 ms more.
	static void takeWhatPlays(QuickTimeLegacy::SoundMedia *sound, uint32 &credit, bool &leadPending) {
		const QuickTimeLegacy::SoundOutputFormat format = sound->outputFormat();
		const uint frameBytes = format.channels * (format.bits / 8);
		credit += 5 * format.rate;
		uint32 want = (credit / 1000) * frameBytes;
		credit %= 1000;

		if (leadPending && sound->queuedBytes() != 0) {
			want += (5 * format.rate / 1000) * frameBytes;
			leadPending = false;
		}

		byte buffer[4096];
		while (want > 0) {
			const uint32 count = sound->readOutput(buffer, MIN<uint32>(want, sizeof(buffer)));
			if (count == 0)
				break;
			want -= count;
		}

		if (sound->queuedBytes() == 0)
			leadPending = true;
	}

	static const char *rootVariable(const Common::String &root) {
		if (root == "real")
			return "QUICKTIME_REAL_MOVIES";
		if (root == "original")
			return "QUICKTIME_ORIGINAL_MOVIES";
		return "QUICKTIME_TEST_MOVIES";
	}

	static bool versionOf(const Common::String &name, QuickTime::Version &version) {
		if (name == "11")
			version = QuickTime::kVersion1_1;
		else if (name == "201")
			version = QuickTime::kVersion2_01;
		else if (name == "212")
			version = QuickTime::kVersion2_12;
		else
			return false;

		return true;
	}

public:
	void test_the_sound_of_a_script_of_calls_is_the_one_the_original_handed_to_its_device() {
		const Common::String path = environment("QUICKTIME_LEGACY_SEQUENCES");
		if (path.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;

		Common::FSNode node{Common::Path(path)};
		Common::ScopedPtr<Common::SeekableReadStream> list(node.createReadStream());
		if (!list) {
			TS_WARN((Common::String("cannot read ") + path).c_str());
			return;
		}

		uint known = 0, compared = 0, skipped = 0;
		uint scriptCount = 0;
		const Script *table = scripts(scriptCount);

		while (!list->eos()) {
			const Common::String line = list->readLine();
			if (line.empty() || line[0] == '#')
				continue;

			Common::Array<Common::String> fields;
			Common::StringTokenizer tokens(line, "\t");
			while (!tokens.empty())
				fields.push_back(tokens.nextToken());

			if (fields.size() < 7)
				continue;

			QuickTime::Version version;
			const Common::String root = environment(rootVariable(fields[1]));
			const Script *script = nullptr;
			for (uint i = 0; i < scriptCount; i++) {
				if (fields[3] == table[i].name)
					script = &table[i];
			}

			Bytes file;
			if (!versionOf(fields[0], version) || !script || root.empty() || !readFile(root + "/" + fields[2], file)) {
				skipped++;
				continue;
			}

			const Common::String name = fields[0] + " " + fields[2] + " " + fields[3];
			const Output output = play(version, file, script->text);
			TSM_ASSERT(name.c_str(), output.opened && output.hasSound);
			compared++;

			if (fields[4] == "equal") {
				TSM_ASSERT_EQUALS(name.c_str(), Common::String::format("%u", output.bytes), fields[5]);
				TSM_ASSERT_EQUALS(name.c_str(), output.md5, fields[6]);
			} else {
				known++;
				TSM_ASSERT_EQUALS(name.c_str(), output.md5, fields[6]);
				TSM_ASSERT(name.c_str(), fields.size() < 8 || fields[7].find(output.md5) == Common::String::npos);
			}
		}

		Common::String message = Common::String::format("%u scripts played, %u of them with a known difference, %u not played", compared, known, skipped);
		TS_WARN(message.c_str());
	}
};
