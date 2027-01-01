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

// The parts of the text handler that a corpus movie does not have: the links of a hypertext, the
// text that a sample keeps in its own encoding, a track without a size, the text that is still on
// its way out when the next one comes in, a box of text that is not the track, a shadow, a
// highlight that starts at the beginning, a graphics mode that keys the text. A font of squares is
// used so that the places of the characters are known: every character is 6 wide and 10 high and a
// letter is a block of 5 by 8 at the top left of its cell.

class QuickTimeModernTextFeaturesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::HandlerRig Rig;
	typedef QuickTimeModern::TextColor TextColor;

	bool _systemInstalled;
	QuickTimeModernTextTest::BlockFontSource _fonts;

	static QuickTimeModernTextTest::LinkSpec link(int32 start, int32 end, uint32 event = 0) {
		QuickTimeModernTextTest::LinkSpec spec;
		spec.start = start;
		spec.end = end;
		spec.eventType = event;
		return spec;
	}

	static Common::Array<QuickTimeModernTextTest::LinkSpec> linksOf(const QuickTimeModernTextTest::LinkSpec &a) {
		Common::Array<QuickTimeModernTextTest::LinkSpec> list;
		list.push_back(a);
		return list;
	}

	static uint pixelsOtherThan(const Rig &rig, const Common::Rect &area, uint32 color) {
		uint count = 0;
		for (int y = area.top; y < area.bottom; y++) {
			for (int x = area.left; x < area.right; x++) {
				if (rig.pixel(x, y) != color)
					count++;
			}
		}

		return count;
	}

public:
	QuickTimeModernTextFeaturesTestSuite() : _systemInstalled(false) {}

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

	// The links

	void test_the_links_of_a_sample_are_found_by_a_point_and_written_in_blue_with_an_underline() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const Bytes atoms = atomOf("wtxt", hyperTextContainer(linksOf(link(3, 7, MKTAG('c', 'l', 'i', 'k')))));
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("GO HERE NOW", atoms), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.state().linkCount, 1u);
		TS_ASSERT_EQUALS(rig.handler->links().size(), 1u);
		Common::Array<Common::Rect> rects;
		rig.handler->linkRects(0, rects);
		TS_ASSERT_EQUALS(rects.size(), 1u);
		TS_ASSERT_EQUALS(rects[0], Common::Rect(18, 0, 42, 10));

		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(20, 5)), 1);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(41, 9)), 1);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(42, 5)), 0);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(5, 5)), 0);

		// The characters of the link are blue, the others black; the link is underlined one line
		// under the baseline
		const uint32 blue = rig.pixelOf(TextColor(0, 0, 0xFFFF));
		const uint32 black = rig.pixelOf(TextColor(0, 0, 0));
		TS_ASSERT_EQUALS(rig.pixel(19, 2), blue);
		TS_ASSERT_EQUALS(rig.pixel(1, 2), black);
		TS_ASSERT_EQUALS(rig.pixel(30, 9), blue);
		TS_ASSERT_EQUALS(rig.pixel(5, 9), rig.pixelOf(spec.background));

		TS_ASSERT(rig.handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')));
		TS_ASSERT_EQUALS(rig.handler->links()[0].events.size(), 1u);
		TS_ASSERT_EQUALS(rig.handler->links()[0].events[0].type, MKTAG('c', 'l', 'i', 'k'));
	}

	void test_the_style_of_a_link_comes_from_the_sample_in_5_0_2_only() {
		using namespace QuickTimeModernTextTest;
		LinkSpec styled = link(3, 7);
		styled.hasFace = true;
		styled.face = QuickTimeModern::kFaceBold;
		styled.hasColor = true;
		styled.color = TextColor(0xFFFF, 0, 0);
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const Bytes atoms = atomOf("wtxt", hyperTextContainer(linksOf(styled)));

		Rig later(QuickTime::kVersion5_02, oneDescription(spec), samplesOf(SampleSpec(sampleOf("GO HERE NOW", atoms), 600)), 160, 48, 32, &_fonts);
		later.seekTo(0);
		TS_ASSERT_EQUALS(later.pixel(19, 2), later.pixelOf(TextColor(0xFFFF, 0, 0)));
		// A bold face has no underline
		TS_ASSERT_EQUALS(later.pixel(30, 9), later.pixelOf(spec.background));

		Rig before(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("GO HERE NOW", atoms), 600)), 160, 48, 32, &_fonts);
		before.seekTo(0);
		TS_ASSERT_EQUALS(before.pixel(19, 2), before.pixelOf(TextColor(0, 0, 0xFFFF)));
		TS_ASSERT_EQUALS(before.pixel(30, 9), before.pixelOf(TextColor(0, 0, 0xFFFF)));
	}

	void test_the_links_of_a_highlight_sample_replace_the_ones_of_the_text_it_goes_with() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const Bytes first = atomOf("wtxt", hyperTextContainer(linksOf(link(0, 2))));
		const Bytes second = atomOf("wtxt", hyperTextContainer(linksOf(link(3, 7))));
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(sampleOf("GO HERE NOW", first), 600, true));
		samples.push_back(SampleSpec(sampleOf("", second), 600, false));
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samples, 160, 48, 32, &_fonts);

		const uint32 blue = rig.pixelOf(TextColor(0, 0, 0xFFFF));
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.pixel(1, 2), blue);
		TS_ASSERT_EQUALS(rig.pixel(19, 2), rig.pixelOf(TextColor(0, 0, 0)));

		rig.seekTo(700);
		TS_ASSERT_EQUALS(rig.state().linkCount, 1u);
		TS_ASSERT_EQUALS(rig.handler->links()[0].start, 3);
		TS_ASSERT_EQUALS(rig.pixel(19, 2), blue);
		TS_ASSERT_EQUALS(rig.pixel(1, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}

	void test_3_0_has_no_links() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const Bytes atoms = atomOf("wtxt", hyperTextContainer(linksOf(link(3, 7))));
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("GO HERE NOW", atoms), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.state().linkCount, 0u);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(20, 5)), 0);
		TS_ASSERT_EQUALS(rig.pixel(19, 2), rig.pixelOf(TextColor(0, 0, 0)));
		TS_ASSERT(!rig.handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')));
	}

	void test_a_link_moves_with_the_scroll() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextScrollIn;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const Bytes atoms = atomOf("wtxt", hyperTextContainer(linksOf(link(0, 4))));
		Rig rig(QuickTime::kVersion4_12, oneDescription(spec), samplesOf(SampleSpec(sampleOf("LINK TEXT", atoms), 2400)), 160, 48, 32, &_fonts);

		// At the start the text is below the box: its first line is at the bottom
		rig.seekTo(0);
		TS_ASSERT_EQUALS((int16)rig.state().scrollVertical, 48);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(5, 50)), 1);
		TS_ASSERT_EQUALS(rig.handler->linkAt(Common::Point(5, 5)), 0);
	}

	// The text of the author's computer

	void test_the_text_that_a_sample_keeps_in_its_own_encoding_is_the_text_from_4_1_2() {
		using namespace QuickTimeModernTextTest;
		const Bytes original = atomOf("orig", Writer().u32(0x500).u8('W').u8('a').u8('s').data());
		const SampleSpec sample(sampleOf("xyz", original), 600);

		Rig old(QuickTime::kVersion3_0, oneDescription(), samplesOf(sample));
		old.seekTo(0);
		TS_ASSERT_EQUALS(old.handler->text(), Common::U32String("xyz"));

		Rig later(QuickTime::kVersion4_12, oneDescription(), samplesOf(sample));
		later.seekTo(0);
		TS_ASSERT_EQUALS(later.handler->text(), Common::U32String("Was"));
	}

	// The size of the track

	void test_a_track_that_has_no_size_has_one_in_4_1_2_and_no_text_in_3_0() {
		using namespace QuickTimeModernTextTest;
		const SampleSpec sample(sampleOf("TEXT"), 600);

		Rig later(QuickTime::kVersion4_12, oneDescription(), samplesOf(sample), 0, 0);
		TS_ASSERT_EQUALS(later.seekTo(0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(later.state().trackBounds, Common::Rect(300, 100));
		TS_ASSERT(later._result & QuickTimeModern::kResultDrew);

		Rig old(QuickTime::kVersion3_0, oneDescription(), samplesOf(sample), 0, 0);
		TS_ASSERT_EQUALS(old.seekTo(0), -1);
		TS_ASSERT(!(old._result & QuickTimeModern::kResultDrew));
	}

	// The text before

	void test_the_text_before_a_continuous_scroll_is_still_on_its_way_out() {
		using namespace QuickTimeModernTextTest;
		DescSpec scroll;
		scroll.flags = QuickTimeModern::kTextScrollIn | QuickTimeModern::kTextContinuousScroll;
		scroll.justification = QuickTimeModern::kTextJustifyLeft;
		scroll.background = TextColor(0, 0, 0xFFFF);
		Common::Array<DescSpec> descriptions;
		DescSpec plain;
		plain.justification = QuickTimeModern::kTextJustifyLeft;
		plain.background = TextColor(0, 0, 0xFFFF);
		descriptions.push_back(plain);
		descriptions.push_back(scroll);

		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(sampleOf("BEFORE"), 1200, true, 1));
		samples.push_back(SampleSpec(sampleOf("A\rB"), 2400, true, 2));
		Rig rig(QuickTime::kVersion3_0, descriptions, samples, 160, 48, 32, &_fonts);

		// The text of the second sample comes up from below: 47 pixels down 100 ticks after it
		// starts, so that the box above it is empty. The first text is one line, 10 high, and is
		// above it
		rig.seekTo(1300);
		TS_ASSERT_EQUALS((int16)rig.state().scrollVertical, 48 + 100 * (28 - 48) / 2399);
		TS_ASSERT_EQUALS(rig.state().historyCount, 1u);
		const uint32 ink = rig.pixelOf(TextColor(0, 0, 0));
		const int y = (int16)rig.state().scrollVertical - 10;
		TS_ASSERT_EQUALS(rig.pixel(1, y + 1), ink);

		// A first sample that scrolls out by itself is not drawn again
		DescSpec leaves = plain;
		leaves.flags = QuickTimeModern::kTextScrollOut;
		Common::Array<DescSpec> others;
		others.push_back(leaves);
		others.push_back(scroll);
		Rig leaving(QuickTime::kVersion3_0, others, samples, 160, 48, 32, &_fonts);
		leaving.seekTo(1300);
		TS_ASSERT_EQUALS(leaving.state().historyCount, 0u);
	}

	// The box

	void test_a_box_of_the_sample_keeps_the_text_inside_it() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0, 0, 0xFFFF);
		spec.color = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec),
			samplesOf(SampleSpec(sampleOf("MMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMMM\rMMMMMMMMMMMMMMMMMMMMMMMM\rMMMMMMMMMMMMMMMM", boxAtom(10, 20, 30, 100)),
				600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.state().textBounds, Common::Rect(20, 10, 100, 30));
		const uint32 background = rig.pixelOf(spec.background);
		// The whole track is filled, the text is in the box only
		TS_ASSERT_EQUALS(rig.pixel(0, 0), background);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 0, 160, 10), background), 0u);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 30, 160, 48), background), 0u);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 10, 20, 30), background), 0u);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(100, 10, 160, 30), background), 0u);
		TS_ASSERT(pixelsOtherThan(rig, Common::Rect(20, 10, 100, 30), background) > 100);
	}

	void test_a_box_of_the_description_with_no_size_is_the_whole_track() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.right = 0;
		spec.bottom = 0;
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X"), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.state().textBounds, Common::Rect(0, 0, 160, 48));
	}

	void test_a_track_that_shrinks_to_its_box_fills_only_the_box_and_hides_nothing_around_it() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextClipToTextBox | QuickTimeModern::kTextShrinkBoxToFit;
		spec.background = TextColor(0x4000, 0x8000, 0xC000);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X", boxAtom(10, 20, 30, 100)), 600)), 160, 48, 32, &_fonts);
		rig.host._compositor.surface().fillRect(Common::Rect(160, 120), 0xFF336699);
		rig.seekTo(0);

		const uint32 fill = rig.pixelOf(spec.background);
		TS_ASSERT_EQUALS(rig.pixel(50, 25), fill);
		TS_ASSERT_EQUALS(rig.pixel(20, 10), fill);
		TS_ASSERT_EQUALS(rig.pixel(99, 29), fill);
		// The rest of the track is what was there
		TS_ASSERT_EQUALS(rig.pixel(19, 25), 0xFF336699u);
		TS_ASSERT_EQUALS(rig.pixel(100, 25), 0xFF336699u);
		TS_ASSERT_EQUALS(rig.pixel(50, 9), 0xFF336699u);
		TS_ASSERT_EQUALS(rig.pixel(50, 30), 0xFF336699u);
		TS_ASSERT_EQUALS(rig.pixel(0, 47), 0xFF336699u);

		bool opaque = true;
		bool composes = false;
		rig.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(!opaque);
	}

	void test_a_box_that_clips_without_shrinking_leaves_the_track_filled() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextClipToTextBox;
		spec.background = TextColor(0x4000, 0x8000, 0xC000);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X", boxAtom(10, 20, 30, 100)), 600)), 160, 48, 32, &_fonts);
		rig.host._compositor.surface().fillRect(Common::Rect(160, 120), 0xFF336699);
		rig.seekTo(0);

		const uint32 fill = rig.pixelOf(spec.background);
		TS_ASSERT_EQUALS(rig.pixel(0, 0), fill);
		TS_ASSERT_EQUALS(rig.pixel(159, 47), fill);
		TS_ASSERT_EQUALS(rig.pixel(19, 25), fill);

		bool opaque = false;
		bool composes = true;
		rig.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(opaque);
	}

	void test_a_text_that_is_not_to_be_displayed_fills_its_track_and_writes_nothing() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextDontDisplay;
		spec.background = TextColor(0x4000, 0x8000, 0xC000);
		spec.color = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("MMMM"), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 0, 160, 48), rig.pixelOf(spec.background)), 0u);

		// Keyed, there is nothing to key: the movie shows through
		DescSpec keyed = spec;
		keyed.flags = QuickTimeModern::kTextDontDisplay | QuickTimeModern::kTextKeyedText;
		Rig behind(QuickTime::kVersion3_0, oneDescription(keyed), samplesOf(SampleSpec(sampleOf("MMMM"), 600)), 160, 48, 32, &_fonts);
		behind.host._compositor.surface().fillRect(Common::Rect(160, 120), 0xFF336699);
		behind.seekTo(0);
		TS_ASSERT_EQUALS(pixelsOtherThan(behind, Common::Rect(0, 0, 160, 48), 0xFF336699u), 0u);
	}

	// The shadow

	void test_a_shadow_is_a_grey_copy_of_the_text_behind_it() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextDropShadow;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		spec.color = TextColor(0, 0, 0);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("M", shadowAtoms(2, 3, 127)), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.state().shadowVertical, 2);
		TS_ASSERT_EQUALS(rig.state().shadowHorizontal, 3);
		// The letter is a block at 0..4 by 0..7 and its shadow the same block at 3..7 by 2..9
		TS_ASSERT_EQUALS(rig.pixel(1, 1), rig.pixelOf(TextColor(0, 0, 0)));
		TS_ASSERT_EQUALS(rig.pixel(7, 9), rig.pixelOf(TextColor(0x80FF, 0x80FF, 0x80FF)));
		TS_ASSERT_EQUALS(rig.pixel(5, 5), rig.pixelOf(TextColor(0x80FF, 0x80FF, 0x80FF)));
		TS_ASSERT_EQUALS(rig.pixel(8, 9), rig.pixelOf(spec.background));
	}

	// The highlight

	void test_a_karaoke_that_continues_is_highlighted_from_the_first_character() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextContinuousKaraoke;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABCDEFGH", highlightAtom(5, 7)), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		// The cells from the character 0 to 7 are painted, a pixel more on each side
		const uint32 highlight = rig.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF));
		TS_ASSERT_EQUALS(rig.pixel(5, 9), highlight);
		TS_ASSERT_EQUALS(rig.pixel(40, 9), highlight);
		TS_ASSERT_EQUALS(rig.pixel(42, 9), highlight);
		TS_ASSERT_EQUALS(rig.pixel(43, 9), rig.pixelOf(spec.background));
		TS_ASSERT_EQUALS(rig.state().highlightStart, 5);
	}

	void test_a_highlight_that_inverts_turns_the_colours_round() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextInverseHighlight;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC", highlightAtom(1, 2)), 600)), 160, 48, 32, &_fonts);
		rig.seekTo(0);

		// The cell of the character 1 is black where there is no letter and white where the letter
		// is
		TS_ASSERT_EQUALS(rig.pixel(11, 9), rig.pixelOf(TextColor(0, 0, 0)));
		TS_ASSERT_EQUALS(rig.pixel(7, 2), rig.pixelOf(TextColor(0xFFFF, 0xFFFF, 0xFFFF)));
		TS_ASSERT_EQUALS(rig.pixel(2, 2), rig.pixelOf(TextColor(0, 0, 0)));
	}

	// The graphics mode

	void test_a_track_whose_graphics_mode_keys_a_colour_leaves_that_colour_out() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0, 0, 0);
		spec.color = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("M"), 600)), 160, 48, 32, &_fonts);
		QuickTimeModern::GraphicsMode mode;
		mode.mode = QuickTimeModern::kModeTransparent;
		rig.host.setMode(mode);
		rig.host._compositor.surface().fillRect(Common::Rect(160, 120), 0x00336699);
		rig.handler->graphicsModeChanged();
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.pixel(100, 30), 0x00336699u);
		TS_ASSERT_EQUALS(rig.pixel(1, 1), rig.pixelOf(spec.color));
	}

	// Damaged samples

	// A sample with an atom of every kind that the handler reads
	static QuickTimeTestAtoms::Bytes richSample() {
		using namespace QuickTimeModernTextTest;
		Common::Array<QuickTimeModern::TextStyle> runs;
		QuickTimeModern::TextStyle run;
		run.size = 12;
		runs.push_back(run);
		run.startChar = 4;
		run.size = 20;
		run.face = QuickTimeModern::kFaceBold;
		runs.push_back(run);

		Common::Array<KaraokeStep> steps;
		KaraokeStep step = {300, 0, 3};
		steps.push_back(step);
		step.endTime = 900;
		step.start = 4;
		step.end = 9;
		steps.push_back(step);

		Bytes atoms = styleAtom(runs);
		atoms = QuickTimeTestAtoms::join(atoms, boxAtom(2, 4, 40, 150));
		atoms = QuickTimeTestAtoms::join(atoms, highlightAtom(1, 6));
		atoms = QuickTimeTestAtoms::join(atoms, highlightColorAtom(1, 2, 3));
		atoms = QuickTimeTestAtoms::join(atoms, delayAtom(300));
		atoms = QuickTimeTestAtoms::join(atoms, shadowAtoms(2, 2, 100));
		atoms = QuickTimeTestAtoms::join(atoms, karaokeAtom(steps));
		atoms = QuickTimeTestAtoms::join(atoms, atomOf("ftab", Writer().u16(1).pascal("Geneva", 7).data()));
		atoms = QuickTimeTestAtoms::join(atoms, atomOf("wtxt", hyperTextContainer(linksOf(link(1, 5, MKTAG('c', 'l', 'i', 'k'))))));
		atoms = QuickTimeTestAtoms::join(atoms, atomOf("orig", Writer().u32(0x500).u8('A').u8('B').data()));
		return sampleOf("SOME TEXT TO SHOW\rAND MORE", atoms);
	}

	void test_damaged_samples_and_descriptions_never_stop_the_handler() {
		using namespace QuickTimeModernTextTest;
		const Bytes good = richSample();
		uint32 seed = 12345;
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int round = 0; round < 120; round++) {
			Bytes bytes = good;
			seed = seed * 1664525u + 1013904223u;
			const uint flips = 1 + (seed >> 24) % 6;
			for (uint i = 0; i < flips; i++) {
				seed = seed * 1664525u + 1013904223u;
				bytes[(seed >> 8) % bytes.size()] = (byte)(seed >> 3);
			}

			seed = seed * 1664525u + 1013904223u;
			if ((seed >> 20) % 4 == 0)
				bytes.resize(1 + (seed >> 8) % bytes.size());

			// The flags of the description are any number as well
			DescSpec spec;
			seed = seed * 1664525u + 1013904223u;
			spec.flags = seed;
			spec.justification = (int16)(seed >> 16) % 4 - 2;
			if ((seed >> 30) == 0)
				spec.flags &= 0x7FFFF;

			Rig rig(versions[round % 3], oneDescription(spec), samplesOf(SampleSpec(bytes, 2400)), 160, 48, 32, &_fonts);
			rig.seekTo(0);
			rig.play();
			rig.task(500);
			rig.task(1500);
			rig.task(2300);
			rig.seekTo(100);
			TS_ASSERT(rig.state().sampleNumber >= -1);
		}
	}

	void test_a_description_of_any_size_is_read_without_stopping() {
		using namespace QuickTimeModernTextTest;
		// A track that is very large is not drawn, a track of one pixel is; a box that is upside
		// down or empty is a box
		DescSpec spec;
		spec.top = 30;
		spec.bottom = 10;
		spec.left = 90;
		spec.right = 20;
		Rig upside(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("TEXT"), 600)), 160, 48, 32, &_fonts);
		TS_ASSERT_EQUALS(upside.seekTo(0), QuickTime::kNoErr);

		Rig huge(QuickTime::kVersion3_0, oneDescription(), samplesOf(SampleSpec(sampleOf("TEXT"), 600)), 30000, 30000, 32, &_fonts);
		TS_ASSERT_EQUALS(huge.seekTo(0), QuickTime::kNoErr);
		TS_ASSERT(!(huge._result & QuickTimeModern::kResultDrew));

		Rig tiny(QuickTime::kVersion3_0, oneDescription(), samplesOf(SampleSpec(sampleOf("TEXT"), 600)), 1, 1, 32, &_fonts);
		TS_ASSERT_EQUALS(tiny.seekTo(0), QuickTime::kNoErr);
		TS_ASSERT(tiny._result & QuickTimeModern::kResultDrew);
	}

	void test_an_indexed_display_gets_the_colours_of_its_palette_that_are_the_nearest() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.background = TextColor(0xFFFF, 0x2000, 0x2000);
		spec.color = TextColor(0, 0xFFFF, 0);
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("M"), 600)), 160, 48, 8, &_fonts);
		rig.seekTo(0);

		const byte *palette = rig.host._compositor.palette();
		TS_ASSERT(palette != nullptr);
		if (!palette)
			return;

		// The index of the palette that is the nearest to a colour
		const TextColor wanted[2] = {spec.background, spec.color};
		uint32 expected[2] = {0, 0};
		for (int c = 0; c < 2; c++) {
			uint32 best = 0xFFFFFFFFu;
			for (uint i = 0; i < 256; i++) {
				const int dr = (wanted[c].red >> 8) - palette[i * 3];
				const int dg = (wanted[c].green >> 8) - palette[i * 3 + 1];
				const int db = (wanted[c].blue >> 8) - palette[i * 3 + 2];
				const uint32 distance = (uint32)(dr * dr + dg * dg + db * db);
				if (distance < best) {
					best = distance;
					expected[c] = i;
				}
			}
		}

		// The background fills the track and the letter is a block of the colour of the text
		const uint32 background = rig.pixel(100, 40);
		const uint32 letter = rig.pixel(1, 1);
		TS_ASSERT_EQUALS(rig.pixel(159, 47), background);
		TS_ASSERT_EQUALS(rig.pixel(0, 47), background);
		TS_ASSERT_EQUALS(letter == background, false);
		// The colours that the palette makes of them are as near to the wanted ones as any colour
		// of the palette
		for (int c = 0; c < 2; c++) {
			const uint32 got = c == 0 ? background : letter;
			const int dr = (wanted[c].red >> 8) - palette[got * 3];
			const int dg = (wanted[c].green >> 8) - palette[got * 3 + 1];
			const int db = (wanted[c].blue >> 8) - palette[got * 3 + 2];
			const int ex = (wanted[c].red >> 8) - palette[expected[c] * 3];
			const int ey = (wanted[c].green >> 8) - palette[expected[c] * 3 + 1];
			const int ez = (wanted[c].blue >> 8) - palette[expected[c] * 3 + 2];
			TS_ASSERT_EQUALS(dr * dr + dg * dg + db * db, ex * ex + ey * ey + ez * ez);
		}
	}

	// The picture at another depth

	void test_the_picture_of_a_text_is_the_same_at_15_bits() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.background = TextColor(0x8000, 0x4000, 0x2000);
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X"), 600)), 160, 48, 15, &_fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.pixel(0, 0), rig.pixelOf(spec.background));
		TS_ASSERT_EQUALS(rig.pixel(159, 47), rig.pixelOf(spec.background));
	}
};
