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

#include "test/system/null_osystem.h"
#include "test/video/quicktime/modern_movie_fakes.h"
#include "test/video/quicktime/modern_text_refs.h"
#include "video/quicktime/modern/text.h"

// The text movies of the corpus and a few more of the same kind, played by the engine, against what
// the original QuickTime engine had in its text handler for the same movie at the same time: the
// file text_state.tsv of the folder that QUICKTIME_TEXT_REFS names has one line for each release,
// movie and time, with the sample on show, where its text starts, the flags and the delay of the
// scroll, the highlight, the karaoke, the colours, the boxes and the shadow. The sizes of the text
// and the scroll that depends on them are not compared here: they come from the fonts, and the
// scroll has its own test. It passes at once when the folder or the movies are not there.

class QuickTimeModernTextCorpusTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernMovieTest::Rig Rig;
	typedef QuickTimeModernTextRefs::Rows Rows;

	// The first text handler of a movie, 0 for a movie with no text
	static QuickTimeModern::TextMediaHandler *textHandlerOf(QuickTimeModern::ModernMovie *movie) {
		for (uint i = 0; i < movie->trackCount(); i++) {
			QuickTimeModern::ModernTrack *track = movie->trackAt(i);
			if (track && track->mediaType() == MKTAG('t', 'e', 'x', 't') && track->handler())
				return static_cast<QuickTimeModern::TextMediaHandler *>(track->handler());
		}

		return nullptr;
	}

	static QuickTime::Version versionOf(int release) {
		return release == 3 ? QuickTime::kVersion3_0 : release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02;
	}

	// The path of a movie: the corpus has the ones that start with text_, the folder of the tables
	// the others
	static Common::String pathOf(const Common::String &name) {
		if (name.hasPrefix("text_"))
			return QuickTimeModernTextRefs::corpusFolder() + "/handlers/" + name + ".mov";

		return QuickTimeModernTextRefs::folder() + "/movies/" + name + ".mov";
	}

public:
	void test_the_state_of_the_text_is_the_one_of_the_original_for_every_movie_and_time() {
		QuickTimeModernTextRefs::System system;
		Rows rows;
		if (!rows.open("text_state.tsv") || QuickTimeModernTextRefs::corpusFolder().empty())
			return;

		uint compared = 0;
		uint failed = 0;
		uint skipped = 0;
		Common::String report;

		Common::String loadedName;
		Common::Array<byte> file;
		for (uint i = 0; i < rows.count(); i++) {
			const int release = rows.number(i, 0);
			const Common::String name = rows.text(i, 1);
			const int32 time = rows.number(i, 2);
			const Common::String key = name;
			if (loadedName != key) {
				file.clear();
				if (!QuickTimeModernTextRefs::readFile(pathOf(name), file))
					file.clear();

				loadedName = key;
			}

			if (file.empty()) {
				skipped++;
				continue;
			}

			Rig rig(versionOf(release), false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file);
			if (!movie || !textHandlerOf(movie)) {
				failed++;
				if (failed <= 8)
					report += Common::String::format("\n  release %d %s: no text handler", release, name.c_str());

				continue;
			}

			// Times at or after the end of the movie, and of the track, are not tasked: what the
			// original left there is what it had before
			if (time >= movie->duration() || rows.number(i, 3) < 0) {
				skipped++;
				continue;
			}

			movie->setCurrentTime(time);
			movie->render();
			const QuickTimeModern::TextState &state = textHandlerOf(movie)->state();
			compared++;

			const uint32 flags = (uint32)rows.number(i, 11);
			const bool scrolls = (flags & 0x60) != 0;
			const bool sideways = scrolls && (flags & 0x80);
			Common::String problem;
			if (state.sampleNumber != rows.number(i, 3))
				problem += Common::String::format(" sample %d (%d)", state.sampleNumber, rows.number(i, 3));

			if (state.sampleTime != rows.number(i, 4))
				problem += Common::String::format(" sampleTime %d (%d)", state.sampleTime, rows.number(i, 4));

			if (state.displayFlags != flags)
				problem += Common::String::format(" flags 0x%x (0x%x)", state.displayFlags, flags);

			if (scrolls && state.sampleDuration != rows.number(i, 5))
				problem += Common::String::format(" sampleDuration %d (%d)", state.sampleDuration, rows.number(i, 5));

			if (state.scrollDelay != rows.number(i, 6))
				problem += Common::String::format(" delay %d (%d)", state.scrollDelay, rows.number(i, 6));

			if (state.scrollsVertically != (scrolls && !sideways) || state.scrollsSideways != sideways || state.reverse != ((flags & 0x100) != 0) ||
					state.continuous != ((flags & 0x200) != 0))
				problem += " scroll flags";

			if (state.highlightStart != rows.number(i, 12) || state.highlightEnd != rows.number(i, 13))
				problem += Common::String::format(" highlight %d,%d (%d,%d)", state.highlightStart, state.highlightEnd, rows.number(i, 12), rows.number(i, 13));

			if (state.hasHighlightColor != (rows.number(i, 14) != 0) ||
					(state.hasHighlightColor && (state.highlightColor.red != rows.number(i, 15) || state.highlightColor.green != rows.number(i, 16) ||
					state.highlightColor.blue != rows.number(i, 17))))
				problem += " highlight colour";

			if (rows.number(i, 18) > 0 && (state.karaokeCount != rows.number(i, 18) || state.karaokeIndex != rows.number(i, 19)))
				problem += Common::String::format(" karaoke %d/%d (%d/%d)", state.karaokeIndex, state.karaokeCount, rows.number(i, 19), rows.number(i, 18));

			if (state.background.red != rows.number(i, 20) || state.background.green != rows.number(i, 21) || state.background.blue != rows.number(i, 22))
				problem += " background";

			if (state.trackBounds.width() != rows.number(i, 23) || state.trackBounds.height() != rows.number(i, 24))
				problem += Common::String::format(" track %dx%d (%dx%d)", state.trackBounds.width(), state.trackBounds.height(), rows.number(i, 23),
					rows.number(i, 24));

			if (state.textBounds.left != rows.number(i, 25) || state.textBounds.top != rows.number(i, 26) || state.textBounds.right != rows.number(i, 27) ||
					state.textBounds.bottom != rows.number(i, 28))
				problem += Common::String::format(" text box %d,%d,%d,%d (%d,%d,%d,%d)", state.textBounds.left, state.textBounds.top, state.textBounds.right,
					state.textBounds.bottom, rows.number(i, 25), rows.number(i, 26), rows.number(i, 27), rows.number(i, 28));

			if (state.shadowVertical != rows.number(i, 29) || state.shadowHorizontal != rows.number(i, 30) ||
					MIN<int>(state.shadowTranslucency, 256) != MIN<int>(rows.number(i, 31), 256))
				problem += " shadow";

			if (state.justification != rows.number(i, 32))
				problem += " justification";

			if (!problem.empty()) {
				failed++;
				if (failed <= 8)
					report += Common::String::format("\n  release %d %s time %d:%s", release, name.c_str(), time, problem.c_str());
			}

			rig.runtime().closeMovie(movie);
		}

		TS_ASSERT(compared > 1000);
		TSM_ASSERT_EQUALS((Common::String::format("%u of %u states differ (%u not compared):", failed, compared, skipped) + report).c_str(), failed, 0u);
	}

	void test_a_track_that_has_no_size_has_the_text_area_that_the_original_gives_it_in_each_release() {
		QuickTimeModernTextRefs::System system;
		Rows rows;
		Common::Array<byte> file;
		if (!rows.open("nosize.tsv") || !QuickTimeModernTextRefs::readFile(QuickTimeModernTextRefs::folder() + "/movies/v_nosize.mov", file))
			return;

		for (uint i = 0; i < rows.count(); i++) {
			const int release = rows.number(i, 0);
			Rig rig(versionOf(release), false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file);
			TS_ASSERT(movie != nullptr);
			if (!movie || !textHandlerOf(movie))
				return;

			movie->setCurrentTime(100);
			movie->render();
			const QuickTimeModern::TextState &state = textHandlerOf(movie)->state();
			const Common::String where = Common::String::format("release %d", release);
			TSM_ASSERT_EQUALS(where.c_str(), state.trackBounds.width(), rows.number(i, 1));
			TSM_ASSERT_EQUALS(where.c_str(), state.trackBounds.height(), rows.number(i, 2));
			TSM_ASSERT_EQUALS(where.c_str(), state.textHeight > 0, rows.number(i, 3) != 0);
			rig.runtime().closeMovie(movie);
		}
	}

	void test_the_text_that_a_sample_keeps_in_its_own_encoding_is_read_in_the_releases_that_read_it() {
		QuickTimeModernTextRefs::System system;
		Rows rows;
		Common::Array<byte> file;
		if (!rows.open("orig_encoding.tsv") || !QuickTimeModernTextRefs::readFile(QuickTimeModernTextRefs::folder() + "/movies/v_orig.mov", file))
			return;

		static const char *const plain[] = {"xyz", "abc", "plain only"};
		static const char *const original[] = {"Was it here?", "Wide text", "plain only"};
		for (uint i = 0; i < rows.count(); i++) {
			const int release = rows.number(i, 0);
			const int32 time = rows.number(i, 1);
			const bool readsOriginal = rows.number(i, 2) != 0;
			Rig rig(versionOf(release), false, 32);
			QuickTimeModern::ModernMovie *movie = rig.openFile(file);
			TS_ASSERT(movie != nullptr);
			if (!movie || !textHandlerOf(movie))
				return;

			movie->setCurrentTime(time);
			movie->render();
			const char *const *texts = readsOriginal ? original : plain;
			const Common::String where = Common::String::format("release %d at %d", release, time);
			TSM_ASSERT_EQUALS(where.c_str(), textHandlerOf(movie)->text(), Common::U32String(texts[time / 1200]));
			rig.runtime().closeMovie(movie);
		}
	}
};
