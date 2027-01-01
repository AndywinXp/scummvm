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
#include "common/str.h"
#include "common/textconsole.h"

#include "test/video/quicktime/legacy_sound_whole_support.h"

// getenv is poisoned by common/forbidden.h unless it was first included here
#undef getenv

// How far ahead the sound of a movie with a picture is read, and the whole sound of a movie whose
// sound track has many edits, for the releases 2.01 and 2.12. The values are those of the original
// engine for the same movies: the amounts for movies of the corpus (the folder of
// QUICKTIME_TEST_MOVIES), and the sound of a movie of 78 seconds whose sound track has 157 edits
// (the folder of QUICKTIME_REAL_MOVIES). The tests pass when the folders are not set.
class QuickTimeLegacySoundPreloadTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacySoundWholeTest::Bytes Bytes;

	struct Amount {
		const char *movie;
		int32 ticks;  // In the time scale of the movie, 600.
	};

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

public:
	void test_a_movie_with_picture_and_sound_reads_its_sound_ahead_by_the_amount_of_the_original() {
		const Common::String folder = environment("QUICKTIME_TEST_MOVIES");
		if (folder.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;

		// the amount comes from the layout of the data in the file: a few milliseconds for a movie
		// whose picture is bulky, half a second for one that is not
		static const Amount amounts[] = {
			{"handlers/tween_volume_fade_in.mov", 77},
			{"real_content/real_raw24_twos22k.mov", 18},
			{"real_content/real_rle24_twos44k.mov", 300},
			{"real_content/real_rle8_raw8_11k.mov", 11},
			{"real_content/real_rpza_ima4_22k.mov", 2}
		};

		for (uint i = 0; i < ARRAYSIZE(amounts); i++) {
			Bytes file;
			if (!readFile(folder + "/" + amounts[i].movie, file)) {
				TS_WARN((Common::String("cannot read ") + folder + "/" + amounts[i].movie).c_str());
				continue;
			}

			TSM_ASSERT_EQUALS(amounts[i].movie, QuickTimeLegacySoundWholeTest::readAhead(QuickTime::kVersion2_01, file), amounts[i].ticks);
			TSM_ASSERT_EQUALS(amounts[i].movie, QuickTimeLegacySoundWholeTest::readAhead(QuickTime::kVersion2_12, file), amounts[i].ticks);
		}
	}

	void test_the_sound_of_a_movie_with_157_edits_is_the_sound_of_the_original_from_start_to_end() {
		const Common::String folder = environment("QUICKTIME_REAL_MOVIES");
		if (folder.empty())
			return;

		QuickTimeDecoderCorpusTest::World world;

		Bytes file;
		if (!readFile(folder + "/asset_4356.mov", file)) {
			TS_WARN((Common::String("cannot read ") + folder + "/asset_4356.mov").c_str());
			return;
		}

		// the sound is IMA4 in 44.1 kHz stereo, 22050 frames of every chunk of 22080 are used by an
		// edit; the movie is read ahead by 702 ms
		static const struct {
			QuickTime::Version version;
			uint32 frames;
			const char *md5;
		} runs[] = {
			{QuickTime::kVersion2_01, 3454400, "9f27ebb144f97d88fad7202ae30a239d"},
			{QuickTime::kVersion2_12, 3454400, "e7170578520679dda01a9c684058d50d"}
		};

		for (uint i = 0; i < ARRAYSIZE(runs); i++) {
			TS_ASSERT_EQUALS(QuickTimeLegacySoundWholeTest::readAhead(runs[i].version, file), 421);

			const QuickTimeLegacySoundWholeTest::Played played = QuickTimeLegacySoundWholeTest::play(runs[i].version, file, 0);
			TS_ASSERT(played.hasSound);
			TS_ASSERT_EQUALS(played.rate, 44100u);
			TS_ASSERT_EQUALS(played.channels, 2u);
			TS_ASSERT_EQUALS(played.bits, 16u);
			TS_ASSERT_EQUALS(played.frames, runs[i].frames);
			TS_ASSERT_EQUALS(played.md5, Common::String(runs[i].md5));
		}
	}
};
