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
#include "test/video/quicktime/modern_video_support.h"
#include "video/quicktime/modern/text.h"

// A text sample that carries its text as a picture: the picture is decoded into the box of the text in place of the
// characters, and a highlight is marked over it by the lines and the places of the characters that the sample gives. The
// picture is made by a codec of the test that gives one grey level; the record of the description starts at the atom of the
// picture, whose size and type are the first two fields of the record.

class QuickTimeModernTextPictureTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernTextTest::DescSpec DescSpec;
	typedef QuickTimeModernTextTest::SampleSpec SampleSpec;
	typedef QuickTimeModernTextTest::HandlerRig Rig;
	typedef QuickTimeModernTextTest::TextColor TextColor;
	typedef QuickTimeTestAtoms::Bytes Bytes;
	typedef QuickTimeTestAtoms::Writer Writer;

	bool _systemInstalled;
	QuickTimeModernTextTest::BlockFontSource _fonts;

	static const uint kGrey = 200;

	// An image description of 86 bytes: its type is the one of the codec of the test
	static Bytes imageRecord(uint16 width, uint16 height) {
		Writer w;
		w.u32(86).u32(MKTAG('i', 'd', 's', 'c')).u32(0).u16(0).u16(1).u16(0).u16(0).u32(0).u32(0).u32(0x200);
		w.u16(width).u16(height).u32(0x480000).u32(0x480000).u32(0).u16(1).zeros(32).u16(24).u16((uint16)-1);
		return w.data();
	}

	// The data that the codec of the test takes: a key frame with the grey level
	static Bytes pictureData(byte level) {
		Bytes data;
		data.push_back(1);
		data.push_back(level);
		data.push_back(0);
		data.push_back(0);
		return data;
	}

	static Bytes pictureAtom(byte level) {
		return QuickTimeModernTextTest::atomOf("imag", QuickTimeTestAtoms::join(imageRecord(16, 16), QuickTimeModernTextTest::atomOf("idat", pictureData(level))));
	}

	// The lines and the places of the characters of "ABC", ten pixels for each character
	static Bytes metricsAtom(const TextColor &background) {
		Writer header;
		header.u16(background.red).u16(background.green).u16(background.blue).u32(3).u16(0);
		Writer lines;
		lines.u16(1).u16(0).u16(2).u16(12).u16(30);
		Writer places;
		places.u16(4).u16(0).u16(10).u16(20).u16(30);
		return QuickTimeModernTextTest::atomOf("metr", QuickTimeTestAtoms::join(header.data(), QuickTimeModernTextTest::atomOf("Ldat", lines.data()),
			QuickTimeModernTextTest::atomOf("cdat", places.data())));
	}

	// The picture covers the box: 100 by 20 at the corner of the track
	static Bytes boxAtom() {
		return QuickTimeModernTextTest::boxAtom(0, 0, 20, 100);
	}

	static DescSpec description(uint32 flags = 0) {
		DescSpec spec;
		spec.flags = flags;
		spec.justification = QuickTimeModern::kTextJustifyLeft;
		spec.background = TextColor(0xFFFF, 0xFFFF, 0xFFFF);
		spec.color = TextColor(0, 0, 0);
		return spec;
	}

	struct Picture {
		Rig rig;
		QuickTimeModernVideoTest::SumCodec *codec;

		Picture(QuickTime::Version version, const DescSpec &spec, const Bytes &atoms, bool withCodec = true) : rig(version, QuickTimeModernTextTest::oneDescription(spec),
				QuickTimeModernTextTest::samplesOf(SampleSpec(QuickTimeModernTextTest::sampleOf("ABC", atoms), 600)), 160, 48, 32, nullptr), codec(nullptr) {
			if (!withCodec)
				return;

			codec = new QuickTimeModernVideoTest::SumCodec();
			QuickTime::ComponentInfo info;
			info.name = "Sum";
			rig.host._manager.registerComponent(QuickTime::ComponentDescription(QuickTimeModern::kImageCodecComponentType, MKTAG('i', 'd', 's', 'c'),
				MKTAG('s', 'u', 'm', '!')), info, codec, QuickTime::kRegisterOwned);
		}
	};

public:
	QuickTimeModernTextPictureTestSuite() : _systemInstalled(false) {}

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

	void test_the_atom_of_a_picture_gives_the_record_and_the_data() {
		using namespace QuickTimeModernTextTest;
		const Bytes bytes = sampleOf("ABC", QuickTimeTestAtoms::join(pictureAtom(7), metricsAtom(TextColor(1, 2, 3))));
		QuickTimeModern::TextSample sample;
		TS_ASSERT(sample.parse(bytes, MKTAG('t', 'e', 'x', 't'), true, true, 1));
		TS_ASSERT(sample.hasExtensions);
		TS_ASSERT(sample.hasImage);
		TS_ASSERT_EQUALS(sample.imageDescription.size(), 86u);
		TS_ASSERT_EQUALS(sample.imageData.size(), 4u);
		TS_ASSERT_EQUALS(sample.imageData[1], 7);
		TS_ASSERT(sample.metrics.present);
		TS_ASSERT(sample.metrics.background == TextColor(1, 2, 3));
		TS_ASSERT_EQUALS(sample.metrics.characterCount, 3u);
		TS_ASSERT_EQUALS(sample.metrics.lines.size(), 1u);
		TS_ASSERT_EQUALS(sample.metrics.lines[0].origin, 2);
		TS_ASSERT_EQUALS(sample.metrics.lines[0].horizontalExtent, 12);
		TS_ASSERT_EQUALS(sample.metrics.lines[0].verticalExtent, 30);
		TS_ASSERT_EQUALS(sample.metrics.positions.size(), 4u);
		TS_ASSERT_EQUALS(sample.metrics.positions[1], 10);
		TS_ASSERT_EQUALS(sample.metrics.textLength, 3);
	}

	void test_the_data_alone_takes_the_record_of_the_description() {
		using namespace QuickTimeModernTextTest;
		const Bytes bytes = sampleOf("ABC", atomOf("imag", atomOf("idat", pictureData(7))));
		QuickTimeModern::TextSample sample;
		TS_ASSERT(sample.parse(bytes, MKTAG('t', 'e', 'x', 't'), true, true, 1));
		TS_ASSERT(!sample.hasImage);
		TS_ASSERT_EQUALS(sample.imageData.size(), 4u);

		// a description that has the atom with the record after its header
		DescSpec spec = description();
		Writer atom;
		atom.u32(8 + 86).u32(MKTAG('i', 'd', 's', 'c')).bytes(imageRecord(16, 16));
		spec.atoms = atom.data();
		QuickTimeModern::TextDescription parsed;
		TS_ASSERT(parsed.parse(spec.make()));
		TS_ASSERT(parsed.hasImage);
		TS_ASSERT_EQUALS(parsed.imageDescription.size(), 86u);
	}

	void test_the_picture_is_drawn_in_the_box_and_the_text_is_not() {
		const QuickTime::Version versions[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		for (int v = 0; v < 3; v++) {
			Picture p(versions[v], description(), QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey)));
			p.rig.seekTo(0);

			// inside the box, also where a character would be: the grey of the picture; outside: the background
			const uint32 grey = p.rig.pixelOf(TextColor(0xC8C8, 0xC8C8, 0xC8C8));
			TS_ASSERT_EQUALS(p.rig.pixel(2, 2), grey);
			TS_ASSERT_EQUALS(p.rig.pixel(50, 10), grey);
			TS_ASSERT_EQUALS(p.rig.pixel(99, 19), grey);
			TS_ASSERT_EQUALS(p.rig.pixel(120, 10), p.rig.pixelOf(TextColor(0xFFFF, 0xFFFF, 0xFFFF)));
			TS_ASSERT_EQUALS(p.rig.pixel(50, 30), p.rig.pixelOf(TextColor(0xFFFF, 0xFFFF, 0xFFFF)));
		}
	}

	void test_a_picture_that_no_codec_decodes_leaves_the_background_and_no_text() {
		Picture p(QuickTime::kVersion4_12, description(), QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey)), false);
		p.rig.seekTo(0);
		const uint32 white = p.rig.pixelOf(TextColor(0xFFFF, 0xFFFF, 0xFFFF));
		TS_ASSERT_EQUALS(p.rig.pixel(2, 2), white);
		TS_ASSERT_EQUALS(p.rig.pixel(50, 10), white);
	}

	void test_the_flag_of_a_picture_that_is_not_opaque_draws_the_text() {
		Picture p(QuickTime::kVersion4_12, description(0x20000000u), QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey)));
		p.rig.seekTo(0);
		TS_ASSERT_EQUALS(p.rig.pixel(50, 10), p.rig.pixelOf(TextColor(0xFFFF, 0xFFFF, 0xFFFF)));
	}

	void test_the_picture_of_the_description_goes_with_the_data_of_the_sample() {
		using namespace QuickTimeModernTextTest;
		DescSpec spec = description();
		Writer atom;
		atom.u32(8 + 86).u32(MKTAG('i', 'd', 's', 'c')).bytes(imageRecord(16, 16));
		spec.atoms = atom.data();
		Picture p(QuickTime::kVersion4_12, spec, QuickTimeTestAtoms::join(boxAtom(), atomOf("imag", atomOf("idat", pictureData(kGrey)))));
		p.rig.seekTo(0);
		TS_ASSERT_EQUALS(p.rig.pixel(50, 10), p.rig.pixelOf(TextColor(0xC8C8, 0xC8C8, 0xC8C8)));
	}

	void test_the_highlight_is_marked_over_the_picture_by_the_places_of_the_characters() {
		using namespace QuickTimeModernTextTest;
		const TextColor grey(0xC8C8, 0xC8C8, 0xC8C8);
		const Bytes atoms = QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey), metricsAtom(grey), highlightAtom(1, 2));
		Picture p(QuickTime::kVersion4_12, description(), atoms);
		p.rig.seekTo(0);

		// the characters 1 up to 2 are at 10 to 20, with a pixel more at each side; the lines are 2 to 14 high; the pixels that are
		// the colour of the picture take the colour of the highlight
		const uint32 highlight = p.rig.pixelOf(TextColor(0x3333, 0xFFFF, 0xFFFF));
		TS_ASSERT_EQUALS(p.rig.pixel(15, 8), highlight);
		TS_ASSERT_EQUALS(p.rig.pixel(9, 8), highlight);
		TS_ASSERT_EQUALS(p.rig.pixel(20, 8), highlight);
		TS_ASSERT_EQUALS(p.rig.pixel(8, 8), p.rig.pixelOf(grey));
		TS_ASSERT_EQUALS(p.rig.pixel(21, 8), p.rig.pixelOf(grey));
		TS_ASSERT_EQUALS(p.rig.pixel(15, 1), p.rig.pixelOf(grey));
		TS_ASSERT_EQUALS(p.rig.pixel(15, 14), p.rig.pixelOf(grey));
	}

	void test_the_highlight_can_be_inverted_or_turned_off_by_the_flags() {
		using namespace QuickTimeModernTextTest;
		const TextColor grey(0xC8C8, 0xC8C8, 0xC8C8);
		const Bytes atoms = QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey), metricsAtom(grey), highlightAtom(1, 2));

		Picture inverse(QuickTime::kVersion4_12, description(QuickTimeModern::kTextInverseHighlight), atoms);
		inverse.rig.seekTo(0);
		TS_ASSERT_EQUALS(inverse.rig.pixel(15, 8), inverse.rig.pixelOf(TextColor(55 << 8, 55 << 8, 55 << 8)));

		Picture off(QuickTime::kVersion4_12, description(0x40000000u), atoms);
		off.rig.seekTo(0);
		TS_ASSERT_EQUALS(off.rig.pixel(15, 8), off.rig.pixelOf(grey));
	}

	void test_the_highlight_of_a_text_without_metrics_is_not_drawn_over_the_picture() {
		using namespace QuickTimeModernTextTest;
		Picture p(QuickTime::kVersion4_12, description(), QuickTimeTestAtoms::join(boxAtom(), pictureAtom(kGrey), highlightAtom(1, 2)));
		p.rig.seekTo(0);
		TS_ASSERT_EQUALS(p.rig.pixel(15, 8), p.rig.pixelOf(TextColor(0xC8C8, 0xC8C8, 0xC8C8)));
	}
};
