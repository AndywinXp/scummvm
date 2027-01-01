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
#include "video/quicktime/modern/text.h"

// The editor of a text that takes keys (5.02): what it shows when it is active. An active editor with nothing selected shows
// a caret, a column of pixels turned to the opposite colour that blinks, and with a selection the selected characters with the
// colours of the background and of the highlight swapped. An editor that is not active shows neither. The text is of squares
// of 6 by 10 pixels, five characters to a line.

class QuickTimeModernTextEditorTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::TextColor TextColor;
	typedef QuickTimeTestAtoms::Bytes Bytes;
	typedef QuickTimeModern::TextPropertyData Data;

	bool _systemInstalled;
	QuickTimeModernTextTest::BlockFontSource _fonts;

	static Bytes leaf(uint32 type, uint32 id, const Bytes &data) {
		return QuickTimeModernTextTest::qtAtom(type, id, data);
	}

	// The property atoms of a text track of 5.02 that has actions and takes keys
	static Bytes properties() {
		Common::Array<Bytes> children;
		children.push_back(leaf(105, 1, QuickTimeTestAtoms::Writer().u8(1).data()));
		children.push_back(leaf(MKTAG('k', 'e', 'd', 't'), 1, QuickTimeTestAtoms::Writer().u8(1).data()));
		return QuickTimeTestAtoms::join(QuickTimeTestAtoms::Writer().zeros(12).data(), QuickTimeModernTextTest::qtAtom(MKTAG('s', 'e', 'a', 'n'), 1, Bytes(), children));
	}

	struct Editor {
		QuickTimeModernTextTest::TextHost host;
		QuickTimeModern::TextHandlerComponent component;
		QuickTimeModern::TextMediaHandler *handler;
		uint32 lastResult;

		Editor(QuickTime::Version version, const QuickTimeModernTextTest::BlockFontSource &fonts, uint samples = 1) : host(version, 32), handler(nullptr), lastResult(0) {
			DescSpec spec;
			spec.justification = QuickTimeModern::kTextJustifyLeft;
			Common::Array<SampleSpec> list;
			for (uint i = 0; i < samples; i++)
				list.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("HELLO"), 600));

			host.build(QuickTimeModernTextTest::oneDescription(spec), list, 160, 48);
			host._track.media.propertyAtoms = properties();
			host._options.timeSource = &host._clock;
			component.setFontSource(&fonts);
			handler = static_cast<QuickTimeModern::TextMediaHandler *>(component.createHandler());
			handler->initialize(host, host.makeInit());
			handler->setActive(true);
		}

		~Editor() { delete handler; }

		void seekTo(QuickTime::TimeValue movieTime) {
			uint32 result = 0;
			handler->timeJumped();
			handler->preroll(movieTime, 0x10000);
			handler->task(0, movieTime, result);
			lastResult = result;
		}

		void task(QuickTime::TimeValue movieTime) {
			uint32 result = 0;
			handler->task(0, movieTime, result);
			lastResult = result;
		}

		uint32 pixel(int x, int y) const {
			const Graphics::ManagedSurface &surface = host._compositor.surface();
			return *(const uint32 *)surface.getBasePtr(x, y);
		}

		uint32 pixelOf(const TextColor &color) const {
			return host._compositor.surface().format.RGBToColor((byte)(color.red >> 8), (byte)(color.green >> 8), (byte)(color.blue >> 8));
		}

		void select(int32 start, int32 end) {
			Data data;
			data.start = start;
			data.end = end;
			TS_ASSERT_EQUALS(handler->setTextProperty(0, QuickTimeModern::kTextPropertySelection, data), 0);
		}
	};

	static const TextColor white() { return TextColor(0xFFFF, 0xFFFF, 0xFFFF); }
	static const TextColor black() { return TextColor(0, 0, 0); }

public:
	QuickTimeModernTextEditorTestSuite() : _systemInstalled(false) {}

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

	void test_an_editor_that_is_not_active_shows_no_caret() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.select(2, 2);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));
	}

	void test_the_active_editor_shows_the_caret_and_blinks_it() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.select(2, 2);
		TS_ASSERT_EQUALS(editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true), 0);

		// the caret is a column that turns the pixels of the row to their opposite, at the left of the character: the
		// column before the edge of the character for a text that is not right justified
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 0), editor.pixelOf(black()));
		TS_ASSERT_EQUALS(editor.pixel(11, 9), editor.pixelOf(black()));
		TS_ASSERT_EQUALS(editor.pixel(11, 10), editor.pixelOf(white()));
		TS_ASSERT_EQUALS(editor.pixel(10, 9), editor.pixelOf(white()));
		TS_ASSERT_EQUALS(editor.pixel(12, 9), editor.pixelOf(white()));

		// the first task after the drawing found the time of a change gone by, and the next drawing has the caret gone
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));

		// a stopped movie says that a frame is due at every task of an editor; the caret stays as it is until the time of a
		// blink has gone by
		editor.host._clock._now += 200;
		editor.task(0);
		TS_ASSERT(editor.lastResult & QuickTimeModern::kResultDue);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));

		editor.host._clock._now += 400;
		editor.task(0);
		TS_ASSERT(editor.lastResult & QuickTimeModern::kResultDue);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(black()));
	}

	void test_the_caret_goes_when_the_editor_is_not_active_any_more() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.select(2, 2);
		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(black()));

		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, false);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));
	}

	void test_a_selection_swaps_the_colours_of_the_background_and_of_the_highlight() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.select(1, 3);
		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true);
		editor.task(0);

		// the characters 1 and 2 cover the pixels 6 up to 18; the letters keep their colour
		const uint32 highlight = editor.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF));
		TS_ASSERT_EQUALS(editor.pixel(11, 9), highlight);
		TS_ASSERT_EQUALS(editor.pixel(6, 9), highlight);
		TS_ASSERT_EQUALS(editor.pixel(17, 9), highlight);
		TS_ASSERT_EQUALS(editor.pixel(7, 2), editor.pixelOf(black()));
		TS_ASSERT_EQUALS(editor.pixel(5, 9), editor.pixelOf(white()));
		TS_ASSERT_EQUALS(editor.pixel(18, 9), editor.pixelOf(white()));
		TS_ASSERT_EQUALS(editor.pixel(11, 10), editor.pixelOf(white()));
	}

	void test_a_selection_that_reaches_the_start_or_the_end_of_the_line_goes_on_to_the_edge_of_the_track() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.select(0, 5);
		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true);
		editor.task(0);
		const uint32 highlight = editor.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF));
		TS_ASSERT_EQUALS(editor.pixel(0, 9), highlight);
		TS_ASSERT_EQUALS(editor.pixel(100, 5), highlight);
		TS_ASSERT_EQUALS(editor.pixel(159, 9), highlight);
		TS_ASSERT_EQUALS(editor.pixel(100, 10), editor.pixelOf(white()));
	}

	void test_a_click_shows_the_caret_where_it_goes() {
		Editor editor(QuickTime::kVersion5_02, _fonts);
		editor.seekTo(0);
		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true);
		editor.task(0);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(17, 5), editor.pixelOf(white()));

		Data state;
		state.number = 3;
		editor.handler->setTextProperty(0, QuickTimeModern::kTextPropertyEditState, state);
		Data click;
		click.point = Common::Point(20, 4);
		editor.handler->setTextProperty(0, QuickTimeModern::kTextPropertyMouseDown, click);
		editor.task(0);

		// the character nearest to 20 is the one that starts at 18, and the caret is the column before it
		TS_ASSERT_EQUALS(editor.pixel(17, 5), editor.pixelOf(black()));
	}

	void test_a_new_sample_leaves_the_editor() {
		Editor editor(QuickTime::kVersion5_02, _fonts, 2);
		editor.seekTo(0);
		editor.select(2, 2);
		editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true);
		editor.task(0);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(black()));

		editor.seekTo(700);
		editor.select(2, 2);
		editor.task(700);
		editor.task(700);
		TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));
	}

	void test_the_releases_before_5_02_have_no_editor_to_activate() {
		const QuickTime::Version versions[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		for (int v = 0; v < 2; v++) {
			Editor editor(versions[v], _fonts);
			editor.seekTo(0);
			TS_ASSERT_EQUALS(editor.handler->setKeyFocus(QuickTimeModern::kTextWholeTrackObject, true), QuickTime::kBadComponentSelector);
			editor.task(0);
			editor.task(0);
			TS_ASSERT_EQUALS(editor.pixel(11, 5), editor.pixelOf(white()));
		}
	}
};
