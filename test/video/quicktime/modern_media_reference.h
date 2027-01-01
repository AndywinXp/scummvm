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

// The next interesting times of the generic media handler against the output of the original
// QuickTime engine for the same movie: for every movie of the corpus and every track, the answer of
// the media for the flags and the two directions at a list of times, and the answer of the track
// for the samples (what the handler uses to skip its tasks) in three rates. The original engine was
// asked the same questions once and only the hash of its answers for each group is kept.
// QUICKTIME_SAMPLE_REFERENCE names the folder of the lists of hashes and QUICKTIME_TEST_MOVIES the
// corpus; without them the tests pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/modern_media_reference_support.h"

class QuickTimeModernMediaReferenceTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMediaTest::FakeHost FakeHost;

	bool _systemInstalled;

	// Files whose tables are damaged and that the original engine reads in its own way
	static bool explained(const Common::String &movie) {
		// the parser of the atoms refuses a movie time scale of 0, which the original engine takes
		if (movie == "robustness/mvhd_timescale_zero.mov")
			return true;

		// a media time scale of 0 turns every conversion of a time into 0 or leaves it to the
		// arithmetic of the original engine
		return movie == "robustness/mdhd_timescale_zero.mov";
	}

	uint compare(QuickTime::Version version, const char *name, char kind) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_SAMPLE_REFERENCE");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		if (folder.empty() || corpus.empty())
			return 0;

		Common::Array<QuickTimeModernMediaTest::ReferenceEntry> entries;
		if (!QuickTimeModernMediaTest::loadReference(folder + "/" + name, entries))
			return 0;

		// a part of the name of a movie narrows the comparison to the movies that have it
		const Common::String only = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_ONLY");
		QuickTimeModernMediaTest::CorpusMovie movie;
		Common::String current;
		uint different = 0;
		uint compared = 0;
		bool kept = false;
		for (uint e = 0; e < entries.size(); e++) {
			const QuickTimeModernMediaTest::ReferenceEntry &entry = entries[e];
			if (!only.empty() && !entry.movie.contains(only.c_str()))
				continue;

			if (entry.tag.size() < 2 || entry.tag[0] != kind || explained(entry.movie))
				continue;

			if (entry.movie != current) {
				current = entry.movie;
				movie.load(corpus + "/" + entry.movie, version);
			}

			// the tag is the letter, the track, and the flags and the rate for the media, or the
			// rate for the track
			const uint track = (uint)atoi(entry.tag.c_str() + 1);
			const char *separator = strchr(entry.tag.c_str(), '_');
			if (movie.parsed && track >= 1 && track <= movie.info.tracks.size() && !QuickTimeModernMediaTest::answersGenerically(movie.info.tracks[track - 1]))
				continue;

			Common::String text;
			if (separator && movie.parsed && track >= 1 && track <= movie.info.tracks.size()) {
				FakeHost host(version);
				QuickTimeModernMediaTest::adoptTrack(host, movie, track - 1);
				QuickTimeModernMediaTest::RecordingHandler handler;
				handler.setCaps(QuickTimeModern::kHandlerHasSpatial);
				handler.initialize(host, QuickTimeModernMediaTest::initOf(host));
				Common::Array<QuickTime::TimeValue> starts;
				if (kind == 'N') {
					QuickTimeModernMediaTest::probeText((int)track, host, starts);
					const int flags = atoi(separator + 1);
					const char *second = strchr(separator + 1, '_');
					const int rate = second ? atoi(second + 1) : 0;
					text = QuickTimeModernMediaTest::nextInterestingText((int)track, handler, host, starts, (uint32)flags, rate);
				} else {
					text = QuickTimeModernMediaTest::trackNextText((int)track, handler, host, atoi(separator + 1));
				}
			}

			compared++;
			if (QuickTimeModernMediaTest::md5Of(text) != entry.md5) {
				different++;
				// the first few are told, the number tells the rest
				if (different <= 12 || !QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_ALL").empty()) {
					const Common::String message = Common::String::format("interesting times differ from the original engine in %s: %s %s", name,
						entry.movie.c_str(), entry.tag.c_str());
					TS_WARN(message.c_str());
				}
				if (!kept && entry.tag.hasPrefix(QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_KEEP_TAG"))) {
					QuickTimeModernMediaTest::keepForLook(text);
					kept = true;
				}
			}
		}

		if (!QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_ALL").empty()) {
			const Common::String message = Common::String::format("%s: %u groups compared, %u differ", name, compared, different);
			TS_WARN(message.c_str());
		}

		TS_ASSERT(compared > 0);
		return different;
	}

public:
	QuickTimeModernMediaReferenceTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (!QuickTimeAtomsFiles::corpusFolder().empty()) {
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

	void test_the_next_interesting_time_of_the_media_in_3_0_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion3_0, "sample_reference_3.tsv", 'N'), 0u);
	}

	void test_the_next_interesting_time_of_the_media_in_4_1_2_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion4_12, "sample_reference_4.tsv", 'N'), 0u);
	}

	void test_the_next_interesting_time_of_the_media_in_5_02_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion5_02, "sample_reference_5.tsv", 'N'), 0u);
	}

	void test_the_next_sample_change_of_the_track_in_3_0_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion3_0, "sample_reference_3.tsv", 'T'), 0u);
	}

	void test_the_next_sample_change_of_the_track_in_4_1_2_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion4_12, "sample_reference_4.tsv", 'T'), 0u);
	}

	void test_the_next_sample_change_of_the_track_in_5_02_equals_the_original() {
		TS_ASSERT_EQUALS(compare(QuickTime::kVersion5_02, "sample_reference_5.tsv", 'T'), 0u);
	}
};
