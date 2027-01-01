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

#include "test/video/quicktime/modern_text_support.h"
#include "video/quicktime/modern/text_sample.h"
#include "video/quicktime/modern/text_scroll.h"

// The description and the samples of a text track as the atoms of a file give them, and the two
// small functions that depend on nothing else: the step of a karaoke at a time and the position of
// scrolling text. The bytes are written by the tests; what they must read as comes from the fields
// of the formats of the original, with the numbers that it narrows to 16 bits.

class QuickTimeModernTextSampleTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModern::TextSample TextSample;

	static TextSample parse(const Common::Array<byte> &bytes, bool hyper = true, bool orig = true, int16 shadow = 1) {
		TextSample sample;
		TS_ASSERT(sample.parse(bytes, MKTAG('t', 'e', 'x', 't'), hyper, orig, shadow));
		return sample;
	}

public:
	// The description

	void test_a_description_reads_its_fields() {
		DescSpec spec;
		spec.flags = 0x1234;
		spec.justification = -2;
		spec.background = QuickTimeModern::TextColor(1, 2, 3);
		spec.top = 5;
		spec.left = 6;
		spec.bottom = 7;
		spec.right = 8;
		spec.font = 3;
		spec.face = 5;
		spec.size = 14;
		spec.color = QuickTimeModern::TextColor(9, 10, 11);
		spec.fontName = "Geneva";

		QuickTimeModern::TextDescription description;
		TS_ASSERT(description.parse(spec.make()));
		TS_ASSERT_EQUALS(description.displayFlags, 0x1234u);
		TS_ASSERT_EQUALS(description.justification, -2);
		TS_ASSERT(description.background == QuickTimeModern::TextColor(1, 2, 3));
		TS_ASSERT_EQUALS(description.defaultBox, Common::Rect(6, 5, 8, 7));
		TS_ASSERT_EQUALS(description.defaultStyle.font, 3);
		TS_ASSERT_EQUALS(description.defaultStyle.face, 5);
		TS_ASSERT_EQUALS(description.defaultStyle.size, 14);
		TS_ASSERT_EQUALS(description.defaultStyle.height, 18);
		TS_ASSERT_EQUALS(description.defaultStyle.ascent, 14);
		TS_ASSERT(description.defaultStyle.color == QuickTimeModern::TextColor(9, 10, 11));
		TS_ASSERT_EQUALS(description.fontName, "Geneva");
	}

	void test_a_description_without_a_name_has_none() {
		QuickTimeModern::TextDescription description;
		TS_ASSERT(description.parse(DescSpec().make()));
		TS_ASSERT(description.fontName.empty());
	}

	void test_a_description_of_another_format_is_refused() {
		QuickTime::SampleDescription other = DescSpec().make();
		other.format = MKTAG('v', 'i', 'd', 'e');
		QuickTimeModern::TextDescription description;
		TS_ASSERT(!description.parse(other));
	}

	void test_a_short_description_reads_zeros_for_what_it_lacks() {
		QuickTime::SampleDescription shortOne = DescSpec().make();
		shortOne.data.resize(20);
		QuickTimeModern::TextDescription description;
		TS_ASSERT(description.parse(shortOne));
		TS_ASSERT_EQUALS(description.displayFlags, 0u);
		TS_ASSERT_EQUALS(description.defaultStyle.size, 0);
	}

	void test_the_flags_of_a_description_tell_the_scroll() {
		QuickTimeModern::TextDescription description;
		description.displayFlags = QuickTimeModern::kTextScrollIn;
		TS_ASSERT(description.scrollsVertically());
		TS_ASSERT(!description.scrollsSideways());

		description.displayFlags = QuickTimeModern::kTextScrollOut | QuickTimeModern::kTextHorizontalScroll;
		TS_ASSERT(!description.scrollsVertically());
		TS_ASSERT(description.scrollsSideways());

		// The direction alone is not a scroll
		description.displayFlags = QuickTimeModern::kTextHorizontalScroll | QuickTimeModern::kTextReverseScroll;
		TS_ASSERT(!description.scrolls());
	}

	// The sample

	void test_a_sample_is_its_text_when_it_has_no_atoms() {
		const TextSample sample = parse(QuickTimeModernTextTest::sampleOf("Hello"));
		TS_ASSERT_EQUALS(sample.text.size(), 5u);
		TS_ASSERT_EQUALS(sample.textUnicode(), Common::U32String("Hello"));
		TS_ASSERT_EQUALS(sample.highlightStart, -1);
		TS_ASSERT_EQUALS(sample.highlightEnd, -1);
		TS_ASSERT(!sample.hasHighlightColor);
		TS_ASSERT(!sample.hasKaraoke);
		TS_ASSERT(!sample.hasTextBox);
		TS_ASSERT_EQUALS(sample.scrollDelay, 0u);
		TS_ASSERT_EQUALS(sample.shadowTranslucency, 127);
	}

	void test_the_atoms_after_the_text_are_read() {
		Common::Array<QuickTimeModern::TextStyle> runs;
		QuickTimeModern::TextStyle run;
		run.startChar = 0;
		run.font = 3;
		run.size = 12;
		runs.push_back(run);
		run.startChar = 2;
		run.face = 1;
		run.size = 18;
		run.color = QuickTimeModern::TextColor(0xFFFF, 0, 0);
		runs.push_back(run);

		using namespace QuickTimeModernTextTest;
		Bytes atoms = delayAtom(1200);
		atoms = QuickTimeTestAtoms::join(atoms, boxAtom(1, 2, 30, 40));
		atoms = QuickTimeTestAtoms::join(atoms, highlightColorAtom(1, 2, 3));
		atoms = QuickTimeTestAtoms::join(atoms, shadowAtoms(4, 3, 200));
		atoms = QuickTimeTestAtoms::join(atoms, styleAtom(runs));
		atoms = QuickTimeTestAtoms::join(atoms, atomOf("encd", Writer().u32(0x500).data()));

		const TextSample sample = parse(sampleOf("Hello", atoms));
		TS_ASSERT_EQUALS(sample.scrollDelay, 1200u);
		TS_ASSERT(sample.hasTextBox);
		TS_ASSERT_EQUALS(sample.textBox, Common::Rect(2, 1, 40, 30));
		TS_ASSERT(sample.hasHighlightColor);
		TS_ASSERT(sample.highlightColor == QuickTimeModern::TextColor(1, 2, 3));
		TS_ASSERT_EQUALS(sample.shadowOffsetV, 4);
		TS_ASSERT_EQUALS(sample.shadowOffsetH, 3);
		TS_ASSERT_EQUALS(sample.shadowTranslucency, 200);
		TS_ASSERT_EQUALS(sample.encoding, 0x500u);
		TS_ASSERT_EQUALS(sample.styles.size(), 2u);
		TS_ASSERT_EQUALS(sample.styles[1].startChar, 2);
		TS_ASSERT_EQUALS(sample.styles[1].face, 1);
		TS_ASSERT_EQUALS(sample.styles[1].size, 18);
		TS_ASSERT(sample.styles[1].color == QuickTimeModern::TextColor(0xFFFF, 0, 0));
	}

	void test_the_shadow_of_a_sample_without_atoms_is_the_default_the_caller_gives() {
		const TextSample sample = parse(QuickTimeModernTextTest::sampleOf("x"), true, true, 3);
		TS_ASSERT_EQUALS(sample.shadowOffsetV, 3);
		TS_ASSERT_EQUALS(sample.shadowOffsetH, 3);
	}

	void test_the_numbers_of_a_highlight_are_cut_to_sixteen_bits() {
		using namespace QuickTimeModernTextTest;
		const TextSample sample = parse(sampleOf("abc", highlightAtom(0x00010005, (int32)0xFFFF8001)));
		TS_ASSERT_EQUALS(sample.highlightStart, 5);
		TS_ASSERT_EQUALS(sample.highlightEnd, -32767);
	}

	void test_an_atom_that_is_too_short_for_its_fields_is_not_read() {
		using namespace QuickTimeModernTextTest;
		const TextSample sample = parse(sampleOf("abc", atomOf("hlit", Writer().u32(1).data())));
		TS_ASSERT_EQUALS(sample.highlightStart, -1);
	}

	void test_the_atoms_end_at_a_size_that_is_not_one() {
		using namespace QuickTimeModernTextTest;
		Bytes atoms = delayAtom(7);
		// An atom of size 0 ends the list, as a size that is negative does
		atoms = QuickTimeTestAtoms::join(atoms, Writer().u32(0).tag("hlit").u32(0).u32(1).data());
		const TextSample sample = parse(sampleOf("abc", atoms));
		TS_ASSERT_EQUALS(sample.scrollDelay, 7u);
		TS_ASSERT_EQUALS(sample.highlightStart, -1);
	}

	void test_a_length_that_the_sample_cannot_hold_is_refused() {
		Common::Array<byte> bytes = QuickTimeModernTextTest::sampleOf("Hello");
		bytes.resize(4);
		TextSample sample;
		TS_ASSERT(!sample.parse(bytes, MKTAG('t', 'e', 'x', 't'), true, true, 1));
	}

	void test_a_sample_of_the_other_format_is_all_text() {
		Common::Array<byte> bytes;
		bytes.push_back('a');
		bytes.push_back('b');
		TextSample sample;
		TS_ASSERT(sample.parse(bytes, MKTAG('t', 'e', 'X', 't'), true, true, 1));
		TS_ASSERT_EQUALS(sample.textUnicode(), Common::U32String("ab"));
	}

	void test_a_sample_of_another_format_is_refused() {
		TextSample sample;
		TS_ASSERT(!sample.parse(QuickTimeModernTextTest::sampleOf("x"), MKTAG('v', 'i', 'd', 'e'), true, true, 1));
	}

	void test_the_table_of_fonts_gives_names_by_number() {
		using namespace QuickTimeModernTextTest;
		Writer table;
		table.u16(3).pascal("Geneva", 7).u16(21).pascal("Helvetica", 10);
		const TextSample sample = parse(sampleOf("x", atomOf("ftab", table.data())));
		TS_ASSERT_EQUALS(sample.fonts.size(), 2u);
		TS_ASSERT_EQUALS(sample.fonts[0].id, 3);
		TS_ASSERT_EQUALS(sample.fonts[0].name, "Geneva");
		TS_ASSERT_EQUALS(sample.fonts[1].id, 21);
		TS_ASSERT_EQUALS(sample.fonts[1].name, "Helvetica");
	}

	void test_the_original_text_replaces_the_text_where_the_release_reads_it() {
		using namespace QuickTimeModernTextTest;
		const Bytes original = atomOf("orig", Writer().u32(0x500).u8('W').u8('a').u8('s').data());
		const TextSample read = parse(sampleOf("xyz", original), true, true);
		TS_ASSERT(read.hasOriginal);
		TS_ASSERT_EQUALS(read.textUnicode(), Common::U32String("Was"));

		const TextSample ignored = parse(sampleOf("xyz", original), true, false);
		TS_ASSERT(!ignored.hasOriginal);
		TS_ASSERT_EQUALS(ignored.textUnicode(), Common::U32String("xyz"));
	}

	void test_the_links_of_a_hypertext_are_read_where_the_release_has_them() {
		using namespace QuickTimeModernTextTest;
		Common::Array<LinkSpec> specs;
		LinkSpec link;
		link.start = 2;
		link.end = 5;
		link.eventType = MKTAG('c', 'l', 'i', 'k');
		specs.push_back(link);
		link.start = 7;
		link.end = 9;
		link.eventType = 0;
		link.hasFace = true;
		link.face = 1;
		link.hasColor = true;
		link.color = QuickTimeModern::TextColor(1, 2, 3);
		specs.push_back(link);

		const Bytes atoms = atomOf("wtxt", hyperTextContainer(specs));
		const TextSample read = parse(sampleOf("0123456789", atoms), true, true);
		TS_ASSERT_EQUALS(read.links.size(), 2u);
		TS_ASSERT_EQUALS(read.links[0].start, 2);
		TS_ASSERT_EQUALS(read.links[0].end, 5);
		TS_ASSERT_EQUALS(read.links[0].events.size(), 1u);
		TS_ASSERT_EQUALS(read.links[0].events[0].type, MKTAG('c', 'l', 'i', 'k'));
		TS_ASSERT(!read.links[0].hasFace);
		TS_ASSERT(read.links[1].hasFace);
		TS_ASSERT_EQUALS(read.links[1].face, 1);
		TS_ASSERT(read.links[1].color == QuickTimeModern::TextColor(1, 2, 3));

		const TextSample ignored = parse(sampleOf("0123456789", atoms), false, true);
		TS_ASSERT(ignored.links.empty());
	}

	void test_a_karaoke_is_a_list_of_steps() {
		using namespace QuickTimeModernTextTest;
		Common::Array<KaraokeStep> steps;
		KaraokeStep step = {300, 0, 3};
		steps.push_back(step);
		step.endTime = 900;
		step.start = 4;
		step.end = 7;
		steps.push_back(step);

		const TextSample sample = parse(sampleOf("ONE TWO", karaokeAtom(steps)));
		TS_ASSERT(sample.hasKaraoke);
		TS_ASSERT_EQUALS(sample.karaoke.size(), 2u);
		TS_ASSERT_EQUALS(sample.karaoke[1].endTime, 900);
		TS_ASSERT_EQUALS(sample.karaoke[1].startChar, 4);
		TS_ASSERT_EQUALS(sample.karaoke[1].endChar, 7);
	}

	// The characters

	void test_the_text_of_the_macintosh_is_read_in_its_own_set() {
		Common::Array<byte> bytes;
		bytes.push_back('a');
		bytes.push_back(0x8A);
		TextSample sample = parse(QuickTimeModernTextTest::sampleOf("a?"));
		sample.text = bytes;
		TS_ASSERT_EQUALS(sample.textUnicode().size(), 2u);
		TS_ASSERT_EQUALS(sample.textUnicode()[1], 0x00E4u);
	}

	void test_the_text_of_the_windows_is_read_in_its_own_set() {
		using namespace QuickTimeModernTextTest;
		const Bytes original = atomOf("orig", Writer().u32(0x500).u8('a').u8(0xE4).data());
		const TextSample sample = parse(sampleOf("xx", original));
		TS_ASSERT_EQUALS(sample.textUnicode()[1], 0x00E4u);
	}

	void test_unicode_text_may_start_with_a_mark_of_the_order() {
		using namespace QuickTimeModernTextTest;
		TextSample big = parse(sampleOf("xx", atomOf("encd", Writer().u32(0x100).data())));
		big.text.clear();
		big.text.push_back(0xFE);
		big.text.push_back(0xFF);
		big.text.push_back(0x00);
		big.text.push_back('A');
		TS_ASSERT_EQUALS(big.textUnicode(), Common::U32String("A"));

		TextSample little = parse(sampleOf("xx", atomOf("encd", Writer().u32(0x100).data())));
		little.text.clear();
		little.text.push_back(0xFF);
		little.text.push_back(0xFE);
		little.text.push_back('B');
		little.text.push_back(0x00);
		TS_ASSERT_EQUALS(little.textUnicode(), Common::U32String("B"));
	}

	// The karaoke steps

	void test_a_karaoke_is_at_the_first_step_that_does_not_end_before_the_time() {
		Common::Array<QuickTimeModern::KaraokeEntry> entries;
		const int32 ends[] = {0, 300, 900, 1500};
		for (int i = 0; i < 4; i++) {
			QuickTimeModern::KaraokeEntry entry;
			entry.endTime = ends[i];
			entries.push_back(entry);
		}

		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 0), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 1), 1);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 300), 1);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 301), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 900), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 901), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 1500), 3);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 1501), 4);
	}

	void test_a_karaoke_has_no_step_after_the_end_of_the_last_one() {
		Common::Array<QuickTimeModern::KaraokeEntry> entries;
		QuickTimeModern::KaraokeEntry entry;
		entry.endTime = 100;
		entries.push_back(entry);
		entry.endTime = 200;
		entries.push_back(entry);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 5000), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 201), 2);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, 200), 1);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(entries, -5), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::karaokeStepAt(Common::Array<QuickTimeModern::KaraokeEntry>(), 10), -1);
	}

	// The scroll

	static QuickTimeModern::TextScrollInput scrollOf(uint32 flags, QuickTime::TimeValue elapsed, int32 box, int32 extent, QuickTime::TimeValue duration = 2400,
			QuickTime::TimeValue delay = 0) {
		QuickTimeModern::TextScrollInput input;
		input.displayFlags = flags;
		input.sideways = (flags & QuickTimeModern::kTextHorizontalScroll) != 0;
		input.reverse = (flags & QuickTimeModern::kTextReverseScroll) != 0;
		input.continuous = (flags & QuickTimeModern::kTextContinuousScroll) != 0;
		input.justification = QuickTimeModern::kTextJustifyCenter;
		input.elapsed = elapsed;
		input.sampleDuration = duration;
		input.delay = delay;
		input.visibleExtent = box;
		input.textExtent = extent;
		return input;
	}

	void test_a_text_that_does_not_scroll_stays_at_the_top() {
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0, 500, 48, 128)), 0);
	}

	void test_a_vertical_scroll_in_goes_from_below_the_box_to_the_last_line() {
		// The span is the duration less one: 2399, and the text goes from 48 to 48 - 128 = -80
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 0, 48, 128)), 48);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 300, 48, 128)), 32);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 600, 48, 128)), 16);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 1200, 48, 128)), -16);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 2300, 48, 128)), -74);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 2399, 48, 128)), -80);
	}

	void test_a_short_text_that_scrolls_in_stops_at_the_top_of_the_box() {
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 2399, 48, 16)), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 0, 48, 16)), 48);
	}

	void test_a_continuous_scroll_in_goes_on_to_the_last_line_whatever_the_size() {
		// A text that is shorter than the box ends with its last line at the bottom
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20 | 0x200, 2399, 48, 16)), 32);
	}

	void test_a_reversed_scroll_in_comes_from_above() {
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20 | 0x100, 0, 48, 128)), -128);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20 | 0x100, 2399, 48, 128)), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20 | 0x100 | 0x200, 2399, 48, 128)), 0);
	}

	void test_a_scroll_out_leaves_the_box_after_the_delay() {
		// Out starts where the text is (0) and ends above the box, and waits for the delay first
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x40, 0, 48, 128, 2400, 600)), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x40, 600, 48, 128, 2400, 600)), 0);
		// 1799 ticks remain: 1200 after the delay is two thirds of the way, 0 - 128 * 1200 / 1799 =
		// -85
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x40, 1800, 48, 128, 2400, 600)), -85);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x40, 2399, 48, 128, 2400, 600)), -128);
	}

	void test_a_scroll_in_and_out_goes_through_the_box() {
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x60, 0, 48, 128)), 48);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x60, 2399, 48, 128)), -128);
	}

	void test_the_delay_holds_a_scroll_in_still_until_it_is_over() {
		// The text waits at the end of its way in (what the delay holds) for 600 ticks
		const int32 end = -80;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 1799, 48, 128, 2400, 600)), end);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 2399, 48, 128, 2400, 600)), end);
	}

	void test_a_delay_that_is_longer_than_the_sample_leaves_nothing_to_scroll() {
		// A span of 0 or less: the end of the way for the scrolls that end somewhere, the start for
		// the others
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x20, 100, 48, 128, 2400, 5000)), -80);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x40, 100, 48, 128, 2400, 5000)), 0);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(scrollOf(0x60, 100, 48, 128, 2400, 5000)), 48 + (-128 - 48) / 2);
	}

	void test_a_sideways_scroll_in_of_centered_text_stops_in_the_middle() {
		// A sideways scroll goes from the first place to the last: 160 wide, text 100 wide, in from
		// the right to the middle (60 / 2)
		QuickTimeModern::TextScrollInput input = scrollOf(0x20 | 0x80, 0, 160, 100);
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), 160);
		input.elapsed = 2399;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), 30);
	}

	void test_a_sideways_scroll_in_of_text_at_the_left_stops_at_the_left_edge() {
		QuickTimeModern::TextScrollInput input = scrollOf(0x20 | 0x80, 2399, 160, 100);
		input.justification = QuickTimeModern::kTextJustifyLeft;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), 0);
		input.justification = QuickTimeModern::kTextJustifyLeftOrDefault;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), 0);

		// Right aligned text comes from the left and stops against the right edge
		input.justification = QuickTimeModern::kTextJustifyRight;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), 60);
		input.elapsed = 0;
		TS_ASSERT_EQUALS(QuickTimeModern::textScrollOffset(input), -100);
	}
};
