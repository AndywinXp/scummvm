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

// The object player of the first generation: the arithmetic of the views against the vectors that
// were recorded from the original (QUICKTIME_VR_VECTORS names the folder of the files), and the
// player on the object movies of the corpus (QUICKTIME_VR_MOVIES and QUICKTIME_VR_REFS). Without
// the variables the tests pass at once.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/vr_legacy_movies.h"
#include "test/video/quicktime/vr_legacy_support.h"

#include "video/quicktime/vr/legacy.h"
#include "video/quicktime/vr/legacy_object.h"

class QuickTimeVrLegacyObjectsTestSuite : public CxxTest::TestSuite {
	// The state of a vector is the bytes of the state of the original that matter, in the order of
	// the original: a field of the original at an offset is at that offset minus 0x48 here, and the
	// last position of the pointer follows.
	enum {
		kModelLength = 0x9C + 4
	};

	static uint modelOffset(uint offset) {
		return offset < 0xE8 ? offset - 0x48 : 0x9C + offset - 0xE8;
	}

	static int16 half(const Common::Array<byte> &model, uint offset) {
		return (int16)READ_LE_UINT16(&model[modelOffset(offset)]);
	}

	static int32 word(const Common::Array<byte> &model, uint offset) {
		return (int32)READ_LE_UINT32(&model[modelOffset(offset)]);
	}

	static double real(const Common::Array<byte> &model, uint offset) {
		uint64 bits = READ_LE_UINT64(&model[modelOffset(offset)]);
		double value;
		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	static void putHalf(Common::Array<byte> &model, uint offset, int16 value) {
		WRITE_LE_UINT16(&model[modelOffset(offset)], (uint16)value);
	}

	static void putWord(Common::Array<byte> &model, uint offset, int32 value) {
		WRITE_LE_UINT32(&model[modelOffset(offset)], (uint32)value);
	}

	static void putReal(Common::Array<byte> &model, uint offset, double value) {
		uint64 bits;
		memcpy(&bits, &value, sizeof(bits));
		WRITE_LE_UINT64(&model[modelOffset(offset)], bits);
	}

	static void loadView(const Common::Array<byte> &model, QuickTimeVr::LegacyObjectView &view) {
		view.columns = half(model, 0x4A);
		view.rows = half(model, 0x4C);
		view.framesPerView = half(model, 0x50);
		view.frameDuration = half(model, 0x52);
		view.navigationMode = half(model, 0x54);
		view.animationFlags = half(model, 0x56);
		view.mouseMotionScale = real(model, 0x58);
		view.minPan = real(model, 0x60);
		view.maxPan = real(model, 0x68);
		view.minTilt = real(model, 0x70);
		view.maxTilt = real(model, 0x78);
		view.defaultPan = real(model, 0x80);
		view.defaultTilt = real(model, 0x88);
		view.panRange = real(model, 0xA8);
		view.tiltRange = real(model, 0xB0);
		view.panAngle = real(model, 0xB8);
		view.tiltAngle = real(model, 0xC0);
		view.currentViewOffset = word(model, 0xC8);
		view.currentSampleTime = word(model, 0xCC);
		view.currentRow = half(model, 0xD0);
		view.currentColumn = half(model, 0xD2);
	}

	static void storeView(const QuickTimeVr::LegacyObjectView &view, Common::Array<byte> &model) {
		putReal(model, 0xB8, view.panAngle);
		putReal(model, 0xC0, view.tiltAngle);
		putWord(model, 0xC8, view.currentViewOffset);
		putWord(model, 0xCC, view.currentSampleTime);
		putHalf(model, 0xD0, view.currentRow);
		putHalf(model, 0xD2, view.currentColumn);
	}

	// Two models are the same when their bytes are, and a double that is not a number is any other
	// that is not.
	static bool sameModel(const Common::Array<byte> &expected, const Common::Array<byte> &actual) {
		for (uint offset = 0; offset < kModelLength;) {
			uint original = offset < 0x9C ? offset + 0x48 : 0;
			bool isDouble = offset < 0x9C && ((original >= 0x58 && original < 0x98) || (original >= 0xA8 && original < 0xC8));

			if (isDouble) {
				uint64 a = READ_LE_UINT64(&expected[offset]);
				uint64 b = READ_LE_UINT64(&actual[offset]);
				double first;
				double second;
				memcpy(&first, &a, sizeof(first));
				memcpy(&second, &b, sizeof(second));

				if (!(first != first && second != second) && a != b)
					return false;

				offset += 8;
			} else {
				if (expected[offset] != actual[offset])
					return false;

				offset++;
			}
		}

		return true;
	}

	static double argReal(const byte *p) {
		uint64 bits = READ_LE_UINT64(p);
		double value;
		memcpy(&value, &bits, sizeof(value));
		return value;
	}

	// Run one vector: the bytes that the function leaves are the model, then what it answers
	// through its pointers, then its 32-bit answer.
	static bool runVector(const Common::String &function, const QuickTimeVrLegacyTest::Vector &vector) {
		if (vector.input.size() < kModelLength)
			return true;

		Common::Array<byte> model;
		for (uint i = 0; i < kModelLength; i++)
			model.push_back(vector.input[i]);

		const byte *args = vector.input.data() + kModelLength;
		QuickTimeVr::LegacyObjectView view;
		loadView(model, view);

		Common::Array<byte> extra;
		uint32 answer = 0;

		if (function == "QTVR_RecomputeObjectMovieView") {
			view.recompute();
		} else if (function == "QTVR_SetObjectMovieRowAndColumn") {
			view.setRowAndColumn((int16)READ_LE_UINT16(args), (int16)READ_LE_UINT16(args + 2));
		} else if (function == "QTVR_ComputeObjectMovieTime") {
			int16 row = (int16)0xAAAA;
			int16 column = (int16)0xAAAA;
			view.computeCell(row, column, argReal(args), argReal(args + 8));
			extra.resize(4);
			WRITE_LE_UINT16(&extra[0], (uint16)row);
			WRITE_LE_UINT16(&extra[2], (uint16)column);
		} else if (function == "QTVR_GetObjectMovieSampleTime") {
			answer = (uint32)view.sampleTime((int16)READ_LE_UINT16(args), (int16)READ_LE_UINT16(args + 2), (int32)READ_LE_UINT32(args + 4));
		} else if (function == "QTVR_GetTiltCursorIndex") {
			answer = (uint16)QuickTimeVr::legacyTiltCursorIndex(argReal(args));
		} else if (function == "QTVR_UpdateObjectRowAndColumnFromTime") {
			view.updateRowAndColumnFromTime();
		} else if (function == "QTVR_GetRadialNavigationDirection" || function == "QTVR_GetRectangularNavigationDirection" ||
				function == "QTVR_GetDominantAxisNavigationDirection") {
			QuickTimeVr::LegacyZone zone;
			zone.left = (int32)READ_LE_UINT32(args);
			zone.top = (int32)READ_LE_UINT32(args + 4);
			zone.right = (int32)READ_LE_UINT32(args + 8);
			zone.bottom = (int32)READ_LE_UINT32(args + 12);
			uint32 packed = READ_LE_UINT32(args + 16);
			int16 h = (int16)(packed >> 16);
			int16 v = (int16)(packed & 0xFFFF);
			int16 outputs[3] = {0x5555, 0x5555, 0x5555};
			int16 direction;

			if (function == "QTVR_GetRadialNavigationDirection")
				direction = QuickTimeVr::legacyRadialDirection(h, v, zone, outputs[0], outputs[1], outputs[2]);
			else if (function == "QTVR_GetRectangularNavigationDirection")
				direction = QuickTimeVr::legacyRectangularDirection(h, v, zone, outputs[0], outputs[1], outputs[2]);
			else
				direction = QuickTimeVr::legacyDominantAxisDirection(h, v, zone, outputs[0], outputs[1], outputs[2]);

			answer = (uint16)direction;
			extra.resize(6);
			for (uint i = 0; i < 3; i++)
				WRITE_LE_UINT16(&extra[2 * i], (uint16)outputs[i]);
		} else {
			return true;
		}

		storeView(view, model);

		Common::Array<byte> actual = model;
		for (uint i = 0; i < extra.size(); i++)
			actual.push_back(extra[i]);

		byte tail[4];
		WRITE_LE_UINT32(tail, answer);
		for (uint i = 0; i < 4; i++)
			actual.push_back(tail[i]);

		if (actual.size() != vector.output.size())
			return false;

		return sameModel(vector.output, actual) && memcmp(vector.output.data() + kModelLength, actual.data() + kModelLength, actual.size() - kModelLength) == 0;
	}

	class ScriptedHost : public QuickTimeVr::PlayerHost {
	public:
		ScriptedHost() : _microseconds(0), _shown(0), lastTime(-1) {}

		uint32 ticks() const override { return (uint32)(_microseconds * 60 / 1000000); }
		uint64 microseconds() const override { return _microseconds; }
		void showObjectFrame(const QuickTimeVr::ObjectFrame &frame) override {
			_shown++;
			lastTime = frame.movieTime;
		}

		void advance(uint32 milliseconds) { _microseconds += (uint64)milliseconds * 1000; }
		uint shown() const { return _shown; }

		int32 lastTime;

	private:
		uint64 _microseconds;
		uint _shown;
	};

public:
	void testViewVectors() {
		Common::String folder = QuickTimeVrLegacyTest::vectorFolder();
		if (folder.empty())
			return;

		QuickTimeVrLegacyTest::SystemGuard guard;
		Common::Array<QuickTimeVrLegacyTest::Vector> vectors;
		TS_ASSERT(QuickTimeVrLegacyTest::loadVectors(folder + "/objectview.txt", "", vectors));
		TS_ASSERT(vectors.size() > 1500);

		uint compared = 0;
		uint wrong = 0;
		for (uint i = 0; i < vectors.size(); i++) {
			if (vectors[i].name == "QTVR_InitializePlayerComponentState")
				continue;

			compared++;
			if (!runVector(vectors[i].name, vectors[i])) {
				wrong++;
				if (wrong < 6)
					TS_WARN(Common::String::format("%s: vector %u differs", vectors[i].name.c_str(), i).c_str());
			}
		}

		TS_ASSERT(compared > 1500);
		TS_ASSERT_EQUALS(wrong, 0u);
	}

	// The object movies of the corpus: where the player sends the movie after a drag, against the
	// frame that the original shows after the same drag (an md5 of its red, green and blue bytes at
	// the size of the movie). The original starts with the movie at its first frame and only a
	// drag, a key or the first update brings it to the default view; its run does not step on a
	// key, because it cannot read the length of the file of the movie.
	void testFramesAgainstTheOriginal() {
		Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (movies.empty())
			return;

		struct Case {
			const char *path;
			int width;
			int height;
			const char *md5;
		};

		static const Case cases[] = {
			{"qt2.12_qtvr32/KEYW_ITA.MOV", 460, 280, "9f35a7b3fd02c83fdaca514eec4cdefb"},
			{"qt3.0_cd_mac/Crane.mov", 320, 240, "4b3bdaac3488d4fbbc32cdea93d6d455"},
			{"qt3.0_cd_mac/Leveled_Head.mov", 640, 480, "ba5d71e175b71e61332469e0889a0b92"}
		};

		QuickTimeLegacyVideoTest::World world;
		for (uint c = 0; c < ARRAYSIZE(cases); c++) {
			QuickTimeVrLegacyTest::LoadedFile file(movies + "/" + cases[c].path, QuickTime::kVersion2_12);
			TSM_ASSERT(cases[c].path, file.ok());
			if (!file.ok())
				continue;

			QuickTime::Version version = QuickTime::kVersion2_12;
			QuickTimeVrLegacyTest::MovieTileDecoder decoder(file);
			ScriptedHost host;

			QuickTimeVr::PlayerOptions options;
			options.version = version;
			options.source = &file.source();
			options.tiles = &decoder;
			options.host = &host;
			options.viewRect = Common::Rect(cases[c].width, cases[c].height);

			Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyObject));
			TSM_ASSERT(cases[c].path, player.get() != nullptr);
			if (!player)
				continue;

			// The drag of the script: the pointer goes down, moves, the player runs, the pointer
			// goes up.
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 230, 140));
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 290, 140));
			player->idle();
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 290, 140));
			player->idle();
			player->idle();
			player->idle();
			player->idle();

			QuickTimeVr::ObjectFrame frame;
			TS_ASSERT(player->objectFrame(frame));
			TSM_ASSERT_EQUALS(cases[c].path, QuickTimeVrLegacyTest::movieFrameDigest(file, decoder, frame.movieTime), Common::String(cases[c].md5));
		}
	}

	// The default view of Crane is the row in the middle of eighteen: the movie is sent there by
	// the first update.
	void testDefaultViewAfterUpdate() {
		Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (movies.empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		QuickTimeVrLegacyTest::LoadedFile file(movies + "/qt3.0_cd_mac/Crane.mov", QuickTime::kVersion2_12);
		TS_ASSERT(file.ok());
		if (!file.ok())
			return;

		QuickTime::Version version = QuickTime::kVersion2_12;
		ScriptedHost host;
		QuickTimeVr::PlayerOptions options;
		options.version = version;
		options.source = &file.source();
		options.host = &host;

		Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyObject));
		TS_ASSERT(player.get() != nullptr);
		if (!player)
			return;

		QuickTimeVr::ObjectFrame frame;
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 0);
		TS_ASSERT_EQUALS(host.shown(), 0u);

		TS_ASSERT_EQUALS(player->update(QuickTimeVr::kImagingStatic), QuickTimeVr::kErrNone);
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 9 * 600);
		TS_ASSERT_EQUALS(frame.start, 9 * 600);
		TS_ASSERT_EQUALS(frame.duration, 600);
		TS_ASSERT_EQUALS(host.lastTime, 9 * 600);

		// The view is put on the angles of the middle of its row: 45 degrees less nine seventeenths
		// of the 90 of the tilt.
		TS_ASSERT_EQUALS(player->pan(), 0.0f);
		TS_ASSERT(ABS(player->tilt() + 2.64706f) < 0.001f);

		float minimum, maximum;
		TS_ASSERT_EQUALS(player->getLimits(QuickTimeVr::kViewTilt, minimum, maximum), QuickTimeVr::kErrNone);
		TS_ASSERT_EQUALS(minimum, -45.0f);
		TS_ASSERT_EQUALS(maximum, 45.0f);
	}

	// KEYW_ITA is a row of 80 views of 60 units that does not turn all the way round: a key to the
	// right goes to the next view, one to the left at the first view stays, and one to the right at
	// the last view goes back to the first, as in the original.
	void testKeysStepTheViews() {
		Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (movies.empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		QuickTimeVrLegacyTest::LoadedFile file(movies + "/qt2.12_qtvr32/KEYW_ITA.MOV", QuickTime::kVersion2_12);
		TS_ASSERT(file.ok());
		if (!file.ok())
			return;

		QuickTime::Version version = QuickTime::kVersion2_12;
		ScriptedHost host;
		QuickTimeVr::PlayerOptions options;
		options.version = version;
		options.source = &file.source();
		options.host = &host;
		options.viewRect = Common::Rect(460, 280);

		Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, QuickTimeVr::kPlayerLegacyObject));
		TS_ASSERT(player.get() != nullptr);
		if (!player)
			return;

		player->setKeysEnabled(true);
		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 230, 140));
		TS_ASSERT_EQUALS(player->pan(), -150.0f);

		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_LEFT));
		TS_ASSERT_EQUALS(player->pan(), -150.0f);

		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));
		QuickTimeVr::ObjectFrame frame;
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 60);
		TS_ASSERT_EQUALS(host.lastTime, 60);

		for (int i = 0; i < 78; i++)
			player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));

		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 79 * 60);
		TS_ASSERT(ABS(player->pan() - 150.0f) < 0.001f);

		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 0);

		// A step up or down in a grid of one row stays where it is.
		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT));
		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_UP));
		player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_DOWN));
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 60);

		// Without the keys switched on nothing moves, and a pointer outside the picture does not
		// step either.
		player->setKeysEnabled(false);
		TS_ASSERT(!player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT)));
		player->setKeysEnabled(true);
		player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 600, 140));
		TS_ASSERT(!player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_RIGHT)));
		TS_ASSERT(player->objectFrame(frame));
		TS_ASSERT_EQUALS(frame.movieTime, 60);
	}

	// A movie whose header was damaged is played as far as it can be, or not at all: nothing here
	// may crash.
	void testDamagedMovies() {
		Common::String movies = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES");
		if (movies.empty())
			return;

		QuickTimeLegacyVideoTest::World world;
		QuickTimeVrLegacyTest::LoadedFile original(movies + "/qt2.12_qtvr32/KEYW_ITA.MOV", QuickTime::kVersion2_12);
		TS_ASSERT(original.ok());
		if (!original.ok())
			return;

		static const uint flips[] = {1, 3, 8, 24};
		uint played = 0;

		for (uint seed = 0; seed < 300; seed++) {
			Common::Array<byte> bytes = original.bytes();
			QuickTimeVrLegacyTest::damageMovieAtom(bytes, seed, flips[seed % ARRAYSIZE(flips)]);

			QuickTimeVrLegacyTest::LoadedFile file(bytes, QuickTime::kVersion2_12);
			if (!file.ok())
				continue;

			QuickTime::Version version = QuickTime::kVersion2_12;
			ScriptedHost host;
			QuickTimeVr::PlayerOptions options;
			options.version = version;
			options.source = &file.source();
			options.host = &host;
			options.viewRect = Common::Rect(460, 280);

			QuickTimeVr::PlayerKind kind = seed % 2 ? QuickTimeVr::kPlayerLegacyObject : QuickTimeVr::kPlayerNavigation;
			Common::ScopedPtr<QuickTimeVr::Player> player(QuickTimeVr::createLegacyPlayer(options, kind));
			if (!player)
				continue;

			played++;
			player->setKeysEnabled(true);
			player->update(QuickTimeVr::kImagingStatic);
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 230, 140));
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 230, 140));
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_MOUSEMOVE, 10, 10));
			player->idle();
			host.advance(500);
			player->idle();
			player->handleEvent(QuickTimeVrLegacyTest::mouseEvent(Common::EVENT_LBUTTONUP, 10, 10));
			player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_LEFT));
			player->handleEvent(QuickTimeVrLegacyTest::keyEvent(Common::KEYCODE_DOWN));
			player->nudge(135);
			player->nudge(-30);
			player->setPan(1000.0f);
			player->setTilt(-1000.0f);
			player->update(QuickTimeVr::kImagingStatic);
			player->showDefaultView();
			player->goToNode(1, 0, nullptr);

			QuickTimeVr::ObjectFrame frame;
			player->objectFrame(frame);
		}

		TS_ASSERT(played > 40);
	}
};
