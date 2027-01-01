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

#ifndef TEST_VIDEO_QUICKTIME_VR_GLUE_MODERN_H
#define TEST_VIDEO_QUICKTIME_VR_GLUE_MODERN_H

#include <cxxtest/TestSuite.h>

#include "common/keyboard.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

// The movies of QuickTime VR in the modern engine: the handlers of their tracks, the player that
// the movie makes, the picture that the movie shows and what the mouse and the keys do to it. The
// movies that these tests make themselves are objects of the first file format; the panoramas and
// the other objects are the ones of the corpus that QUICKTIME_VR_MOVIES names, and the tests that
// need them pass at once without it.
class QuickTimeVrGlueModernTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	// The colour that the frame at the time of the view of an object is made of, and the colour of
	// the middle of the picture
	static bool objectColors(QuickTimeVr::Player &player, const Graphics::Surface &picture, byte *expected, byte *shown) {
		QuickTimeVr::ObjectFrame frame;
		if (!player.objectFrame(frame))
			return false;

		const uint index = (uint)(frame.movieTime / QuickTimeVrGlueTest::kObjectFrameDuration);
		QuickTimeVrGlueTest::cellColor(index / 8, index % 8, expected[0], expected[1], expected[2]);
		QuickTimeVrGlueTest::colorOf(picture, nullptr, picture.w / 2, picture.h / 2, shown[0], shown[1], shown[2]);
		return true;
	}

	static void turn(QuickTime::Movie *movie, float pan, float tilt) {
		QuickTimeVr::Player *player = movie->vr();

		player->setPan(pan);
		player->setTilt(tilt);
		player->update(QuickTimeVr::kImagingStatic);
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void testTheHandlersAreRegistered() {
		static const char *const kTypes[] = {"qtvr", "obje", "pano", "STpn"};

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);

			for (uint t = 0; t < ARRAYSIZE(kTypes); t++) {
				const QuickTime::OSType type = MKTAG(kTypes[t][0], kTypes[t][1], kTypes[t][2], kTypes[t][3]);
				TS_ASSERT_EQUALS(rig.runtime()->components().count(QuickTimeModern::describeMediaHandler(type)), 1u);
			}
		}
	}

	void testAnOrdinaryMovieHasNoPlayer() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectPlain));

			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(movie->vr() == nullptr);

			// It has the standard controller, which stands for the bar of a movie that plays
			movie->setControllerVisible(true);
			TS_ASSERT(movie->controllerVisible());
			TS_ASSERT(static_cast<QuickTimeModern::ModernMovie *>(movie)->controller() != nullptr);
			TS_ASSERT(!movie->controllerRect().isEmpty());
		}
	}

	void testAnObjectOfTheFirstFormatHasAPlayer() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));

			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT(player != nullptr);
			if (!player)
				return;

			TS_ASSERT_EQUALS(player->format(), QuickTimeVr::kFormatObject1);
			TS_ASSERT_EQUALS(player->nodeCount(), 1u);
			TS_ASSERT_EQUALS(player->nodeType(QuickTimeVr::kNodeIdCurrent), QuickTimeVr::kNodeObject);

			// The controller of the movie is the one of the player, not the standard one
			TS_ASSERT(static_cast<QuickTimeModern::ModernMovie *>(movie)->controller() == nullptr);
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(QuickTimeVrGlueTest::kObjectFrameWidth, QuickTimeVrGlueTest::kObjectFrameHeight));
		}
	}

	void testTheMovieShowsTheFrameOfTheView() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			static const float kPans[] = {0.0f, 50.0f, 100.0f, 200.0f, 300.0f, 359.0f};
			static const float kTilts[] = {-30.0f, 0.0f, 30.0f};
			uint colors[3] = {0, 0, 0};

			for (uint p = 0; p < ARRAYSIZE(kPans); p++) {
				for (uint t = 0; t < ARRAYSIZE(kTilts); t++) {
					turn(movie, kPans[p], kTilts[t]);
					const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
					TS_ASSERT(picture != nullptr);
					if (!picture)
						return;

					byte expected[3], shown[3];
					TS_ASSERT(objectColors(*movie->vr(), *picture, expected, shown));
					TS_ASSERT_EQUALS((int)shown[0], (int)expected[0]);
					TS_ASSERT_EQUALS((int)shown[1], (int)expected[1]);
					TS_ASSERT_EQUALS((int)shown[2], (int)expected[2]);

					// The movie is at the time of the frame, and shows all of the frame
					QuickTimeVr::ObjectFrame frame;
					movie->vr()->objectFrame(frame);
					TS_ASSERT_EQUALS(movie->getCurrentTime(), frame.movieTime);
					TS_ASSERT_EQUALS(QuickTimeVrGlueTest::distinctPixels(*picture), 0u);

					if (p == 0)
						colors[t] = shown[0] * 65536u + shown[1] * 256u + shown[2];
				}
			}

			// The rows of the grid are not the same picture
			TS_ASSERT(colors[0] != colors[1] && colors[1] != colors[2] && colors[0] != colors[2]);
		}
	}

	// The frame of a view that changed while the frame is held is the frame of the movie after the next idle of the controller,
	// and the task after that draws it
	void test_a_held_frame_is_given_to_the_movie_at_the_next_idle_of_the_controller() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeModern::ModernMovie *modern = static_cast<QuickTimeModern::ModernMovie *>(movie);
			QuickTimeVr::Player *player = movie->vr();
			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);
			const QuickTime::TimeValue before = movie->getCurrentTime();

			modern->holdViewFrame(true);
			player->setPan(200.0f);
			player->setTilt(30.0f);
			modern->holdViewFrame(false);

			QuickTimeVr::ObjectFrame frame;
			TS_ASSERT(player->objectFrame(frame));
			TS_ASSERT(frame.movieTime != before);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), before);

			rig.clock.advance(33);
			rig.runtime()->taskMovie(movie);
			TS_ASSERT_EQUALS(movie->getCurrentTime(), frame.movieTime);
		}
	}

	void testTheMouseTurnsAnObject() {
		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticObject(QuickTimeVrGlueTest::kObjectNamed));
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);
			const float before = player->pan();

			TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 8, 6)));
			TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 8, 6)));

			// The pointer is carried to the right across the picture, one pass of the loop at a
			// time
			for (int x = 9; x <= 15; x++) {
				movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, 6));
				rig.clock.advance(20);
				rig.runtime()->task();
			}

			TS_ASSERT(movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 15, 6)));
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			TS_ASSERT(player->pan() != before);

			byte expected[3], shown[3];
			if (picture && objectColors(*player, *picture, expected, shown)) {
				TS_ASSERT_EQUALS((int)shown[0], (int)expected[0]);
				TS_ASSERT_EQUALS((int)shown[1], (int)expected[1]);
				TS_ASSERT_EQUALS((int)shown[2], (int)expected[2]);
			}
		}
	}

	void testACubicPanoramaIsDrawnThroughTheMovie() {
		Rig rig(QuickTime::kVersion5_02);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeVr::Player *player = movie->vr();
		TS_ASSERT(player != nullptr);
		if (!player)
			return;

		TS_ASSERT_EQUALS(player->format(), QuickTimeVr::kFormatVr2);
		TS_ASSERT_EQUALS(player->nodeType(QuickTimeVr::kNodeIdCurrent), QuickTimeVr::kNodePanorama);
		TS_ASSERT_EQUALS(movie->box(), Common::Rect(QuickTimeVrGlueTest::kCubeViewSize, QuickTimeVrGlueTest::kCubeViewSize));

		// The face that the view looks at fills the middle of the picture
		static const struct {
			float pan;
			float tilt;
			int face;
		} kViews[] = {{0.0f, 0.0f, 0}, {90.0f, 0.0f, 3}, {180.0f, 0.0f, 2}, {270.0f, 0.0f, 1}, {0.0f, 80.0f, 4}, {0.0f, -80.0f, 5}};

		for (uint i = 0; i < ARRAYSIZE(kViews); i++) {
			turn(movie, kViews[i].pan, kViews[i].tilt);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			byte expected[3], shown[3];
			QuickTimeVrGlueTest::cubeFaceColor(kViews[i].face, expected[0], expected[1], expected[2]);
			QuickTimeVrGlueTest::colorOf(*picture, nullptr, picture->w / 2, picture->h / 2, shown[0], shown[1], shown[2]);
			TS_ASSERT_EQUALS((int)shown[0], (int)expected[0]);
			TS_ASSERT_EQUALS((int)shown[1], (int)expected[1]);
			TS_ASSERT_EQUALS((int)shown[2], (int)expected[2]);

			// and the picture is the one that the player draws
			Graphics::ManagedSurface direct(picture->w, picture->h, picture->format);
			TS_ASSERT(player->draw(direct));
			TS_ASSERT(QuickTimeVrGlueTest::samePicture(*picture, direct.rawSurface()));
		}
	}

	void testTheVolumeButtonOfTheBarIsThereForAMovieWithSound() {
		if (!QuickTimeVrGlueTest::resourcePack())
			return;

		Common::String bars[2];
		for (int sound = 0; sound < 2; sound++) {
			Rig rig(QuickTime::kVersion5_02, 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube(sound != 0, 200));
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				return;

			const Common::Rect strip = movie->vr()->barRect();
			if (strip.isEmpty())
				return;

			movie->setControllerVisible(true);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			bars[sound] = QuickTimeVrGlueTest::rowsDigest(*picture, nullptr, strip.top, strip.bottom);

			if (!sound)
				continue;

			// The button at the left end of the bar is the volume: with the option key held it is a
			// switch that mutes the movie, which remembers the volume that it had
			const int full = movie->volume();
			const int y = strip.top + strip.height() / 2;
			movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYDOWN, Common::KEYCODE_LALT, Common::KBD_ALT));
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 8, y));
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 8, y));
			rig.clock.advance(17);
			rig.runtime()->task();
			TS_ASSERT(movie->volume() < 0);

			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 8, y));
			rig.clock.advance(17);
			rig.runtime()->task();
			TS_ASSERT_EQUALS(movie->volume(), -full);
		}

		// The bar of a movie with sound is another picture than the one of a silent movie
		TS_ASSERT(bars[0] != bars[1]);
	}

	void testThePointerTurnsACubicPanorama() {
		Rig rig(QuickTime::kVersion5_02);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		const float before = movie->vr()->pan();
		const float right = turnedBy(before, dragAcross(rig, movie, 32, 52, 32));
		TS_ASSERT(ABS(right) > 0.5f);

		// To the left it turns the other way
		Rig other(QuickTime::kVersion5_02);
		QuickTime::Movie *again = other.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(again != nullptr);
		if (!again)
			return;

		const float left = turnedBy(before, dragAcross(other, again, 32, 12, 32));
		TS_ASSERT(right * left < 0.0f);

		// A movie that is shown twice as big takes a drag that is twice as long for the same turn
		Rig doubled(QuickTime::kVersion5_02);
		QuickTime::Movie *big = doubled.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(big != nullptr);
		if (!big)
			return;

		big->setBox(Common::Rect(2 * QuickTimeVrGlueTest::kCubeViewSize, 2 * QuickTimeVrGlueTest::kCubeViewSize));
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(doubled, big);
		TS_ASSERT_EQUALS(picture->w, 2 * QuickTimeVrGlueTest::kCubeViewSize);
		TS_ASSERT_EQUALS(picture->h, 2 * QuickTimeVrGlueTest::kCubeViewSize);

		const float scaled = turnedBy(before, dragAcross(doubled, big, 64, 104, 64));
		TS_ASSERT_EQUALS(scaled, right);
	}

	void testTheModifierKeysZoomACubicPanorama() {
		Rig rig(QuickTime::kVersion5_02);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);
		QuickTimeVr::Player *player = movie->vr();
		const float before = player->fieldOfView();

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 32, 32));
		movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYDOWN, Common::KEYCODE_LSHIFT, Common::KBD_SHIFT));

		for (int pass = 0; pass < 10; pass++) {
			rig.clock.advance(17);
			rig.runtime()->task();
		}

		TS_ASSERT(player->fieldOfView() < before);

		// With the control key held it zooms out, as far as the view goes
		movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYUP, Common::KEYCODE_LSHIFT, 0));
		movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYDOWN, Common::KEYCODE_LCTRL, Common::KBD_CTRL));
		const float zoomed = player->fieldOfView();

		for (int pass = 0; pass < 10; pass++) {
			rig.clock.advance(17);
			rig.runtime()->task();
		}

		TS_ASSERT(player->fieldOfView() > zoomed);
	}

	void testADisplayWithAPaletteShowsACubicPanorama() {
		Rig rig(QuickTime::kVersion5_02, 8);
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube());
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1);
		TS_ASSERT(movie->palette() != nullptr);

		// The middle of the picture is the colour of the face in front, as near as the colours of
		// the display come
		byte expected[3], shown[3];
		QuickTimeVrGlueTest::cubeFaceColor(0, expected[0], expected[1], expected[2]);
		QuickTimeVrGlueTest::colorOf(*picture, movie->palette(), picture->w / 2, picture->h / 2, shown[0], shown[1], shown[2]);
		TS_ASSERT(ABS((int)shown[0] - (int)expected[0]) + ABS((int)shown[1] - (int)expected[1]) + ABS((int)shown[2] - (int)expected[2]) < 120);
	}

private:
	// How far the pan went from one angle to another, the short way round the circle
	static float turnedBy(float from, float to) {
		float difference = to - from;

		while (difference > 180.0f)
			difference -= 360.0f;

		while (difference < -180.0f)
			difference += 360.0f;

		return difference;
	}

	// The pan that a drag of the pointer leaves a view at, taking the passes of a host's loop to do
	// it
	static float dragAcross(Rig &rig, QuickTime::Movie *movie, int fromX, int toX, int y) {
		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, fromX, y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, fromX, y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, toX, y));

		for (int pass = 0; pass < 12; pass++) {
			rig.clock.advance(17);
			rig.runtime()->task();
		}

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, toX, y));
		return movie->vr()->pan();
	}

	QuickTimeVrGlueTest::GlueWorld *_world;
};

#endif
