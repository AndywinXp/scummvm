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

// The font that a text has when its description names one: the name if the fonts have it, and from
// 5.02 the first of the alternate names of the sample that they have.

class QuickTimeModernTextAlternateFontsTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::HandlerRig Rig;
	typedef QuickTimeModernTextTest::Bytes Bytes;

	// Fonts of squares that have only some names and write down what they were asked for
	class ListedFonts : public QuickTimeModernTextTest::BlockFontSource {
	public:
		ListedFonts() : _lastId(-1) {}

		void has(const char *name) { _names.push_back(name); }

		bool hasFont(const Common::String &name) const override {
			for (uint i = 0; i < _names.size(); i++) {
				if (_names[i] == name)
					return true;
			}

			return false;
		}

		const Graphics::Font *font(const QuickTimeModern::TextFontRequest &request) const override {
			_lastName = request.name;
			_lastId = request.fontId;
			return QuickTimeModernTextTest::BlockFontSource::font(request);
		}

		mutable Common::String _lastName;
		mutable int _lastId;

	private:
		Common::Array<Common::String> _names;
	};

	bool _systemInstalled;

	static Bytes alternateAtom(const char *first, const char *second, const char *third) {
		using namespace QuickTimeModernTextTest;
		Writer w;
		const char *names[3] = {first, second, third};
		for (uint i = 0; i < 3; i++) {
			if (!names[i])
				continue;

			w.u8((uint8)strlen(names[i]));
			for (const char *c = names[i]; *c; c++)
				w.u8((uint8)*c);
		}

		return atomOf("altf", w.data());
	}

	// The font that a sample asks for when it is drawn
	static void draw(QuickTime::Version version, const DescSpec &spec, const Bytes &atoms, ListedFonts &fonts) {
		using namespace QuickTimeModernTextTest;
		Rig rig(version, oneDescription(spec), samplesOf(SampleSpec(sampleOf("ABC", atoms), 600)), 160, 48, 32, &fonts);
		rig.seekTo(0);
	}

public:
	QuickTimeModernTextAlternateFontsTestSuite() : _systemInstalled(false) {}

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

	void test_the_sample_lists_the_alternate_names_as_pascal_strings() {
		using namespace QuickTimeModernTextTest;
		QuickTimeModern::TextSample sample;
		const Bytes bytes = sampleOf("ABC", alternateAtom("One", "", "Three"));
		TS_ASSERT(sample.parse(bytes, MKTAG('t', 'e', 'x', 't'), true, true, 1, true));
		TS_ASSERT_EQUALS(sample.alternateFonts.size(), 3u);
		TS_ASSERT_EQUALS(sample.alternateFonts[0], "One");
		TS_ASSERT_EQUALS(sample.alternateFonts[1], "");
		TS_ASSERT_EQUALS(sample.alternateFonts[2], "Three");

		QuickTimeModern::TextSample ignored;
		TS_ASSERT(ignored.parse(bytes, MKTAG('t', 'e', 'x', 't'), true, true, 1, false));
		TS_ASSERT(ignored.alternateFonts.empty());
	}

	void test_the_first_alternate_name_that_the_fonts_have_is_the_font_of_5_02() {
		DescSpec spec;
		spec.fontName = "Missing";
		ListedFonts fonts;
		fonts.has("Second");
		fonts.has("Third");
		draw(QuickTime::kVersion5_02, spec, alternateAtom("Nope", "Second", "Third"), fonts);

		TS_ASSERT_EQUALS(fonts._lastName, "Second");
	}

	void test_the_name_of_the_description_is_tried_first() {
		DescSpec spec;
		spec.fontName = "Main";
		ListedFonts fonts;
		fonts.has("Main");
		fonts.has("Second");
		draw(QuickTime::kVersion5_02, spec, alternateAtom("Second", nullptr, nullptr), fonts);

		TS_ASSERT_EQUALS(fonts._lastName, "Main");
	}

	void test_no_name_that_the_fonts_have_is_the_font_of_the_application() {
		DescSpec spec;
		spec.fontName = "Missing";
		spec.font = 7;
		ListedFonts fonts;
		draw(QuickTime::kVersion5_02, spec, alternateAtom("Nope", "Never", nullptr), fonts);

		TS_ASSERT_EQUALS(fonts._lastName, "");
		TS_ASSERT_EQUALS(fonts._lastId, 1);
	}

	void test_the_releases_before_5_02_do_not_read_the_alternate_names() {
		DescSpec spec;
		spec.fontName = "Missing";
		spec.font = 7;
		ListedFonts fonts;
		fonts.has("Second");
		draw(QuickTime::kVersion4_12, spec, alternateAtom("Second", nullptr, nullptr), fonts);

		TS_ASSERT_EQUALS(fonts._lastName, "");
		TS_ASSERT_EQUALS(fonts._lastId, 1);
	}

	void test_a_description_without_a_name_has_no_name_to_replace() {
		DescSpec spec;
		spec.font = 7;
		ListedFonts fonts;
		fonts.has("Second");
		draw(QuickTime::kVersion5_02, spec, alternateAtom("Second", nullptr, nullptr), fonts);

		TS_ASSERT_EQUALS(fonts._lastName, "");
		TS_ASSERT_EQUALS(fonts._lastId, 7);
	}
};
