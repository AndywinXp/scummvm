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
#include "common/textconsole.h"

#include "video/quicktime/legacy/avi_import.h"

#include "test/system/null_osystem.h"
#include "test/video/quicktime/legacy_sound_host.h"

// getenv is poisoned by common/forbidden.h unless it was first included here
#undef getenv

// The PCM that the sound engine of the original hands to its wave device for the movies of the
// corpus: the first frames of a run from a start time are compared as MD5. Passes trivially without
// QUICKTIME_TEST_MOVIES and QUICKTIME_REFERENCE_DIR.
class QuickTimeLegacySoundReferenceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeSoundTest::Bytes Bytes;

	struct Record {
		Common::String movie;
		uint32 start;
		uint32 durationMs;
		uint32 rate;
		uint32 channels;
		uint32 bits;
		uint32 frames;
		Common::String md5;
		Common::String status;
	};

	// What the player does not reproduce, and why: the sound of an AVI file is a list of pieces
	// that the original places at the rounded time at which each piece ends, a list that the edits
	// of a track can only approximate to a tick. A record in this list is expected to differ, and
	// the test fails when it does not.
	struct KnownDifference {
		const char *movie;
		uint32 start;
		const char *why;
	};

	static const char *knownDifference(const char *release, const Record &record) {
		static const KnownDifference known[] = {
			{"avi/mjpeg.avi", 0, "the head that every run agrees on is the silence in front of the first piece of the sound, which the original puts "
				"at the rounded time of its end (56 ticks) and the player at 55"},
			{"avi/audio_ulaw.avi", 600, "the first piece of the sound is shorter than the others, so that the edits of the track place the pieces "
				"two ticks from where the original has them"}
		};

		if (Common::String(release) != "212")
			return nullptr;

		for (uint i = 0; i < ARRAYSIZE(known); i++) {
			if (record.movie == known[i].movie && record.start == known[i].start)
				return known[i].why;
		}

		return nullptr;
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

	static bool readRecords(const Common::String &folder, const char *release, Common::Array<Record> &records) {
		Bytes text;
		if (!readFile(folder + "/pcm_" + release + ".tsv", text))
			return false;

		Common::String all((const char *)text.data(), text.size());
		uint pos = 0;
		while (pos < all.size()) {
			uint end = pos;
			while (end < all.size() && all[end] != '\n')
				end++;
			Common::String line(all.c_str() + pos, end - pos);
			pos = end + 1;
			if (line.empty() || line[0] == '#')
				continue;

			Common::Array<Common::String> fields;
			uint from = 0;
			for (uint i = 0; i <= line.size(); i++) {
				if (i == line.size() || line[i] == '\t') {
					fields.push_back(Common::String(line.c_str() + from, i - from));
					from = i + 1;
				}
			}
			if (fields.size() < 14)
				continue;

			Record record;
			record.movie = fields[0];
			record.start = (uint32)fields[2].asUint64();
			record.durationMs = (uint32)fields[3].asUint64();
			record.rate = (uint32)fields[4].asUint64();
			record.channels = (uint32)fields[5].asUint64();
			record.bits = (uint32)fields[6].asUint64();
			record.frames = (uint32)fields[7].asUint64();
			record.md5 = fields[8];
			record.status = fields[9];
			records.push_back(record);
		}
		return true;
	}

	/**
	 * The capture of the track of a movie that is set to a time, activated and
	 * prerolled there, and played for a number of frames, as the recorded PCM
	 * was made.
	 *
	 * @param openMs  milliseconds the movie runs between its rate and its
	 *                activation
	 * @return        false when the movie has no such track the release plays
	 */
	static bool play(QuickTime::Version version, const Bytes &file, uint trackIndex, uint32 start, uint32 openMs, uint32 frames, Bytes &capture,
			QuickTimeLegacy::SoundOutputFormat &format, uint &tracks) {
		QuickTime::MovieInfo info;
		Common::MemoryReadStream stream(file.data(), file.size());

		// a file that is not a QuickTime movie is made into one by the importer of the release
		Common::ScopedPtr<QuickTime::MovieImporter> importer(QuickTimeLegacy::createAviImporter(version));
		if (importer && importer->recognizes(&stream)) {
			if (importer->import(&stream, info) != QuickTime::kNoErr)
				return false;
		} else if (!QuickTime::parse(&stream, version, info)) {
			return false;
		}

		tracks = info.tracks.size();
		if (trackIndex >= info.tracks.size() || info.tracks[trackIndex].media.kind != QuickTime::kMediaSound)
			return false;

		QuickTimeSoundTest::FakeHost host(version, file);
		host._timeScale = info.timeScale;
		QuickTimeLegacy::SoundMedia player(host, info, info.tracks[trackIndex]);
		if (!player.usable())
			return false;

		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::NO);
		player.setCapture(&out);
		QuickTimeSoundTest::MiniMovie movie(host, player, (QuickTime::TimeValue)info.duration, info.preferredRate ? info.preferredRate : 0x10000);
		movie.setVolume(info.preferredVolume);
		if (start != 0)
			movie.setTime((QuickTime::TimeValue)start);
		movie.setActive(true);
		movie.prerollMovie((QuickTime::TimeValue)start, 0x10000);
		movie.start(openMs);

		format = player.outputFormat();
		QuickTimeSoundTest::runAtDeviceSpeed(host, movie, player, out, frames * format.channels * (format.bits / 8),
			(uint32)((uint64)info.duration * 1000 / info.timeScale) + 3000);

		capture.resize(out.size());
		if (out.size() != 0)
			memcpy(capture.data(), out.getData(), out.size());
		return true;
	}

	static Common::String md5Of(const Bytes &bytes) {
		Common::MemoryReadStream stream(bytes.data(), bytes.size());
		return Common::computeStreamMD5AsString(stream);
	}

	/**
	 * The longest start of the sound after the movie was set to its start that
	 * is tried, in milliseconds.
	 */
	static const uint32 kMaximumDelay = 10;

	struct Found {
		bool matched;
		uint32 delay;
		Common::String note;
		Found() : matched(false), delay(0) {}
	};

	/**
	 * Looks for the way the player gives a record. The run of the original is
	 * real time: its sound can start a few milliseconds after the movie was
	 * started, and the first piece is cut to the movie time of that moment, so
	 * the player is run with a start at once and with later starts.
	 */
	static Found search(QuickTime::Version version, const Bytes &file, const Record &record) {
		Found found;
		const uint frameBytes = record.channels * (record.bits / 8);
		const uint wanted = record.frames * frameBytes;

		for (uint track = 0; track < 8 && !found.matched; track++) {
			for (uint32 delay = 0; delay < kMaximumDelay && !found.matched; delay++) {
				Bytes capture;
				QuickTimeLegacy::SoundOutputFormat format;
				uint tracks = 0;
				if (!play(version, file, track, record.start, delay, record.frames, capture, format, tracks))
					break;
				if (format.rate != record.rate || format.channels != record.channels || format.bits != record.bits)
					break;

				Bytes prefix;
				for (uint b = 0; b < wanted && b < capture.size(); b++)
					prefix.push_back(capture[b]);

				if (prefix.size() == wanted && md5Of(prefix) == record.md5) {
					found.matched = true;
					found.delay = delay;
				} else if (delay == 0) {
					found.note = Common::String::format("the MD5 of %u frames differs (%u frames captured)", record.frames,
						(uint)(capture.size() / frameBytes));
				}
			}
		}
		return found;
	}

	void checkRelease(QuickTime::Version version, const char *release) {
		const Common::String corpus = environment("QUICKTIME_TEST_MOVIES");
		const Common::String references = environment("QUICKTIME_REFERENCE_DIR");
		if (corpus.empty() || references.empty())
			return;

		Common::Array<Record> records;
		if (!readRecords(references, release, records)) {
			TS_FAIL(("cannot read the references of release " + Common::String(release)).c_str());
			return;
		}

		uint checked = 0;
		uint delayed = 0;
		for (uint i = 0; i < records.size(); i++) {
			const Record &record = records[i];
			// the frames and the MD5 of an unstable record are the start of its runs that all of
			// them agree on
			const bool reproducible = record.status == "ok" || (record.status == "unstable" && record.frames != 0 && record.md5 != "-");
			if (!reproducible || record.rate == 0)
				continue;

			Bytes file;
			if (!readFile(corpus + "/" + record.movie, file)) {
				TS_WARN((Common::String("cannot read ") + corpus + "/" + record.movie).c_str());
				continue;
			}

			const Found found = search(version, file, record);
			checked++;
			if (found.matched && found.delay != 0)
				delayed++;
			const char *why = knownDifference(release, record);
			const Common::String where = Common::String::format("release %s %s @%u+%u: ", release, record.movie.c_str(), record.start, record.durationMs);
			if (!found.matched && why) {
				TS_WARN((where + "differs, as expected: " + why).c_str());
			} else if (!found.matched) {
				TS_FAIL((where + found.note).c_str());
			} else if (why) {
				TS_FAIL((where + "equals the original now: take it out of the list of known differences").c_str());
			}
		}
		TSM_ASSERT((Common::String("release ") + release + ": no record was compared").c_str(), checked > 0);
		TS_WARN(Common::String::format("release %s: %u records compared with the original (%u needed the sound to open late)",
			release, checked, delayed).c_str());
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_runs_of_release_1_1_equal_the_original() {
		checkRelease(QuickTime::kVersion1_1, "11");
	}

	void test_the_runs_of_release_2_01_equal_the_original() {
		checkRelease(QuickTime::kVersion2_01, "201");
	}

	void test_the_runs_of_release_2_12_equal_the_original() {
		checkRelease(QuickTime::kVersion2_12, "212");
	}
};
