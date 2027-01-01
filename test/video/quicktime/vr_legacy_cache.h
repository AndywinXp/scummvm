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

// The tiles that the panorama player keeps in memory, and the reading of the movie file, on tiles
// and movies that the tests make.

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/vr/legacy_cache.h"
#include "video/quicktime/vr/legacy_movie.h"

class QuickTimeVrLegacyCacheTestSuite : public CxxTest::TestSuite {
	// A decoder whose tile is a picture of one colour: the colour of the tile is the number of the
	// sample.
	class ColorDecoder : public QuickTimeVr::TileDecoder {
	public:
		ColorDecoder() : fail(-1) {}

		bool decodeTile(uint32 trackId, uint32 sample, const Graphics::PixelFormat &format, Graphics::ManagedSurface &tile) override {
			asked.push_back(sample);
			if ((int)sample == fail)
				return false;

			tile.create(kTileWidth, kTileHeight, format);
			for (int y = 0; y < kTileHeight; y++) {
				for (int x = 0; x < kTileWidth; x++)
					tile.setPixel(x, y, format.RGBToColor((byte)(sample * 10), (byte)(sample * 10), (byte)(sample * 10)));
			}

			return true;
		}

		Common::Array<uint32> asked;
		int fail;
	};

	enum {
		kTileWidth = 8,
		kTileHeight = 4
	};

	// The first word of the row of the ring that a tile fills: its colour in 5-5-5 bits.
	static uint16 wordAt(const QuickTimeVr::LegacyTileCache &cache, int x, int y) {
		return READ_LE_UINT16(cache.buffer() + y * cache.rowBytes() + 2 * x);
	}

	static uint16 colorOfSample(uint32 sample) {
		uint16 level = (uint16)((sample * 10) >> 3);
		return (uint16)((level << 10) | (level << 5) | level);
	}

	static void addItem(QuickTime::MovieInfo &info, const char *type, const Common::Array<byte> &data) {
		QuickTime::UserDataItem item;
		item.type = READ_BE_UINT32(type);
		item.data = data;
		info.userData.push_back(item);
	}

	class BareMovie : public QuickTimeVr::MovieSource {
	public:
		const QuickTime::MovieInfo &info() const override { return movie; }
		bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override { return false; }

		QuickTime::MovieInfo movie;
	};

public:
	// The tiles of the rows that a view needs are decoded, once, into the rows of the ring that
	// their row number gives.
	void testTilesGoToTheRowsOfTheRing() {
		ColorDecoder decoder;
		QuickTimeVr::LegacyTileCache cache(decoder, 1, QuickTimeVr::kLegacyLayout555, false, kTileWidth, kTileHeight, 2, 3);
		cache.setGrid(4, 3);
		cache.setSampleBase(1);

		TS_ASSERT_EQUALS(cache.rowBytes(), 2 * 3 * kTileWidth);
		TS_ASSERT_EQUALS(cache.ringBytes(), cache.rowBytes() * kTileHeight * 2);
		TS_ASSERT(cache.bufferBytes() > cache.ringBytes());

		// The view covers the rows 1 and 2 of the image, in the pixels that the cache counts from
		// the top, and all the columns.
		const int32 bounds[4] = {0, kTileHeight, 3 * kTileWidth - 1, 3 * kTileHeight - 1};
		cache.loadVisibleTiles(bounds);
		TS_ASSERT_EQUALS(decoder.asked.size(), 6u);

		// The tile of the row 1 and the column 2 is the sample 1 + 3 + 2 = 5 counting from 1 and
		// goes to the row 1 of the ring; the row 2 goes to the row 0.
		TS_ASSERT_EQUALS(wordAt(cache, 2 * kTileWidth, kTileHeight), colorOfSample(5));
		TS_ASSERT_EQUALS(wordAt(cache, 0, 0), colorOfSample(6));

		// What is there is not decoded again.
		decoder.asked.clear();
		cache.loadVisibleTiles(bounds);
		TS_ASSERT_EQUALS(decoder.asked.size(), 0u);

		// A row that takes the place of another in the ring makes the first one absent again.
		const int32 next[4] = {0, 2 * kTileHeight, 3 * kTileWidth - 1, 4 * kTileHeight - 1};
		cache.loadVisibleTiles(next);
		TS_ASSERT_EQUALS(wordAt(cache, 0, kTileHeight), colorOfSample(9));
		decoder.asked.clear();
		cache.loadVisibleTiles(bounds);
		TS_ASSERT_EQUALS(decoder.asked.size(), 3u);

		// Another node has other samples: the tiles are asked for again, from the sample that the
		// node starts at.
		cache.setSampleBase(13);
		cache.reset();
		decoder.asked.clear();
		cache.loadVisibleTiles(bounds);
		TS_ASSERT_EQUALS(decoder.asked.size(), 6u);
		TS_ASSERT_EQUALS(decoder.asked[0], 15u);
	}

	// A tile that cannot be decoded is left black and asked for again at the next picture; a range
	// that wraps past the last row goes on from the first.
	void testMissingTilesAndWrappedRows() {
		ColorDecoder decoder;
		decoder.fail = 3;
		QuickTimeVr::LegacyTileCache cache(decoder, 1, QuickTimeVr::kLegacyLayout555, false, kTileWidth, kTileHeight, 4, 1);
		cache.setGrid(4, 1);
		cache.setSampleBase(1);

		const int32 whole[4] = {0, 0, kTileWidth - 1, 4 * kTileHeight - 1};
		cache.loadVisibleTiles(whole);
		TS_ASSERT_EQUALS(decoder.asked.size(), 4u);
		TS_ASSERT_EQUALS(wordAt(cache, 0, 3 * kTileHeight), (uint16)0);

		decoder.asked.clear();
		decoder.fail = -1;
		cache.loadVisibleTiles(whole);
		TS_ASSERT_EQUALS(decoder.asked.size(), 1u);
		TS_ASSERT_EQUALS(wordAt(cache, 0, 3 * kTileHeight), colorOfSample(3));

		// From the last row to the first: the range of rows is 3 to 0 and means 3 and 4, which is
		// the row 0 again.
		cache.reset();
		decoder.asked.clear();
		const int32 around[4] = {0, 3 * kTileHeight, kTileWidth - 1, kTileHeight - 1};
		cache.loadVisibleTiles(around);
		TS_ASSERT_EQUALS(decoder.asked.size(), 2u);
		TS_ASSERT_EQUALS(decoder.asked[0], 3u);
		TS_ASSERT_EQUALS(decoder.asked[1], 0u);

		// Numbers that no picture has do not make it load what is not there.
		cache.reset();
		decoder.asked.clear();
		const int32 absurd[4] = {-1000000, -1000000, 1000000, 1000000};
		cache.loadVisibleTiles(absurd);
		TS_ASSERT(decoder.asked.size() <= 4u);
	}

	void testGridsThatDoNotFit() {
		TS_ASSERT(QuickTimeVr::LegacyTileCache::gridFits(12, 16));
		TS_ASSERT(QuickTimeVr::LegacyTileCache::gridFits(1, 192));
		TS_ASSERT(!QuickTimeVr::LegacyTileCache::gridFits(13, 16));
		TS_ASSERT(!QuickTimeVr::LegacyTileCache::gridFits(0, 4));
		TS_ASSERT(!QuickTimeVr::LegacyTileCache::gridFits(4, -1));
		TS_ASSERT(!QuickTimeVr::LegacyTileCache::gridFits(100000, 100000));
	}

	// The record of an object movie: the angles are 16.16 numbers, and an item that is shorter than
	// the record reads as zero behind its end.
	void testObjectRecord() {
		BareMovie movie;
		QuickTimeVr::LegacyObjectRecord record;
		uint length = 99;
		TS_ASSERT(!QuickTimeVr::readObjectRecord(movie.movie, record, length));

		Common::Array<byte> data(48);
		for (uint i = 0; i < data.size(); i++)
			data[i] = 0;

		WRITE_BE_UINT16(&data[2], 80);
		WRITE_BE_UINT16(&data[4], 3);
		WRITE_BE_UINT16(&data[8], 2);
		WRITE_BE_UINT16(&data[10], 60);
		WRITE_BE_UINT16(&data[12], 1);
		WRITE_BE_UINT32(&data[16], 0x00280000);
		WRITE_BE_UINT32(&data[20], (uint32)-9830400);
		WRITE_BE_UINT32(&data[24], 9830400);
		addItem(movie.movie, "NAVG", data);

		TS_ASSERT(QuickTimeVr::readObjectRecord(movie.movie, record, length));
		TS_ASSERT_EQUALS(length, 48u);
		TS_ASSERT_EQUALS(record.columns, 80);
		TS_ASSERT_EQUALS(record.rows, 3);
		TS_ASSERT_EQUALS(record.framesPerView, 2);
		TS_ASSERT_EQUALS(record.frameDuration, 60);
		TS_ASSERT_EQUALS(record.navigationMode, 1);
		TS_ASSERT_EQUALS(record.mouseMotionScale, 0x00280000);
		TS_ASSERT_EQUALS(record.minPan, -9830400);
		TS_ASSERT_EQUALS(record.maxPan, 9830400);
		TS_ASSERT_EQUALS(record.defaultTilt, 0);

		// An item that ends after the 12 bytes of the grid has no angles.
		BareMovie shortMovie;
		Common::Array<byte> shortData;
		for (uint i = 0; i < 14; i++)
			shortData.push_back(data[i]);

		addItem(shortMovie.movie, "NAVG", shortData);
		QuickTimeVr::LegacyObjectRecord shortRecord;
		TS_ASSERT(QuickTimeVr::readObjectRecord(shortMovie.movie, shortRecord, length));
		TS_ASSERT_EQUALS(length, 14u);
		TS_ASSERT_EQUALS(shortRecord.columns, 80);
		TS_ASSERT_EQUALS(shortRecord.navigationMode, 1);
		TS_ASSERT_EQUALS(shortRecord.animationFlags, 0);
		TS_ASSERT_EQUALS(shortRecord.mouseMotionScale, 0);
		TS_ASSERT_EQUALS(shortRecord.maxPan, 0);
	}

	void testMoviesWithoutAPanorama() {
		BareMovie movie;
		TS_ASSERT(QuickTimeVr::LegacyPanoramaMovie::open(movie, 0) == nullptr);

		QuickTime::TrackInfo track;
		track.id = 1;
		track.media.type = MKTAG('v', 'i', 'd', 'e');
		movie.movie.tracks.push_back(track);
		TS_ASSERT(QuickTimeVr::LegacyPanoramaMovie::open(movie, 0) == nullptr);

		// One that has the handler but no description of the panorama in it.
		QuickTime::TrackInfo panorama;
		panorama.id = 2;
		panorama.media.type = MKTAG('S', 'T', 'p', 'n');
		movie.movie.tracks.push_back(panorama);
		TS_ASSERT(QuickTimeVr::LegacyPanoramaMovie::open(movie, 0) == nullptr);
	}

	// The strings of a node are Pascal strings at offsets that are counted from the start of the
	// atom.
	void testNodeStrings() {
		QuickTimeVr::LegacyNodeSample sample;
		TS_ASSERT_EQUALS(sample.stringAt(0), Common::String());
		TS_ASSERT_EQUALS(sample.stringAt(12), Common::String());

		// An atom of the size 8 + 7, the type, and two strings: 'Open' and an empty one.
		static const byte atom[] = {0, 0, 0, 15, 's', 't', 'r', 'T', 4, 'O', 'p', 'e', 'n', 0, 'x'};
		for (uint i = 0; i < sizeof(atom); i++)
			sample.strings.push_back(atom[i]);

		TS_ASSERT_EQUALS(sample.stringAt(8), Common::String("Open"));
		TS_ASSERT_EQUALS(sample.stringAt(13), Common::String());
		TS_ASSERT_EQUALS(sample.stringAt(14), Common::String());
		TS_ASSERT_EQUALS(sample.stringAt(-4), Common::String());
		TS_ASSERT_EQUALS(sample.stringAt(100), Common::String());

		// A string that claims more bytes than the atom has is cut at its end.
		static const byte cut[] = {0, 0, 0, 12, 's', 't', 'r', 'T', 9, 'a', 'b', 'c'};
		QuickTimeVr::LegacyNodeSample other;
		for (uint i = 0; i < sizeof(cut); i++)
			other.strings.push_back(cut[i]);

		TS_ASSERT_EQUALS(other.stringAt(8), Common::String("abc"));
	}
};
