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

namespace QuickTimeResourcesTest {

// A pack with one entry of every kind, built the way the generator of quicktime.dat builds it
static void buildPack(Common::Array<byte> &bytes) {
	QuickTime::ResourcePackWriter writer;

	Graphics::Surface indexed;
	indexed.create(5, 3, Graphics::PixelFormat::createFormatCLUT8());
	for (int y = 0; y < 3; y++)
		for (int x = 0; x < 5; x++)
			*(byte *)indexed.getBasePtr(x, y) = (byte)(y * 5 + x);
	const byte palette[] = {10, 11, 12, 20, 21, 22, 30, 31, 32};
	QuickTime::ResourcePackImage image;
	image.surface = &indexed;
	image.storedDepth = 8;
	image.palette = palette;
	image.paletteCount = 3;
	writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, image);

	Graphics::Surface mono;
	mono.create(10, 2, Graphics::PixelFormat::createFormatCLUT8());
	for (int y = 0; y < 2; y++)
		for (int x = 0; x < 10; x++)
			*(byte *)mono.getBasePtr(x, y) = (byte)((x + y) & 1);
	QuickTime::ResourcePackImage monoImage;
	monoImage.surface = &mono;
	monoImage.storedDepth = 1;
	monoImage.hotX = 3;
	monoImage.hotY = 1;
	writer.addImage(QuickTime::kVersion1_1, "QTIM", QuickTime::ResourcePack::kCursor, 5, monoImage);

	Graphics::Surface truecolor;
	truecolor.create(2, 2, Graphics::PixelFormat::createFormatRGBA32());
	truecolor.setPixel(0, 0, truecolor.format.ARGBToColor(255, 255, 0, 0));
	truecolor.setPixel(1, 0, truecolor.format.ARGBToColor(128, 0, 255, 0));
	truecolor.setPixel(0, 1, truecolor.format.ARGBToColor(0, 0, 0, 255));
	truecolor.setPixel(1, 1, truecolor.format.ARGBToColor(7, 1, 2, 3));
	QuickTime::ResourcePackImage truecolorImage;
	truecolorImage.surface = &truecolor;
	truecolorImage.storedDepth = 32;
	writer.addImage(QuickTime::kVersion3_0, "MC", QuickTime::ResourcePack::kIcon, 9, truecolorImage);

	const byte table[] = {1, 2, 3, 4, 5, 6, 7};
	writer.addData(QuickTime::kVersion2_12, "MC32", 7, table, sizeof(table));
	writer.addData(QuickTime::kVersion2_12, "MC32", 8, 0, 0);

	Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
	writer.write(out);
	bytes.resize(out.size());
	memcpy(&bytes[0], out.getData(), out.size());

	indexed.free();
	mono.free();
	truecolor.free();
}

} // End of namespace QuickTimeResourcesTest

class QuickTimeResourcesRoundTripTestSuite : public CxxTest::TestSuite {
public:
	void test_empty_pack() {
		QuickTime::ResourcePackWriter writer;
		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);
		writer.write(out);
		TS_ASSERT_EQUALS(out.size(), 16u);

		Common::MemoryReadStream in(out.getData(), out.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;
		TS_ASSERT_EQUALS(pack->size(), 0u);
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1));
		TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1, 0));
		TS_ASSERT(!pack->loadData(QuickTime::kVersion2_12, "MC32", 1));
		delete pack;
	}

	void test_directory_lookup() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		Common::MemoryReadStream in(&bytes[0], bytes.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;

		TS_ASSERT_EQUALS(pack->size(), 5u);
		TS_ASSERT(pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128));
		TS_ASSERT(pack->has(QuickTime::kVersion1_1, "QTIM", QuickTime::ResourcePack::kCursor, 5));
		TS_ASSERT(pack->has(QuickTime::kVersion3_0, "MC", QuickTime::ResourcePack::kIcon, 9));
		TS_ASSERT(pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kData, 7));

		// Release, module, kind and id all take part in the lookup
		TS_ASSERT(!pack->has(QuickTime::kVersion2_01, "MC32", QuickTime::ResourcePack::kBitmap, 128));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC", QuickTime::ResourcePack::kBitmap, 128));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kIcon, 128));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 129));
		TS_ASSERT(!pack->has(QuickTime::kVersion2_12, "mc32", QuickTime::ResourcePack::kBitmap, 128));
		delete pack;
	}

	void test_indexed_image() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		Common::MemoryReadStream in(&bytes[0], bytes.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;

		byte palette[256 * 3];
		memset(palette, 0x55, sizeof(palette));
		Graphics::Surface *surface = pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, palette);
		TS_ASSERT(surface);
		if (surface) {
			TS_ASSERT_EQUALS(surface->w, 5);
			TS_ASSERT_EQUALS(surface->h, 3);
			TS_ASSERT_EQUALS(surface->format.bytesPerPixel, 1);
			for (int y = 0; y < 3; y++)
				for (int x = 0; x < 5; x++)
					TS_ASSERT_EQUALS(*(const byte *)surface->getBasePtr(x, y), y * 5 + x);
			surface->free();
			delete surface;
		}

		TS_ASSERT_EQUALS(palette[0], 10);
		TS_ASSERT_EQUALS(palette[5], 22);
		TS_ASSERT_EQUALS(palette[8], 32);
		TS_ASSERT_EQUALS(palette[9], 0);
		TS_ASSERT_EQUALS(palette[256 * 3 - 1], 0);

		// The palette is optional
		surface = pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, 0);
		TS_ASSERT(surface);
		if (surface) {
			surface->free();
			delete surface;
		}
		delete pack;
	}

	void test_one_bit_image_and_hot_spot() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		Common::MemoryReadStream in(&bytes[0], bytes.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;

		byte palette[256 * 3];
		Graphics::Surface *surface = pack->loadSurface(QuickTime::kVersion1_1, "QTIM", QuickTime::ResourcePack::kCursor, 5, palette);
		TS_ASSERT(surface);
		if (surface) {
			TS_ASSERT_EQUALS(surface->w, 10);
			TS_ASSERT_EQUALS(surface->h, 2);
			for (int y = 0; y < 2; y++)
				for (int x = 0; x < 10; x++)
					TS_ASSERT_EQUALS(*(const byte *)surface->getBasePtr(x, y), (x + y) & 1);
			surface->free();
			delete surface;
		}

		// Without a palette a 1-bit image is black and white
		TS_ASSERT_EQUALS(palette[0], 0);
		TS_ASSERT_EQUALS(palette[3], 255);
		TS_ASSERT_EQUALS(palette[5], 255);

		int16 x = 0, y = 0;
		TS_ASSERT(pack->loadHotSpot(QuickTime::kVersion1_1, "QTIM", 5, x, y));
		TS_ASSERT_EQUALS(x, 3);
		TS_ASSERT_EQUALS(y, 1);
		TS_ASSERT(!pack->loadHotSpot(QuickTime::kVersion2_12, "MC32", 128, x, y));
		delete pack;
	}

	void test_truecolor_image() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		Common::MemoryReadStream in(&bytes[0], bytes.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;

		byte palette[256 * 3];
		memset(palette, 0x77, sizeof(palette));
		Graphics::Surface *surface = pack->loadSurface(QuickTime::kVersion3_0, "MC", QuickTime::ResourcePack::kIcon, 9, palette);
		TS_ASSERT(surface);
		if (surface) {
			TS_ASSERT_EQUALS(surface->format.bytesPerPixel, 4);
			const int expected[4][4] = {{255, 255, 0, 0}, {128, 0, 255, 0}, {0, 0, 0, 255}, {7, 1, 2, 3}};
			for (int i = 0; i < 4; i++) {
				byte a, r, g, b;
				surface->format.colorToARGB(surface->getPixel(i & 1, i >> 1), a, r, g, b);
				TS_ASSERT_EQUALS(a, expected[i][0]);
				TS_ASSERT_EQUALS(r, expected[i][1]);
				TS_ASSERT_EQUALS(g, expected[i][2]);
				TS_ASSERT_EQUALS(b, expected[i][3]);
			}
			surface->free();
			delete surface;
		}
		TS_ASSERT_EQUALS(palette[0], 0x77);
		delete pack;
	}

	void test_data_blocks() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		Common::MemoryReadStream in(&bytes[0], bytes.size());
		QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(in);
		TS_ASSERT(pack);
		if (!pack)
			return;

		Common::SeekableReadStream *data = pack->loadData(QuickTime::kVersion2_12, "MC32", 7);
		TS_ASSERT(data);
		if (data) {
			TS_ASSERT_EQUALS(data->size(), 7);
			for (int i = 1; i <= 7; i++)
				TS_ASSERT_EQUALS(data->readByte(), i);
			delete data;
		}

		// A block without bytes is still a block
		data = pack->loadData(QuickTime::kVersion2_12, "MC32", 8);
		TS_ASSERT(data);
		if (data) {
			TS_ASSERT_EQUALS(data->size(), 0);
			delete data;
		}

		// Images are not data and data are not images
		TS_ASSERT(!pack->loadData(QuickTime::kVersion2_12, "MC32", 128));
		TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kData, 7, 0));
		delete pack;
	}

	void test_missing_file() {
		TS_ASSERT(!QuickTime::ResourcePack::open(Common::Path("no-such-directory/quicktime.dat")));
	}

	void test_writer_refuses_unfit_images() {
		QuickTime::ResourcePackWriter writer;
		Graphics::Surface indexed;
		indexed.create(4, 4, Graphics::PixelFormat::createFormatCLUT8());
		QuickTime::ResourcePackImage image;
		image.surface = &indexed;

		image.storedDepth = 32;
		TS_ASSERT(!writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1, image));
		image.storedDepth = 4;
		TS_ASSERT(!writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1, image));
		image.storedDepth = 8;
		TS_ASSERT(!writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kData, 1, image));
		TS_ASSERT(!writer.addImage(QuickTime::kVersion2_12, "", QuickTime::ResourcePack::kBitmap, 1, image));
		image.paletteCount = 2;
		TS_ASSERT(!writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1, image));
		image.paletteCount = 0;
		TS_ASSERT_EQUALS(writer.size(), 0u);
		TS_ASSERT(writer.addImage(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 1, image));
		TS_ASSERT_EQUALS(writer.size(), 1u);
		indexed.free();
	}
};

class QuickTimeResourcesDamagedTestSuite : public CxxTest::TestSuite {
public:
	static QuickTime::ResourcePack *openBytes(const Common::Array<byte> &bytes, uint size) {
		Common::MemoryReadStream in(size ? &bytes[0] : 0, size);
		return QuickTime::ResourcePack::open(in);
	}

	// Walks every lookup of the test pack; used to prove that a damaged file never crashes the
	// reader
	static void touchEverything(QuickTime::ResourcePack *pack) {
		const QuickTime::ResourcePack::Kind kinds[] = {
			QuickTime::ResourcePack::kBitmap, QuickTime::ResourcePack::kIcon, QuickTime::ResourcePack::kCursor
		};
		for (int k = 0; k < 3; k++) {
			Graphics::Surface *surface = pack->loadSurface(QuickTime::kVersion2_12, "MC32", kinds[k], 128, 0);
			if (surface) {
				surface->free();
				delete surface;
			}
			surface = pack->loadSurface(QuickTime::kVersion1_1, "QTIM", kinds[k], 5, 0);
			if (surface) {
				surface->free();
				delete surface;
			}
			surface = pack->loadSurface(QuickTime::kVersion3_0, "MC", kinds[k], 9, 0);
			if (surface) {
				surface->free();
				delete surface;
			}
		}
		int16 x, y;
		pack->loadHotSpot(QuickTime::kVersion1_1, "QTIM", 5, x, y);
		delete pack->loadData(QuickTime::kVersion2_12, "MC32", 7);
	}

	void test_no_file_content() {
		Common::Array<byte> bytes;
		TS_ASSERT(!openBytes(bytes, 0));
	}

	void test_every_truncation_is_refused() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);

		for (uint size = 0; size < bytes.size(); size++) {
			QuickTime::ResourcePack *pack = openBytes(bytes, size);
			TS_ASSERT(!pack);
			delete pack;
		}

		QuickTime::ResourcePack *pack = openBytes(bytes, bytes.size());
		TS_ASSERT(pack);
		delete pack;
	}

	void test_trailing_bytes_are_refused() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);
		bytes.push_back(0);
		QuickTime::ResourcePack *pack = openBytes(bytes, bytes.size());
		TS_ASSERT(!pack);
		delete pack;
	}

	void test_wrong_header() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);

		Common::Array<byte> damaged = bytes;
		damaged[0] = 'X';
		QuickTime::ResourcePack *pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[4] = 2; // a format version this reader does not know
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[8] = 0xFF; // more entries than the file can hold
		damaged[9] = 0xFF;
		damaged[10] = 0xFF;
		damaged[11] = 0x7F;
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;
	}

	void test_wrong_directory_record() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);

		// The first record starts at 16: release, kind, module length, id, 0, offset, size
		Common::Array<byte> damaged = bytes;
		damaged[18] = 9; // not a kind
		QuickTime::ResourcePack *pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[19] = 0; // no module name
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[19] = 200; // the name runs out of the directory
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[27] = 0x7F; // the block starts beyond the end of the file
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[24] = 4; // and one inside the header
		damaged[25] = 0;
		damaged[26] = 0;
		damaged[27] = 0;
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;

		damaged = bytes;
		damaged[31] = 0x7F; // a block that is larger than the file
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(!pack);
		delete pack;
	}

	void test_damaged_image_header() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);

		// The block of the first entry starts where its record says
		uint offset = READ_LE_UINT32(&bytes[24]);
		TS_ASSERT(offset + 12 < bytes.size());

		Common::Array<byte> damaged = bytes;
		damaged[offset] = 3; // stored depth
		QuickTime::ResourcePack *pack = openBytes(damaged, damaged.size());
		TS_ASSERT(pack);
		if (pack) {
			TS_ASSERT(pack->has(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128));
			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, 0));
			delete pack;
		}

		damaged = bytes;
		damaged[offset + 2] = 0xFF; // a width the data cannot fill
		damaged[offset + 3] = 0x0F;
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(pack);
		if (pack) {
			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, 0));
			delete pack;
		}

		damaged = bytes;
		damaged[offset + 2] = 0; // no width at all
		damaged[offset + 3] = 0;
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(pack);
		if (pack) {
			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, 0));
			delete pack;
		}

		damaged = bytes;
		damaged[offset + 10] = 0xFF; // a palette of 65535 entries
		damaged[offset + 11] = 0xFF;
		pack = openBytes(damaged, damaged.size());
		TS_ASSERT(pack);
		if (pack) {
			TS_ASSERT(!pack->loadSurface(QuickTime::kVersion2_12, "MC32", QuickTime::ResourcePack::kBitmap, 128, 0));
			delete pack;
		}
	}

	void test_any_single_damaged_byte_is_survived() {
		Common::Array<byte> bytes;
		QuickTimeResourcesTest::buildPack(bytes);

		const byte masks[] = {0xFF, 0x01, 0x80};
		for (uint i = 0; i < bytes.size(); i++) {
			for (uint m = 0; m < ARRAYSIZE(masks); m++) {
				Common::Array<byte> damaged = bytes;
				damaged[i] ^= masks[m];
				QuickTime::ResourcePack *pack = openBytes(damaged, damaged.size());
				if (pack)
					touchEverything(pack);
				delete pack;
			}
		}
	}
};
