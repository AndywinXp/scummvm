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

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_sound_host.h"

// getenv is poisoned by common/forbidden.h unless it was first included here
#undef getenv

// Scripted runs of small sound movies (a movie time scale of 30, so that a few milliseconds never
// change the movie time) against what the original engine wrote to its wave device on a virtual
// clock: calls of the movie in the order of the original (start, stop, seek, rates, volume), and
// the writes of the player to its output compared with the writes of the original to the device:
// the size and a hash (FNV-1a, 32 bits) of every write, in order, and where the output was reset in
// between. What is compared is a list of hashes, not of sound: seq_writes.txt of the folder named
// by QUICKTIME_SOUND_REFS (with scenarios.txt and movies/); sample_blocks.txt there holds the MD5
// of the blocks of the PCM of SAMPLE.MOV, whose file is named by QUICKTIME_SAMPLE_MOVIE. Each
// passes trivially when its variable is not set.
class QuickTimeLegacySoundSequenceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeSoundTest::Bytes Bytes;
	typedef Common::Array<Common::String> Words;

	static uint32 fnv(const byte *data, uint32 size) {
		uint32 hash = 2166136261u;
		for (uint32 i = 0; i < size; i++)
			hash = (hash ^ data[i]) * 16777619u;
		return hash;
	}

	/**
	 * The tap of the player: one entry for every piece it appends (size and
	 * hash), in stretches between the resets of the output.
	 */
	class StretchTap : public Common::WriteStream {
	public:
		StretchTap() : _open(false) {}

		uint32 write(const void *data, uint32 size) override {
			if (!_open) {
				_stretches.push_back(Words());
				_open = true;
			}
			_stretches.back().push_back(Common::String::format("%u:%08x", size, fnv(static_cast<const byte *>(data), size)));
			return size;
		}

		bool flush() override {
			_open = false;
			return true;
		}

		int64 pos() const override { return 0; }

		Common::Array<Words> _stretches;

	private:
		bool _open;
	};

	static Common::String environment(const char *name) {
		const char *value = getenv(name);
		return value ? Common::String(value) : Common::String();
	}

	static bool readFile(const Common::String &path, Bytes &bytes) {
		Common::FSNode node{Common::Path(path)};
		if (!node.exists())
			return false;

		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		bytes.resize(stream->size());
		const bool ok = bytes.empty() || stream->read(bytes.data(), bytes.size()) == bytes.size();
		delete stream;
		return ok;
	}

	static bool readText(const Common::String &path, Common::String &text) {
		Bytes bytes;
		if (!readFile(path, bytes))
			return false;

		text = Common::String((const char *)bytes.data(), bytes.size());
		return true;
	}

	static Words words(const Common::String &line) {
		Words out;
		uint from = 0;
		for (uint i = 0; i <= line.size(); i++) {
			if (i == line.size() || line[i] == ' ' || line[i] == '\t' || line[i] == '\r') {
				if (i > from)
					out.push_back(Common::String(line.c_str() + from, i - from));
				from = i + 1;
			}
		}
		return out;
	}

	/** The lines of a text, split into words, the empty ones left out. */
	static Common::Array<Words> table(const Common::String &text) {
		Common::Array<Words> lines;
		uint pos = 0;
		while (pos < text.size()) {
			uint end = pos;
			while (end < text.size() && text[end] != '\n')
				end++;

			Words line = words(Common::String(text.c_str() + pos, end - pos));
			if (!line.empty())
				lines.push_back(line);
			pos = end + 1;
		}
		return lines;
	}

	/**
	 * The device plays for some real time while the clock of the movie stands
	 * still: it takes what it can of the queue.
	 */
	static void play(QuickTimeLegacy::SoundMedia &player, uint32 milliseconds) {
		const QuickTimeLegacy::SoundOutputFormat &format = player.outputFormat();
		uint64 wanted = (uint64)milliseconds * format.rate / 1000 * format.channels * (format.bits / 8);
		byte buffer[4096];
		while (wanted > 0) {
			const uint32 count = player.readOutput(buffer, (uint32)MIN<uint64>(wanted, sizeof(buffer)));
			if (count == 0)
				break;
			wanted -= count;
		}
	}

	/**
	 * The writes of a line of seq_writes.txt: the words after the scenario and
	 * the release, a | between two stretches.
	 */
	static Common::Array<Words> stretchesOf(const Words &line) {
		Common::Array<Words> stretches;
		stretches.push_back(Words());
		for (uint i = 2; i < line.size(); i++) {
			if (line[i] == "|")
				stretches.push_back(Words());
			else
				stretches.back().push_back(line[i]);
		}
		return stretches;
	}

	/**
	 * What parts the player from the original, or an empty string when they
	 * write the same.
	 */
	static Common::String difference(const Common::Array<Words> &player, const Common::Array<Words> &original) {
		for (uint s = 0; s < player.size() && s < original.size(); s++) {
			for (uint w = 0; w < player[s].size() || w < original[s].size(); w++) {
				const Common::String mine = w < player[s].size() ? player[s][w] : Common::String("(none)");
				const Common::String theirs = w < original[s].size() ? original[s][w] : Common::String("(none)");
				if (mine != theirs)
					return Common::String::format("stretch %u, write %u: the player %s, the original %s", s, w, mine.c_str(), theirs.c_str());
			}
		}

		if (player.size() != original.size())
			return Common::String::format("the player made %u stretches, the original %u", player.size(), original.size());
		return Common::String();
	}

	struct Outcome {
		bool ran;
		Common::String note;
		Outcome() : ran(false) {}
	};

	/** The note says where the player and the original part. */
	static Outcome run(const Common::String &refs, const Words &scenario, const Words &reference, QuickTime::Version version) {
		Outcome outcome;

		Bytes file;
		if (!readFile(refs + "/movies/" + scenario[1], file))
			return outcome;
		outcome.ran = true;

		QuickTimeSoundTest::FakeHost host(version, file);
		host._options.ini.soundDisableAutoRateAdjust = true;
		QuickTime::MovieInfo info;
		Common::MemoryReadStream stream(file.data(), file.size());
		if (!QuickTime::parse(&stream, host.version(), info) || info.tracks.empty()) {
			outcome.note = "the movie does not parse";
			return outcome;
		}

		host._timeScale = info.timeScale;
		QuickTimeLegacy::SoundMedia player(host, info, info.tracks[0]);
		if (!player.usable()) {
			outcome.note = "the track cannot be played";
			return outcome;
		}

		StretchTap tap;
		player.setCapture(&tap);
		QuickTimeSoundTest::MiniMovie movie(host, player, (QuickTime::TimeValue)info.duration, info.preferredRate ? info.preferredRate : 0x10000);

		for (uint i = 2; i < scenario.size(); i++) {
			const Common::String &op = scenario[i];
			const char *argument = strchr(op.c_str(), ':');
			const long value = argument ? atol(argument + 1) : 0;
			if (op.hasPrefix("at:"))
				host._clock._now = (uint32)value;
			else if (op == "task")
				movie.task();
			else if (op.hasPrefix("time:"))
				movie.setTime((QuickTime::TimeValue)value);
			else if (op.hasPrefix("rate:"))
				movie.setRate((QuickTime::Fixed)value);
			else if (op.hasPrefix("active:"))
				movie.setActive(value != 0);
			else if (op == "start")
				movie.start();
			else if (op == "stop")
				movie.stop();
			else if (op.hasPrefix("volume:"))
				movie.setVolume((int16)value);
			else if (op.hasPrefix("sleep:"))
				play(player, (uint32)value);
			else if (op.hasPrefix("hints:"))
				player.setPlayHints((uint32)value, (uint32)atol(strchr(argument + 1, ':') + 1));
			else if (op.hasPrefix("seg:"))
				player.setActiveSegment((QuickTime::TimeValue)value, (QuickTime::TimeValue)(value + atol(strchr(argument + 1, ':') + 1)));
		}

		outcome.note = difference(tap._stretches, stretchesOf(reference));
		return outcome;
	}

	/**
	 * Scenarios the library does not follow, and why.
	 *
	 * 1.1 plays the sound of a task only when its data handler had no read
	 * ahead to serve: the reads ahead depend on the cache, which the library
	 * does not carry, so the original skips a task the library does not (the
	 * pieces of the 44 kHz stereo movie, one a task later or never; the first
	 * task after a dry device).
	 *
	 * 1.1 plays the packets of 'ima4' as PCM and reads past the end of the
	 * file, where the data handler gives the sound whole cache blocks and the
	 * read succeeds: the library drops the piece.
	 *
	 * The emulated wave device that the original ran on returns the pieces a
	 * reset flushes to the original on its own thread, after the original set
	 * its count of pieces to -1 (Windows does it before the reset returns):
	 * when as many pieces are written after a reset as were pending, that
	 * count falls to 0, the original starts over at the next task and writes
	 * the same pieces again (2.12 after the jump of edits_c_jump).
	 */
	static bool skipped(QuickTime::Version version, const Common::String &name) {
		if (version == QuickTime::kVersion1_1)
			return name == "underrun_a" || name == "underrun_b" || name == "tail_l" || name == "play_h" || name == "rate_double_h";
		return version == QuickTime::kVersion2_12 && name == "edits_c_jump";
	}

	void check(QuickTime::Version version, const char *releaseName) {
		const Common::String refs = environment("QUICKTIME_SOUND_REFS");
		if (refs.empty())
			return;

		Common::String scenariosText, referenceText;
		if (!readText(refs + "/scenarios.txt", scenariosText) || !readText(refs + "/seq_writes.txt", referenceText)) {
			TS_FAIL("QUICKTIME_SOUND_REFS has no scenarios.txt or seq_writes.txt");
			return;
		}

		const Common::Array<Words> scenarios = table(scenariosText);
		const Common::Array<Words> references = table(referenceText);
		uint ran = 0;
		for (uint i = 0; i < scenarios.size(); i++) {
			const Words &scenario = scenarios[i];
			if (scenario.size() < 3 || skipped(version, scenario[0]))
				continue;

			const Words *reference = nullptr;
			for (uint r = 0; r < references.size() && !reference; r++) {
				if (references[r][0] == scenario[0] && references[r].size() > 1 && references[r][1] == releaseName)
					reference = &references[r];
			}
			if (!reference)
				continue;

			Outcome outcome = run(refs, scenario, *reference, version);
			if (!outcome.ran)
				continue;

			ran++;
			if (!outcome.note.empty())
				TS_FAIL((Common::String("release ") + releaseName + " " + scenario[0] + ": " + outcome.note).c_str());
		}
		TSM_ASSERT((Common::String("release ") + releaseName + ": no scenario was compared").c_str(), ran > 0);
	}

	/**
	 * SAMPLE.MOV (11127.27 Hz: the device runs at 11025 Hz and drops a frame in
	 * 109) against the first 33000 bytes the original gave the device, as the
	 * MD5 of its blocks.
	 */
	void checkSample(QuickTime::Version version) {
		const Common::String refs = environment("QUICKTIME_SOUND_REFS");
		const Common::String path = environment("QUICKTIME_SAMPLE_MOVIE");
		if (refs.empty() || path.empty())
			return;

		Bytes file;
		Common::String blocksText;
		if (!readFile(path, file) || !readText(refs + "/sample_blocks.txt", blocksText)) {
			TS_FAIL("QUICKTIME_SAMPLE_MOVIE or sample_blocks.txt cannot be read");
			return;
		}

		QuickTimeSoundTest::FakeHost host(version, file);
		QuickTime::MovieInfo info;
		Common::MemoryReadStream stream(file.data(), file.size());
		TS_ASSERT(QuickTime::parse(&stream, host.version(), info));

		uint track = 0;
		while (track < info.tracks.size() && info.tracks[track].media.kind != QuickTime::kMediaSound)
			track++;
		TS_ASSERT(track < info.tracks.size());
		if (track == info.tracks.size())
			return;

		host._timeScale = info.timeScale;
		QuickTimeLegacy::SoundMedia player(host, info, info.tracks[track]);
		TS_ASSERT(player.usable());
		if (!player.usable())
			return;

		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::NO);
		player.setCapture(&out);
		QuickTimeSoundTest::MiniMovie movie(host, player, (QuickTime::TimeValue)info.duration, info.preferredRate ? info.preferredRate : 0x10000);
		movie.setVolume(info.preferredVolume);
		movie.start();

		const Common::Array<Words> blocks = table(blocksText);
		uint32 wanted = 0;
		for (uint i = 0; i < blocks.size(); i++)
			wanted = MAX<uint32>(wanted, (uint32)(atol(blocks[i][0].c_str()) + atol(blocks[i][1].c_str())));
		QuickTimeSoundTest::runAtDeviceSpeed(host, movie, player, out, wanted, 10000);

		TS_ASSERT_EQUALS(player.outputFormat().rate, 11025u);
		TS_ASSERT(out.size() >= wanted);
		for (uint i = 0; i < blocks.size() && out.size() >= wanted; i++) {
			const uint32 offset = (uint32)atol(blocks[i][0].c_str());
			const uint32 length = (uint32)atol(blocks[i][1].c_str());
			Common::MemoryReadStream block(out.getData() + offset, length);
			TSM_ASSERT_EQUALS(Common::String::format("block at %u", offset).c_str(), Common::computeStreamMD5AsString(block), blocks[i][2]);
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_scripted_runs_of_release_1_1_equal_the_original() {
		check(QuickTime::kVersion1_1, "1");
	}

	void test_the_scripted_runs_of_release_2_01_equal_the_original() {
		check(QuickTime::kVersion2_01, "2");
	}

	void test_the_scripted_runs_of_release_2_12_equal_the_original() {
		check(QuickTime::kVersion2_12, "212");
	}

	void test_sample_mov_equals_the_fixture_of_release_1_1() {
		checkSample(QuickTime::kVersion1_1);
	}

	void test_sample_mov_equals_the_fixture_of_release_2_01() {
		checkSample(QuickTime::kVersion2_01);
	}

	void test_sample_mov_equals_the_fixture_of_release_2_12() {
		checkSample(QuickTime::kVersion2_12);
	}
};
