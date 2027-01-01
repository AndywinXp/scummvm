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

#include "test/video/quicktime/decoder_corpus_movie.h"

// The movies of the corpus played through the decoder that an engine would use, with the runtime of
// each of the six releases, against what the original engine made of the same movies.
// QUICKTIME_TEST_MOVIES names the corpus and QUICKTIME_REFERENCE_DIR the lists of the original
// (frames_<release>.tsv and pcm_<release>.tsv); QUICKTIME_CORE_REFS may name the folder with the
// lists of the times of the pictures of the first three releases, and QUICKTIME_MSOUND_REFS the
// folder with the sounds that several runs of the original gave for the last three
// (refs_<release>.tsv). QUICKTIME_DECODER_ONLY limits a run to the movies whose name contains one
// of the texts of a list separated by commas, and QUICKTIME_DECODER_RELEASES to the releases whose
// list names (11, 201, 212, 300, 412, 502) are in the text. Without the corpus and the lists the
// tests pass at once.

class QuickTimeDecoderCorpusTestSuite : public CxxTest::TestSuite {
	/**
	 * Whether the name contains one of the texts of the list that limits a run,
	 * separated by commas.
	 */
	static bool matchesOnly(const Common::String &name, const Common::String &only) {
		Common::String text;
		for (uint i = 0; i <= only.size(); i++) {
			if (i == only.size() || only[i] == ',') {
				if (!text.empty() && name.contains(text))
					return true;

				text.clear();
			} else {
				text += only[i];
			}
		}

		return false;
	}

	static Common::String inheritedText(const QuickTimeDecoderCorpusTest::Findings &findings) {
		Common::String text;
		for (uint c = 0; c < QuickTimeDecoderCorpusTest::kCheckCount; c++) {
			const QuickTimeDecoderCorpusTest::Check check = (QuickTimeDecoderCorpusTest::Check)c;
			if (findings.tally(check).inherited != 0)
				text += Common::String::format("%u differences in %s that the movie has too:\n%s", findings.tally(check).inherited,
					QuickTimeDecoderCorpusTest::kCheckNames[c], findings.inherited(check).c_str());

			if (findings.tally(check).skipped != 0)
				text += Common::String::format("%u comparisons of %s were not made:\n%s", findings.tally(check).skipped,
					QuickTimeDecoderCorpusTest::kCheckNames[c], findings.skipped(check).c_str());
		}

		return text;
	}

	void checkRelease(uint release) {
		using namespace QuickTimeDecoderCorpusTest;

		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		const Common::String references = QuickTimeAtomsFiles::environmentValue("QUICKTIME_REFERENCE_DIR");
		const Common::String refs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CORE_REFS");
		const Common::String soundRefs = QuickTimeAtomsFiles::environmentValue("QUICKTIME_MSOUND_REFS");
		const Common::String only = QuickTimeAtomsFiles::environmentValue("QUICKTIME_DECODER_ONLY");
		const Common::String releases = QuickTimeAtomsFiles::environmentValue("QUICKTIME_DECODER_RELEASES");
		if (corpus.empty() || references.empty())
			return;

		if (!releases.empty() && !releases.contains(releaseAt(release).tag))
			return;

		World world;
		Results results;
		if (!results.read(references, releaseAt(release).tag))
			return;

		FrameTimes times;
		if (isLegacyRelease(release) && !refs.empty())
			times.read(refs, releaseAt(release).tag);

		SoundVariants variants;
		if (!isLegacyRelease(release) && !soundRefs.empty())
			variants.read(soundRefs, releaseAt(release).tag);

		Common::Array<Common::String> names;
		listMovies(Common::FSNode(Common::Path(corpus, '/')), Common::String(), names);

		Findings findings(release);
		MovieSurvey survey(release, world, findings, results, times, variants);

		uint tried = 0;
		for (uint i = 0; i < names.size(); i++) {
			if (!only.empty() && !matchesOnly(names[i], only))
				continue;

			Common::Array<byte> file;
			if (!QuickTimeAtomsFiles::readWholeFile(corpus + "/" + names[i], file))
				continue;

			tried++;
			RuntimeOwner owner(world.os, release);
			survey.run(owner.runtime(), names[i], file);
		}

		TS_WARN(Common::String::format("release %s: %u movies, %u opened by the decoder\n%s%s", releaseAt(release).name, tried, survey.opened(),
			findings.table().c_str(), findings.causes().c_str()).c_str());
		TS_WARN((survey.timing() + inheritedText(findings)).c_str());

		for (uint c = 0; c < kCheckCount; c++) {
			if (findings.tally((Check)c).different != 0) {
				TS_FAIL(Common::String::format("release %s, %s: %u differences\n%s", releaseAt(release).name, kCheckNames[c],
					findings.tally((Check)c).different, findings.details((Check)c).c_str()).c_str());
			}
		}
	}

public:
	void test_movies_of_release_1_1() { checkRelease(0); }
	void test_movies_of_release_2_01() { checkRelease(1); }
	void test_movies_of_release_2_12() { checkRelease(2); }
	void test_movies_of_release_3_0() { checkRelease(3); }
	void test_movies_of_release_4_1_2() { checkRelease(4); }
	void test_movies_of_release_5_0_2() { checkRelease(5); }
};
