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

// The byte kernels of the first-generation panorama player: the copy loops and the tables of the
// 8-bit display. The vectors are the output of the original code for the same input (the folder is
// named by QUICKTIME_VR_VECTORS).

#include <cxxtest/TestSuite.h>

#include "common/endian.h"

#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/display.h"
#include "video/quicktime/vr/legacy_blit.h"
#include "video/quicktime/vr/legacy_palette.h"

class QuickTimeVrLegacyKernelsTestSuite : public CxxTest::TestSuite {
	static const uint kBufferSize = 1 << 16;

	bool runBlit(const QuickTimeVrLegacyTest::Vector &vector, const QuickTimeVr::LegacyBlits &blits, int kind) {
		QuickTimeVrLegacyTest::VectorReader reader(vector.input);
		uint32 count = reader.u32();
		uint32 position = reader.u32();
		int32 step = (int32)reader.u32();
		int32 stride = (int32)reader.u32();
		uint32 length = reader.u32();
		uint32 lengthA = reader.u32();
		const byte *dataA = reader.bytes(lengthA);
		uint32 lengthB = reader.u32();
		const byte *dataB = reader.bytes(lengthB);

		Common::Array<byte> sourceA(kBufferSize);
		Common::Array<byte> sourceB(kBufferSize);
		Common::Array<byte> destination(kBufferSize);
		for (uint i = 0; i < kBufferSize; i++) {
			sourceA[i] = 0;
			sourceB[i] = 0;
			destination[i] = 0xAA;
		}

		for (uint i = 0; i < lengthA && i < kBufferSize; i++)
			sourceA[i] = dataA[i];

		for (uint i = 0; i < lengthB && i < kBufferSize; i++)
			sourceB[i] = dataB[i];

		// The destination starts in the middle of the buffer: a negative stride writes below it.
		byte *target = &destination[kBufferSize / 2];
		switch (kind) {
		case 0:
			blits.wide((int32)count, &sourceA[0], position, step, target, stride);
			break;
		case 1:
			blits.edge((int32)count, &sourceA[0], &sourceB[0], position, step, target, stride);
			break;
		case 2:
			blits.narrow(count, &sourceA[0], position, step, target, stride);
			break;
		default:
			blits.twin(count, &sourceA[0], &sourceB[0], position, step, target, stride);
			break;
		}

		if (vector.output.size() != length)
			return false;

		for (uint i = 0; i < length; i++) {
			if (target[i] != vector.output[i])
				return false;
		}

		return true;
	}

	struct BlitName {
		const char *function;
		QuickTimeVr::LegacyLayout layout;
		int kind;
	};

public:
	void testBlitVectors() {
		Common::String folder = QuickTimeVrLegacyTest::vectorFolder();
		if (folder.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		static const BlitName names[] = {
			{"QTVR_BlitPanoramaWide24", QuickTimeVr::kLegacyLayout24, 0},
			{"QTVR_BlitPanoramaEdge24", QuickTimeVr::kLegacyLayout24, 1},
			{"QTVR_BlitPanoramaNarrow24", QuickTimeVr::kLegacyLayout24, 2},
			{"QTVR_BlitPanoramaFinal24", QuickTimeVr::kLegacyLayout24, 3},
			{"QTVR_BlitPanoramaWide16Mode17", QuickTimeVr::kLegacyLayout555, 0},
			{"QTVR_BlitPanoramaEdge16Mode17", QuickTimeVr::kLegacyLayout555, 1},
			{"QTVR_BlitPanoramaNarrow16", QuickTimeVr::kLegacyLayout555, 2},
			{"QTVR_BlitPanoramaFinal16", QuickTimeVr::kLegacyLayout555, 3},
			{"QTVR_BlitPanoramaWide16Mode16", QuickTimeVr::kLegacyLayout565, 0},
			{"QTVR_BlitPanoramaEdge16Mode16", QuickTimeVr::kLegacyLayout565, 1}
		};

		uint total = 0;
		for (uint n = 0; n < ARRAYSIZE(names); n++) {
			Common::Array<QuickTimeVrLegacyTest::Vector> vectors;
			TS_ASSERT(QuickTimeVrLegacyTest::loadVectors(folder + "/blit.txt", names[n].function, vectors));

			uint wrong = 0;
			for (uint i = 0; i < vectors.size(); i++) {
				if (!runBlit(vectors[i], QuickTimeVr::legacyBlits(names[n].layout), names[n].kind))
					wrong++;
			}

			total += vectors.size();
			TSM_ASSERT_EQUALS(names[n].function, wrong, 0u);
		}

		TS_ASSERT(total > 100);
	}

	// The FNV-1a hash of a table.
	static uint32 hashOf(const byte *data, uint length) {
		uint32 hash = 0x811C9DC5u;
		for (uint i = 0; i < length; i++)
			hash = (hash ^ data[i]) * 0x01000193u;

		return hash;
	}

public:
	// The tables of the 256 colours of the display. The hashes are those of the tables that the
	// original builds for the same palette; the palettes of its recorded runs are made of random
	// words, which the real palettes are not.
	void testSystemPaletteTables() {
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(8);
		QuickTimeVr::LegacyDitherTables tables;
		tables.build(display.palette);

		TS_ASSERT_EQUALS(hashOf(tables.table(0), QuickTimeVr::LegacyDitherTables::kCells), 0xb426f107u);
		TS_ASSERT_EQUALS(hashOf(tables.table(1), QuickTimeVr::LegacyDitherTables::kCells), 0xbca33be0u);
		TS_ASSERT_EQUALS(hashOf(tables.table(2), QuickTimeVr::LegacyDitherTables::kCells), 0x9f3985bcu);
		TS_ASSERT_EQUALS(hashOf(tables.table(3), QuickTimeVr::LegacyDitherTables::kCells), 0xf107fa49u);

		// The darkest and the lightest cell belong to the highest numbered colour that falls in
		// them.
		TS_ASSERT_EQUALS((int)tables.index(0, 0, 0), 226);
		TS_ASSERT_EQUALS((int)tables.index(0, 0, 0x7FFF), 255);
	}

	// The pattern: a row repeats every four rows and each row is the one above shifted by three
	// columns.
	void testDitherPhases() {
		for (uint row = 0; row < 8; row++) {
			for (uint column = 0; column < 8; column++)
				TS_ASSERT_EQUALS(QuickTimeVr::LegacyDitherTables::phase(row, column), QuickTimeVr::LegacyDitherTables::phase(row + 4, column + 4));
		}

		TS_ASSERT_EQUALS(QuickTimeVr::LegacyDitherTables::phase(0, 0), 0u);
		TS_ASSERT_EQUALS(QuickTimeVr::LegacyDitherTables::phase(1, 0), 3u);
		TS_ASSERT_EQUALS(QuickTimeVr::LegacyDitherTables::phase(2, 0), 1u);
		TS_ASSERT_EQUALS(QuickTimeVr::LegacyDitherTables::phase(3, 1), 3u);
	}

	// The conversion of rows of 5-5-5 words to indices, with the tables that the vectors make from
	// a number. The vectors hold random words; a word of a picture has its top bit clear, and only
	// those are compared.
	void testDitherVectors() {
		Common::String folder = QuickTimeVrLegacyTest::vectorFolder();
		if (folder.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		Common::Array<QuickTimeVrLegacyTest::Vector> vectors;
		TS_ASSERT(QuickTimeVrLegacyTest::loadVectors(folder + "/dither.txt", "QTVR_Convert16BitPixelsTo8BitDithered", vectors));
		TS_ASSERT(vectors.size() >= 20);

		uint compared = 0;
		uint wrong = 0;
		for (uint i = 0; i < vectors.size(); i++) {
			QuickTimeVrLegacyTest::VectorReader reader(vectors[i].input);
			uint32 width = reader.u32();
			uint32 height = reader.u32();
			uint32 seed = reader.u32();

			// The table is a function of the number: one byte for each of the 65536 places of the
			// four tables.
			Common::Array<byte> tables(0x10000);
			for (uint32 k = 0; k < 0x10000; k++)
				tables[k] = (byte)((((uint32)(k * 2654435761u + seed * 40503u)) >> 11) & 0xFF);

			QuickTimeVr::LegacyDitherTables dither;
			dither.setTables(&tables[0]);

			// The rows of words are a multiple of four bytes long and the data of the vector is not
			// padded: the words that it does not give are zero.
			uint rowBytes = (2 * width + 3) & ~3u;
			Common::Array<byte> source(rowBytes * height + 16);
			uint32 left = reader.left();
			const byte *data = reader.bytes(left);
			for (uint k = 0; k < left && k < source.size(); k++)
				source[k] = data[k];

			uint columns = (width + 1) & ~1u;
			Common::Array<byte> destination(columns * height);
			dither.convert(&source[0], rowBytes, columns, height, &destination[0], columns);
			TS_ASSERT_EQUALS(vectors[i].output.size(), destination.size());
			if (vectors[i].output.size() != destination.size())
				continue;

			for (uint row = 0; row < height; row++) {
				for (uint column = 0; column < columns; column++) {
					if (READ_LE_UINT16(&source[row * rowBytes + 2 * column]) & 0x8000)
						continue;

					compared++;
					if (destination[row * columns + column] != vectors[i].output[row * columns + column])
						wrong++;
				}
			}
		}

		TS_ASSERT(compared > 1000);
		TS_ASSERT_EQUALS(wrong, 0u);
	}

	// The table of the nearest colours that is made from a palette, against the vectors: the first
	// table of the four, in blocks of 1024 bytes, each hashed with FNV-1a. A flag byte in the high
	// byte of a palette entry makes no difference to it.
	void testNearestVectors() {
		Common::String folder = QuickTimeVrLegacyTest::vectorFolder();
		if (folder.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		Common::Array<QuickTimeVrLegacyTest::Vector> vectors;
		TS_ASSERT(QuickTimeVrLegacyTest::loadVectors(folder + "/nearest.txt", "QTVR_NearestIndex", vectors));
		TS_ASSERT(vectors.size() >= 6);

		for (uint i = 0; i < vectors.size(); i++) {
			const Common::Array<byte> &input = vectors[i].input;
			const Common::Array<byte> &output = vectors[i].output;
			TS_ASSERT_EQUALS(input.size(), 1024u);
			TS_ASSERT_EQUALS(output.size(), 64u);
			if (input.size() != 1024 || output.size() != 64)
				continue;

			byte rgb[256 * 3];
			for (uint k = 0; k < 256; k++) {
				uint32 color = READ_LE_UINT32(&input[4 * k]);
				rgb[3 * k] = (byte)(color >> 16);
				rgb[3 * k + 1] = (byte)(color >> 8);
				rgb[3 * k + 2] = (byte)color;
			}

			QuickTimeVr::LegacyDitherTables tables;
			tables.build(rgb);

			for (uint block = 0; block < 16; block++) {
				uint32 hash = 2166136261u;
				for (uint k = 0; k < 1024; k++)
					hash = (hash ^ tables.table(0)[block * 1024 + k]) * 16777619u;

				TSM_ASSERT_EQUALS(Common::String::format("vector %u block %u", i, block).c_str(), hash, READ_LE_UINT32(&output[4 * block]));
			}
		}
	}
};
