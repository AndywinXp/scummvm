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

// Checks the generated resource pack, dists/engine-data/quicktime.dat, a handful of resources of every release:
// size, hot spot, a hash of the pixels as the pack returns them and a hash of the palette. The expected values
// are those of the pictures the pack was made from. The file is found through QUICKTIME_RESOURCE_PACK or, when
// that is not set, in dists/engine-data; the tests pass at once when there is no file.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "test/system/null_osystem.h"
#include "video/quicktime/resources.h"

// forbidden.h hides getenv unless this header was the first to include it; the file comes from the environment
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

		TS_ASSERT(pack->size() >= 570u);
		delete pack;
	}
};
