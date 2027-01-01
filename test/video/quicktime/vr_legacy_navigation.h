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

// The navigation controller of the releases that have no object player. The movies of the tests
// have the shape of the object movies that the original was run on: a grid of six columns and four
// rows (the controller counts three), a view of 40 units at the time scale 600, 24 views, and a
// video track of 160 by 120. They are described here and no file is needed.

#include <cxxtest/TestSuite.h>

#include "test/video/quicktime/vr_legacy_support.h"

#include "common/memstream.h"

#include "video/quicktime/resources.h"
#include "video/quicktime/vr/legacy.h"
#include "video/quicktime/vr/legacy_navigation.h"

class QuickTimeVrLegacyNavigationTestSuite : public CxxTest::TestSuite {
	// A movie that has only the parts that the controller reads.
	class GridMovie : public QuickTimeVr::MovieSource {
	public:
		GridMovie(int columns, int rows, int serpentine, int frameDuration, uint32 duration, bool video = true, bool record = true) {
			_info.timeScale = 600;
			_info.duration = duration;

			if (video) {
				QuickTime::TrackInfo track;
				track.id = 1;
				track.width = 160 << 16;
				track.height = 120 << 16;
				track.media.type = MKTAG('v', 'i', 'd', 'e');
				_info.tracks.push_back(track);
			}

			if (record) {
				QuickTime::UserDataItem item;
				item.type = MKTAG('N', 'A', 'V', 'G');
				item.data.resize(48);
				for (uint i = 0; i < item.data.size(); i++)
					item.data[i] = 0;

				WRITE_BE_UINT16(&item.data[2], (uint16)columns);
				WRITE_BE_UINT16(&item.data[4], (uint16)rows);
				WRITE_BE_UINT16(&item.data[6], (uint16)serpentine);
				WRITE_BE_UINT16(&item.data[10], (uint16)frameDuration);
				_info.userData.push_back(item);
			}
		}

		const QuickTime::MovieInfo &info() const override { return _info; }
		bool readSample(const QuickTime::TrackInfo &track, uint32 sample, Common::Array<byte> &data) override { return false; }

	private:
		QuickTime::MovieInfo _info;
	};

	class ScriptedHost : public QuickTimeVr::PlayerHost {
	public:
		ScriptedHost() : shown(0), lastTime(-1), cursors(0), _microseconds(0) {}

		uint32 ticks() const override { return (uint32)(_microseconds * 60 / 1000000); }
		uint64 microseconds() const override { return _microseconds; }
		void showObjectFrame(const QuickTimeVr::ObjectFrame &frame) override {
			shown++;
			lastTime = frame.movieTime;
		}
		void cursorChanged(const QuickTimeVr::CursorRef &cursor) override {
			cursors++;
			lastCursor = cursor;
		}

		void advance(uint32 milliseconds) { _microseconds += (uint64)milliseconds * 1000; }

		uint shown;
		int32 lastTime;
		uint cursors;
		QuickTimeVr::CursorRef lastCursor;

	private:
		uint64 _microseconds;
	};

	// A controller on a grid movie, of a release.
	class Rig {
	public:
		Rig(QuickTime::Version version, int serpentine, int columns = 6, int rows = 4, int frameDuration = 40, uint32 duration = 24 * 40,
				QuickTime::ResourcePack *resources = nullptr) :
				movie(columns, rows, serpentine, frameDuration, duration), version(version) {
			QuickTimeVr::PlayerOptions options;
			options.version = version;
			options.source = &movie;
			options.host = &host;
			options.resources = resources;
			player.reset(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation));
		}

		// The view that the movie shows now, as a number of the views of the movie.
		int view() const {
			QuickTimeVr::ObjectFrame frame;
			return player && player->objectFrame(frame) ? (int)(frame.movieTime / 40) : -1;
		}

		GridMovie movie;
		QuickTime::Version version;
		ScriptedHost host;
		Common::ScopedPtr<QuickTimeVr::Player> player;
	};

	static int readNumber(const char *&text) {
		int value = 0;
		while (*text >= '0' && *text <= '9')
			value = value * 10 + (*text++ - '0');

		return value;
	}

	// The operations of the tool of the original: f records the view that is shown, i<n> lets the
	// player run n times, k<key> presses an arrow key of Windows, and d x1:y1:x2:y2 presses the
	// pointer, moves it, lets the player run, releases it and lets it run again.
	static void runScript(Rig &rig, const char *ops, Common::Array<int> &views) {
		QuickTimeVr::Player &player = *rig.player;
		player.setKeysEnabled(true);

		for (const char *p = ops; *p;) {
			char op = *p++;

			if (op == 'f') {
				views.push_back(rig.view());
			} else if (op == 'i') {
				int count = readNumber(p);
				for (int n = 0; n < (count > 0 ? count : 1); n++)
					player.idle();
			} else if (op == 'k') {
				int key = readNumber(p);
				player.handleEvent(QuickTimeVrLegacyTest::keyEvent(QuickTimeVrLegacyTest::arrowKey(key)));
				player.idle();
			} else if (op == 'd') {
				int v[4];
				for (int n = 0; n < 4; n++) {
					v[n] = readNumber(p);
					if (*p == ':')
						p++;
				}

				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, v[0], v[1]));
				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, v[2], v[3]));
				player.idle();
				player.handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, v[2], v[3]));
				player.idle();
			}

			if (*p == ',')
				p++;
		}
	}

	struct Case {
		int serpentine;
		const char *ops;
		int views[8];
	};

public:
	// The views that the original shows for the same keys and presses, on movies of this shape that
	// it was run on (the releases of 2.01 and 2.12 show the same ones).
	void testViewsAgainstTheOriginal() {
		static const Case cases[] = {
			{0, "f", {12, -1}},
			{0, "f,k39,f", {12, 13, -1}},
			{0, "f,k37,k37,f", {12, 16, -1}},
			{0, "f,k38,f,k38,f,k38,f", {12, 6, 0, 0, -1}},
			{0, "f,k40,f,k40,f,k40,f", {12, 12, 12, 12, -1}},
			{0, "f,d140:60:140:60,i2,f", {12, 14, -1}},
			{0, "f,d80:110:80:110,i2,f", {12, 12, -1}},
			{0, "f,d140:110:140:110,i2,f", {12, 14, -1}},
			{1, "f", {12, -1}},
			{1, "f,k39,f,k39,f", {12, 13, 14, -1}},
			{1, "f,k38,f,k38,f,k38,f", {12, 11, 0, 0, -1}},
			{1, "f,k37,k37,k37,f", {12, 15, -1}},
			{1, "f,d140:60:140:60,i2,f,d140:60:140:60,i2,f", {12, 14, 16, -1}},
			{1, "f,k38,k39,k39,k39,f,k38,k37,f", {12, 8, 2, -1}}
		};

		for (int release = 0; release < 2; release++) {
			for (uint c = 0; c < ARRAYSIZE(cases); c++) {
				Rig rig(release == 0 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12, cases[c].serpentine);
				TSM_ASSERT(cases[c].ops, rig.player.get() != nullptr);
				if (!rig.player)
					continue;

				Common::Array<int> views;
				runScript(rig, cases[c].ops, views);

				uint expected = 0;
				while (cases[c].views[expected] >= 0)
					expected++;

				TSM_ASSERT_EQUALS(cases[c].ops, views.size(), expected);
				for (uint k = 0; k < views.size() && k < expected; k++)
					TSM_ASSERT_EQUALS(cases[c].ops, views[k], cases[c].views[k]);
			}
		}
	}

	// A pack with a cursor of the controller of each release, which differ by their hot spots: the
	// 2.12 module has the hot spot 2 and the 2.01 module the hot spot 3.
	class ControllerPack {
	public:
		ControllerPack(bool both) {
			QuickTime::ResourcePackWriter writer;
			Graphics::Surface surface;

			surface.create(4, 3, Graphics::PixelFormat::createFormatCLUT8());
			memset(surface.getPixels(), 0, surface.pitch * surface.h);

			const byte palette[4 * 3] = {0, 0, 0, 255, 255, 255, 255, 0, 255, 128, 128, 128};
			QuickTime::ResourcePackImage image;

			image.surface = &surface;
			image.storedDepth = 8;
			image.palette = palette;
			image.paletteCount = 4;
			image.hotX = 2;
			image.hotY = 1;
			TS_ASSERT(writer.addImage(QuickTime::kVersion2_12, "NAVG32.QTC", QuickTime::ResourcePack::kCursor, 3, image));

			if (both) {
				image.hotX = 3;
				TS_ASSERT(writer.addImage(QuickTime::kVersion2_01, "NAVG.QTC", QuickTime::ResourcePack::kCursor, 3, image));
			}

			surface.free();

			Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);

			writer.write(out);
			_bytes.resize(out.size());
			memcpy(_bytes.data(), out.getData(), out.size());
			_stream.reset(new Common::MemoryReadStream(_bytes.data(), _bytes.size()));
			_pack.reset(QuickTime::ResourcePack::open(*_stream));
			TS_ASSERT(_pack.get() != nullptr);
		}

		QuickTime::ResourcePack *get() const { return _pack.get(); }

	private:
		Common::Array<byte> _bytes;
		Common::ScopedPtr<Common::MemoryReadStream> _stream;
		Common::ScopedPtr<QuickTime::ResourcePack> _pack;
	};

	// The picture of the cursor of a zone comes from the module of the release of the player, and
	// there is none for the arrow or for a release whose module the pack lacks.
	void testCursorPicturesComeFromTheModuleOfTheRelease() {
		ControllerPack both(true);
		ControllerPack only212(false);
		const QuickTime::Version releases[2] = {QuickTime::kVersion2_12, QuickTime::kVersion2_01};

		for (int i = 0; i < 2; i++) {
			Rig rig(releases[i], 0, 6, 4, 40, 24 * 40, both.get());
			TS_ASSERT(rig.player.get() != nullptr);
			if (!rig.player)
				continue;

			TS_ASSERT(rig.player->cursorImage(rig.player->cursor()) == nullptr);
			TS_ASSERT(rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 140, 60)));

			const Graphics::Cursor *image = rig.player->cursorImage(rig.player->cursor());
			TS_ASSERT(image != nullptr);
			if (image) {
				TS_ASSERT_EQUALS(image->getWidth(), 4);
				TS_ASSERT_EQUALS(image->getHeight(), 3);
				TS_ASSERT_EQUALS(image->getHotspotX(), i == 0 ? 2 : 3);
			}

			TS_ASSERT(rig.player->cursorImage(rig.player->cursor()) == image);
			rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 140, 60));
			TS_ASSERT(rig.player->cursorImage(rig.player->cursor()) == nullptr);
		}

		Rig old(QuickTime::kVersion2_01, 0, 6, 4, 40, 24 * 40, only212.get());
		TS_ASSERT(old.player.get() != nullptr);
		if (old.player) {
			old.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 140, 60));
			TS_ASSERT(old.player->cursorImage(old.player->cursor()) == nullptr);
		}
	}

	// The cursor of a zone shows while the pointer is held and goes back when it is let go.
	void testCursorsOfTheZones() {
		Rig rig(QuickTime::kVersion2_12, 0);
		TS_ASSERT(rig.player.get() != nullptr);
		if (!rig.player)
			return;

		TS_ASSERT(rig.player->cursor().arrow);
		TS_ASSERT(rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 140, 60)));
		TS_ASSERT_EQUALS(rig.host.lastCursor.resourceId, 3);
		TS_ASSERT(!rig.host.lastCursor.arrow);

		// The pointer in the middle of the picture shows the cursor of the middle and does not move
		// the view.
		int before = rig.view();
		TS_ASSERT(rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 80, 60)));
		TS_ASSERT_EQUALS(rig.host.lastCursor.resourceId, 9);
		TS_ASSERT_EQUALS(rig.view(), before);

		TS_ASSERT(rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 80, 60)));
		TS_ASSERT(rig.player->cursor().arrow);

		// A press outside the picture does nothing, and so does a release without a press.
		TS_ASSERT(!rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 200, 60)));
		TS_ASSERT(!rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 200, 60)));
		TS_ASSERT(!rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 100, 60)));
	}

	// The view keeps moving while the pointer is held, a step each time that the delay of the last
	// one has run out. The delay is 1000 times the distance of the pointer from the edge over a
	// third of the width; the 16-bit release works the product out in a word, which a distance of
	// more than 32 pixels overflows.
	void testHeldPointerRepeats() {
		for (int release = 0; release < 2; release++) {
			Rig rig(release == 0 ? QuickTime::kVersion2_01 : QuickTime::kVersion2_12, 0);
			TS_ASSERT(rig.player.get() != nullptr);
			if (!rig.player)
				continue;

			rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 120, 60));
			rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 120, 60));
			TS_ASSERT_EQUALS(rig.view(), 13);

			// 40 pixels from the edge: 1000 * 40 / 107 = 373 milliseconds in 2.12 and the word
			// 65298 in 2.01.
			rig.host.advance(300);
			rig.player->idle();
			TS_ASSERT_EQUALS(rig.view(), 13);

			rig.host.advance(100);
			rig.player->idle();
			TS_ASSERT_EQUALS(rig.view(), release == 1 ? 14 : 13);

			if (release == 1) {
				rig.host.advance(374);
				rig.player->idle();
				TS_ASSERT_EQUALS(rig.view(), 15);
			} else {
				rig.host.advance(60000);
				rig.player->idle();
				TS_ASSERT_EQUALS(rig.view(), 13);
				rig.host.advance(6000);
				rig.player->idle();
				TS_ASSERT_EQUALS(rig.view(), 14);
			}

			// Let go, the view stays.
			rig.player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 120, 60));
			int held = rig.view();
			rig.host.advance(100000);
			rig.player->idle();
			TS_ASSERT_EQUALS(rig.view(), held);
		}
	}

	// The nudge and the arrow keys are the steps of the zones; the view starts at half the movie; a
	// movie that shows nothing of the sort is not played.
	void testSetUp() {
		Rig rig(QuickTime::kVersion2_12, 0);
		TS_ASSERT(rig.player.get() != nullptr);
		if (!rig.player)
			return;

		TS_ASSERT_EQUALS(rig.player->format(), QuickTimeVr::kFormatObject1);
		TS_ASSERT_EQUALS(rig.player->nodeCount(), 1u);
		TS_ASSERT_EQUALS(rig.player->nodeId(), 1u);
		TS_ASSERT_EQUALS(rig.player->nodeType(1), QuickTimeVr::kNodeObject);
		TS_ASSERT_EQUALS(rig.view(), 12);
		TS_ASSERT_EQUALS(rig.host.lastTime, 480);
		TS_ASSERT(!rig.player->needsDraw());

		Graphics::ManagedSurface surface;
		TS_ASSERT(!rig.player->draw(surface));

		TS_ASSERT_EQUALS(rig.player->nudge(QuickTimeVr::kNudgeRight), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.view(), 13);
		rig.player->nudge(QuickTimeVr::kNudgeUp);
		TS_ASSERT_EQUALS(rig.view(), 7);
		rig.player->nudge(QuickTimeVr::kNudgeLeft);
		TS_ASSERT_EQUALS(rig.view(), 6);
		rig.player->nudge(QuickTimeVr::kNudgeDown);
		TS_ASSERT_EQUALS(rig.view(), 12);
		rig.player->nudge(45);
		TS_ASSERT_EQUALS(rig.view(), 7);
		rig.player->nudge(225);
		TS_ASSERT_EQUALS(rig.view(), 12);

		TS_ASSERT_EQUALS(rig.player->showDefaultView(), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(rig.view(), 12);
		TS_ASSERT_EQUALS(rig.player->goToNode(2, 0, nullptr), QuickTimeVr::kErrNodeNotFound);
		TS_ASSERT_EQUALS(rig.player->goToNode(1, 0, nullptr), QuickTimeVr::kErrNone);

		QuickTimeVr::ObjectFrame frame;
		TS_ASSERT(rig.player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.duration, 40);
		TS_ASSERT_EQUALS(frame.clip, Common::Rect(160, 120));
	}

	void testMoviesThatAreNotGrids() {
		QuickTimeVr::PlayerOptions options;
		ScriptedHost host;
		QuickTime::Version version = QuickTime::kVersion2_12;
		options.version = version;
		options.host = &host;

		GridMovie noVideo(6, 4, 0, 40, 960, false, true);
		options.source = &noVideo;
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation) == nullptr);

		GridMovie noRecord(6, 4, 0, 40, 960, true, false);
		options.source = &noRecord;
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation) == nullptr);

		GridMovie noColumns(0, 4, 0, 40, 960);
		options.source = &noColumns;
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation) == nullptr);

		GridMovie noDuration(6, 4, 0, 0, 960);
		options.source = &noDuration;
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation) == nullptr);

		// A kind of player that this module does not make gives none.
		GridMovie grid(6, 4, 0, 40, 960);
		options.source = &grid;
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNone) == nullptr);
		TS_ASSERT(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerVr2) == nullptr);
	}

	// A release makes the players that it had: the navigation controller is that of 2.01 and 2.12,
	// the panorama and the object players are those of 2.12 only.
	void testReleasesAndTheirPlayers() {
		GridMovie grid(6, 4, 0, 40, 960);
		ScriptedHost host;
		QuickTimeVr::PlayerOptions options;
		options.source = &grid;
		options.host = &host;

		static const QuickTime::Version versions[] = {QuickTime::kVersion1_1, QuickTime::kVersion2_01, QuickTime::kVersion2_12,
			QuickTime::kVersion3_0, QuickTime::kVersion4_12};
		static const bool navigation[] = {false, true, true, false, false};
		static const bool object[] = {false, false, true, false, false};

		for (uint i = 0; i < ARRAYSIZE(versions); i++) {
			QuickTime::Version version = versions[i];
			options.version = version;

			Common::ScopedPtr<QuickTimeVr::Player> controller(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerNavigation));
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[i]).c_str(), controller.get() != nullptr, navigation[i]);

			Common::ScopedPtr<QuickTimeVr::Player> objects(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyObject));
			TSM_ASSERT_EQUALS(Common::String::format("release %d", (int)versions[i]).c_str(), objects.get() != nullptr, object[i]);
		}
	}

	// A grid of one row has no row to go to, and a view that lies past the end of the movie is not
	// shown.
	void testGridsWithOneRowAndShortMovies() {
		Rig oneRow(QuickTime::kVersion2_12, 0, 6, 2, 40, 6 * 40);
		TS_ASSERT(oneRow.player.get() != nullptr);
		if (oneRow.player) {
			// The controller counts one row less than the record names, so that this grid has only
			// the row 0.
			oneRow.player->setKeysEnabled(true);
			oneRow.player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_DOWN));
			TS_ASSERT_EQUALS(oneRow.view(), 3);
			oneRow.player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_UP));
			TS_ASSERT_EQUALS(oneRow.view(), 3);
		}

		// Half of 100 units is the view 1 and the grid reaches 240 units: the step to the last view
		// is shown, and one that the movie does not hold is not.
		Rig shortMovie(QuickTime::kVersion2_12, 0, 6, 4, 40, 100);
		TS_ASSERT(shortMovie.player.get() != nullptr);
		if (shortMovie.player) {
			shortMovie.player->setKeysEnabled(true);
			TS_ASSERT_EQUALS(shortMovie.view(), 1);
			shortMovie.player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));
			TS_ASSERT_EQUALS(shortMovie.view(), 2);
			shortMovie.player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));
			TS_ASSERT_EQUALS(shortMovie.view(), 2);
		}
	}
};
