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

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/fs.h"
#include "graphics/surface.h"
#include "common/str.h"
#include "common/stream.h"

#include "test/system/null_osystem.h"

#include "video/quicktime/modern/indexed.h"
#include "video/quicktime/modern/indexed_tables.h"

// forbidden.h hides getenv unless this header was the first to include it
#undef getenv

class QuickTimeModernIndexedTestSuite : public CxxTest::TestSuite {
	// The hash of a lookup as the output of the original QuickTime engine for the same table was
	// reduced to it: the bytes of every entry, the lowest first.
	static uint64 hashOf(const uint32 *entries) {
		uint64 h = 1469598103934665603ull;
		for (uint i = 0; i < QuickTimeModern::kDitherLookupCells; i++) {
			for (int k = 0; k < 4; k++)
				h = (h ^ (byte)(entries[i] >> (8 * k))) * 1099511628211ull;
		}

		return h;
	}

	static uint64 parseHex(const Common::String &text) {
		uint64 value = 0;
		for (uint i = 0; i < text.size(); i++) {
			char c = text[i];
			int digit = (c >= '0' && c <= '9') ? c - '0' : (c >= 'a' && c <= 'f') ? c - 'a' + 10 : -1;
			if (digit < 0)
				break;

			value = (value << 4) | (uint64)digit;
		}

		return value;
	}

public:
	void test_the_default_palettes_run_from_white_to_black() {
		for (uint depth = 1; depth <= 8; depth *= 2) {
			const byte *rgb = QuickTimeModern::defaultIndexedPalette(depth);
			uint last = (1u << depth) - 1;
			TS_ASSERT_EQUALS(rgb[0], 255);
			TS_ASSERT_EQUALS(rgb[1], 255);
			TS_ASSERT_EQUALS(rgb[2], 255);
			TS_ASSERT_EQUALS(rgb[last * 3], 0);
			TS_ASSERT_EQUALS(rgb[last * 3 + 1], 0);
			TS_ASSERT_EQUALS(rgb[last * 3 + 2], 0);
		}

		const byte *grey = QuickTimeModern::defaultIndexedPalette(2);
		TS_ASSERT_EQUALS(grey[3], 172);
		TS_ASSERT_EQUALS(grey[6], 85);
	}

	void test_the_inverse_table_finds_the_nearest_entry_of_the_ends() {
		const byte *inverse = QuickTimeModern::defaultInverseTable(8);
		TS_ASSERT_EQUALS(inverse[0], 255);       // black cell: the entry that is black
		TS_ASSERT_EQUALS(inverse[4095], 0);      // white cell
		const byte *mono = QuickTimeModern::defaultInverseTable(1);
		TS_ASSERT_EQUALS(mono[0], 1);
		TS_ASSERT_EQUALS(mono[4095], 0);
	}

	void test_the_grey_levels_of_the_two_colour_device_go_to_its_two_entries() {
		byte links[256];
		QuickTimeModern::buildGrayLinks(QuickTimeModern::defaultIndexedPalette(1), 2, links);
		TS_ASSERT_EQUALS(links[0], 1);    // black
		TS_ASSERT_EQUALS(links[127], 1);
		TS_ASSERT_EQUALS(links[128], 0);  // white
		TS_ASSERT_EQUALS(links[255], 0);
	}

	void test_a_device_of_greys_is_recognised_and_a_colour_one_is_not() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::IndexedDevice greys(version), colors(version);
		greys.setPalette(2, QuickTimeModern::defaultIndexedPalette(2), 4);
		colors.setPalette(4, QuickTimeModern::defaultIndexedPalette(4), 16);
		TS_ASSERT(greys.isGray());
		TS_ASSERT(greys.isStandard());
		TS_ASSERT(!colors.isGray());
		TS_ASSERT(colors.isStandard());

		// a copy goes by luminance on the grey device and by the inverse table on the colour one
		TS_ASSERT_EQUALS(greys.quantize(255, 0, 0), greys.grayEntry((5 * 255) >> 4));
		TS_ASSERT_EQUALS(greys.mapped(255, 0, 0), greys.nearest(255, 0, 0));
	}

	void test_the_colours_of_a_colour_table_have_16_bit_components_on_the_grey_devices() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::IndexedDevice mono(version), greys(version);
		mono.setPalette(1, QuickTimeModern::defaultIndexedPalette(1), 2);
		greys.setPalette(2, QuickTimeModern::defaultIndexedPalette(2), 4);

		// 9 green + 5 red + 2 blue is 2041: 127 of 255 in the pixels of a direct picture, which is
		// black, and just over half in a colour table, which is white
		TS_ASSERT_EQUALS(mono.quantize(1, 226, 1), 1);
		TS_ASSERT_EQUALS(mono.quantizeEntry(1, 226, 1), 0);

		// 3411 is 213 of 255 for a pixel and just over 214 for a colour of a table, where the entry
		// of 172 gives way to the white one
		TS_ASSERT_EQUALS(greys.quantize(222, 255, 3), 1);
		TS_ASSERT_EQUALS(greys.quantizeEntry(222, 255, 3), 0);

		// the colour devices go by the inverse table in both cases
		QuickTimeModern::IndexedDevice colors(version);
		colors.setPalette(4, QuickTimeModern::defaultIndexedPalette(4), 16);
		TS_ASSERT_EQUALS(colors.quantizeEntry(200, 30, 90), colors.quantize(200, 30, 90));
	}

	void test_the_dither_of_the_two_colour_device_is_a_halftone() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::IndexedDevice device(version);
		device.setPalette(1, QuickTimeModern::defaultIndexedPalette(1), 2);

		Graphics::Surface source, target;
		source.create(16, 4, Graphics::PixelFormat::createFormatRGB24());
		target.create(16, 4, Graphics::PixelFormat::createFormatCLUT8());
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 16; x++) {
				byte *p = (byte *)source.getBasePtr(x, y);
				p[0] = p[1] = p[2] = 128;
			}
		}

		QuickTimeModern::TransferOptions options;
		options.mode.mode = QuickTimeModern::kModeDitherCopy;
		QuickTimeModern::transferRect(QuickTimeModern::TransferSource(source), Common::Rect(16, 4),
			QuickTimeModern::TransferTarget(target, 1, QuickTimeModern::defaultIndexedPalette(1), 2), Common::Rect(16, 4), options, version);

		// a flat middle grey is half black and half white
		int black = 0;
		for (int y = 0; y < 4; y++) {
			for (int x = 0; x < 16; x++)
				black += *(const byte *)target.getBasePtr(x, y);
		}

		TS_ASSERT(black >= 28 && black <= 36);
		source.free();
		target.free();
	}

	void test_a_device_finds_the_entry_of_a_colour() {
		QuickTime::Version version = QuickTime::kVersion4_12;
		QuickTimeModern::IndexedDevice device(version);
		device.setPalette(1, QuickTimeModern::defaultIndexedPalette(1), 2);
		TS_ASSERT_EQUALS(device.nearest(0, 0, 0), 1);
		TS_ASSERT_EQUALS(device.nearest(255, 255, 255), 0);
	}

	void test_the_lookup_of_3_0_is_not_the_one_of_4_12() {
		QuickTime::Version old = QuickTime::kVersion3_0;
		QuickTime::Version newer = QuickTime::kVersion4_12;
		QuickTimeModern::IndexedDevice first(old), second(newer);
		first.setPalette(8, QuickTimeModern::defaultIndexedPalette(8), 256);
		second.setPalette(8, QuickTimeModern::defaultIndexedPalette(8), 256);
		TS_ASSERT(hashOf(first.ditherLookup()) != hashOf(second.ditherLookup()));
	}

	// The lookups of the four default devices, built for the three releases, equal the output of
	// the original (file lookups.txt of the folder that QUICKTIME_MCOMP_REFERENCE names: release,
	// depth, hash).
	void test_the_lookups_of_the_default_devices_equal_the_reference_output() {
		const char *folder = getenv("QUICKTIME_MCOMP_REFERENCE");
		if (!folder || !*folder)
			return;

		Common::install_null_g_system();
		Common::FSNode node(Common::Path(Common::String(folder)).appendComponent("lookups.txt"));
		Common::SeekableReadStream *stream = node.createReadStream();
		TS_ASSERT(stream != nullptr);
		uint compared = 0;

		while (stream && !stream->eos()) {
			Common::String line = stream->readLine();
			uint firstSpace = line.findFirstOf(' ');
			uint secondSpace = firstSpace == Common::String::npos ? firstSpace : line.findFirstOf(' ', firstSpace + 1);
			if (secondSpace == Common::String::npos)
				continue;

			int release = atoi(line.substr(0, firstSpace).c_str());
			int depth = atoi(line.substr(firstSpace + 1, secondSpace - firstSpace - 1).c_str());
			uint64 expected = parseHex(line.substr(secondSpace + 1));

			QuickTime::Version version = release == 3 ? QuickTime::kVersion3_0 : (release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02);
			QuickTimeModern::IndexedDevice device(version);
			device.setPalette(depth, QuickTimeModern::defaultIndexedPalette(depth), 1u << depth);
			TS_ASSERT_EQUALS(hashOf(device.ditherLookup()), expected);
			compared++;
		}

		TS_ASSERT_EQUALS(compared, 12u);
		delete stream;

		// the table that stands for the grey levels of the black and white device and of the four
		// grey device
		Common::FSNode linksNode(Common::Path(Common::String(folder)).appendComponent("links.txt"));
		Common::SeekableReadStream *links = linksNode.createReadStream();
		TS_ASSERT(links != nullptr);
		uint linksCompared = 0;

		while (links && !links->eos()) {
			Common::String line = links->readLine();
			uint space = line.findFirstOf(' ');
			if (space == Common::String::npos)
				continue;

			int depth = atoi(line.substr(0, space).c_str());
			uint64 expected = parseHex(line.substr(space + 1));
			byte table[256];
			QuickTimeModern::buildGrayLinks(QuickTimeModern::defaultIndexedPalette(depth), 1u << depth, table);
			uint64 h = 1469598103934665603ull;
			for (int i = 0; i < 256; i++)
				h = (h ^ table[i]) * 1099511628211ull;

			TS_ASSERT_EQUALS(h, expected);
			linksCompared++;
		}

		TS_ASSERT_EQUALS(linksCompared, 2u);
		delete links;
		Common::uninstall_null_g_system();
	}
};
