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
#include "common/str.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/legacy_sound_whole_support.h"

// getenv is poisoned by common/forbidden.h unless it was first included here
#undef getenv

// Whole movies played from a time to their end by the runtime of a release, against the PCM
// that the original engine handed to its wave device for the same run. The references are a
// file named by QUICKTIME_LEGACY_RUNS: release (11, 201, 212), root (corpus:
// QUICKTIME_TEST_MOVIES, real: QUICKTIME_REAL_MOVIES, original: QUICKTIME_ORIGINAL_MOVIES),
// movie, start time, status, frames, md5, note. A "known" line is a difference that is
// understood: it holds the frames and the md5 of the library, and the note those of the
// original, which must stay different. Runs longer than QUICKTIME_LEGACY_RUNS_FRAMES frames
// (100000 when it is not set) are left out. The test passes without the file or the movies.
class QuickTimeLegacySoundRunsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacySoundWholeTest::Bytes Bytes;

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
	void test_a_whole_movie_gives_the_output_the_pcm_of_the_original() {
		const Common::String path = environment("QUICKTIME_LEGACY_RUNS");
		if (path.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;

		Common::FSNode node{Common::Path(path)};
		Common::ScopedPtr<Common::SeekableReadStream> list(node.createReadStream());
		if (!list) {
			TS_WARN((Common::String("cannot read ") + path).c_str());
			return;
		}

		const Common::String limit = environment("QUICKTIME_LEGACY_RUNS_FRAMES");
		const uint32 maxFrames = limit.empty() ? 100000 : (uint32)strtoul(limit.c_str(), nullptr, 10);
		uint compared = 0, known = 0, skipped = 0;

		while (!list->eos()) {
			const Common::String line = list->readLine();
			if (line.empty() || line[0] == '#')
				continue;

			Common::Array<Common::String> fields;
			Common::StringTokenizer tokens(line, "\t");
			while (!tokens.empty())
				fields.push_back(tokens.nextToken());

			QuickTime::Version version;
			Bytes file;
			const uint32 frames = fields.size() > 5 ? (uint32)strtoul(fields[5].c_str(), nullptr, 10) : 0;
			const Common::String root = fields.size() > 1 ? environment(rootVariable(fields[1])) : Common::String();
			if (fields.size() < 7 || frames > maxFrames || !versionOf(fields[0], version) || root.empty() || !readFile(root + "/" + fields[2], file)) {
				skipped++;
				continue;
			}

			const Common::String name = fields[0] + " " + fields[2] + " @" + fields[3];
			const QuickTime::TimeValue start = (QuickTime::TimeValue)strtoul(fields[3].c_str(), nullptr, 10);
			const QuickTimeLegacySoundWholeTest::Played played = QuickTimeLegacySoundWholeTest::play(version, file, start);
			TSM_ASSERT(name.c_str(), played.opened && played.hasSound);
			compared++;

			TSM_ASSERT_EQUALS(name.c_str(), Common::String::format("%u", played.frames), fields[5]);
			TSM_ASSERT_EQUALS(name.c_str(), played.md5, fields[6]);
			if (fields[4] != "equal") {
				known++;
				TSM_ASSERT(name.c_str(), fields.size() < 8 || fields[7].find(played.md5) == Common::String::npos);
			}
		}

		const Common::String message = Common::String::format("%u runs compared, %u of them with a known difference, %u left out", compared, known, skipped);
		TS_WARN(message.c_str());
	}
};
