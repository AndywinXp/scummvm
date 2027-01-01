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

#include "common/array.h"
#include "common/fs.h"
#include "common/memstream.h"
#include "common/str.h"
#include "image/codecs/dither.h"

#include "test/video/quicktime/pixelfiles.h"
#include "video/quicktime/common/pixel/dither.h"
#include "video/quicktime/display.h"

class QuickTimePixelDitherTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
		_files.install(false);
	}

	void tearDown() {
		_files.remove();
	}

	void test_black_and_white() {
		static const byte palette[6] = { 0, 0, 0, 255, 255, 255 };
		QuickTime::DitherTable table;
		table.build(palette, 2, QuickTime::kVersion2_12);

		for (uint phase = 0; phase < 4; phase++) {
			TS_ASSERT_EQUALS(table.lookup(phase, 0), 0);
			TS_ASSERT_EQUALS(table.lookup(phase, 0x3FFF), 1);
		}
	}

	void test_phase_of_a_pixel() {
		// Rows take the phases 0, 3, 1, 2 and every column advances the phase by one
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(0, 0), 0u);
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(1, 0), 3u);
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(2, 0), 1u);
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(3, 0), 2u);
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(4, 5), 1u);
		TS_ASSERT_EQUALS(QuickTime::DitherTable::plane(3, 3), 1u);
	}

	void test_every_cell_gets_an_entry_of_the_palette() {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(4);
		for (int version = 0; version < 3; version++) {
			QuickTime::DitherTable table;
			table.build(display.palette, 16, releases[version]);
			for (uint i = 0; i < 0x10000; i++)
				TS_ASSERT(table.data()[i] < 16);
		}
	}

	// A palette that holds black and white seeds the same cells in every release, and the table is
	// the one of Image::DitherCodec
	void test_equal_to_scummvm_when_the_palette_has_black_and_white() {
		Common::Array<Palette> palettes;
		builtInPalettes(palettes);

		for (uint i = 0; i < palettes.size(); i++) {
			if (!palettes[i].hasBlackAndWhite)
				continue;

			byte *expected = Image::DitherCodec::createQuickTimeDitherTable(palettes[i].colors, palettes[i].count);
			for (int version = 0; version < 3; version++) {
				QuickTime::DitherTable table;
				table.build(palettes[i].colors, palettes[i].count, releases[version]);
				uint differing = countDifferences(table.data(), expected);
				if (differing)
					TS_FAIL(describe(palettes[i].name, "Image::DitherCodec", differing, releaseNames[version]).c_str());
			}

			delete[] expected;
		}
	}

	// Where the palette lacks black or white the releases before 2.12 start from both extreme
	// cells, and 2.12 equals Image::DitherCodec
	void test_scummvm_differences_for_palettes_without_black_or_white() {
		Common::Array<Palette> palettes;
		builtInPalettes(palettes);

		for (uint i = 0; i < palettes.size(); i++) {
			if (palettes[i].hasBlackAndWhite)
				continue;

			byte *expected = Image::DitherCodec::createQuickTimeDitherTable(palettes[i].colors, palettes[i].count);
			for (int version = 0; version < 3; version++) {
				QuickTime::DitherTable table;
				table.build(palettes[i].colors, palettes[i].count, releases[version]);
				uint differing = countDifferences(table.data(), expected);
				if (releases[version] == QuickTime::kVersion2_12 && differing)
					TS_FAIL(describe(palettes[i].name, "Image::DitherCodec", differing, releaseNames[version]).c_str());
				else if (differing)
					TS_WARN(describe(palettes[i].name, "Image::DitherCodec", differing, releaseNames[version]).c_str());
			}

			delete[] expected;
		}
	}

	// The tables of the original for the palettes of dither/palettes in the folder of
	// the references are dither/<release>/<name>.bin. The test also reports the palettes for which
	// Image::DitherCodec builds another table than the release.
	void test_equal_to_the_reference_tables() {
		if (!_files.installed())
			return;

		Common::String base = QuickTimePixelFiles::referenceFolder() + "/dither";
		Common::FSNode paletteDir(Common::Path(base + "/palettes", '/'));
		Common::FSList files;
		if (!paletteDir.getChildren(files, Common::FSNode::kListFilesOnly))
			return;

		static const char *const releaseDirs[3] = { "r1", "r2", "r212" };
		uint compared = 0, palettes = 0;
		Common::String report;
		for (uint i = 0; i < files.size(); i++) {
			Common::String fileName = files[i].getName();
			if (!fileName.hasSuffix(".pal"))
				continue;

			Common::String name(fileName.c_str(), fileName.size() - 4);
			Palette palette;
			if (!readPalette(files[i], palette))
				continue;

			palettes++;
			byte *scummvm = Image::DitherCodec::createQuickTimeDitherTable(palette.colors, palette.count);
			Common::String line;
			for (int version = 0; version < 3; version++) {
				Common::FSNode tableFile(Common::Path(base + "/" + releaseDirs[version] + "/" + name + ".bin", '/'));
				Common::SeekableReadStream *stream = tableFile.createReadStream();
				if (!stream)
					continue;

				byte reference[0x10000];
				if (stream->read(reference, sizeof(reference)) == sizeof(reference)) {
					QuickTime::DitherTable table;
					table.build(palette.colors, palette.count, releases[version]);
					uint differing = countDifferences(table.data(), reference);
					if (differing)
						TS_FAIL(describe(name, "the reference table", differing, releaseNames[version]).c_str());

					uint scummvmDiffering = countDifferences(scummvm, reference);
					if (scummvmDiffering)
						line += Common::String::format(" %s %u", releaseDirs[version], scummvmDiffering);

					compared++;
				}

				delete stream;
			}

			if (!line.empty())
				report += name + ":" + line + "\n";

			delete[] scummvm;
		}

		TS_ASSERT(compared > 0);
		Common::String title = Common::String::format("%u palettes, entries of Image::DitherCodec that differ from the release "
				"(r1: 1.1, r2: 2.01, r212: 2.12):\n", palettes);
		TS_WARN((title + report).c_str());
	}

private:
	struct Palette {
		Common::String name;
		byte colors[256 * 3];
		uint count;
		bool hasBlackAndWhite;
	};

	static const QuickTime::Version releases[3];
	static const char *const releaseNames[3];

	QuickTimePixelFiles::FileSystem _files;

	static Common::String describe(const Common::String &name, const char *other, uint differing, const char *release) {
		return Common::String::format("%s differs from %s in %u entries in release %s", name.c_str(), other, differing, release);
	}

	static uint countDifferences(const byte *a, const byte *b) {
		uint differing = 0;
		for (uint i = 0; i < 0x10000; i++) {
			if (a[i] != b[i])
				differing++;
		}

		return differing;
	}

	static bool readPalette(const Common::FSNode &file, Palette &palette) {
		Common::SeekableReadStream *stream = file.createReadStream();
		if (!stream)
			return false;

		bool ok = false;
		uint count = stream->readUint16LE();
		if (count >= 1 && count <= 256 && stream->read(palette.colors, count * 3) == count * 3) {
			palette.count = count;
			palette.name = file.getName();
			ok = true;
		}

		delete stream;
		return ok;
	}

	static void add(Common::Array<Palette> &palettes, const char *name, const byte *colors, uint count) {
		Palette palette;
		palette.name = name;
		palette.count = count;
		memset(palette.colors, 0, sizeof(palette.colors));
		memcpy(palette.colors, colors, count * 3);

		bool black = false, white = false;
		for (uint i = 0; i < count; i++) {
			black = black || QuickTime::DitherTable::cell(colors[i * 3], colors[i * 3 + 1], colors[i * 3 + 2]) == 0;
			white = white || QuickTime::DitherTable::cell(colors[i * 3], colors[i * 3 + 1], colors[i * 3 + 2]) == 0x3FFF;
		}

		palette.hasBlackAndWhite = black && white;
		palettes.push_back(palette);
	}

	static void builtInPalettes(Common::Array<Palette> &palettes) {
		QuickTime::DisplayModel system = QuickTime::DisplayModel::forDepth(8);
		add(palettes, "system", system.palette, 256);

		QuickTime::DisplayModel vga = QuickTime::DisplayModel::forDepth(4);
		add(palettes, "vga16", vga.palette, 16);

		byte grey[256 * 3];
		for (uint i = 0; i < 256; i++)
			grey[i * 3] = grey[i * 3 + 1] = grey[i * 3 + 2] = (byte)i;
		add(palettes, "grey256", grey, 256);

		byte cube[216 * 3];
		memcpy(cube, system.palette + 10 * 3, sizeof(cube));
		add(palettes, "cube", cube, 216);

		byte noBlack[256 * 3];
		memcpy(noBlack, system.palette, sizeof(noBlack));
		noBlack[0] = noBlack[1] = noBlack[2] = 16;
		add(palettes, "no black", noBlack, 256);

		byte noWhite[256 * 3];
		memcpy(noWhite, system.palette, sizeof(noWhite));
		noWhite[255 * 3 + 2] = 223;
		noWhite[246 * 3 + 2] = 224;
		add(palettes, "no white", noWhite, 256);

		static const byte mid[6] = { 96, 96, 96, 160, 160, 160 };
		add(palettes, "two greys", mid, 2);

		static const byte red[3] = { 255, 0, 0 };
		add(palettes, "one red", red, 1);

		byte random[64 * 3];
		uint32 state = 12345;
		for (uint i = 0; i < sizeof(random); i++) {
			state = state * 1103515245 + 12345;
			random[i] = (byte)(state >> 16);
		}
		add(palettes, "random64", random, 64);
	}
};

const QuickTime::Version QuickTimePixelDitherTestSuite::releases[3] = { QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12 };
const char *const QuickTimePixelDitherTestSuite::releaseNames[3] = { "1.1", "2.01", "2.12" };
