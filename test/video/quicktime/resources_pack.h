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

// Checks the generated resource pack, dists/engine-data/quicktime.dat, a handful of resources of
// every release: size, hot spot, a hash of the pixels as the pack returns them and a hash of the
// palette. The expected values are those of the pictures the pack was made from. The file is found
// through QUICKTIME_RESOURCE_PACK or, when that is not set, in dists/engine-data; the tests pass at
// once when there is no file.
//
// A second suite checks the resources of the QuickTime VR controller as a whole: its 103 cursors in
// each of the three releases that have it, the lists of strings and the sheets of buttons.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "test/system/null_osystem.h"

#include "video/quicktime/resources.h"

// forbidden.h hides getenv unless this header was the first to include it; the file comes from the
// environment
#undef getenv

namespace QuickTimeResourcesPackTest {

struct Expected {
	QuickTime::Version release;
	const char *module;
	QuickTime::ResourcePack::Kind kind;
	uint16 id;
	int width;
	int height;
	int bytesPerPixel; // 1 for an indexed picture, 4 for a 32 bit one, 0 for data
	int paletteEntries;
	int hotX;
	int hotY;
	uint32 dataSize;   // of a data resource
	uint32 hash;       // of the pixels, or of the bytes of a data resource
	uint32 paletteHash;
};

static const Expected kExpected[] = {
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kBitmap, 4, 16, 16, 1, 16, 0, 0, 0, 0xB5B05C52u, 0x0FE24EA1u},
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kBitmap, 1, 16, 16, 1, 256, 0, 0, 0, 0x67D99608u, 0xA4592ECAu},
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kBitmap, 509, 8, 8, 1, 2, 0, 0, 0, 0xD1FCC7C5u, 0x293250EEu},
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kBitmap, 508, 26, 128, 1, 16, 0, 0, 0, 0x9D0D7269u, 0x0FE24EA1u},
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kIcon, 500, 32, 32, 4, 0, 0, 0, 0, 0x92F9932Du, 0x811C9DC5u},
	{QuickTime::kVersion1_1, "QCMC.QTC", QuickTime::ResourcePack::kIcon, 502, 32, 32, 4, 0, 0, 0, 0, 0x7C227F2Du, 0x811C9DC5u},
	{QuickTime::kVersion2_01, "QCMC.QTC", QuickTime::ResourcePack::kBitmap, 4, 16, 16, 1, 16, 0, 0, 0, 0xB5B05C52u, 0x0FE24EA1u},
	{QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 4, 16, 16, 1, 16, 0, 0, 0, 0xB5B05C52u, 0x0FE24EA1u},
	{QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kBitmap, 101, 24, 24, 1, 256, 0, 0, 0, 0x30D7D5E1u, 0xA4592ECAu},
	{QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kData, 800, 0, 0, 0, 0, 0, 0, 1028, 0x9143CFC3u, 0},
	{QuickTime::kVersion2_12, "NAVG32.QTC", QuickTime::ResourcePack::kCursor, 1, 32, 32, 1, 4, 15, 0, 0, 0x5F9BC405u, 0xC6F111E6u},
	{QuickTime::kVersion2_12, "NAVG32.QTC", QuickTime::ResourcePack::kCursor, 9, 32, 32, 1, 4, 15, 15, 0, 0xC28300DFu, 0xC6F111E6u},
	{QuickTime::kVersion2_01, "NAVG.QTC", QuickTime::ResourcePack::kCursor, 9, 32, 32, 1, 4, 15, 15, 0, 0xC28300DFu, 0xC6F111E6u},
	{QuickTime::kVersion2_12, "QTVRW32.QTC", QuickTime::ResourcePack::kCursor, 128, 32, 32, 1, 4, 4, 1, 0, 0x389F89BDu, 0xC6F111E6u},
	{QuickTime::kVersion2_12, "QTVRW32.QTC", QuickTime::ResourcePack::kCursor, 133, 32, 32, 1, 4, 8, 13, 0, 0x45B23B0Eu, 0xC6F111E6u},
	{QuickTime::kVersion2_12, "QTVRW32.QTC", QuickTime::ResourcePack::kCursor, 564, 32, 32, 1, 4, 4, 11, 0, 0xA64DCEB1u, 0xC6F111E6u},
	{QuickTime::kVersion2_12, "QTVRW32.QTC", QuickTime::ResourcePack::kData, 36, 0, 0, 0, 0, 0, 0, 140, 0xA8AC2494u, 0},
	{QuickTime::kVersion3_0, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19183, 15, 10, 1, 2, 0, 0, 0, 0xD402352Du, 0x9335261Cu},
	{QuickTime::kVersion3_0, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19182, 17, 73, 1, 2, 0, 0, 0, 0x6EC44F6Fu, 0x9335261Cu},
	{QuickTime::kVersion3_0, "mcpm", QuickTime::ResourcePack::kBitmap, (uint16)-19180, 400, 32, 1, 16, 0, 0, 0, 0x40EB0A8Eu, 0x86B30125u},
	{QuickTime::kVersion3_0, "ppat", QuickTime::ResourcePack::kBitmap, (uint16)-19183, 16, 16, 1, 2, 0, 0, 0, 0x4783E585u, 0x9335261Cu},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-19071, 16, 16, 1, 4, 8, 8, 0, 0xBB66B9A4u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "ICN#", QuickTime::ResourcePack::kIcon, (uint16)-19071, 32, 32, 4, 0, 0, 0, 0, 0x7B0F5875u, 0x811C9DC5u},
	{QuickTime::kVersion3_0, "cicn", QuickTime::ResourcePack::kIcon, (uint16)-19183, 32, 32, 4, 0, 0, 0, 0, 0xBB4F966Du, 0x811C9DC5u},
	{QuickTime::kVersion4_12, "crsr", QuickTime::ResourcePack::kCursor, (uint16)-19183, 16, 16, 4, 0, 8, 8, 0, 0xF78497F4u, 0x811C9DC5u},
	{QuickTime::kVersion4_12, "crsr", QuickTime::ResourcePack::kCursor, (uint16)-19176, 16, 16, 4, 0, 7, 4, 0, 0xB824C8A5u, 0x811C9DC5u},
	{QuickTime::kVersion4_12, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19183, 15, 10, 1, 2, 0, 0, 0, 0xD402352Du, 0x9335261Cu},
	{QuickTime::kVersion5_02, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19183, 385, 96, 4, 0, 0, 0, 0, 0xCBB34CFBu, 0x811C9DC5u},
	{QuickTime::kVersion5_02, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19180, 64, 32, 1, 256, 0, 0, 0, 0x2949E319u, 0xC01E03C5u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-32000, 16, 16, 1, 4, 8, 4, 0, 0xAA32ECD9u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-31994, 16, 16, 1, 4, 7, 0, 0, 0xECED3E59u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-31500, 16, 16, 1, 4, 5, 5, 0, 0xBEE3E2BEu, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-31494, 16, 16, 1, 4, 7, 7, 0, 0xD45AE53Fu, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-19000, 16, 16, 1, 4, 7, 7, 0, 0xF5844DB5u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-18999, 16, 16, 1, 4, 7, 7, 0, 0xA068D6F0u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-18975, 16, 16, 1, 4, 4, 11, 0, 0x5D61D727u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-18500, 16, 16, 1, 4, 8, 7, 0, 0xBB66B9A4u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-18000, 16, 16, 1, 4, 7, 7, 0, 0x981E5B12u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-17961, 16, 16, 1, 4, 7, 1, 0, 0xDDB4660Au, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-17500, 16, 16, 1, 4, 7, 7, 0, 0x3ED70440u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-17483, 16, 16, 1, 4, 7, 7, 0, 0xE608BDD4u, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-17000, 16, 16, 1, 4, 7, 0, 0, 0x8E9B0D0Cu, 0xC6F111E6u},
	{QuickTime::kVersion4_12, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-18996, 16, 16, 1, 4, 5, 7, 0, 0xD7E579ECu, 0xC6F111E6u},
	{QuickTime::kVersion5_02, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-17986, 16, 16, 1, 4, 10, 4, 0, 0x6662BA0Du, 0xC6F111E6u},
	{QuickTime::kVersion3_0, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19996, 136, 288, 1, 16, 0, 0, 0, 0x462BF5DFu, 0x86B30125u},
	{QuickTime::kVersion4_12, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19996, 128, 256, 1, 16, 0, 0, 0, 0x1DDBF977u, 0x86B30125u},
	{QuickTime::kVersion5_02, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19996, 178, 96, 4, 0, 0, 0, 0, 0x073A4511u, 0x811C9DC5u},
	{QuickTime::kVersion3_0, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19980, 84, 85, 1, 256, 0, 0, 0, 0x0852D462u, 0xE0AF24B9u},
	{QuickTime::kVersion5_02, "PICT", QuickTime::ResourcePack::kBitmap, (uint16)-19980, 84, 85, 1, 256, 0, 0, 0, 0x0852D462u, 0xE0AF24B9u},
	{QuickTime::kVersion3_0, "STR#", QuickTime::ResourcePack::kData, (uint16)-19999, 0, 0, 0, 0, 0, 0, 106, 0xB0918114u, 0},
	{QuickTime::kVersion4_12, "STR#", QuickTime::ResourcePack::kData, (uint16)-19998, 0, 0, 0, 0, 0, 0, 132, 0xEC1934CFu, 0},
	{QuickTime::kVersion3_0, "STR#", QuickTime::ResourcePack::kData, (uint16)-19997, 0, 0, 0, 0, 0, 0, 164, 0xCEBA27D9u, 0},
	{QuickTime::kVersion5_02, "STR#", QuickTime::ResourcePack::kData, (uint16)-19997, 0, 0, 0, 0, 0, 0, 165, 0x4D2BE844u, 0},
};

static uint32 hashBytes(const byte *bytes, uint size) {
	uint32 hash = 2166136261u;
	for (uint i = 0; i < size; i++)
		hash = (hash ^ bytes[i]) * 16777619u;
	return hash;
}

static QuickTime::ResourcePack *openPack() {
#if NULL_OSYSTEM_IS_AVAILABLE
	const char *name = getenv("QUICKTIME_RESOURCE_PACK");
	Common::FSNode node(Common::Path(name ? name : "dists/engine-data/quicktime.dat"));

	// The pack is optional: without it there is nothing to check
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return 0;

	QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(*stream);
	delete stream;
	TS_ASSERT(pack);
	return pack;
#else
	return 0;
#endif
}

static uint32 hashSurface(const Graphics::Surface *surface) {
	Common::Array<byte> bytes;

	for (int y = 0; y < surface->h; y++) {
		for (int x = 0; x < surface->w; x++) {
			if (surface->format.bytesPerPixel == 1) {
				bytes.push_back(*(const byte *)surface->getBasePtr(x, y));
			} else {
				byte a, r, g, b;
				surface->format.colorToARGB(surface->getPixel(x, y), a, r, g, b);
				bytes.push_back(r);
				bytes.push_back(g);
				bytes.push_back(b);
				bytes.push_back(a);
			}
		}
	}

	return hashBytes(&bytes[0], bytes.size());
}

// The strings of an 'STR#' resource: a big endian count, then that many Pascal strings that end
// with the data.
static bool parseStringList(const Common::Array<byte> &data, Common::Array<Common::String> &strings) {
	if (data.size() < 2)
		return false;

	uint count = (data[0] << 8) | data[1];
	uint pos = 2;
	for (uint i = 0; i < count; i++) {
		if (pos >= data.size())
			return false;

		uint length = data[pos++];
		if (pos + length > data.size())
			return false;

		strings.push_back(Common::String((const char *)data.begin() + pos, length));
		pos += length;
	}

	return pos == data.size();
}

static bool loadStringList(const QuickTime::ResourcePack *pack, QuickTime::Version version, uint16 id, Common::Array<Common::String> &strings) {
	Common::SeekableReadStream *data = pack->loadData(version, "STR#", id);
	if (!data)
		return false;

	Common::Array<byte> bytes(data->size());
	data->read(&bytes[0], bytes.size());
	delete data;
	return parseStringList(bytes, strings);
}

// The families of cursors of the QuickTime VR controller: the first id and how many follow it.
struct CursorFamily {
	int first;
	int count;
};

static const CursorFamily kVrCursorFamilies[] = {
	{-32000, 9}, {-31500, 7}, {-19000, 26}, {-18500, 2}, {-18000, 40}, {-17500, 18}, {-17000, 1}
};

static const QuickTime::Version kVrReleases[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

} // End of namespace QuickTimeResourcesPackTest

class QuickTimeResourcesPackFileTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::uninstall_null_g_system();
#endif
	}

	void test_listed_resources() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		for (uint i = 0; i < ARRAYSIZE(QuickTimeResourcesPackTest::kExpected); i++) {
			const QuickTimeResourcesPackTest::Expected &e = QuickTimeResourcesPackTest::kExpected[i];
			TSM_ASSERT(e.module, pack->has(e.release, e.module, e.kind, e.id));

			if (e.kind == QuickTime::ResourcePack::kData) {
				Common::SeekableReadStream *data = pack->loadData(e.release, e.module, e.id);
				TSM_ASSERT(e.module, data);
				if (!data)
					continue;

				Common::Array<byte> bytes(data->size());
				TSM_ASSERT_EQUALS(e.module, (uint32)data->size(), e.dataSize);
				data->read(&bytes[0], bytes.size());
				TSM_ASSERT_EQUALS(e.module, QuickTimeResourcesPackTest::hashBytes(&bytes[0], bytes.size()), e.hash);
				delete data;
				continue;
			}

			byte palette[256 * 3];
			memset(palette, 0, sizeof(palette));
			Graphics::Surface *surface = pack->loadSurface(e.release, e.module, e.kind, e.id, palette);
			TSM_ASSERT(e.module, surface);
			if (!surface)
				continue;

			TSM_ASSERT_EQUALS(e.module, surface->w, e.width);
			TSM_ASSERT_EQUALS(e.module, surface->h, e.height);
			TSM_ASSERT_EQUALS(e.module, (int)surface->format.bytesPerPixel, e.bytesPerPixel);
			TSM_ASSERT_EQUALS(e.module, QuickTimeResourcesPackTest::hashSurface(surface), e.hash);

			if (e.bytesPerPixel == 1)
				TSM_ASSERT_EQUALS(e.module, QuickTimeResourcesPackTest::hashBytes(palette, e.paletteEntries * 3), e.paletteHash);

			if (e.kind == QuickTime::ResourcePack::kCursor) {
				int16 x = -1, y = -1;
				TSM_ASSERT(e.module, pack->loadHotSpot(e.release, e.module, e.id, x, y));
				TSM_ASSERT_EQUALS(e.module, x, e.hotX);
				TSM_ASSERT_EQUALS(e.module, y, e.hotY);
			}

			surface->free();
			delete surface;
		}

		delete pack;
	}

	void test_releases_share_what_they_have_in_common() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		// The controller of 2.01 draws the bitmaps of 1.1 and the one of 2.12 has the same pictures
		const QuickTime::ResourcePack::Kind bitmap = QuickTime::ResourcePack::kBitmap;
		for (uint16 id = 1; id <= 29; id++) {
			Graphics::Surface *a = pack->loadSurface(QuickTime::kVersion1_1, "QCMC.QTC", bitmap, id, 0);
			Graphics::Surface *b = pack->loadSurface(QuickTime::kVersion2_01, "QCMC.QTC", bitmap, id, 0);
			Graphics::Surface *c = pack->loadSurface(QuickTime::kVersion2_12, "MC32.QTC", bitmap, id, 0);
			TS_ASSERT(a && b && c);

			if (a && b && c) {
				TS_ASSERT_EQUALS(QuickTimeResourcesPackTest::hashSurface(a), QuickTimeResourcesPackTest::hashSurface(b));
				TS_ASSERT_EQUALS(QuickTimeResourcesPackTest::hashSurface(a), QuickTimeResourcesPackTest::hashSurface(c));
			}

			for (int i = 0; i < 3; i++) {
				Graphics::Surface *s = i == 0 ? a : (i == 1 ? b : c);
				if (s) {
					s->free();
					delete s;
				}
			}
		}

		delete pack;
	}

	void test_release_module_kind_and_id_all_count() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		const QuickTime::ResourcePack::Kind bitmap = QuickTime::ResourcePack::kBitmap;
		TS_ASSERT(pack->has(QuickTime::kVersion2_12, "MC32.QTC", bitmap, 4));
		TS_ASSERT(!pack->has(QuickTime::kVersion1_1, "MC32.QTC", bitmap, 4));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "QCMC.QTC", bitmap, 4));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC32.QTC", QuickTime::ResourcePack::kIcon, 4));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC32.QTC", bitmap, 30));
		TS_ASSERT(!pack->has(QuickTime::kVersion3_0, "PICT", bitmap, 4));

		// A picture that is not a bitmap is not in the pack
		const uint16 pattern = (uint16)-19135;
		TS_ASSERT(!pack->has(QuickTime::kVersion3_0, "PICT", bitmap, pattern));
		TS_ASSERT(!pack->has(QuickTime::kVersion3_0, "PICT", QuickTime::ResourcePack::kData, pattern));
		TS_ASSERT(!pack->loadSurface(QuickTime::kVersion3_0, "PICT", bitmap, pattern, 0));

		int16 x, y;
		TS_ASSERT(!pack->loadHotSpot(QuickTime::kVersion2_12, "MC32.QTC", 500, x, y));
		TS_ASSERT(!pack->loadHotSpot(QuickTime::kVersion2_12, "QTVRW32.QTC", 99, x, y));
		delete pack;
	}

	void test_pack_has_every_listed_resource() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		TS_ASSERT(pack->size() >= 896u);
		delete pack;
	}
};

class QuickTimeResourcesPackVrTestSuite : public CxxTest::TestSuite {
public:
	void setUp() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::install_null_g_system();
#endif
	}

	void tearDown() {
#if NULL_OSYSTEM_IS_AVAILABLE
		Common::uninstall_null_g_system();
#endif
	}

	void test_every_cursor_of_the_vr_controller_is_in_the_three_releases() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		const QuickTime::ResourcePack::Kind cursor = QuickTime::ResourcePack::kCursor;
		uint total = 0;

		for (uint f = 0; f < ARRAYSIZE(QuickTimeResourcesPackTest::kVrCursorFamilies); f++) {
			const QuickTimeResourcesPackTest::CursorFamily &family = QuickTimeResourcesPackTest::kVrCursorFamilies[f];

			for (int i = 0; i < family.count; i++) {
				uint16 id = (uint16)(family.first + i);
				uint32 firstHash = 0;
				total++;

				for (uint r = 0; r < ARRAYSIZE(QuickTimeResourcesPackTest::kVrReleases); r++) {
					QuickTime::Version version = QuickTimeResourcesPackTest::kVrReleases[r];
					byte palette[256 * 3];
					Graphics::Surface *surface = pack->loadSurface(version, "CURS", cursor, id, palette);
					TSM_ASSERT("a cursor is missing", surface);
					if (!surface)
						continue;

					TS_ASSERT_EQUALS(surface->w, 16);
					TS_ASSERT_EQUALS(surface->h, 16);
					TS_ASSERT_EQUALS((int)surface->format.bytesPerPixel, 1);

					bool shows = false;
					bool inStates = true;
					for (int y = 0; y < surface->h; y++) {
						for (int x = 0; x < surface->w; x++) {
							byte state = *(const byte *)surface->getBasePtr(x, y);
							inStates = inStates && state < 4;
							shows = shows || state != 2;
						}
					}

					TSM_ASSERT("a cursor has four states per pixel", inStates);
					TSM_ASSERT("a cursor shows something", shows);

					int16 x = -1, y = -1;
					TS_ASSERT(pack->loadHotSpot(version, "CURS", id, x, y));
					TS_ASSERT(x >= 0 && x < 16 && y >= 0 && y < 16);

					// The three releases share the cursors
					uint32 hash = QuickTimeResourcesPackTest::hashSurface(surface);
					if (r == 0)
						firstHash = hash;
					else
						TSM_ASSERT_EQUALS("the releases differ in a cursor", hash, firstHash);

					surface->free();
					delete surface;
				}
			}
		}

		TS_ASSERT_EQUALS(total, 103u);
		delete pack;
	}

	void test_vr_string_lists() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		Common::Array<Common::String> keysOff, keysOn, messages30, messages412, messages502;
		TS_ASSERT(QuickTimeResourcesPackTest::loadStringList(pack, QuickTime::kVersion3_0, (uint16)-19999, keysOff));
		TS_ASSERT(QuickTimeResourcesPackTest::loadStringList(pack, QuickTime::kVersion4_12, (uint16)-19998, keysOn));
		TS_ASSERT(QuickTimeResourcesPackTest::loadStringList(pack, QuickTime::kVersion3_0, (uint16)-19997, messages30));
		TS_ASSERT(QuickTimeResourcesPackTest::loadStringList(pack, QuickTime::kVersion4_12, (uint16)-19997, messages412));
		TS_ASSERT(QuickTimeResourcesPackTest::loadStringList(pack, QuickTime::kVersion5_02, (uint16)-19997, messages502));

		TS_ASSERT_EQUALS(keysOff.size(), 11u);
		TS_ASSERT_EQUALS(keysOn.size(), 11u);
		TS_ASSERT_EQUALS(messages30.size(), 6u);
		TS_ASSERT_EQUALS(messages412.size(), 6u);
		TS_ASSERT_EQUALS(messages502.size(), 6u);

		if (keysOff.size() == 11 && keysOn.size() == 11) {
			TS_ASSERT_EQUALS(keysOff[0], "Volume");
			TS_ASSERT_EQUALS(keysOff[2], "Zoom Out");
			TS_ASSERT_EQUALS(keysOff[6], "");
			TS_ASSERT_EQUALS(keysOff[10], "Badge");
			TS_ASSERT_EQUALS(keysOn[2], "Zoom Out (Control Key)");
			TS_ASSERT_EQUALS(keysOn[3], "Zoom In (Shift Key)");
		}

		// The last release corrects the spelling of one message and keeps the others
		if (messages30.size() == 6 && messages412.size() == 6 && messages502.size() == 6) {
			for (uint i = 0; i < 6; i++) {
				TS_ASSERT_EQUALS(messages30[i], messages412[i]);

				if (i != 3)
					TS_ASSERT_EQUALS(messages30[i], messages502[i]);
			}

			TS_ASSERT_EQUALS(messages30[3], "A software error occured.");
			TS_ASSERT_EQUALS(messages502[3], "A software error occurred.");
		}

		delete pack;
	}

	void test_sheets_of_buttons_have_the_format_of_their_release() {
		QuickTime::ResourcePack *pack = QuickTimeResourcesPackTest::openPack();
		if (!pack)
			return;

		const QuickTime::ResourcePack::Kind bitmap = QuickTime::ResourcePack::kBitmap;
		const uint16 id = (uint16)-19996;
		byte palette[256 * 3];

		// 3.0: indices of the controller colour table, the artwork uses two of them on a white
		// ground
		Graphics::Surface *sheet = pack->loadSurface(QuickTime::kVersion3_0, "PICT", bitmap, id, palette);
		TS_ASSERT(sheet);
		if (sheet) {
			TS_ASSERT_EQUALS(sheet->w, 136);
			TS_ASSERT_EQUALS(sheet->h, 288);
			TS_ASSERT_EQUALS((int)sheet->format.bytesPerPixel, 1);

			bool onlyArtwork = true;
			bool plainBackground = true;
			bool plainSizeBox = true;
			for (int y = 0; y < sheet->h; y++) {
				for (int x = 0; x < sheet->w; x++) {
					byte index = *(const byte *)sheet->getBasePtr(x, y);
					onlyArtwork = onlyArtwork && (index == 0 || index == 9 || index == 15);
					plainBackground = plainBackground && (y < 272 || index == 0);
					plainSizeBox = plainSizeBox && (x < 119 || index == 0);
				}
			}

			TSM_ASSERT("the sheet has other colours than white and the artwork", onlyArtwork);
			TSM_ASSERT("the background of the bar is white", plainBackground);
			TSM_ASSERT("the cells of the size box are white", plainSizeBox);

			// Every button has its artwork in the state in which it is ready, 17 pixels to the
			// right of the one before
			for (int button = 1; button <= 7; button++) {
				int artwork = 0;
				for (int y = 32; y < 48; y++) {
					for (int x = 17 * (button - 1); x < 17 * button; x++)
						artwork += *(const byte *)sheet->getBasePtr(x, y) != 0 ? 1 : 0;
				}

				TSM_ASSERT("a button has no artwork", artwork > 0);
			}

			sheet->free();
			delete sheet;
		}

		// 4.1.2: the 16 greys of the controller table
		sheet = pack->loadSurface(QuickTime::kVersion4_12, "PICT", bitmap, id, palette);
		TS_ASSERT(sheet);
		if (sheet) {
			TS_ASSERT_EQUALS(sheet->w, 128);
			TS_ASSERT_EQUALS(sheet->h, 256);
			TS_ASSERT_EQUALS((int)sheet->format.bytesPerPixel, 1);

			bool inTable = true;
			for (int y = 0; y < sheet->h; y++) {
				for (int x = 0; x < sheet->w; x++)
					inTable = inTable && *(const byte *)sheet->getBasePtr(x, y) < 16;
			}

			TSM_ASSERT("the sheet has a colour that is not one of the 16 greys", inTable);
			sheet->free();
			delete sheet;
		}

		// 5.0.2: colours, no transparency
		sheet = pack->loadSurface(QuickTime::kVersion5_02, "PICT", bitmap, id, 0);
		TS_ASSERT(sheet);
		if (sheet) {
			TS_ASSERT_EQUALS(sheet->w, 178);
			TS_ASSERT_EQUALS(sheet->h, 96);
			TS_ASSERT_EQUALS((int)sheet->format.bytesPerPixel, 4);

			bool opaque = true;
			for (int y = 0; y < sheet->h; y++) {
				for (int x = 0; x < sheet->w; x++) {
					byte a, r, g, b;
					sheet->format.colorToARGB(sheet->getPixel(x, y), a, r, g, b);
					opaque = opaque && a == 255;
				}
			}

			TSM_ASSERT("the sheet has transparent pixels", opaque);
			sheet->free();
			delete sheet;
		}

		delete pack;
	}
};
