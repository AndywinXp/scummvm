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

#include "test/video/quicktime/modern_text_support.h"

// A highlight that changes the colour of the characters, in the text of squares of the other tests of
// the text handler: every character is 6 wide and 10 high and a letter is a block of 5 by 8 at the top
// left of its cell.

class QuickTimeModernTextHighlightTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::HandlerRig Rig;
	typedef QuickTimeModern::TextColor TextColor;

	bool _systemInstalled;
	QuickTimeModernTextTest::BlockFontSource _fonts;

	static DescSpec colorHighlight(uint32 more = 0) {
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextColorHighlight | more;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		spec.color = TextColor(0, 0, 0);
		return spec;
	}

public:
	QuickTimeModernTextHighlightTestSuite() : _systemInstalled(false) {}

	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
		_systemInstalled = true;
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		if (_systemInstalled)
			Common::uninstall_null_g_system();
#endif
	}

	void test_a_highlight_by_colour_writes_the_characters_in_the_colour_and_paints_no_bar() {
		using namespace QuickTimeModernTextTest;
		const DescSpec spec = colorHighlight();
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC", highlightAtom(1, 2)), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		// The letter of the second character is in the colour of the highlight that the handler has when it
		// is given none; the cell around it is the background and the other letters keep their colour
		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(TextColor(0xFFFF, 0, 0xFFFF)));
		TS_ASSERT_EQUALS(rig.pixel(11, 9), rig.pixelOf(spec.background));
		TS_ASSERT_EQUALS(rig.pixel(5, 9), rig.pixelOf(spec.background));
		TS_ASSERT_EQUALS(rig.pixel(2, 2), rig.pixelOf(TextColor(0, 0, 0)));
		TS_ASSERT_EQUALS(rig.pixel(14, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}

	void test_the_colour_that_the_sample_gives_is_not_the_colour_of_the_characters() {
		using namespace QuickTimeModernTextTest;
		const DescSpec spec = colorHighlight();
		const Bytes atoms = QuickTimeTestAtoms::join(highlightAtom(1, 2), highlightColorAtom(0x1111, 0x2222, 0x3333));
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC", atoms), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(TextColor(0xFFFF, 0, 0xFFFF)));
	}

	void test_the_colour_that_the_host_gives_is_the_colour_of_the_characters() {
		using namespace QuickTimeModernTextTest;
		const DescSpec spec = colorHighlight();
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC"), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(TextColor(0, 0, 0)));

		const TextColor green(0, 0xFFFF, 0);
		TS_ASSERT_EQUALS(rig.handler->hiliteTextSample(0, 1, 2, &green), 0);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(green));
		TS_ASSERT_EQUALS(rig.pixel(2, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}

	void test_a_highlight_that_goes_on_is_by_colour_from_the_first_character() {
		using namespace QuickTimeModernTextTest;
		Common::Array<KaraokeStep> steps;
		KaraokeStep step = {300, 0, 3};
		steps.push_back(step);
		const DescSpec spec = colorHighlight(QuickTimeModern::kTextContinuousKaraoke);
		const Bytes atoms = QuickTimeTestAtoms::join(karaokeAtom(steps), highlightAtom(2, 3));
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABCD", atoms), 2400)), 160, 48, 32, &_fonts);
		rig.seekTo(0);
		rig.seekTo(100);

		// The three characters of the step are all in the colour
		TS_ASSERT_EQUALS(rig.pixel(2, 2), rig.pixelOf(TextColor(0xFFFF, 0, 0xFFFF)));
		TS_ASSERT_EQUALS(rig.pixel(14, 2), rig.pixelOf(TextColor(0xFFFF, 0, 0xFFFF)));
		TS_ASSERT_EQUALS(rig.pixel(20, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}

	void test_a_highlight_by_bar_is_not_changed_by_the_flag_being_absent() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec = colorHighlight();
		spec.flags = 0;
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC", highlightAtom(1, 2)), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		// The cell is painted and the letter on it stays in its colour
		TS_ASSERT_EQUALS(rig.pixel(11, 9), rig.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF)));
		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}
};
