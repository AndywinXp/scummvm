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

#include "common/memstream.h"

#include "video/quicktime/resources.h"

// A small pack with compressed blocks, as the generator of quicktime.dat writes them; the bytes
// were made with another zlib. Five entries:
//   2.12 MC32.QTC bitmap 7   8 x 4, 8 bits, three palette entries, compressed (block at 136,
//                            42 bytes)
//   2.01 MC32.QTC bitmap 7   the same block
//   2.12 MC32.QTC data 9     200 bytes, compressed (block at 178, 57 bytes)
//   1.1  QCMC.QTC cursor 3   10 x 2, 1 bit, hot spot (3, 1), not compressed
//   2.12 MC32.QTC icon 5     4 x 4, 32 bits, compressed (block at 251, 62 bytes)
// Each directory record has 24 bytes and starts at 16 + 24 * entry: flags at +6, offset at +8, size
// at +12.

namespace QuickTimeResourcesBlocksTest {

static const byte kPack[] = {
	0x51, 0x54, 0x52, 0x50, 0x01, 0x00, 0x00, 0x00, 0x05, 0x00, 0x00, 0x00, 0x39, 0x01, 0x00, 0x00,
	0xD4, 0x00, 0x00, 0x08, 0x07, 0x00, 0x01, 0x00, 0x88, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x00, 0x00,
	0x4D, 0x43, 0x33, 0x32, 0x2E, 0x51, 0x54, 0x43, 0xC9, 0x00, 0x00, 0x08, 0x07, 0x00, 0x01, 0x00,
	0x88, 0x00, 0x00, 0x00, 0x2A, 0x00, 0x00, 0x00, 0x4D, 0x43, 0x33, 0x32, 0x2E, 0x51, 0x54, 0x43,
	0xD4, 0x00, 0x03, 0x08, 0x09, 0x00, 0x01, 0x00, 0xB2, 0x00, 0x00, 0x00, 0x39, 0x00, 0x00, 0x00,
	0x4D, 0x43, 0x33, 0x32, 0x2E, 0x51, 0x54, 0x43, 0x6E, 0x00, 0x02, 0x08, 0x03, 0x00, 0x00, 0x00,
	0xEB, 0x00, 0x00, 0x00, 0x10, 0x00, 0x00, 0x00, 0x51, 0x43, 0x4D, 0x43, 0x2E, 0x51, 0x54, 0x43,
	0xD4, 0x00, 0x01, 0x08, 0x05, 0x00, 0x01, 0x00, 0xFB, 0x00, 0x00, 0x00, 0x3E, 0x00, 0x00, 0x00,
	0x4D, 0x43, 0x33, 0x32, 0x2E, 0x51, 0x54, 0x43, 0x35, 0x00, 0x00, 0x00, 0x78, 0xDA, 0xE3, 0x60,
	0xE0, 0x60, 0x60, 0x61, 0x00, 0x01, 0x66, 0x06, 0x2E, 0x6E, 0x1E, 0x11, 0x51, 0x31, 0x39, 0x79,
	0x05, 0x06, 0x46, 0x26, 0x30, 0x82, 0x52, 0x4C, 0x50, 0x8A, 0x01, 0x26, 0x0E, 0x00, 0x21, 0x53,
	0x00, 0xF4, 0xC8, 0x00, 0x00, 0x00, 0x78, 0xDA, 0x63, 0x60, 0xE7, 0x13, 0x95, 0x51, 0xD6, 0x32,
	0xB4, 0xB0, 0x77, 0xF3, 0x0D, 0x89, 0x4E, 0xCA, 0x2C, 0x28, 0xAF, 0x6B, 0xED, 0x99, 0x3C, 0x6B,
	0xE1, 0x8A, 0xF5, 0xDB, 0xF6, 0x1E, 0x39, 0x7D, 0xE9, 0xE6, 0x83, 0xE7, 0xEF, 0xBE, 0xFE, 0x61,
	0xE6, 0x12, 0x0C, 0x1D, 0xE4, 0x00, 0x00, 0x49, 0x07, 0x47, 0x75, 0x01, 0x00, 0x0A, 0x00, 0x02,
	0x00, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00, 0xA0, 0x80, 0x55, 0x40, 0x4C, 0x00, 0x00, 0x00, 0x78,
	0xDA, 0x35, 0xC9, 0x31, 0x01, 0x00, 0x20, 0x14, 0x02, 0x51, 0x06, 0x83, 0x18, 0x84, 0x60, 0x14,
	0xFA, 0x0D, 0x68, 0x60, 0x12, 0x93, 0x20, 0x8B, 0x77, 0xE3, 0xDB, 0x58, 0xFD, 0x97, 0x10, 0x17,
	0xC2, 0x89, 0x31, 0x00, 0x03, 0xF2, 0x46, 0x3C, 0x30, 0x27, 0x50, 0x5D, 0x75, 0xD5, 0x55, 0x77,
	0xDD, 0x75, 0xD7, 0x3D, 0x79, 0xCB, 0xC9, 0x20, 0x81,
};

static const uint kDirectoryStart = 16;
static const uint kRecordSize = 24;

static QuickTime::ResourcePack *openBytes(const Common::Array<byte> &bytes) {
	Common::MemoryReadStream in(&bytes[0], bytes.size());
	return QuickTime::ResourcePack::open(in);
}

static void makePack(Common::Array<byte> &bytes) {
	bytes.resize(sizeof(kPack));
	memcpy(&bytes[0], kPack, sizeof(kPack));
}

static void freeSurface(Graphics::Surface *surface) {
	if (surface) {
		surface->free();
		delete surface;
	}
}

// Loads everything the pack has; a damaged pack must never crash the reader
static void touchEverything(QuickTime::ResourcePack *pack) {
	byte palette[256 * 3];
	freeSurface(pack->loadSurface(QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 7, palette));
	freeSurface(pack->loadSurface(QuickTime::kVersion2_01, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 7, palette));
	freeSurface(pack->loadSurface(QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kCursor, 3, palette));
	freeSurface(pack->loadSurface(QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kIcon, 5, 0));
	delete pack->loadData(QuickTime::kVersion2_12, "MC32.QTC", 9);

	int16 x, y;
	pack->loadHotSpot(QuickTime::kVersion1_1, "QCMC.QTC", 3, x, y);
}

} // End of namespace QuickTimeResourcesBlocksTest

class QuickTimeResourcesBlocksTestSuite : public CxxTest::TestSuite {
public:
	void test_compressed_and_plain_blocks_are_read() {
		Common::Array<byte> bytes;
		QuickTimeResourcesBlocksTest::makePack(bytes);
		QuickTime::ResourcePack *pack = QuickTimeResourcesBlocksTest::openBytes(bytes);
		TS_ASSERT(pack);
		if (!pack)
			return;

		TS_ASSERT_EQUALS(pack->size(), 5u);

		// Two entries may name the same block
		for (int i = 0; i < 2; i++) {
			byte palette[256 * 3];
			Graphics::Surface *surface = pack->loadSurface(i == 0 ? QuickTime::kVersion2_12 : QuickTime::kVersion2_01, "MC32.QTC",
					QuickTime::ResourcePack::kBitmap, 7, palette);
			TS_ASSERT(surface);
			if (!surface)
				continue;

			TS_ASSERT_EQUALS(surface->w, 8);
			TS_ASSERT_EQUALS(surface->h, 4);
			TS_ASSERT_EQUALS(surface->format.bytesPerPixel, 1);
			for (int y = 0; y < 4; y++)
				for (int x = 0; x < 8; x++)
					TS_ASSERT_EQUALS(*(const byte *)surface->getBasePtr(x, y), (x + y) % 3);

			const byte expected[] = {10, 11, 12, 20, 21, 22, 30, 31, 32, 0};
			for (uint k = 0; k < sizeof(expected); k++)
				TS_ASSERT_EQUALS(palette[k], expected[k]);

			QuickTimeResourcesBlocksTest::freeSurface(surface);
		}

		Common::SeekableReadStream *data = pack->loadData(QuickTime::kVersion2_12, "MC32.QTC", 9);
		TS_ASSERT(data);
		if (data) {
			TS_ASSERT_EQUALS(data->size(), 200);
			for (int i = 0; i < 200; i++)
				TS_ASSERT_EQUALS(data->readByte(), i < 40 ? ((i * 7) & 0xFF) : 0x55);
			delete data;
		}

		// A block that is not compressed
		Graphics::Surface *cursor = pack->loadSurface(QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kCursor, 3, 0);
		TS_ASSERT(cursor);
		if (cursor) {
			const char *rows[] = {"1010000010", "0101010101"};
			for (int y = 0; y < 2; y++)
				for (int x = 0; x < 10; x++)
					TS_ASSERT_EQUALS(*(const byte *)cursor->getBasePtr(x, y), rows[y][x] - '0');
			QuickTimeResourcesBlocksTest::freeSurface(cursor);
		}

		int16 hotX = 0, hotY = 0;
		TS_ASSERT(pack->loadHotSpot(QuickTime::kVersion1_1, "QCMC.QTC", 3, hotX, hotY));
		TS_ASSERT_EQUALS(hotX, 3);
		TS_ASSERT_EQUALS(hotY, 1);

		Graphics::Surface *icon = pack->loadSurface(QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kIcon, 5, 0);
		TS_ASSERT(icon);
		if (icon) {
			TS_ASSERT_EQUALS(icon->format.bytesPerPixel, 4);
			for (int y = 0; y < 4; y++) {
				for (int x = 0; x < 4; x++) {
					byte a, r, g, b;
					icon->format.colorToARGB(icon->getPixel(x, y), a, r, g, b);
					TS_ASSERT_EQUALS(r, x * 60);
					TS_ASSERT_EQUALS(g, y * 60);
					TS_ASSERT_EQUALS(b, 255 - x * 30);
					TS_ASSERT_EQUALS(a, (x + y) % 2 == 0 ? 255 : 0);
				}
			}
			QuickTimeResourcesBlocksTest::freeSurface(icon);
		}

		delete pack;
	}

	void test_a_flag_the_reader_does_not_know_is_refused() {
		const byte unknown[] = {2, 3, 0x80, 0x10};

		for (uint i = 0; i < sizeof(unknown); i++) {
			Common::Array<byte> bytes;
			QuickTimeResourcesBlocksTest::makePack(bytes);
			bytes[QuickTimeResourcesBlocksTest::kDirectoryStart + 2 * QuickTimeResourcesBlocksTest::kRecordSize + 6] = unknown[i];
			QuickTime::ResourcePack *pack = QuickTimeResourcesBlocksTest::openBytes(bytes);
			TS_ASSERT(!pack);
			delete pack;
		}
	}

	void test_a_size_that_does_not_match_the_stream_is_refused() {
		// The first four bytes of the block of the bitmap say how large the data is
		const uint32 sizes[] = {0, 1, 52, 54, 1000, 0x00FFFFFFu, 0x01000001u, 0xFFFFFFFFu};

		for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
			Common::Array<byte> bytes;
			QuickTimeResourcesBlocksTest::makePack(bytes);
			WRITE_LE_UINT32(&bytes[136], sizes[i]);
			QuickTime::ResourcePack *pack = QuickTimeResourcesBlocksTest::openBytes(bytes);
			TS_ASSERT(pack);
			if (!pack)
				continue;

			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 7, 0));
			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_01, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 7, 0));
			QuickTimeResourcesBlocksTest::touchEverything(pack);
			delete pack;
		}
	}

	void test_a_compressed_block_that_is_too_short_is_refused() {
		// The data block has 57 bytes: cut it to less than the size field, then to a stream that
		// ends too early
		const uint32 sizes[] = {0, 3, 4, 5, 6, 20};

		for (uint i = 0; i < ARRAYSIZE(sizes); i++) {
			Common::Array<byte> bytes;
			QuickTimeResourcesBlocksTest::makePack(bytes);
			WRITE_LE_UINT32(&bytes[QuickTimeResourcesBlocksTest::kDirectoryStart + 2 * QuickTimeResourcesBlocksTest::kRecordSize + 12], sizes[i]);
			QuickTime::ResourcePack *pack = QuickTimeResourcesBlocksTest::openBytes(bytes);
			TS_ASSERT(pack);
			if (!pack)
				continue;

			TS_ASSERT(!pack->loadData(QuickTime::kVersion2_12, "MC32.QTC", 9));
			delete pack;
		}
	}

	void test_every_damaged_byte_is_survived() {
		Common::Array<byte> original;
		QuickTimeResourcesBlocksTest::makePack(original);

		const byte masks[] = {0xFF, 0x01, 0x80};
		for (uint i = 0; i < original.size(); i++) {
			for (uint m = 0; m < ARRAYSIZE(masks); m++) {
				Common::Array<byte> damaged = original;
				damaged[i] ^= masks[m];
				QuickTime::ResourcePack *pack = QuickTimeResourcesBlocksTest::openBytes(damaged);
				if (pack)
					QuickTimeResourcesBlocksTest::touchEverything(pack);
				delete pack;
			}
		}
	}

	void test_every_truncation_is_refused() {
		Common::Array<byte> bytes;
		QuickTimeResourcesBlocksTest::makePack(bytes);

		for (uint size = 0; size < bytes.size(); size++) {
			Common::MemoryReadStream in(size ? &bytes[0] : 0, size);
			QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
			TS_ASSERT(!pack);
			delete pack;
		}
	}
};
