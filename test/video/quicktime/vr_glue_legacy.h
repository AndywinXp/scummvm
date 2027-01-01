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

#ifndef TEST_VIDEO_QUICKTIME_VR_GLUE_LEGACY_H
#define TEST_VIDEO_QUICKTIME_VR_GLUE_LEGACY_H

#include <cxxtest/TestSuite.h>

#include "common/keyboard.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/legacy/runtime.h"

// The movies of QuickTime VR in the legacy engine: which releases have a player for a movie, the
// movie that the host gets, and the picture that it shows. The objects that these tests make
// themselves have a frame of one colour for each cell of their grid; the panoramas are the ones of
// the corpus that QUICKTIME_VR_MOVIES names, and the tests that need them pass at once without it.
class QuickTimeVrGlueLegacyTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	static bool hasMovies() { return !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty(); }

	// Whether the middle of the frame has the colour of the cell that the movie is at; the bar of a
	// controller that is shown lies under the frame
	static bool showsTheFrameAt(const Graphics::Surface &picture, QuickTime::TimeValue time) {
		const uint index = (uint)(time / QuickTimeVrGlueTest::kObjectFrameDuration);
		byte expected[3], shown[3];

		QuickTimeVrGlueTest::cellColor(index / 8, index % 8, expected[0], expected[1], expected[2]);
		QuickTimeVrGlueTest::colorOf(picture, nullptr, QuickTimeVrGlueTest::kObjectFrameWidth / 2, QuickTimeVrGlueTest::kObjectFrameHeight / 2, shown[0],
			shown[1], shown[2]);
		return shown[0] == expected[0] && shown[1] == expected[1] && shown[2] == expected[2];
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void testAnOrdinaryMovieHasNoPlayer() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::legacyReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectPlain));

			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(movie->vr() == nullptr);
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(QuickTimeVrGlueTest::kObjectFrameWidth, QuickTimeVrGlueTest::kObjectFrameHeight));
		}
	}

	void testOnlyTheObjectPlayerOf212TakesTheNameOfTheController() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::legacyReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));

			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			// The releases before it play the video track under the standard controller, as the
			// original did
			TS_ASSERT_EQUALS(movie->vr() != nullptr, QuickTimeVrGlueTest::legacyReleases()[i] == QuickTime::kVersion2_12);
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(QuickTimeVrGlueTest::kObjectFrameWidth, QuickTimeVrGlueTest::kObjectFrameHeight));

			if (movie->vr()) {
				TS_ASSERT_EQUALS(movie->vr()->format(), QuickTimeVr::kFormatObject1);
				TS_ASSERT_EQUALS(movie->vr()->nodeCount(), 1u);
			}
		}
	}

	void testTheNavigationRecordAloneIsEnoughFrom201() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::legacyReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNavigation));

			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT_EQUALS(movie->vr() != nullptr, QuickTimeVrGlueTest::legacyReleases()[i] != QuickTime::kVersion1_1);
		}
	}

	void testTheMovieShowsTheFrameOfTheView() {
		Rig rig(QuickTime::kVersion2_12);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeVr::Player *player = movie->vr();
		TS_ASSERT(player != nullptr);
		if (!player)
			return;

		static const float kPans[] = {0.0f, 50.0f, 100.0f, 200.0f, 300.0f};
		static const float kTilts[] = {-30.0f, 0.0f, 30.0f};
		uint views = 0;

		for (uint p = 0; p < ARRAYSIZE(kPans); p++) {
			for (uint t = 0; t < ARRAYSIZE(kTilts); t++) {
				player->setPan(kPans[p]);
				player->setTilt(kTilts[t]);
				player->update(QuickTimeVr::kImagingStatic);

				const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
				TS_ASSERT(picture != nullptr);
				if (!picture)
					return;

				// The movie is where the player says, and the picture is the frame there
				QuickTimeVr::ObjectFrame frame;
				TS_ASSERT(player->objectFrame(frame));
				TS_ASSERT_EQUALS(movie->getCurrentTime(), frame.movieTime);
				TS_ASSERT(showsTheFrameAt(*picture, frame.movieTime));
				views++;
			}
		}

		TS_ASSERT_EQUALS(views, 15u);
	}

	void testThePointerTurnsAnObject() {
		Rig rig(QuickTime::kVersion2_12);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);
		const QuickTime::TimeValue before = movie->getCurrentTime();

		TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 8, 6)));
		TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 8, 6)));

		for (int x = 9; x <= 15; x++) {
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, 6));
			rig.clock.advance(20);
			rig.runtime()->task();
		}

		TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 15, 6)));
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		TS_ASSERT(picture != nullptr);
		TS_ASSERT(movie->getCurrentTime() != before);

		if (picture)
			TS_ASSERT(showsTheFrameAt(*picture, movie->getCurrentTime()));
	}

	void testThePointerMovesTheViewOfTheNavigationController() {
		for (uint i = 1; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::legacyReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNavigation));
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			movie->setControllerVisible(true);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			const QuickTime::TimeValue before = movie->getCurrentTime();
			TS_ASSERT(showsTheFrameAt(*picture, before));

			// A press in the third of the picture at the right moves the view to the next column,
			// as the buttons of the movie do
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 14, 6));
			TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 14, 6)));

			for (int pass = 0; pass < 20; pass++) {
				rig.clock.advance(60);
				rig.runtime()->task();
			}

			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 14, 6));
			picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			TS_ASSERT(movie->getCurrentTime() != before);

			if (picture)
				TS_ASSERT(showsTheFrameAt(*picture, movie->getCurrentTime()));
		}
	}

	void testClosingTheMoviesOfEveryKind() {
		Rig rig(QuickTime::kVersion2_12);

		for (int round = 0; round < 3; round++) {
			QuickTime::Movie *object = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			QuickTime::Movie *navigation = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNavigation));
			QuickTime::Movie *plain = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectPlain));
			TS_ASSERT(object != nullptr && navigation != nullptr && plain != nullptr);

			if (!object || !navigation || !plain)
				return;

			object->setActive(true);
			navigation->setActive(true);
			rig.runtime()->task();

			// The order that they are closed in does not matter
			rig.runtime()->closeMovie(navigation);
			rig.runtime()->closeMovie(object);
			rig.runtime()->closeMovie(plain);
			rig.runtime()->task();
		}
	}

	void testAPanoramaOfTheFirstFormatIsDrawnThroughTheMovie() {
		if (!hasMovies())
			return;

		static const uint kDepths[] = {32, 16, 15, 8};

		for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
			Rig rig(QuickTime::kVersion2_12, kDepths[d]);
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", "qt2.12_qtvr32/QTVR/CORRIDOR.MOV");
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT(player != nullptr);
			if (!player)
				return;

			// The picture of the movie is the view, and it is not the tiles of the image
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(320, 240));
			TS_ASSERT_EQUALS(movie->trackCount(), 0u);

			const Graphics::Surface *first = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(first != nullptr);
			if (!first)
				return;

			TS_ASSERT_EQUALS(first->w, 320);
			TS_ASSERT_EQUALS(first->h, 240);
			TS_ASSERT_EQUALS(first->format.bytesPerPixel == 1, kDepths[d] == 8);
			TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*first) > 500);

			Graphics::ManagedSurface firstCopy;
			firstCopy.copyFrom(*first);

			// The view is turned and drawn again when the player is asked to
			TS_ASSERT(!movie->needsRender());
			player->setPan(player->pan() + 40.0f);
			player->update(QuickTimeVr::kImagingStatic);
			TS_ASSERT(movie->needsRender());

			const Graphics::Surface *second = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(!QuickTimeVrGlueTest::samePicture(firstCopy.rawSurface(), *second, movie->palette(), movie->palette()));
		}
	}

	void testThePointerTurnsAPanoramaOfTheFirstFormat() {
		if (!hasMovies())
			return;

		Rig rig(QuickTime::kVersion2_12);
		QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", "qt2.12_qtvr32/QTVR/CORRIDOR.MOV");
		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);
		const float before = movie->vr()->pan();

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 160, 120));
		TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 160, 120)));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 230, 120));

		// The view moves a step for every pass of the loop, whatever the clock says
		float last = before;
		uint steps = 0;
		for (int pass = 0; pass < 10; pass++) {
			rig.runtime()->task();

			if (movie->vr()->pan() != last)
				steps++;

			last = movie->vr()->pan();
		}

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 230, 120));
		TS_ASSERT(steps >= 8);
		TS_ASSERT(last != before);
	}

	void testEveryMovieOfTheFirstFormatOfTheCorpusPlays() {
		if (!hasMovies())
			return;

		static const char *const kMovies[] = {
			"KEYW_ITA.MOV", "R37.MOV", "QTVR/ARCHIVE.MOV", "QTVR/COMP.MOV", "QTVR/CORRIDOR.MOV", "QTVR/DEEPPIT.MOV", "QTVR/DOMESUN.MOV", "QTVR/ELEVATOR.MOV",
			"QTVR/ENDLESS.MOV", "QTVR/EXPER.MOV", "QTVR/FIRPLACE.MOV", "QTVR/FNLREST.MOV", "QTVR/GENRATOR.MOV", "QTVR/HALLROOM.MOV", "QTVR/KING.MOV",
			"QTVR/SERVANTS.MOV", "QTVR/SLOT.MOV", "QTVR/SPIKE.MOV", "QTVR/STATUE.MOV", "QTVR/WATER.MOV"
		};

		for (uint n = 0; n < ARRAYSIZE(kMovies); n++) {
			Rig rig(QuickTime::kVersion2_12);
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", Common::String("qt2.12_qtvr32/") + kMovies[n]);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				continue;

			TS_ASSERT(movie->vr() != nullptr);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);

			if (picture)
				TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 100);
		}
	}

private:
	QuickTimeVrGlueTest::GlueWorld *_world;
};

#endif
