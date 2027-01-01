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

// The pictures of the cursors of the first-generation players: what a player says its pointer is
// and the picture it gives for it, from the real resource pack (QUICKTIME_RESOURCE_PACK) and the
// movies of QuickTime 2.12 (QUICKTIME_VR_MOVIES). Without them the tests pass at once.

#include <cxxtest/TestSuite.h>

#include "common/memstream.h"
#include "common/ptr.h"

#include "test/video/quicktime/vr_legacy_movies.h"
#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/resources.h"
#include "video/quicktime/vr/cursors.h"
#include "video/quicktime/vr/legacy.h"

class QuickTimeVrLegacyCursorsTestSuite : public CxxTest::TestSuite {
	class Host : public QuickTimeVr::PlayerHost {
	public:
		Host() : _microseconds(0) {}

		uint32 ticks() const override { return (uint32)(_microseconds * 60 / 1000000); }
		uint64 microseconds() const override { return _microseconds; }

	private:
		uint64 _microseconds;
	};

	// The real pack, kept in memory for as long as the object lives
	class RealPack {
	public:
		RealPack() {
			const Common::String path = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");

			if (!path.empty() && QuickTimeAtomsFiles::readWholeFile(path, _bytes)) {
				_stream.reset(new Common::MemoryReadStream(_bytes.data(), _bytes.size()));
				_pack.reset(QuickTime::ResourcePack::open(*_stream));
			}
		}

		QuickTime::ResourcePack *get() const { return _pack.get(); }

	private:
		Common::Array<byte> _bytes;
		Common::ScopedPtr<Common::MemoryReadStream> _stream;
		Common::ScopedPtr<QuickTime::ResourcePack> _pack;
	};

public:
	// The pack has the cursors of the controller of 2.01 and 2.12.
	void testNavigationCursorsAreInThePack() {
		QuickTimeVrLegacyTest::SystemGuard guard;
		RealPack real;

		if (!real.get())
			return;

		QuickTimeVr::CursorSet set212(real.get(), QuickTime::kVersion2_12, "NAVG32.QTC");
		QuickTimeVr::CursorSet set201(real.get(), QuickTime::kVersion2_01, "NAVG.QTC");

		for (int id = 1; id <= 9; id++) {
			TS_ASSERT(set212.find(QuickTimeVr::resourceCursor(id)) != nullptr);
			TS_ASSERT(set201.find(QuickTimeVr::resourceCursor(id)) != nullptr);
		}
	}

	// A drag of a panorama shows the cursor of its direction, with its picture.
	void testPanoramaCursorHasAPicture() {
		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");

		if (movies.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		RealPack real;

		if (!real.get())
			return;

		QuickTimeVrLegacyTest::LoadedFile file(movies + "/qt2.12_qtvr32/QTVR/CORRIDOR.MOV", QuickTime::kVersion2_12);
		TS_ASSERT(file.ok());

		if (!file.ok())
			return;

		QuickTimeVrLegacyTest::MovieTileDecoder decoder(file);
		QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(24);
		Host host;
		QuickTimeVr::PlayerOptions options;

		options.version = QuickTime::kVersion2_12;
		options.source = &file.source();
		options.tiles = &decoder;
		options.host = &host;
		options.display = &display;
		options.resources = real.get();
		options.viewRect = Common::Rect(320, 240);

		Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyPanorama));
		TS_ASSERT(player.get() != nullptr);

		if (!player)
			return;

		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 160, 120));
		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 220, 120));
		player->idle();

		checkPicture(*player);
	}

	// The pointer over an object shows the cursor of its navigation, with its picture.
	void testObjectCursorHasAPicture() {
		const Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");

		if (movies.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		RealPack real;

		if (!real.get())
			return;

		QuickTimeVrLegacyTest::LoadedFile file(movies + "/qt2.12_qtvr32/KEYW_ITA.MOV", QuickTime::kVersion2_12);
		TS_ASSERT(file.ok());

		if (!file.ok())
			return;

		QuickTimeVrLegacyTest::MovieTileDecoder decoder(file);
		Host host;
		QuickTimeVr::PlayerOptions options;

		options.version = QuickTime::kVersion2_12;
		options.source = &file.source();
		options.tiles = &decoder;
		options.host = &host;
		options.resources = real.get();
		options.viewRect = Common::Rect(460, 280);

		Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyObject));
		TS_ASSERT(player.get() != nullptr);

		if (!player)
			return;

		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 230, 140));
		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 290, 140));
		player->idle();

		checkPicture(*player);
	}

private:
	// The player does not ask for the arrow and gives a picture that is a cursor of the pack
	void checkPicture(QuickTimeVr::Player &player) {
		const QuickTimeVr::CursorRef cursor = player.cursor();

		TS_ASSERT(!cursor.arrow);
		TS_ASSERT(cursor.resourceId != 0);

		const Graphics::Cursor *image = player.cursorImage(cursor);

		TS_ASSERT(image != nullptr);

		if (image) {
			TS_ASSERT_EQUALS(image->getWidth(), 32);
			TS_ASSERT_EQUALS(image->getHeight(), 32);
		}

		TS_ASSERT(player.cursorImage(QuickTimeVr::arrowCursor()) == nullptr);
	}
};
