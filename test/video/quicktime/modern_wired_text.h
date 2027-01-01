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
#include "test/video/quicktime/modern_wired_world.h"
#include "video/quicktime/modern/text.h"
#include "video/quicktime/modern/wired_operands.h"

// The text properties that the wired actions of a text track set and read, the links of a text and the events that the
// text takes. Every expected value is worked out from the rules of the properties: a selection is kept inside the text, a
// text that may be changed takes what is pasted in the place of the selection and keeps the caret after it, a style is put
// on the selected characters, and a box that is moved by a distance stops at the edges of the track.

class QuickTimeModernWiredTextTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::TextColor TextColor;
	typedef QuickTimeModernWiredWorld::Actions Actions;
	typedef QuickTimeModernWiredWorld::Atom Atom;
	typedef QuickTimeModernWiredWorld::Bytes Bytes;
	typedef QuickTimeModernWiredWorld::World World;
	typedef QuickTimeModern::TextPropertyData Data;

	enum {
		kOk = 0,
		kBadSelector = -32766,
		kDontPass = -2129,
		kNoTrack = -2030,
		kMediaTypesDontMatch = -2018,
		kParamErr = -50
	};

	bool _systemInstalled;
	QuickTimeModernTextTest::BlockFontSource _fonts;

	// A text handler over the samples of a release, with the property atoms of its media
	struct TextRig {
		QuickTimeModernTextTest::TextHost host;
		QuickTimeModern::TextHandlerComponent component;
		QuickTimeModern::TextMediaHandler *handler;

		TextRig(QuickTime::Version version, const Common::Array<DescSpec> &descriptions, const Common::Array<SampleSpec> &samples,
				const QuickTimeModernTextTest::BlockFontSource &fonts, const Bytes &properties = Bytes()) : host(version, 32), handler(nullptr) {
			host.build(descriptions, samples, 160, 48);
			host._track.media.propertyAtoms = properties;
			component.setFontSource(&fonts);
			handler = static_cast<QuickTimeModern::TextMediaHandler *>(component.createHandler());
			handler->initialize(host, host.makeInit());
			handler->setActive(true);
		}

		~TextRig() { delete handler; }

		void seekTo(QuickTime::TimeValue movieTime) {
			uint32 result = 0;
			handler->timeJumped();
			handler->preroll(movieTime, 0x10000);
			handler->task(0, movieTime, result);
			lastResult = result;
		}

		void task(QuickTime::TimeValue movieTime, uint32 flags = 0) {
			uint32 result = 0;
			handler->task(flags, movieTime, result);
			lastResult = result;
		}

		uint32 pixel(int x, int y) const {
			const Graphics::ManagedSurface &surface = host._compositor.surface();
			return surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : 0;
		}

		uint32 pixelOf(const TextColor &color) const {
			return host._compositor.surface().format.RGBToColor((byte)(color.red >> 8), (byte)(color.green >> 8), (byte)(color.blue >> 8));
		}

		uint32 lastResult = 0;
	};

	static Bytes bytesOf(const char *text) {
		Bytes bytes;
		for (; *text; text++)
			bytes.push_back((byte)*text);

		return bytes;
	}

	static Common::String stringOf(const Bytes &bytes) {
		Common::String text;
		for (uint i = 0; i < bytes.size(); i++)
			text += (char)bytes[i];

		return text;
	}

	static Common::String textOf(const QuickTimeModern::TextMediaHandler &handler) {
		return handler.text().encode(Common::kUtf8);
	}

	static Common::Array<DescSpec> oneLeftDescription() {
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		return QuickTimeModernTextTest::oneDescription(spec);
	}

	static Common::Array<SampleSpec> oneSample(const char *text, const Bytes &atoms = Bytes()) {
		return QuickTimeModernTextTest::samplesOf(SampleSpec(QuickTimeModernTextTest::sampleOf(text, atoms), 600));
	}

	static Data selectionData(int32 start, int32 end) {
		Data data;
		data.start = start;
		data.end = end;
		return data;
	}

	static Data numberData(int32 number) {
		Data data;
		data.number = number;
		return data;
	}

	static Data textData(const char *text) {
		Data data;
		data.bytes = bytesOf(text);
		return data;
	}

	// The properties that the tests read back
	static int32 number(QuickTimeModern::TextMediaHandler &handler, int32 property) {
		Data data;
		TS_ASSERT_EQUALS(handler.getTextProperty(property, data), kOk);
		return data.number;
	}

	static Common::String selectedText(QuickTimeModern::TextMediaHandler &handler, int32 start, int32 end) {
		TS_ASSERT_EQUALS(handler.setTextProperty(0, QuickTimeModern::kTextPropertySelection, selectionData(start, end)), kOk);
		Data data;
		TS_ASSERT_EQUALS(handler.getTextProperty(QuickTimeModern::kTextPropertyText, data), kOk);
		return stringOf(data.bytes);
	}

	static Data selectionOf(QuickTimeModern::TextMediaHandler &handler) {
		Data data;
		TS_ASSERT_EQUALS(handler.getTextProperty(QuickTimeModern::kTextPropertySelection, data), kOk);
		return data;
	}

	static QuickTimeModernTextTest::LinkSpec link(int32 start, int32 end, uint32 event) {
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

	static Bytes container(const Common::Array<Bytes> &children) {
		using namespace QuickTimeModernTextTest;
		return QuickTimeTestAtoms::join(QuickTimeTestAtoms::Writer().zeros(12).data(), qtAtom(MKTAG('s', 'e', 'a', 'n'), 1, Bytes(), children));
	}

	static Bytes leaf(uint32 type, uint32 id, const Bytes &data) {
		return QuickTimeModernTextTest::qtAtom(type, id, data);
	}

	static Bytes node(uint32 type, uint32 id, const Common::Array<Bytes> &children) {
		return QuickTimeModernTextTest::qtAtom(type, id, Bytes(), children);
	}

	static Bytes be32(uint32 value) {
		return QuickTimeTestAtoms::Writer().u32(value).data();
	}

	static Bytes be16(uint32 value) {
		return QuickTimeTestAtoms::Writer().u16(value).data();
	}

	// The property atoms of a text track of 5.02: it has actions, takes keys and makes an idle event every so many ticks
	static Bytes properties(bool keys, int32 idleFrequency = -1) {
		Common::Array<Bytes> children;
		children.push_back(leaf(105, 1, QuickTimeTestAtoms::Writer().u8(1).data()));
		children.push_back(leaf(MKTAG('k', 'e', 'd', 't'), 1, QuickTimeTestAtoms::Writer().u8(keys ? 1 : 0).data()));
		if (idleFrequency != -1)
			children.push_back(leaf(107, 1, be32((uint32)idleFrequency)));

		return container(children);
	}

	// A list of the atoms 'evnt' of the text as a whole: each event has one action that sets the edit state
	static Bytes eventActions(uint32 eventType, int16 editState) {
		Common::Array<Bytes> action;
		action.push_back(leaf(MKTAG('w', 'h', 'i', 'c'), 1, be32(12310)));
		action.push_back(leaf(MKTAG('p', 'a', 'r', 'm'), 1, be16((uint32)editState)));
		Common::Array<Bytes> actions;
		actions.push_back(node(MKTAG('a', 'c', 't', 'n'), 1, action));
		Common::Array<Bytes> events;
		events.push_back(node(MKTAG('e', 'v', 'n', 't'), eventType, actions));
		return container(events);
	}

public:
	QuickTimeModernWiredTextTestSuite() : _systemInstalled(false) {}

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

	// The text that is edited

	void test_a_text_that_may_not_be_changed_does_not_take_a_pasted_text() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5)), kOk);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyText, textData("PASTED")), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELLO WORLD");
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyLength), 11);
	}

	void test_a_text_that_may_be_changed_takes_the_pasted_text_in_place_of_the_selection() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2)), kOk);
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyEditState), 2);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5)), kOk);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyText, textData("PASTED")), kOk);

		// The five characters go, six come, and the caret stands after them: 12 characters, the caret at 6
		TS_ASSERT_EQUALS(textOf(*rig.handler), "PASTED WORLD");
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyLength), 12);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).start, 6);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).end, 6);
	}

	void test_the_text_is_laid_out_again_after_a_change() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("AB"), _fonts);
		rig.seekTo(0);
		TS_ASSERT_EQUALS(rig.handler->layout().length(), 2u);

		rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(2, 2));
		rig.handler->setTextProperty(0, kTextPropertyText, textData("CDE"));
		TS_ASSERT_EQUALS(rig.handler->layout().length(), 5u);
	}

	// The text that an action changed stays for as long as the sample is on show: a seek or a loop that lands in the same sample
	// reads nothing again, and the text is read again only when another sample has been on show in between.
	void test_the_text_that_was_changed_stays_when_the_movie_seeks_inside_the_sample() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);
		rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyText, textData("PASTED")), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "PASTED WORLD");

		rig.seekTo(300);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "PASTED WORLD");

		// the movie plays on to the end of the sample and loops to its start: still the same sample
		rig.task(500);
		rig.seekTo(0);
		rig.task(100);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "PASTED WORLD");
	}

	void test_the_text_that_was_changed_is_read_again_when_another_sample_has_been_on_show() {
		using namespace QuickTimeModern;
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("FIRST TEXT"), 600));
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("SECOND TEXT"), 600));
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), samples, _fonts);
		rig.seekTo(0);
		rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		rig.handler->setTextProperty(0, kTextPropertyText, textData("EDITED"));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "EDITED TEXT");

		rig.seekTo(700);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "SECOND TEXT");
		rig.seekTo(0);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "FIRST TEXT");
	}

	// The same through a movie: the text that an action changed is still there after the movie was moved inside the sample, after it
	// was run to its end and after it looped to the start
	void test_the_text_that_was_changed_stays_when_the_movie_seeks_and_loops() {
		using namespace QuickTimeModern;
		World world(QuickTime::kVersion5_02);
		ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO WORLD")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		TextMediaHandler &text = *textHandler(movie);
		text.setTextProperty(0, kTextPropertyEditState, numberData(2));
		text.setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		TS_ASSERT_EQUALS(text.setTextProperty(0, kTextPropertyText, textData("PASTED")), kOk);
		TS_ASSERT_EQUALS(textOf(text), "PASTED WORLD");

		movie->setCurrentTime(300);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(textOf(text), "PASTED WORLD");

		movie->setCurrentTime(0);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(textOf(text), "PASTED WORLD");

		movie->setLoop(QuickTime::kLoopNormal);
		movie->setCurrentTime(599);
		movie->taskMovie(0);
		movie->setCurrentTime(0);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(textOf(text), "PASTED WORLD");
	}

	// A new clip only shows the text again. A new matrix makes the text again before 5.02, and from 5.02 only puts it where the matrix says.
	void test_a_new_clip_keeps_the_changed_text_and_a_new_matrix_keeps_it_from_5_02_on() {
		using namespace QuickTimeModern;
		const QuickTime::Version releases[2] = {QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (uint r = 0; r < 2; r++) {
			TextRig rig(releases[r], oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
			rig.seekTo(0);
			if (releases[r] >= QuickTime::kVersion5_02)
				rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));

			rig.handler->setTextProperty(0, kTextPropertyText, textData("PASTED"));
			const Common::String edited = textOf(*rig.handler);
			TS_ASSERT(edited != "HELLO WORLD");

			rig.handler->displayStateChanged(false, true);
			rig.task(0);
			TS_ASSERT_EQUALS(textOf(*rig.handler), edited);

			// the movie draws a track whose matrix changed again at once
			rig.handler->displayStateChanged(true, false);
			rig.task(0, kTaskForce);
			const Common::String expected = releases[r] >= QuickTime::kVersion5_02 ? edited : Common::String("HELLO WORLD");
			TS_ASSERT_EQUALS(textOf(*rig.handler), expected);
		}
	}

	void test_the_release_4_1_2_puts_the_pasted_text_in_place_of_all_the_text() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion4_12, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyText, textData("NEW")), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "NEW");

		// It has no call that reads a property, and the properties that 5.02 adds are ignored
		Data data;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyLength, data), kBadSelector);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2)), kOk);
	}

	void test_the_release_3_0_has_no_text_property_calls() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion3_0, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyText, textData("NEW")), kBadSelector);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELLO");
	}

	void test_the_selection_is_kept_inside_the_text_and_the_right_way_round() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(-5, 100));
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).start, 0);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).end, 11);

		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(8, 3));
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).start, 3);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).end, 8);
		TS_ASSERT_EQUALS(selectedText(*rig.handler, 6, 11), "WORLD");
	}

	void test_the_keys_of_an_editable_text_are_typed_and_erased() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		// A key is not typed into a text that may not be changed
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(5, 5));
		rig.handler->setTextProperty(0, kTextPropertyKeyEntry, numberData('!'));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELLO");

		rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));
		rig.handler->setTextProperty(0, kTextPropertyKeyEntry, numberData('!'));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELLO!");

		// The key 8 erases the character before the caret
		rig.handler->setTextProperty(0, kTextPropertyKeyEntry, numberData(8));
		rig.handler->setTextProperty(0, kTextPropertyKeyEntry, numberData(8));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELL");
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).start, 4);

		// A typed character takes the place of the selection
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(1, 3));
		rig.handler->setTextProperty(0, kTextPropertyKeyEntry, numberData('O'));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HOL");
	}

	// The styles

	void test_a_face_is_put_on_the_selected_characters_and_switched_off_by_a_number_in_the_upper_half() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		rig.handler->setTextProperty(0, kTextPropertyFace, numberData(1));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 0));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 1);
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(6, 6));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 0);

		// The bold face is on all of the first five: the number with something in its upper half takes it off
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		rig.handler->setTextProperty(0, kTextPropertyFace, numberData(0x10001));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 0));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 0);

		// Switched on again, and the italic face is added to it
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		rig.handler->setTextProperty(0, kTextPropertyFace, numberData(0x10001));
		rig.handler->setTextProperty(0, kTextPropertyFace, numberData(0x10002));
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(2, 2));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 3);
	}

	void test_the_font_the_size_and_the_colour_are_put_on_the_selected_characters() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(6, 11));
		rig.handler->setTextProperty(0, kTextPropertySize, numberData(18));
		rig.handler->setTextProperty(0, kTextPropertyFont, numberData(21));
		Data red;
		red.color = TextColor(0xFFFF, 0, 0);
		rig.handler->setTextProperty(0, kTextPropertyForeColor, red);

		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(7, 7));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertySize), 18);
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFont), 21);
		Data color;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyForeColor, color), kOk);
		TS_ASSERT(color.color == TextColor(0xFFFF, 0, 0));

		// The characters before keep the size of the description
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(2, 2));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertySize), 12);
	}

	void test_a_style_that_is_given_whole_is_put_on_the_selected_characters() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		Data style;
		style.style.font = 3;
		style.style.face = 2;
		style.style.size = 20;
		style.style.color = TextColor(1, 2, 3);
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 3));
		rig.handler->setTextProperty(0, kTextPropertyStyle, style);
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(1, 1));

		Data read;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyStyle, read), kOk);
		TS_ASSERT_EQUALS(read.style.font, 3);
		TS_ASSERT_EQUALS(read.style.face, 2);
		TS_ASSERT_EQUALS(read.style.size, 20);
		TS_ASSERT(read.style.color == TextColor(1, 2, 3));
	}

	void test_the_runs_of_style_follow_an_insertion() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO WORLD"), _fonts);
		rig.seekTo(0);

		// The first five characters are bold: one run from 0 and one from 5
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 5));
		rig.handler->setTextProperty(0, kTextPropertyFace, numberData(1));
		rig.handler->setTextProperty(0, kTextPropertyEditState, numberData(2));

		// Two characters go in at the start and join the bold run, whose end moves from 5 to 7
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(0, 0));
		rig.handler->setTextProperty(0, kTextPropertyText, textData("AB"));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "ABHELLO WORLD");
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(6, 6));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 1);
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(7, 7));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 0);

		// Three characters that go take the runs that started inside them
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(5, 8));
		rig.handler->setTextProperty(0, kTextPropertyText, textData(""));
		TS_ASSERT_EQUALS(textOf(*rig.handler), "ABHELWORLD");
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(4, 4));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 1);
		rig.handler->setTextProperty(0, kTextPropertySelection, selectionData(5, 5));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyFace), 0);
	}

	// The settings

	void test_the_alignment_the_background_the_shadow_and_the_flags_are_set_and_read() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		Data alignment;
		alignment.alignment = kTextJustifyRight;
		rig.handler->setTextProperty(0, kTextPropertyAlignment, alignment);
		Data read;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyAlignment, read), kOk);
		TS_ASSERT_EQUALS(read.alignment, kTextJustifyRight);
		TS_ASSERT_EQUALS(rig.handler->state().justification, kTextJustifyRight);

		Data background;
		background.color = TextColor(10, 20, 30);
		rig.handler->setTextProperty(0, kTextPropertyBackColor, background);
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyBackColor, read), kOk);
		TS_ASSERT(read.color == TextColor(10, 20, 30));
		TS_ASSERT(rig.handler->state().background == TextColor(10, 20, 30));

		Data shadow;
		shadow.point = Common::Point(2, 3);
		shadow.transparency = 100;
		rig.handler->setTextProperty(0, kTextPropertyDropShadow, shadow);
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyDropShadow, read), kOk);
		TS_ASSERT_EQUALS(read.point.x, 2);
		TS_ASSERT_EQUALS(read.point.y, 3);
		TS_ASSERT_EQUALS(read.transparency, 100);

		rig.handler->setTextProperty(0, kTextPropertyDisplayFlags, numberData(0x1000));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyDisplayFlags), 0x1000);

		rig.handler->setTextProperty(0, kTextPropertyScroll, numberData(90));
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyScroll), 90);
	}

	void test_the_release_4_1_2_sets_the_offset_of_the_shadow_and_not_its_translucency() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion4_12, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		Data shadow;
		shadow.point = Common::Point(2, 3);
		shadow.transparency = 100;
		rig.handler->setTextProperty(0, kTextPropertyDropShadow, shadow);
		TS_ASSERT_EQUALS(rig.handler->state().shadowHorizontal, 2);
		TS_ASSERT_EQUALS(rig.handler->state().shadowVertical, 3);
		TS_ASSERT_EQUALS(rig.handler->state().shadowTranslucency, 127);
	}

	void test_the_box_of_the_text_is_set_and_moved_by_a_distance_up_to_the_edges_of_the_track() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		Data box;
		box.box = Common::Rect(10, 5, 90, 30);
		rig.handler->setTextProperty(0, kTextPropertyTextBox, box);
		Data read;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyTextBox, read), kOk);
		TS_ASSERT_EQUALS(read.box, Common::Rect(10, 5, 90, 30));

		// 5 to the right: the left edge of the track is 10 to the left of the box, which is less than 5, so the box goes 10 to
		// the left; 3 down: the top is 5 above the box, so it goes 5 up
		Data scroll;
		scroll.point = Common::Point(5, 3);
		rig.handler->setTextProperty(0, kTextPropertyRelativeScroll, scroll);
		rig.handler->getTextProperty(kTextPropertyTextBox, read);
		TS_ASSERT_EQUALS(read.box, Common::Rect(0, 0, 80, 25));

		// 7 to the left: the right edge of the box is 80 short of the one of the track, more than 7, so the box goes 80 to the right
		scroll.point = Common::Point(-7, 0);
		rig.handler->setTextProperty(0, kTextPropertyRelativeScroll, scroll);
		rig.handler->getTextProperty(kTextPropertyTextBox, read);
		TS_ASSERT_EQUALS(read.box, Common::Rect(80, 0, 160, 25));
	}

	void test_a_box_that_cannot_be_moved_stays_where_it_is() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts);
		rig.seekTo(0);

		Data box;
		box.box = Common::Rect(0, 0, 160, 48);
		rig.handler->setTextProperty(0, kTextPropertyTextBox, box);
		Data scroll;
		scroll.point = Common::Point(5, 3);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyRelativeScroll, scroll), kOk);
		Data read;
		rig.handler->getTextProperty(kTextPropertyTextBox, read);
		TS_ASSERT_EQUALS(read.box, Common::Rect(0, 0, 160, 48));
	}

	// The highlight

	void test_a_highlight_that_a_property_sets_is_drawn_when_the_sample_has_none() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("ABCDEFGH"), _fonts);
		rig.seekTo(0);

		Data hilite;
		hilite.start = 2;
		hilite.end = 4;
		hilite.color = TextColor(0xFFFF, 0, 0);
		rig.handler->setTextProperty(0, kTextPropertyHilite, hilite);
		rig.task(0, kTaskForce);

		// The third and the fourth character are 12 to 24 across; a letter covers 5 of the 6 columns and 8 of the 10 rows
		const uint32 red = rig.pixelOf(TextColor(0xFFFF, 0, 0));
		TS_ASSERT_EQUALS(rig.pixel(17, 9), red);
		TS_ASSERT_EQUALS(rig.pixel(23, 9), red);
		TS_ASSERT(rig.pixel(5, 9) != red);
		TS_ASSERT(rig.pixel(29, 9) != red);

		Data read;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyHilite, read), kOk);
		TS_ASSERT_EQUALS(read.start, 2);
		TS_ASSERT_EQUALS(read.end, 4);
	}

	void test_a_highlight_of_the_sample_is_drawn_before_the_one_of_a_property() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion4_12, oneLeftDescription(), oneSample("ABCDEFGH", QuickTimeModernTextTest::highlightAtom(0, 1)), _fonts);
		rig.seekTo(0);

		Data hilite;
		hilite.start = 2;
		hilite.end = 4;
		hilite.color = TextColor(0xFFFF, 0, 0);
		rig.handler->setTextProperty(0, kTextPropertyHilite, hilite);
		rig.task(0, kTaskForce);

		// The sample highlights the first character in the colour of the system; the property is not used
		TS_ASSERT_EQUALS(rig.pixel(5, 9), rig.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF)));
		TS_ASSERT(rig.pixel(17, 9) != rig.pixelOf(TextColor(0xFFFF, 0, 0)));
	}

	void test_a_highlight_that_is_asked_for_a_sample_comes_before_the_others_and_goes_with_the_sample() {
		using namespace QuickTimeModern;
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("ABCDEFGH"), 600));
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("ABCDEFGH"), 600));
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), samples, _fonts);
		rig.seekTo(0);

		Data hilite;
		hilite.start = 2;
		hilite.end = 4;
		hilite.color = TextColor(0xFFFF, 0, 0);
		rig.handler->setTextProperty(0, kTextPropertyHilite, hilite);

		const TextColor green(0, 0xFFFF, 0);
		rig.handler->hiliteTextSample(0, 0, 1, &green);
		rig.task(0, kTaskForce);

		TS_ASSERT_EQUALS(rig.pixel(5, 9), rig.pixelOf(green));
		TS_ASSERT(rig.pixel(17, 9) != rig.pixelOf(TextColor(0xFFFF, 0, 0)));
	}

	// The links

	void test_a_link_is_found_by_a_point_and_the_release_4_1_2_gives_the_actions_of_its_event() {
		using namespace QuickTimeModern;
		const Bytes atoms = QuickTimeModernTextTest::atomOf("wtxt", QuickTimeModernTextTest::hyperTextContainer(linksOf(link(3, 7, MKTAG('c', 'l', 'i', 'k')))));
		TextRig rig(QuickTime::kVersion4_12, oneLeftDescription(), oneSample("GO HERE NOW", atoms), _fonts);
		rig.seekTo(0);

		// The link covers 18 to 42 across and 0 to 10 down
		int32 object = 0;
		TS_ASSERT(rig.handler->hitTestTarget(Common::Point(20, 5), 22, object));
		TS_ASSERT_EQUALS(object, 1);
		TS_ASSERT(!rig.handler->hitTestTarget(Common::Point(5, 5), 22, object));
		TS_ASSERT_EQUALS(object, 0);
		TS_ASSERT(rig.handler->hitTestObject(1, Common::Point(41, 9), 22));
		TS_ASSERT(!rig.handler->hitTestObject(1, Common::Point(42, 9), 22));
		TS_ASSERT(!rig.handler->hitTestObject(2, Common::Point(20, 5), 22));

		WiredEvent event;
		event.type = kWiredEventClick;
		WiredActionList list;
		bool notHandled = true;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 1, list, notHandled), kOk);
		TS_ASSERT(!notHandled);
		TS_ASSERT(list.container != nullptr);
		TS_ASSERT_EQUALS(list.container->typeOf(list.parent), (uint32)MKTAG('e', 'v', 'n', 't'));
		uint32 size = 0;
		const byte *data = list.container->dataOf(list.parent, size);
		TS_ASSERT(data != nullptr);
		TS_ASSERT_EQUALS(size, 4u);
		TS_ASSERT_EQUALS(READ_BE_UINT32(data), 0x12345678u);

		// An event that the link has no actions for gives no list
		event.type = kWiredEventEnter;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 1, list, notHandled), kOk);
		TS_ASSERT(list.container == nullptr);
		event.type = kWiredEventClick;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 2, list, notHandled), kOk);
		TS_ASSERT(list.container == nullptr);
	}

	void test_the_face_and_the_colour_of_a_link_are_set_in_the_hypertext_of_the_sample() {
		using namespace QuickTimeModern;
		const Bytes atoms = QuickTimeModernTextTest::atomOf("wtxt", QuickTimeModernTextTest::hyperTextContainer(linksOf(link(3, 7, 0))));
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("GO HERE NOW", atoms), _fonts);
		rig.seekTo(0);
		TS_ASSERT(!rig.handler->links()[0].hasFace);
		TS_ASSERT(!rig.handler->links()[0].hasColor);

		Data face;
		face.linkIndex = 1;
		face.face[0] = 1;
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyHyperTextFace, face), kOk);
		Data color;
		color.linkIndex = 1;
		color.color = TextColor(1, 2, 3);
		TS_ASSERT_EQUALS(rig.handler->setTextProperty(0, kTextPropertyHyperTextColor, color), kOk);

		TS_ASSERT(rig.handler->links()[0].hasFace);
		TS_ASSERT_EQUALS(rig.handler->links()[0].face, 1);
		TS_ASSERT(rig.handler->links()[0].hasColor);
		TS_ASSERT(rig.handler->links()[0].color == TextColor(1, 2, 3));

		Data read;
		read.linkIndex = 1;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyHyperTextFace, read), kOk);
		TS_ASSERT_EQUALS(read.face[0], 1);
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyHyperTextColor, read), kOk);
		TS_ASSERT(read.color == TextColor(1, 2, 3));

		// A link that the text does not have has no style to read
		read.linkIndex = 9;
		TS_ASSERT_EQUALS(rig.handler->getTextProperty(kTextPropertyHyperTextFace, read), (int)QuickTime::kAtomErrCannotFind);
	}

	// The events of the text as a whole (5.02)

	void test_a_text_with_actions_has_the_characteristics_of_actions_and_of_keys() {
		using namespace QuickTimeModern;
		TextRig plain(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts);
		plain.seekTo(0);
		TS_ASSERT(!plain.handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')));

		TextRig withKeys(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(true));
		withKeys.seekTo(0);
		TS_ASSERT(withKeys.handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')));
		TS_ASSERT(withKeys.handler->hasCharacteristic(MKTAG('k', 'e', 'y', 'f')));
		TS_ASSERT_EQUALS(number(*withKeys.handler, kTextPropertyEditState), 1);

		TextRig withoutKeys(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(false));
		withoutKeys.seekTo(0);
		TS_ASSERT(withoutKeys.handler->hasCharacteristic(MKTAG('a', 'c', 't', 'n')));
		TS_ASSERT(!withoutKeys.handler->hasCharacteristic(MKTAG('k', 'e', 'y', 'f')));
		TS_ASSERT_EQUALS(number(*withoutKeys.handler, kTextPropertyEditState), 0);
	}

	void test_the_whole_text_is_an_object_of_a_point_when_it_takes_clicks_or_has_actions_of_its_own() {
		using namespace QuickTimeModern;
		TextRig withKeys(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(true));
		withKeys.seekTo(0);
		int32 object = 0;
		TS_ASSERT(withKeys.handler->hitTestTarget(Common::Point(100, 40), 22, object));
		TS_ASSERT_EQUALS(object, kTextWholeTrackObject);
		TS_ASSERT(withKeys.handler->hitTestObject(kTextWholeTrackObject, Common::Point(100, 40), 22));
		TS_ASSERT(!withKeys.handler->hitTestObject(kTextWholeTrackObject, Common::Point(200, 40), 22));

		TextRig withoutKeys(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(false));
		withoutKeys.seekTo(0);
		TS_ASSERT(!withoutKeys.handler->hitTestTarget(Common::Point(100, 40), 22, object));

		// A text that has actions of its own for an event takes the point
		TextRig withEvents(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO", QuickTimeModernTextTest::atomOf("evnt", eventActions(MKTAG('c', 'l', 'i', 'k'), 3))), _fonts, properties(false));
		withEvents.seekTo(0);
		TS_ASSERT(withEvents.handler->hitTestTarget(Common::Point(100, 40), 22, object));
		TS_ASSERT_EQUALS(object, kTextWholeTrackObject);
	}

	void test_a_click_on_a_text_that_takes_keys_puts_the_caret_at_the_nearest_character_and_is_not_passed_on() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(true));
		rig.seekTo(0);

		WiredEvent event;
		event.type = kWiredEventClick;
		event.where = Common::Point(14, 5);
		WiredActionList list;
		bool notHandled = false;

		// The characters are 6 across: the edges are at 0, 6, 12, 18; 14 is nearer to 12
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, kTextWholeTrackObject, list, notHandled), kDontPass);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).start, 2);
		TS_ASSERT_EQUALS(selectionOf(*rig.handler).end, 2);
		TS_ASSERT(list.container == nullptr);
	}

	void test_a_key_is_typed_into_a_text_that_takes_keys_unless_the_command_key_is_held() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(true));
		rig.seekTo(0);

		WiredEvent event;
		event.type = kWiredEventKey;
		event.version = 2;
		event.param[0] = 'A';
		WiredActionList list;
		bool notHandled = false;

		// The caret is at the start of the text: the character goes in there, and the event is not passed on
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 0, list, notHandled), kDontPass);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "AHELLO");

		event.param[1] = 0x100;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 0, list, notHandled), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "AHELLO");

		// The keys that are not characters of the text are not taken: the tab, for one
		event.param[0] = 9;
		event.param[1] = 0;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 0, list, notHandled), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "AHELLO");
	}

	void test_the_actions_of_the_text_for_an_event_come_from_its_sample() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO", QuickTimeModernTextTest::atomOf("evnt", eventActions(MKTAG('k', 'e', 'y', ' '), 3))), _fonts, properties(false));
		rig.seekTo(0);

		WiredEvent event;
		event.type = kWiredEventKey;
		event.version = 2;
		event.param[0] = 'A';
		WiredActionList list;
		bool notHandled = false;

		// The text does not take keys: no character goes in, and the list is the one of the atom of the event
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 0, list, notHandled), kOk);
		TS_ASSERT_EQUALS(textOf(*rig.handler), "HELLO");
		TS_ASSERT(list.container != nullptr);
		TS_ASSERT_EQUALS(list.container->countChildren(list.parent, MKTAG('a', 'c', 't', 'n')), 1u);

		// An event that the atoms do not have gives no list
		event.type = kWiredEventEnter;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, kTextWholeTrackObject, list, notHandled), kOk);
		TS_ASSERT(list.container == nullptr);
	}

	void test_the_idle_frequency_is_read_from_the_track_and_set_keeping_the_period_that_is_going_on() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("HELLO"), _fonts, properties(false, 60));
		TS_ASSERT_EQUALS(rig.handler->idleFrequency(), 60);

		// Nothing is scheduled: a new period that the time has passed begins at once
		rig.handler->setIdleFrequency(30, 100);
		TS_ASSERT_EQUALS(rig.handler->idleFrequency(), 30);
		rig.handler->setIdleFrequency(0xFFFFFFFFu, 100);
		TS_ASSERT_EQUALS(rig.handler->idleFrequency(), -1);
	}

	// The actions and the operands, on a movie that has a text track

	// The file of a movie with a text track of the samples (each as long as the sample says), its property atoms, and a second
	// track that is not a text track when asked
	static Bytes textMovie(const Common::Array<SampleSpec> &samples, const Bytes &props = Bytes(), bool withFakeTrack = false) {
		using namespace QuickTimeTestAtoms;
		DescSpec spec;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		const QuickTime::SampleDescription description = spec.make();

		TrackSpec track;
		track.id = 1;
		track.mediaType = "text";
		track.width = 160;
		track.height = 48;
		track.mediaTimeScale = 600;
		track.descriptions.push_back(Writer().u32(16 + description.data.size()).tag("text").zeros(6).u16(1).bytes(description.data).data());
		track.chunks.push_back(ChunkSpec(1, 1, 1));

		Bytes mdat;
		uint32 total = 0;
		for (uint i = 0; i < samples.size(); i++) {
			track.times.push_back(RunSpec(1, samples[i].duration));
			track.sizes.push_back(samples[i].data.size());
			track.offsets.push_back(8 + mdat.size());
			mdat = join(mdat, samples[i].data);
			total += samples[i].duration;
		}

		track.duration = total;
		track.mediaDuration = total;

		Bytes body = QuickTimeModernMovieTest::Rig::header(total, 0x10000, 0x100);
		body = join(body, QuickTimeModernWiredWorld::trackWithProperties(track, props));
		if (withFakeTrack)
			body = join(body, trak(QuickTimeModernMovieTest::fakeTrack(2, total, 1, 32, 16)));

		return join(atom("mdat", mdat), atom("moov", body));
	}

	static QuickTimeModern::TextMediaHandler *textHandler(QuickTimeModern::ModernMovie *movie) {
		return static_cast<QuickTimeModern::TextMediaHandler *>(movie->trackAt(0)->handler());
	}

	static Bytes cString(const char *text) {
		Bytes bytes = bytesOf(text);
		bytes.push_back(0);
		return bytes;
	}

	static Bytes graphicsMode(uint16 red, uint16 green, uint16 blue) {
		return QuickTimeModernWiredTest::join(be32(0x40), QuickTimeModernWiredTest::join(be16(red), QuickTimeModernWiredTest::join(be16(green), be16(blue))));
	}

	static QuickTime::ComponentResult run(QuickTimeModern::ModernMovie &movie, int32 code, Actions &actions, Atom action) {
		return QuickTimeModernWiredWorld::run(movie, 0, code, actions, action);
	}

public:
	void test_the_text_actions_and_operands_are_registered_with_the_engine() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeModern::WiredEngine *engine = movie->wired();
		TS_ASSERT(engine != nullptr);
		TS_ASSERT(engine->findActionHandler(12288) != nullptr);
		TS_ASSERT(engine->findActionHandler(12310) != nullptr);
		TS_ASSERT(engine->findActionHandler(12310) == engine->findActionHandler(12288));
		TS_ASSERT(engine->findActionHandler(11267) == engine->findActionHandler(12288));
		for (int32 code = 6144; code <= 6154; code++)
			TS_ASSERT(engine->findOperandProvider(code) != nullptr);
	}

	void test_the_actions_set_the_properties_of_the_text_on_show() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO WORLD")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		TS_ASSERT_EQUALS(text.state().sampleNumber, 0);

		// The text may be changed; the first five characters are selected and then taken out by the pasted text
		Actions editable;
		editable.parameterShort(editable.action(12310), 2);
		TS_ASSERT_EQUALS(run(*movie, 12310, editable, editable.container.findChild(0, MKTAG('a', 'c', 't', 'n'), 1)), kOk);
		TS_ASSERT_EQUALS(number(text, QuickTimeModern::kTextPropertyEditState), 2);

		Actions selection;
		Atom action = selection.action(12293);
		selection.parameterLong(action, 0);
		selection.parameterLong(action, 5);
		TS_ASSERT_EQUALS(run(*movie, 12293, selection, action), kOk);
		TS_ASSERT_EQUALS(selectionOf(text).start, 0);
		TS_ASSERT_EQUALS(selectionOf(text).end, 5);

		// The selection that the paste gives is the one that is used: the last five characters
		Actions paste;
		action = paste.action(12288);
		paste.parameter(action, cString("PASTED"));
		paste.parameterLong(action, 6);
		paste.parameterLong(action, 11);
		TS_ASSERT_EQUALS(run(*movie, 12288, paste, action), kOk);
		TS_ASSERT_EQUALS(textOf(text), "HELLO PASTED");
	}

	void test_the_actions_of_the_box_the_colours_the_alignment_and_the_flags() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO WORLD")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		using namespace QuickTimeModern;

		Actions box;
		Atom action = box.action(12291);
		box.parameterShort(action, 10);
		box.parameterShort(action, 5);
		box.parameterShort(action, 90);
		box.parameterShort(action, 30);
		TS_ASSERT_EQUALS(run(*movie, 12291, box, action), kOk);
		Data read;
		text.getTextProperty(kTextPropertyTextBox, read);
		TS_ASSERT_EQUALS(read.box, Common::Rect(10, 5, 90, 30));

		Actions background;
		action = background.action(12294);
		background.parameter(action, graphicsMode(10, 20, 30));
		TS_ASSERT_EQUALS(run(*movie, 12294, background, action), kOk);
		text.getTextProperty(kTextPropertyBackColor, read);
		TS_ASSERT(read.color == TextColor(10, 20, 30));

		Actions alignment;
		action = alignment.action(12299);
		alignment.parameterShort(action, 1);
		TS_ASSERT_EQUALS(run(*movie, 12299, alignment, action), kOk);
		text.getTextProperty(kTextPropertyAlignment, read);
		TS_ASSERT_EQUALS(read.alignment, 1);

		Actions flags;
		action = flags.action(12302);
		flags.parameterLong(action, 0x1000);
		TS_ASSERT_EQUALS(run(*movie, 12302, flags, action), kOk);
		TS_ASSERT_EQUALS(number(text, kTextPropertyDisplayFlags), 0x1000);

		Actions scroll;
		action = scroll.action(12303);
		scroll.parameterLong(action, 90);
		TS_ASSERT_EQUALS(run(*movie, 12303, scroll, action), kOk);
		TS_ASSERT_EQUALS(number(text, kTextPropertyScroll), 90);

		// The record of the point of the shadow is the vertical number and then the horizontal one
		Actions shadow;
		action = shadow.action(12301);
		shadow.parameter(action, QuickTimeModernWiredTest::join(be16(3), be16(2)));
		shadow.parameterShort(action, 100);
		TS_ASSERT_EQUALS(run(*movie, 12301, shadow, action), kOk);
		text.getTextProperty(kTextPropertyDropShadow, read);
		TS_ASSERT_EQUALS(read.point.x, 2);
		TS_ASSERT_EQUALS(read.point.y, 3);
		TS_ASSERT_EQUALS(read.transparency, 100);

		// 5 to the right and 3 down, from the box at 10, 5: the box goes to the left and up edges of the track
		Actions relative;
		action = relative.action(12304);
		relative.parameterShort(action, 5);
		relative.parameterShort(action, 3);
		TS_ASSERT_EQUALS(run(*movie, 12304, relative, action), kOk);
		text.getTextProperty(kTextPropertyTextBox, read);
		TS_ASSERT_EQUALS(read.box, Common::Rect(0, 0, 80, 25));
	}

	void test_the_actions_of_the_selection_the_style_and_the_highlight() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO WORLD")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		using namespace QuickTimeModern;

		Actions selection;
		Atom action = selection.action(12293);
		selection.parameterLong(action, 0);
		selection.parameterLong(action, 3);
		TS_ASSERT_EQUALS(run(*movie, 12293, selection, action), kOk);

		// A style of 12 bytes: the font 3, the face 1, the flags 0, the size 20 and the colour
		Actions style;
		action = style.action(12292);
		Bytes styleBytes = QuickTimeModernWiredTest::join(be16(3), QuickTimeTestAtoms::Writer().u8(1).u8(0).data());
		styleBytes = QuickTimeModernWiredTest::join(styleBytes, be16(20));
		styleBytes = QuickTimeModernWiredTest::join(styleBytes, QuickTimeModernWiredTest::join(be16(1), QuickTimeModernWiredTest::join(be16(2), be16(3))));
		style.parameter(action, styleBytes);
		TS_ASSERT_EQUALS(run(*movie, 12292, style, action), kOk);

		Data read;
		TS_ASSERT_EQUALS(text.getTextProperty(kTextPropertyStyle, read), kOk);
		TS_ASSERT_EQUALS(read.style.font, 3);
		TS_ASSERT_EQUALS(read.style.face, 1);
		TS_ASSERT_EQUALS(read.style.size, 20);
		TS_ASSERT(read.style.color == TextColor(1, 2, 3));

		Actions face;
		action = face.action(12296);
		face.parameterLong(action, 2);
		TS_ASSERT_EQUALS(run(*movie, 12296, face, action), kOk);
		TS_ASSERT_EQUALS(number(text, kTextPropertyFace), 2);

		Actions font;
		action = font.action(12297);
		font.parameterLong(action, 7);
		TS_ASSERT_EQUALS(run(*movie, 12297, font, action), kOk);
		TS_ASSERT_EQUALS(number(text, kTextPropertyFont), 7);

		Actions size;
		action = size.action(12298);
		size.parameterLong(action, 14);
		TS_ASSERT_EQUALS(run(*movie, 12298, size, action), kOk);
		TS_ASSERT_EQUALS(number(text, kTextPropertySize), 14);

		Actions foreground;
		action = foreground.action(12295);
		foreground.parameter(action, graphicsMode(0xFFFF, 0, 0));
		TS_ASSERT_EQUALS(run(*movie, 12295, foreground, action), kOk);
		text.getTextProperty(kTextPropertyForeColor, read);
		TS_ASSERT(read.color == TextColor(0xFFFF, 0, 0));

		Actions hilite;
		action = hilite.action(12300);
		hilite.parameterLong(action, 1);
		hilite.parameterLong(action, 4);
		hilite.parameter(action, graphicsMode(0, 0xFFFF, 0));
		TS_ASSERT_EQUALS(run(*movie, 12300, hilite, action), kOk);
		text.getTextProperty(kTextPropertyHilite, read);
		TS_ASSERT_EQUALS(read.start, 1);
		TS_ASSERT_EQUALS(read.end, 4);
		TS_ASSERT(read.color == TextColor(0, 0xFFFF, 0));
	}

	void test_the_actions_of_the_keys_and_the_mouse() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		using namespace QuickTimeModern;

		Actions editable;
		Atom action = editable.action(12310);
		editable.parameterShort(action, 2);
		run(*movie, 12310, editable, action);

		Actions caret;
		action = caret.action(12293);
		caret.parameterLong(action, 5);
		caret.parameterLong(action, 5);
		run(*movie, 12293, caret, action);

		Actions key;
		action = key.action(12308);
		key.parameterShort(action, '!');
		TS_ASSERT_EQUALS(run(*movie, 12308, key, action), kOk);
		TS_ASSERT_EQUALS(textOf(text), "HELLO!");

		// A click at the third character puts the caret there: the action takes the place of the pointer of the host, which the
		// null system puts at the origin, so the caret goes to the start
		Actions mouse;
		action = mouse.action(12309);
		TS_ASSERT_EQUALS(run(*movie, 12309, mouse, action), kOk);
		TS_ASSERT_EQUALS(selectionOf(text).start, 0);
	}

	void test_the_actions_answer_the_errors_of_a_wrong_track_a_missing_parameter_and_a_code_that_is_not_one() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO"), Bytes(), true));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		// The second track is not a text track
		Actions actions;
		Atom action = actions.action(12310);
		actions.parameterShort(action, 2);
		TS_ASSERT_EQUALS(QuickTimeModernWiredWorld::run(*movie, 1, 12310, actions, action), kMediaTypesDontMatch);

		Actions missing;
		action = missing.action(12310);
		TS_ASSERT_EQUALS(run(*movie, 12310, missing, action), kParamErr);

		Actions notAnAction;
		action = notAnAction.action(12289);
		TS_ASSERT_EQUALS(run(*movie, 12289, notAnAction, action), kParamErr);
		action = notAnAction.action(11300);
		TS_ASSERT_EQUALS(run(*movie, 11300, notAnAction, action), kParamErr);
	}

	void test_the_earlier_releases_have_no_text_actions() {
		const QuickTime::Version versions[2] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		const int expected[2] = {-4, 0};
		for (int i = 0; i < 2; i++) {
			World world(versions[i]);
			QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO")));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			Actions actions;
			Atom action = actions.action(12310);
			actions.parameterShort(action, 2);
			QuickTimeModern::WiredTarget target;
			target.track = movie->trackAt(0);
			QuickTimeModern::WiredContext context(*movie->wired(), nullptr, target);
			QuickTimeModern::WiredActionList list;
			list.container = &actions.container;
			TS_ASSERT_EQUALS(movie->wired()->runAction(context, list, action), expected[i]);
		}
	}

	void test_the_actions_find_a_text_in_another_sample_go_there_and_highlight_it() {
		Common::Array<SampleSpec> samples;
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("ALPHA"), 600));
		samples.push_back(SampleSpec(QuickTimeModernTextTest::sampleOf("BETA GAMMA"), 600));
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(samples));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);

		// The search starts at the sample of the time 0 and goes to the next one, whose text is "BETA GAMMA": "gamma" is at 5
		QuickTime::TimeValue foundTime = -5;
		int32 foundOffset = 0;
		TS_ASSERT_EQUALS(text.findText(bytesOf("gamma"), 0, 0, foundTime, foundOffset), kOk);
		TS_ASSERT_EQUALS(foundTime, 600);
		TS_ASSERT_EQUALS(foundOffset, 5);

		// With the case that counts, "gamma" is not in the text
		foundOffset = 0;
		TS_ASSERT_EQUALS(text.findText(bytesOf("gamma"), 2, 0, foundTime, foundOffset), kOk);
		TS_ASSERT_EQUALS(foundTime, -1);
		TS_ASSERT_EQUALS(foundOffset, -1);

		// The first sample looked at is the one at the start time: "alpha" is in it at 0
		foundOffset = 0;
		TS_ASSERT_EQUALS(text.findText(bytesOf("alpha"), 1, 0, foundTime, foundOffset), kOk);
		TS_ASSERT_EQUALS(foundTime, 0);
		TS_ASSERT_EQUALS(foundOffset, 0);

		// Backwards from the end of the second sample, the last place of "a" in it counts: "BETA GAMMA" has it at 9
		foundOffset = 0;
		TS_ASSERT_EQUALS(text.findText(bytesOf("a"), 1 | 4, 600, foundTime, foundOffset), kOk);
		TS_ASSERT_EQUALS(foundTime, 600);
		TS_ASSERT_EQUALS(foundOffset, 9);

		// The action puts the movie at the time of the sample that it finds
		Actions find;
		Atom action = find.action(12305);
		find.parameterLong(action, 0);
		Bytes pascal;
		pascal.push_back(5);
		pascal = QuickTimeModernWiredTest::join(pascal, bytesOf("gamma"));
		find.parameter(action, pascal);
		find.parameter(action, graphicsMode(0, 0xFFFF, 0));
		TS_ASSERT_EQUALS(run(*movie, 12305, find, action), kOk);
		TS_ASSERT_EQUALS(movie->getCurrentTime(), 600);
	}

	void test_the_operands_read_the_state_of_the_text() {
		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO WORLD")));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setActive(true);
		movie->taskMovie(0);
		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		using namespace QuickTimeModern;
		text.setTextProperty(0, kTextPropertyEditState, numberData(3));
		text.setTextProperty(0, kTextPropertySelection, selectionData(2, 7));
		Data box;
		box.box = Common::Rect(10, 5, 90, 30);
		text.setTextProperty(0, kTextPropertyTextBox, box);

		const int32 codes[9] = {6144, 6146, 6147, 6148, 6149, 6150, 6151, 6152, 6153};
		const float expected[9] = {3, 2, 7, 10, 5, 90, 30, 11, 0};
		for (int i = 0; i < 9; i++) {
			Actions actions;
			Atom oprn = actions.add(0, "oprn", 0);
			Atom value = actions.add(oprn, (uint32)codes[i], 1);
			WiredTarget target;
			target.track = movie->trackAt(0);
			WiredContext context(*movie->wired(), nullptr, target);
			WiredActionList list;
			list.container = &actions.container;
			WiredValue out;
			TS_ASSERT_EQUALS(movie->wired()->findOperandProvider(codes[i])->evaluate(context, codes[i], list, value, out), kOk);
			TS_ASSERT_EQUALS(out.number, expected[i]);
		}

		// The text between two characters is the text of the selection that the operand gives, and the selection stays
		Actions copy;
		Atom oprn = copy.add(0, "oprn", 0);
		Atom value = copy.add(oprn, 6145, 1);
		copy.parameterLong(value, 6);
		copy.parameterLong(value, 11);
		WiredTarget target;
		target.track = movie->trackAt(0);
		WiredContext context(*movie->wired(), nullptr, target);
		WiredActionList list;
		list.container = &copy.container;
		WiredValue out;
		TS_ASSERT_EQUALS(movie->wired()->findOperandProvider(6145)->evaluate(context, 6145, list, value, out), kOk);
		TS_ASSERT(out.isText);
		TS_ASSERT_EQUALS(out.text, "WORLD");
		TS_ASSERT_EQUALS(selectionOf(text).start, 2);
		TS_ASSERT_EQUALS(selectionOf(text).end, 7);

		// A track that is not a text track has no such property
		Actions other;
		oprn = other.add(0, "oprn", 0);
		value = other.add(oprn, 6152, 1);
		list.container = &other.container;
		target.track = movie->trackAt(0);
		WiredContext again(*movie->wired(), nullptr, target);
		TS_ASSERT_EQUALS(movie->wired()->findOperandProvider(6152)->evaluate(again, 6152, list, value, out), kOk);
	}

	void test_the_first_frame_and_the_idle_events_run_the_actions_of_the_text() {
		// A frame event that sets the edit state to 3 when the sample comes on show
		Common::Array<Bytes> action;
		action.push_back(leaf(MKTAG('w', 'h', 'i', 'c'), 1, be32(12310)));
		action.push_back(leaf(MKTAG('p', 'a', 'r', 'm'), 1, be16(3)));
		Common::Array<Bytes> actions;
		actions.push_back(node(MKTAG('a', 'c', 't', 'n'), 1, action));
		Common::Array<Bytes> frames;
		frames.push_back(node(MKTAG('f', 'r', 'a', 'm'), 1, actions));
		const Bytes frameAtoms = QuickTimeModernTextTest::atomOf("fram", container(frames));

		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO", frameAtoms), properties(false)));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeModern::TextMediaHandler &text = *textHandler(movie);
		TS_ASSERT_EQUALS(number(text, QuickTimeModern::kTextPropertyEditState), 0);
		movie->setActive(true);
		movie->taskMovie(0);
		movie->setActive(true);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(number(text, QuickTimeModern::kTextPropertyEditState), 3);
	}

	void test_the_idle_event_is_made_every_period_of_the_track() {
		// An idle event that sets the edit state to 4, every 60 ticks: a second
		const Bytes eventAtoms = QuickTimeModernTextTest::atomOf("evnt", eventActions(MKTAG('i', 'd', 'l', 'e'), 4));

		World world(QuickTime::kVersion5_02);
		QuickTimeModern::ModernMovie *movie = world.openFile(textMovie(oneSample("HELLO", eventAtoms), properties(false, 60)));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		using namespace QuickTimeModern;
		TextMediaHandler &text = *textHandler(movie);
		movie->setActive(true);
		movie->taskMovie(0);
		movie->setActive(true);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(number(text, kTextPropertyEditState), 4);

		// The period has not passed: no other event
		text.setTextProperty(0, kTextPropertyEditState, numberData(0));
		world.clock.advance(500);
		movie->setActive(true);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(number(text, kTextPropertyEditState), 0);

		world.clock.advance(600);
		movie->setActive(true);
		movie->taskMovie(0);
		TS_ASSERT_EQUALS(number(text, kTextPropertyEditState), 4);
	}

	// The behaviors of the links (5.02)

	// A text with one link that has a behavior: the five styles of its states (normal, outside, inside, pressed, released) are the
	// styles 1 to 5 of the list, each with a face of its number and a colour that has the number in it
	static Bytes behaviorAtoms(uint32 flags) {
		Common::Array<Bytes> styles;
		for (uint32 i = 1; i <= 5; i++) {
			Common::Array<Bytes> parts;
			parts.push_back(leaf(MKTAG('h', 'f', 'a', 'c'), 1, QuickTimeTestAtoms::Writer().u8(i).u8(0).u8(0).u8(0).data()));
			parts.push_back(leaf(MKTAG('h', 'c', 'o', 'l'), 1, QuickTimeTestAtoms::Writer().u16(i).u16(0).u16(i * 2).data()));
			styles.push_back(node(MKTAG('s', 't', 'y', 'l'), i, parts));
		}

		Common::Array<Bytes> link;
		link.push_back(leaf(MKTAG('s', 't', 'r', 't'), 1, be32(3)));
		link.push_back(leaf(MKTAG('e', 'n', 'd', ' '), 1, be32(7)));
		link.push_back(leaf(MKTAG('b', 'e', 'h', 'a'), 1, QuickTimeTestAtoms::Writer().u32(1).u32(1).u32(3).u32(4).u32(5).data()));

		Common::Array<Bytes> hyper;
		hyper.push_back(node(MKTAG('h', 't', 'x', 't'), 1, link));
		hyper.push_back(node(MKTAG('b', 's', 't', 'l'), 1, styles));

		// The flags are read in the byte order of the computer of the original: the number 1 is its first byte
		hyper.push_back(leaf(MKTAG('b', 'f', 'l', 'g'), 1, QuickTimeTestAtoms::Writer().u8(flags).u8(0).u8(0).u8(0).data()));

		Common::Array<Bytes> root;
		root.push_back(node(MKTAG('w', 't', 'x', 't'), 1, hyper));
		return QuickTimeModernTextTest::atomOf("wtxt", container(root));
	}

	void test_the_pointer_over_a_link_adds_the_actions_of_the_style_of_its_behavior() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("GO HERE NOW", behaviorAtoms(0)), _fonts, properties(false));
		rig.seekTo(0);

		WiredEvent event;
		event.type = kWiredEventEnter;
		WiredActionList list;
		bool notHandled = false;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 1, list, notHandled), kOk);
		TS_ASSERT(list.container != nullptr);
		if (!list.container)
			return;

		// The pointer goes in: the style 3 (inside). The colour action is put first, before the face action
		const uint32 actionType = MKTAG('a', 'c', 't', 'n');
		TS_ASSERT_EQUALS(list.container->countChildren(list.parent, actionType), 2u);
		const Atom color = list.container->findChild(list.parent, actionType, 1);
		const Atom face = list.container->findChild(list.parent, actionType, 2);
		uint32 size = 0;
		const byte *which = list.container->dataOf(list.container->findChild(color, MKTAG('w', 'h', 'i', 'c'), 1), size);
		TS_ASSERT(which != nullptr);
		TS_ASSERT_EQUALS(READ_BE_UINT32(which), 12307u);
		which = list.container->dataOf(list.container->findChild(face, MKTAG('w', 'h', 'i', 'c'), 1), size);
		TS_ASSERT_EQUALS(READ_BE_UINT32(which), 12306u);

		// The link is written as the computer of the original writes a number, the face as it is in the style, the colour after
		// four bytes for the mode
		const byte *index = list.container->dataOf(list.container->findChild(face, MKTAG('p', 'a', 'r', 'm'), 1), size);
		TS_ASSERT_EQUALS(size, 2u);
		TS_ASSERT_EQUALS(index[0], 1);
		TS_ASSERT_EQUALS(index[1], 0);
		const byte *faceBytes = list.container->dataOf(list.container->findChild(face, MKTAG('p', 'a', 'r', 'm'), 2), size);
		TS_ASSERT_EQUALS(size, 4u);
		TS_ASSERT_EQUALS(faceBytes[0], 3);
		const byte *colorBytes = list.container->dataOf(list.container->findChild(color, MKTAG('p', 'a', 'r', 'm'), 2), size);
		TS_ASSERT_EQUALS(size, 10u);
		TS_ASSERT_EQUALS(colorBytes[3], 0);
		TS_ASSERT_EQUALS(READ_BE_UINT16(colorBytes + 4), 3u);
		TS_ASSERT_EQUALS(READ_BE_UINT16(colorBytes + 8), 6u);

		// The pointer goes out: the style 2 (outside)
		event.type = kWiredEventExit;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 1, list, notHandled), kOk);
		TS_ASSERT(list.container != nullptr);
		faceBytes = list.container->dataOf(list.container->findChild(list.container->findChild(list.parent, actionType, 2), MKTAG('p', 'a', 'r', 'm'), 2), size);
		TS_ASSERT_EQUALS(faceBytes[0], 1);

		// The button goes down: the style 4 (pressed); a click on another link is ignored while this one lasts
		event.type = kWiredEventClick;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 1, list, notHandled), kOk);
		faceBytes = list.container->dataOf(list.container->findChild(list.container->findChild(list.parent, actionType, 2), MKTAG('p', 'a', 'r', 'm'), 2), size);
		TS_ASSERT_EQUALS(faceBytes[0], 4);
		TS_ASSERT_EQUALS(number(*rig.handler, kTextPropertyActiveLink), 0);
	}

	void test_the_frame_event_gives_the_first_styles_of_the_links() {
		using namespace QuickTimeModern;
		TextRig rig(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("GO HERE NOW", behaviorAtoms(0)), _fonts, properties(false));
		rig.seekTo(0);

		WiredEvent event;
		event.type = kWiredEventFrame;
		WiredActionList list;
		bool notHandled = false;
		TS_ASSERT_EQUALS(rig.handler->actionsForEvent(event, 0, list, notHandled), kOk);
		TS_ASSERT(list.container != nullptr);
		if (!list.container)
			return;

		// One link: the style 1 as two actions, in the root of the list
		TS_ASSERT_EQUALS(list.parent, 0u);
		TS_ASSERT_EQUALS(list.container->countChildren(0, MKTAG('a', 'c', 't', 'n')), 2u);
	}

	void test_the_link_that_is_on_at_the_start_follows_the_flags_of_the_behaviors() {
		using namespace QuickTimeModern;

		// With the flag of the click, and the normal style that is the style of the inside, the link is on from the start: the
		// normal style (1) and the style of the inside (3) are not the same here, so none is
		TextRig none(QuickTime::kVersion5_02, oneLeftDescription(), oneSample("GO HERE NOW", behaviorAtoms(1)), _fonts, properties(false));
		none.seekTo(0);
		TS_ASSERT_EQUALS(number(*none.handler, kTextPropertyActiveLink), 0);

		// The pointer goes in and the click flag has it on only after a trigger: the link is on then, and its text can be read
		WiredEvent event;
		event.type = kWiredEventClickEndTrigger;
		WiredActionList list;
		bool notHandled = false;
		none.handler->actionsForEvent(event, 1, list, notHandled);
		TS_ASSERT_EQUALS(number(*none.handler, kTextPropertyActiveLink), 1);
		Data read;
		TS_ASSERT_EQUALS(none.handler->getTextProperty(kTextPropertyActiveLinkText, read), kOk);
		TS_ASSERT_EQUALS(stringOf(read.bytes), "HERE");
	}
};
