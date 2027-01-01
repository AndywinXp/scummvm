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

#include "test/video/quicktime/modern_text_refs.h"
#include "video/quicktime/modern/text_scroll.h"

// The position of scrolling text against what the original QuickTime engine answered: the file
// text_scroll.tsv of the folder that QUICKTIME_TEXT_REFS names has one line for every state of a
// scrolling text of the three releases (the flags of its description, the sizes of the box and of
// the text that the original had, the times, the delay and the justification) and the offset that
// it gave. The sizes are the ones of the original's fonts: the test gives them to the function,
// which depends on nothing else. It passes at once when the folder is not set.

class QuickTimeModernTextScrollReferenceTestSuite : public CxxTest::TestSuite {
public:
	void test_the_scroll_is_where_the_original_put_it_for_every_state_of_the_corpus() {
		QuickTimeModernTextRefs::System system;
		QuickTimeModernTextRefs::Rows rows;
		if (!rows.open("text_scroll.tsv"))
			return;

		uint failed = 0;
		Common::String report;
		for (uint i = 0; i < rows.count(); i++) {
			QuickTimeModern::TextScrollInput input;
			input.displayFlags = (uint32)rows.number(i, 3);
			input.sideways = rows.number(i, 4) != 0;
			input.reverse = rows.number(i, 5) != 0;
			input.continuous = rows.number(i, 6) != 0;
			input.justification = (int16)rows.number(i, 7);
			input.elapsed = rows.number(i, 8);
			input.sampleDuration = rows.number(i, 9);
			input.delay = rows.number(i, 10);
			input.visibleExtent = rows.number(i, 11);
			input.textExtent = rows.number(i, 12);

			const int16 expected = (int16)rows.number(i, 13);
			const int16 got = (int16)QuickTimeModern::textScrollOffset(input);
			if (got != expected) {
				failed++;
				if (failed <= 6)
					report += Common::String::format("\n  release %s %s time %d: %d, the original has %d", rows.text(i, 0).c_str(), rows.text(i, 1).c_str(),
						rows.number(i, 2), (int)got, (int)expected);
			}
		}

		TS_ASSERT(rows.count() > 1000);
		TSM_ASSERT_EQUALS((Common::String::format("%u of %u states differ:", failed, rows.count()) + report).c_str(), failed, 0u);
	}
};
