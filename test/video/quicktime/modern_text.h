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

// The text handler over a track of samples that the tests write: which sample is on show at a time,
// what is drawn and what is left alone, how the highlight and the karaoke follow the time, and what
// the flags of a description do to the picture. The sizes of the text depend on the fonts, so the
// tests that need them read them from the handler and check that the numbers are consistent.

class QuickTimeModernTextTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::HandlerRig Rig;
	typedef QuickTimeModern::TextColor TextColor;

	static const uint32 kOne = 0x10000;

	bool _systemInstalled;

	// Three samples of 2 seconds
	static Common::Array<SampleSpec> threeTexts() {
		using namespace QuickTimeModernTextTest;
		return samplesOf(SampleSpec(sampleOf("HELLO"), 1200), SampleSpec(sampleOf("SECOND SAMPLE"), 1200), SampleSpec(sampleOf("THIRD"), 1200));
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
	QuickTimeModernTextTestSuite() : _systemInstalled(false) {}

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

	// The sample on show

	void test_the_sample_of_the_time_is_on_show() {
		Rig rig(QuickTime::kVersion3_0, QuickTimeModernTextTest::oneDescription(), threeTexts());
		TS_ASSERT_EQUALS(rig.seekTo(0), QuickTime::kNoErr);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 0);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 0);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.handler->text(), Common::U32String("HELLO"));

		rig.seekTo(1500);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 1);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 1200);
		TS_ASSERT_EQUALS(rig.handler->text(), Common::U32String("SECOND SAMPLE"));

		rig.seekTo(3599);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 2);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 2400);
	}

	void test_a_playing_text_is_drawn_when_the_sample_changes_and_not_before() {
		Rig rig(QuickTime::kVersion3_0, QuickTimeModernTextTest::oneDescription(), threeTexts());
		rig.seekTo(0);
		rig.play();

		rig.task(100);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		rig.task(1199);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));

		rig.task(1200);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 1);

		rig.task(1300);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
	}

	void test_a_stopped_movie_draws_when_it_is_forced_only() {
		Rig rig(QuickTime::kVersion3_0, QuickTimeModernTextTest::oneDescription(), threeTexts());
		rig.seekTo(0);

		rig.task(100, QuickTimeModern::kTaskForce);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
	}

	void test_a_task_that_only_asks_whether_a_frame_is_due_draws_nothing() {
		Rig rig(QuickTime::kVersion3_0, QuickTimeModernTextTest::oneDescription(), threeTexts());
		rig.seekTo(0);
		rig.play();

		rig.task(1300, QuickTimeModern::kTaskReportOnly);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDue);
		TS_ASSERT(!(rig._result & QuickTimeModern::kResultDrew));
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 0);
	}

	// The picture

	void test_the_track_is_filled_with_the_background_and_nothing_else_is_touched() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.background = TextColor(0x1234, 0x5678, 0x9ABC);
		spec.right = 160;
		spec.bottom = 48;

		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X"), 600)));
		rig.host._compositor.surface().fillRect(Common::Rect(160, 120), 0x00445566);
		rig.seekTo(0);

		const uint32 background = rig.pixelOf(spec.background);
		// The four corners of the track are in the background colour, whatever the text is
		TS_ASSERT_EQUALS(rig.pixel(0, 0), background);
		TS_ASSERT_EQUALS(rig.pixel(159, 0), background);
		TS_ASSERT_EQUALS(rig.pixel(0, 47), background);
		TS_ASSERT_EQUALS(rig.pixel(159, 47), background);

		// Below the track the picture is as it was
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 48, 160, 120), 0x00445566), 0u);
	}

	void test_the_text_is_written_in_the_colour_of_its_style() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.background = TextColor(0, 0, 0);
		spec.color = TextColor(0xFFFF, 0xFFFF, 0);

		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("MMMM"), 600)));
		rig.seekTo(0);

		// Every pixel is the background or the colour of the text
		const uint32 background = rig.pixelOf(spec.background);
		const uint32 ink = rig.pixelOf(spec.color);
		uint inked = 0;
		for (int y = 0; y < 48; y++) {
			for (int x = 0; x < 160; x++) {
				const uint32 pixel = rig.pixel(x, y);
				TS_ASSERT(pixel == background || pixel == ink);
				if (pixel == ink)
					inked++;
			}
		}

		TS_ASSERT(inked > 0);
	}

	void test_a_description_that_does_not_display_fills_the_box_and_writes_nothing() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextDontDisplay;
		spec.background = TextColor(0, 0xFFFF, 0);

		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("MMMM"), 600)));
		rig.seekTo(0);
		TS_ASSERT_EQUALS(pixelsOtherThan(rig, Common::Rect(0, 0, 160, 48), rig.pixelOf(spec.background)), 0u);
	}

	void test_keyed_text_leaves_what_is_behind_it() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextKeyedText;
		spec.background = TextColor(0, 0, 0);
		spec.color = TextColor(0xFFFF, 0xFFFF, 0xFFFF);

		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("MMMM"), 600)));
		rig.host._compositor.surface().fillRect(Common::Rect(160, 120), 0x00336699);
		rig.seekTo(0);

		// The corners keep the picture and the characters are white
		TS_ASSERT_EQUALS(rig.pixel(0, 0), 0x00336699u);
		TS_ASSERT_EQUALS(rig.pixel(159, 47), 0x00336699u);
		TS_ASSERT(pixelsOtherThan(rig, Common::Rect(0, 0, 160, 48), 0x00336699) > 0);
		const uint32 white = rig.pixelOf(spec.color);
		for (int y = 0; y < 48; y++) {
			for (int x = 0; x < 160; x++) {
				const uint32 pixel = rig.pixel(x, y);
				TS_ASSERT(pixel == 0x00336699u || pixel == white);
			}
		}
	}

	void test_the_pictures_of_a_text_hide_what_is_below_unless_it_is_keyed_or_has_a_shadow() {
		using namespace QuickTimeModernTextTest;
		static const uint32 flags[] = {0, QuickTimeModern::kTextDropShadow, QuickTimeModern::kTextAntiAlias, QuickTimeModern::kTextKeyedText,
			QuickTimeModern::kTextClipToTextBox};
		static const bool opaque[] = {true, false, false, false, true};
		for (int i = 0; i < 5; i++) {
			DescSpec spec;
			spec.flags = flags[i];
			Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("X"), 600)));
			rig.seekTo(0);

			bool isOpaque = true;
			bool composes = false;
			rig.handler->getTrackOpaque(isOpaque, composes);
			TSM_ASSERT_EQUALS(Common::String::format("flags 0x%x", flags[i]).c_str(), isOpaque, opaque[i]);
			TS_ASSERT(!composes);
		}
	}

	void test_the_opacity_is_known_before_the_first_task_from_the_sample_at_the_time_of_the_movie() {
		using namespace QuickTimeModernTextTest;
		DescSpec plain;
		DescSpec keyed;
		keyed.flags = QuickTimeModern::kTextKeyedText;
		Common::Array<DescSpec> descriptions;
		descriptions.push_back(plain);
		descriptions.push_back(keyed);

		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(sampleOf("ONE"), 600, true, 1));
		samples.push_back(SampleSpec(sampleOf("TWO"), 600, true, 2));
		Rig rig(QuickTime::kVersion3_0, descriptions, samples);

		// Nothing has been tasked yet: the movie is at its start, where the text is plain
		bool opaque = false;
		bool composes = true;
		rig.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(opaque);
		TS_ASSERT(!composes);

		// The movie goes to the keyed text and asks before drawing
		rig.host._timeBase->setValue(700, rig.host.movieTimeScale());
		rig.handler->getTrackOpaque(opaque, composes);
		TS_ASSERT(!opaque);
	}

	// The scroll

	void test_a_text_that_scrolls_is_served_at_every_task_and_moves() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextScrollIn;
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("A\rB\rC\rD\rE\rF\rG\rH\rI\rJ"), 2400)));
		rig.seekTo(0);
		TS_ASSERT_EQUALS((int16)rig.state().scrollVertical, 48);
		TS_ASSERT(rig.state().scrollsVertically);
		TS_ASSERT_EQUALS(rig.state().sampleDuration, 2400);

		rig.play();
		int16 previous = 48;
		for (int t = 200; t < 2400; t += 200) {
			rig.task(t);
			TSM_ASSERT(Common::String::format("time %d", t).c_str(), rig._result & QuickTimeModern::kResultDrew);
			TS_ASSERT((int16)rig.state().scrollVertical < previous);
			previous = (int16)rig.state().scrollVertical;
		}

	}

	void test_the_scroll_the_handler_reports_is_the_function_of_its_sizes() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextScrollIn | QuickTimeModern::kTextScrollOut | QuickTimeModern::kTextReverseScroll;
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec), samplesOf(SampleSpec(sampleOf("A\rB\rC"), 1800)));
		for (int t = 0; t < 1800; t += 150) {
			rig.seekTo(t);
			QuickTimeModern::TextScrollInput input;
			input.displayFlags = spec.flags;
			input.reverse = true;
			input.elapsed = t;
			input.sampleDuration = rig.state().sampleDuration;
			input.visibleExtent = 48;
			input.textExtent = rig.state().textHeight;
			TSM_ASSERT_EQUALS(Common::String::format("time %d", t).c_str(), (int16)rig.state().scrollVertical, (int16)QuickTimeModern::textScrollOffset(input));
		}
	}

	void test_a_sideways_scroll_is_laid_out_without_wrapping() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec;
		spec.flags = QuickTimeModern::kTextScrollIn | QuickTimeModern::kTextHorizontalScroll;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		Rig rig(QuickTime::kVersion3_0, oneDescription(spec),
			samplesOf(SampleSpec(sampleOf("A LINE THAT IS FAR TOO LONG TO FIT IN A BOX OF ONE HUNDRED AND SIXTY PIXELS"), 1800)));
		rig.seekTo(0);
		TS_ASSERT(rig.state().scrollsSideways);
		TS_ASSERT_EQUALS(rig.handler->layout().lineCount(), 1u);
		TS_ASSERT(rig.state().textWidth > 160);
		TS_ASSERT_EQUALS((int16)rig.state().scrollHorizontal, 160);
		TS_ASSERT_EQUALS(rig.state().scrollVertical, 0);
	}

	// The highlight

	void test_a_highlight_sample_changes_the_highlight_of_the_text_before_it() {
		using namespace QuickTimeModernTextTest;
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(sampleOf("HIGHLIGHT THE WORDS", QuickTimeTestAtoms::join(highlightAtom(0, 9), highlightColorAtom(0xFFFF, 0, 0))), 1200));
		samples.push_back(SampleSpec(sampleOf("", highlightAtom(10, 15)), 600, false));
		samples.push_back(SampleSpec(sampleOf("", QuickTimeTestAtoms::join(highlightAtom(16, 19), highlightColorAtom(0, 0xFFFF, 0))), 600, false));
		samples.push_back(SampleSpec(sampleOf("SECOND TEXT", highlightAtom(3, 3)), 1200));

		Rig rig(QuickTime::kVersion3_0, oneDescription(), samples);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 0);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 0);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 9);
		TS_ASSERT(rig.state().hasHighlightColor);
		TS_ASSERT(rig.state().highlightColor == TextColor(0xFFFF, 0, 0));

		// The highlight sample goes on showing the text of the sample that it belongs to
		rig.seekTo(1300);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 1);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 0);
		TS_ASSERT_EQUALS(rig.handler->text(), Common::U32String("HIGHLIGHT THE WORDS"));
		TS_ASSERT_EQUALS(rig.state().highlightStart, 10);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 15);
		TS_ASSERT(!rig.state().hasHighlightColor);

		rig.seekTo(1900);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 2);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 0);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 16);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 19);
		TS_ASSERT(rig.state().highlightColor == TextColor(0, 0xFFFF, 0));

		rig.seekTo(2500);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 3);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 2400);
		TS_ASSERT_EQUALS(rig.handler->text(), Common::U32String("SECOND TEXT"));
		TS_ASSERT_EQUALS(rig.state().highlightStart, 3);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 3);
	}

	void test_a_playing_text_follows_the_highlight_samples_without_laying_the_text_out_again() {
		using namespace QuickTimeModernTextTest;
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(sampleOf("HIGHLIGHT THE WORDS", highlightAtom(0, 9)), 1200));
		samples.push_back(SampleSpec(sampleOf("", highlightAtom(10, 15)), 600, false));

		Rig rig(QuickTime::kVersion3_0, oneDescription(), samples);
		rig.seekTo(0);
		rig.play();
		rig.task(1200);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);
		TS_ASSERT_EQUALS(rig.state().sampleNumber, 1);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 10);
		TS_ASSERT_EQUALS(rig.state().sampleTime, 0);
	}

	// The karaoke

	void test_the_karaoke_goes_from_step_to_step_with_the_time() {
		using namespace QuickTimeModernTextTest;
		Common::Array<KaraokeStep> steps;
		KaraokeStep step = {300, 0, 3};
		steps.push_back(step);
		step.endTime = 900;
		step.start = 4;
		step.end = 7;
		steps.push_back(step);
		step.endTime = 1500;
		step.start = 8;
		step.end = 13;
		steps.push_back(step);

		Rig rig(QuickTime::kVersion3_0, oneDescription(), samplesOf(SampleSpec(sampleOf("ONE TWO THREE", karaokeAtom(steps)), 2400)));
		rig.seekTo(100);
		TS_ASSERT_EQUALS(rig.state().karaokeCount, 3);
		TS_ASSERT_EQUALS(rig.state().karaokeIndex, 0);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 0);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 3);

		rig.play();
		rig.task(301);
		TS_ASSERT_EQUALS(rig.state().karaokeIndex, 1);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 4);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 7);
		TS_ASSERT(rig._result & QuickTimeModern::kResultDrew);

		// A time inside the step changes nothing
		rig.task(600);
		TS_ASSERT_EQUALS(rig.state().karaokeIndex, 1);

		rig.task(1200);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 8);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 13);

		// After the last step there is nothing to highlight
		rig.task(2000);
		TS_ASSERT_EQUALS(rig.state().karaokeIndex, 3);
		TS_ASSERT_EQUALS(rig.state().highlightStart, 0);
		TS_ASSERT_EQUALS(rig.state().highlightEnd, 0);
	}

	void test_a_karaoke_starts_at_the_beginning_of_the_media_in_3_0_and_not_in_4_1_2() {
		using namespace QuickTimeModernTextTest;
		Common::Array<KaraokeStep> steps;
		KaraokeStep step = {300, 0, 3};
		steps.push_back(step);
		const Bytes atoms = QuickTimeTestAtoms::join(karaokeAtom(steps), highlightAtom(5, 6));

		Rig old(QuickTime::kVersion3_0, oneDescription(), samplesOf(SampleSpec(sampleOf("ONE TWO", atoms), 2400)));
		old.seekTo(0);
		TS_ASSERT_EQUALS(old.state().highlightStart, 0);
		TS_ASSERT_EQUALS(old.state().highlightEnd, 3);

		Rig later(QuickTime::kVersion4_12, oneDescription(), samplesOf(SampleSpec(sampleOf("ONE TWO", atoms), 2400)));
		later.seekTo(0);
		TS_ASSERT_EQUALS(later.state().highlightStart, 5);
		TS_ASSERT_EQUALS(later.state().highlightEnd, 6);

		// Anywhere else the two do the same
		later.seekTo(100);
		TS_ASSERT_EQUALS(later.state().highlightStart, 0);
		TS_ASSERT_EQUALS(later.state().highlightEnd, 3);
	}
};
