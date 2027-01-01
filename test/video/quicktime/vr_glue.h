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

#ifndef TEST_VIDEO_QUICKTIME_VR_GLUE_H
#define TEST_VIDEO_QUICKTIME_VR_GLUE_H

#include <cxxtest/TestSuite.h>

#include "common/keyboard.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

// The movies of the corpus of QuickTime VR in the modern engine: panoramas, objects and a movie of
// both, made by the releases that the corpus holds. The folder of the movies is the one that
// QUICKTIME_VR_MOVIES names, and the folder of the movies that were made for the tests the one of
// QUICKTIME_TEST_MOVIES; a test that needs one passes at once when the folder is not there.
class QuickTimeVrGlueCorpusTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	static bool hasMovies() { return !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty(); }

	static QuickTime::Movie *openPanorama(Rig &rig) { return rig.openFile("QUICKTIME_VR_MOVIES", "qt3.0_cd_mac/QTVR1.mov"); }

	// The first track of a kind of media, 0 for a movie without one
	static QuickTime::Track *trackOfType(QuickTime::Movie *movie, QuickTime::OSType type) {
		for (uint i = 0; i < movie->trackCount(); i++) {
			if (movie->track(i)->mediaType() == type)
				return movie->track(i);
		}

		return nullptr;
	}

	// How far the pan went from one angle to another, the short way round the circle
	static float turned(float from, float to) {
		float difference = to - from;

		while (difference > 180.0f)
			difference -= 360.0f;

		while (difference < -180.0f)
			difference += 360.0f;

		return difference;
	}

	// The pan that a drag of the pointer from one place to another leaves a panorama at, taking the
	// passes of a host's loop to do it
	static float panAfterDrag(Rig &rig, QuickTime::Movie *movie, int fromX, int toX, int y) {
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

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void testAPanoramaIsDrawnThroughTheMovie() {
		if (!hasMovies())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = openPanorama(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT(player != nullptr);
			if (!player)
				return;

			TS_ASSERT_EQUALS(player->nodeType(QuickTimeVr::kNodeIdCurrent), QuickTimeVr::kNodePanorama);
			TS_ASSERT_EQUALS(movie->box(), Common::Rect(500, 300));

			// What the movie shows is what the player draws
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 1000);

			Graphics::ManagedSurface direct(500, 300, picture->format);
			TS_ASSERT(player->draw(direct));
			TS_ASSERT(QuickTimeVrGlueTest::samePicture(*picture, direct.rawSurface()));
		}
	}

	void testThePictureFollowsTheView() {
		if (!hasMovies())
			return;

		Rig rig(QuickTime::kVersion3_0);
		QuickTime::Movie *movie = openPanorama(rig);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeVr::Player *player = movie->vr();
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		Graphics::ManagedSurface first;
		first.copyFrom(*picture);

		// A view that is set shows when the player is asked to make its picture again, and then the
		// movie has the new one at its next task
		player->setPan(player->pan() + 25.0f);
		player->update(QuickTimeVr::kImagingStatic);
		TS_ASSERT(movie->needsRender() || player->needsDraw());
		picture = QuickTimeVrGlueTest::show(rig, movie);
		TS_ASSERT(!QuickTimeVrGlueTest::samePicture(first.rawSurface(), *picture));

		Graphics::ManagedSurface direct(500, 300, picture->format);
		player->draw(direct);
		TS_ASSERT(QuickTimeVrGlueTest::samePicture(*picture, direct.rawSurface()));
	}

	void testThePointerTurnsAPanorama() {
		if (!hasMovies())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = openPanorama(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const float before = movie->vr()->pan();
			const float after = turned(before, panAfterDrag(rig, movie, 250, 330, 150));
			TS_ASSERT(ABS(after) > 0.5f);

			// To the left it turns the other way
			Rig other(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *again = openPanorama(other);
			const float opposite = turned(before, panAfterDrag(other, again, 250, 170, 150));
			TS_ASSERT(after * opposite < 0.0f);
		}
	}

	void testAMovieThatStandsDoesNotMoveWhileItIsDrawn() {
		if (!hasMovies())
			return;

		Rig rig(QuickTime::kVersion3_0);
		QuickTime::Movie *movie = openPanorama(rig);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 250, 150));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 250, 150));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 330, 150));
		const float held = movie->vr()->pan();

		// The pictures that a host asks for between two of its tasks are not time that passes for
		// the view
		for (int i = 0; i < 4; i++) {
			movie->render();
			movie->setCurrentTime(movie->getCurrentTime());
		}

		TS_ASSERT_EQUALS(movie->vr()->pan(), held);
	}

	void testTheModifierKeysZoom() {
		if (!hasMovies())
			return;

		Rig rig(QuickTime::kVersion3_0);
		QuickTime::Movie *movie = openPanorama(rig);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		movie->setControllerVisible(true);
		QuickTimeVrGlueTest::show(rig, movie);
		QuickTimeVr::Player *player = movie->vr();
		const float before = player->fieldOfView();

		// With the pointer over the picture and the shift key held the view zooms in
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 250, 150));
		movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYDOWN, Common::KEYCODE_LSHIFT, Common::KBD_SHIFT));

		for (int pass = 0; pass < 10; pass++) {
			rig.clock.advance(17);
			rig.runtime()->task();
		}

		const float zoomed = player->fieldOfView();
		TS_ASSERT(zoomed < before);

		// and when the key is let go it stops
		movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYUP, Common::KEYCODE_LSHIFT, 0));

		for (int pass = 0; pass < 5; pass++) {
			rig.clock.advance(17);
			rig.runtime()->task();
		}

		TS_ASSERT_EQUALS(player->fieldOfView(), zoomed);
	}

	void testTheMovieGoesToTheTimeOfANode() {
		if (!hasMovies())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", "qt3.0_cd_mac/QTVR3.mov");
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			TS_ASSERT_EQUALS(player->nodeCount(), 6u);

			bool sawObject = false;

			for (uint n = 0; n < player->nodeCount(); n++) {
				const uint32 id = player->nodeIdAt(n);
				TS_ASSERT_EQUALS(player->goToNode(id, 0, nullptr), (int32)QuickTimeVr::kErrNone);
				const QuickTime::OSType type = player->nodeType(id);
				const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
				TS_ASSERT(picture != nullptr);

				if (type == QuickTimeVr::kNodeObject) {
					// The object shows the frame of its view, at a time of its own
					QuickTimeVr::ObjectFrame frame;
					TS_ASSERT(player->objectFrame(frame));
					TS_ASSERT_EQUALS(movie->getCurrentTime(), frame.movieTime);
					sawObject = true;
				} else {
					TS_ASSERT_EQUALS(movie->getCurrentTime(), player->node()->entry.startTime);
				}

				if (picture)
					TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 1000);
			}

			TS_ASSERT(sawObject);

			// The way back goes to the node that was left, and the movie with it
			const uint32 last = player->nodeId();
			const uint32 first = player->nodeIdAt(0);
			TS_ASSERT_EQUALS(player->goToNode(first, 0, nullptr), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(player->goToNode(QuickTimeVr::kNodeIdBack, 0, nullptr), (int32)QuickTimeVr::kErrNone);
			TS_ASSERT_EQUALS(player->nodeId(), last);
		}
	}

	void testAScaledMovieMapsThePointerToTheView() {
		if (!hasMovies())
			return;

		Rig rig(QuickTime::kVersion3_0);
		QuickTime::Movie *movie = openPanorama(rig);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		const float unscaled = panAfterDrag(rig, movie, 250, 300, 150);

		// At twice the size the same drag is twice as long in the pictures that the host sees
		Rig doubled(QuickTime::kVersion3_0);
		QuickTime::Movie *big = openPanorama(doubled);
		TS_ASSERT(big != nullptr);
		if (!big)
			return;

		big->setBox(Common::Rect(1000, 600));
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(doubled, big);
		TS_ASSERT_EQUALS(picture->w, 1000);
		TS_ASSERT_EQUALS(picture->h, 600);
		TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 1000);

		const float scaled = panAfterDrag(doubled, big, 500, 600, 300);
		TS_ASSERT_EQUALS(scaled, unscaled);
	}

	void testADisplayWithAPaletteShowsTheView() {
		if (!hasMovies())
			return;

		Rig direct(QuickTime::kVersion3_0, 32);
		QuickTime::Movie *colors = openPanorama(direct);
		TS_ASSERT(colors != nullptr);
		if (!colors)
			return;

		const Graphics::Surface *exact = QuickTimeVrGlueTest::show(direct, colors);

		Rig indexed(QuickTime::kVersion3_0, 8);
		QuickTime::Movie *movie = openPanorama(indexed);
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		TS_ASSERT(movie->vr() != nullptr);
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(indexed, movie);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT_EQUALS(picture->format.bytesPerPixel, 1);
		TS_ASSERT(movie->palette() != nullptr);
		TS_ASSERT_EQUALS(picture->w, exact->w);
		TS_ASSERT_EQUALS(picture->h, exact->h);

		// The picture has the colours of the view as far as the colours of the display go
		uint64 difference = 0;
		for (int y = 0; y < picture->h; y++) {
			for (int x = 0; x < picture->w; x++) {
				byte a[3], b[3];
				QuickTimeVrGlueTest::colorOf(*picture, movie->palette(), x, y, a[0], a[1], a[2]);
				QuickTimeVrGlueTest::colorOf(*exact, nullptr, x, y, b[0], b[1], b[2]);
				difference += ABS((int)a[0] - (int)b[0]) + ABS((int)a[1] - (int)b[1]) + ABS((int)a[2] - (int)b[2]);
			}
		}

		TS_ASSERT(difference / (picture->w * picture->h * 3) < 40);
	}

	void testEveryDepthOfTheDisplayShowsTheView() {
		if (!hasMovies())
			return;

		Rig reference(QuickTime::kVersion4_12, 32);
		QuickTime::Movie *exact = openPanorama(reference);
		TS_ASSERT(exact != nullptr);
		if (!exact)
			return;

		const Graphics::Surface *colors = QuickTimeVrGlueTest::show(reference, exact);
		static const uint kDepths[] = {1, 2, 4, 8, 15, 16, 24, 32};

		for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
			Rig rig(QuickTime::kVersion4_12, kDepths[d]);
			QuickTime::Movie *movie = openPanorama(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			TS_ASSERT(movie->vr() != nullptr);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			TS_ASSERT_EQUALS(picture->w, colors->w);
			TS_ASSERT_EQUALS(picture->h, colors->h);
			TS_ASSERT_EQUALS(picture->format.bytesPerPixel == 1, kDepths[d] <= 8);
			TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 1000);

			// The colours are the ones of the view up to what the depth keeps of them; two colours
			// keep next to nothing
			if (kDepths[d] == 1)
				continue;

			uint64 difference = 0;
			for (int y = 0; y < picture->h; y += 2) {
				for (int x = 0; x < picture->w; x += 2) {
					byte a[3], b[3];
					QuickTimeVrGlueTest::colorOf(*picture, movie->palette(), x, y, a[0], a[1], a[2]);
					QuickTimeVrGlueTest::colorOf(*colors, nullptr, x, y, b[0], b[1], b[2]);
					difference += ABS((int)a[0] - (int)b[0]) + ABS((int)a[1] - (int)b[1]) + ABS((int)a[2] - (int)b[2]);
				}
			}

			const uint pixels = ((picture->w + 1) / 2) * ((picture->h + 1) / 2);
			TS_ASSERT(difference / (pixels * 3) <= (kDepths[d] >= 15 ? 12u : (kDepths[d] == 8 ? 40u : 60u)));
		}
	}

	void testTheDefaultViewAndTheBarAreThePicturesOfTheOriginal() {
		if (!hasMovies())
			return;

		// What the original engine drew at the three releases for the first view of a movie: the
		// md5 of the rows of the picture, and of the 16 rows of the bar under it
		static const struct {
			const char *path;
			int release;
			int width;
			int height;
			const char *picture;
			const char *bar;
		} kOriginals[] = {
			{"qt3.0_cd_mac/QTVR1.mov", 3, 500, 300, "8216cb5918e84dd819d9979698b1d8dd", "6312ec5f934867e84804bf0556e8c438"},
			{"qt3.0_cd_mac/QTVR1.mov", 4, 500, 300, "0a989f3fe1fc996967c3884e7c24431f", "b62b8de898bfbcae9cc0569765398e4f"},
			{"qt3.0_cd_mac/QTVR1.mov", 5, 500, 300, "094da9c31250d9cf68fe1fb96f98b5fe", "73c24d3235a3c810452dc3d3aae9b531"},
			{"qt3.0_cd_mac/QTVR3.mov", 3, 366, 252, "0488a4f94b5b2d529856bb41ef3b2d5d", "1d5df059aaca48442629957d6df0052b"},
			{"qt3.0_cd_mac/QTVR3.mov", 4, 366, 252, "99af49731b9a6f1d119735a9ebf128bc", "bee8a5fdf11dc71381f0a2ee0e85c04c"},
			{"qt3.0_cd_mac/QTVR3.mov", 5, 366, 252, "55f51e31f32e95329e0991e67e448bb6", "8abc14da73770dac9469f1b9915a5bbe"},
			{"qt3.0_cd_mac/Sir_Real.mov", 3, 320, 240, "0f7ff23b4f19297b75c032b520060ac1", "b48646671d3d6c7c9f5f326061795f77"},
			{"qt3.0_cd_mac/Sir_Real.mov", 4, 320, 240, "07c60dc68df5da0348963b2904cc71b4", "319ed34dfe0afa7356b959c28ad5b4d2"},
			{"qt3.0_cd_mac/Sir_Real.mov", 5, 320, 240, "f30b8bbca25edefe7c204b2ff550b013", "2ac2dbe445f39213822c62c7630fc99b"},
			{"qt3.0_cd_mac/Tropical_Paradise.mov", 3, 320, 240, "29fb457001189a9c66992f81a6dc3fc2", "b48646671d3d6c7c9f5f326061795f77"},
			{"qt3.0_cd_mac/Tropical_Paradise.mov", 4, 320, 240, "e2950fb320e5273e25cae57765ea4cf5", "319ed34dfe0afa7356b959c28ad5b4d2"},
			{"qt3.0_cd_mac/Tropical_Paradise.mov", 5, 320, 240, "9c425b69ea21f7777ea7d9983c114805", "2ac2dbe445f39213822c62c7630fc99b"},
			{"qt2.12_qtvr32/interior.mov", 3, 160, 120, "346dfe6b2b31827c4ab1446597529bed", "6707c0629b6a34171f9fd719cf90d3f5"},
			{"qt2.12_qtvr32/interior.mov", 4, 160, 120, "e44b7b8fa32e03ba5e0b252a01288051", "a685fe4f4ac07ca97dde5e91af72da7e"},
			{"qt2.12_qtvr32/interior.mov", 5, 160, 120, "0d8a589ecaae76f3782252617770e56f", "e8e9f8ec89db9c8013a4aa597d45d3e5"},
			{"qt3.0_cd_mac/jpi_interior_vr.mov", 3, 320, 240, "6f3ad8f779aaf3203d840e8f3b4c1333", "b48646671d3d6c7c9f5f326061795f77"},
			{"qt3.0_cd_mac/jpi_interior_vr.mov", 4, 320, 240, "7deeea68bac07f1a12be1455be5c0882", "319ed34dfe0afa7356b959c28ad5b4d2"},
			{"qt3.0_cd_mac/jpi_interior_vr.mov", 5, 320, 240, "0c48069cb537639e876ee90e4d4d41e0", "2ac2dbe445f39213822c62c7630fc99b"},
			{"qt3.0_cd_mac/qtvr_example.mov", 3, 172, 151, "e292745ab2df67a6c2121536582e8fd9", "7919864dfcefab0088c04b9c03da1c0a"},
			{"qt3.0_cd_mac/qtvr_example.mov", 4, 172, 151, "91f0036384bae0ef02dcd3fd6690242e", "93b44dd45c663fe19a14cff52fceeea9"},
			{"qt3.0_cd_mac/qtvr_example.mov", 5, 172, 151, "91f0036384bae0ef02dcd3fd6690242e", "32ac0fd0a2abc5b4c7388bcd5e965738"},
			// an object: its picture is a frame of its movie, moved and zoomed by the view
			{"qt3.0_cd_mac/skull.mov", 3, 320, 240, "a19e8e2e1142d73521660a5a2277e658", nullptr},
			{"qt3.0_cd_mac/skull.mov", 4, 320, 240, "a19e8e2e1142d73521660a5a2277e658", nullptr},
			{"qt3.0_cd_mac/skull.mov", 5, 320, 240, "a19e8e2e1142d73521660a5a2277e658", nullptr}
		};

		for (uint i = 0; i < ARRAYSIZE(kOriginals); i++) {
			const QuickTime::Version release = kOriginals[i].release == 3 ? QuickTime::kVersion3_0 :
				(kOriginals[i].release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02);
			Rig rig(release, 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", kOriginals[i].path);
			TS_ASSERT(movie != nullptr);
			if (!movie || !movie->vr())
				continue;

			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				continue;

			TS_ASSERT_EQUALS(picture->w, kOriginals[i].width);
			TS_ASSERT_EQUALS(picture->h, kOriginals[i].height);
			TS_ASSERT_EQUALS(QuickTimeVrGlueTest::rowsDigest(*picture, movie->palette(), 0, kOriginals[i].height), Common::String(kOriginals[i].picture));

			// The bar is drawn when the library has the pictures of it
			if (!kOriginals[i].bar || movie->vr()->barRect().isEmpty())
				continue;

			movie->setControllerVisible(true);
			picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(picture->h, kOriginals[i].height + 16);
			TS_ASSERT_EQUALS(QuickTimeVrGlueTest::rowsDigest(*picture, movie->palette(), kOriginals[i].height, picture->h), Common::String(kOriginals[i].bar));
		}
	}

	void testTheBarOfThePlayerLiesUnderThePicture() {
		if (!hasMovies() || !QuickTimeVrGlueTest::resourcePack())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i], 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = openPanorama(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			// A player that has no bar yet, or no pictures of one, has none to show
			const Common::Rect strip = movie->vr()->barRect();
			if (strip.isEmpty())
				return;

			const Graphics::Surface *bare = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(bare->h, 300);
			TS_ASSERT(movie->controllerRect().isEmpty());

			movie->setControllerVisible(true);
			const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(picture->w, 500);
			TS_ASSERT_EQUALS(picture->h, 300 + strip.height());
			TS_ASSERT_EQUALS(movie->controllerRect(), Common::Rect(0, 300, MIN<int>(strip.width(), 500), 300 + strip.height()));

			// The strip is a picture of its own: it is not one colour
			Graphics::Surface below = picture->getSubArea(movie->controllerRect());
			TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(below) > 20);

			movie->setControllerVisible(false);
			TS_ASSERT_EQUALS(QuickTimeVrGlueTest::show(rig, movie)->h, 300);
		}
	}

	void testAPressOnTheBarWorksTheBarAndDoesNotTurnTheView() {
		if (!hasMovies() || !QuickTimeVrGlueTest::resourcePack())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i], 32, QuickTimeVrGlueTest::resourcePack());
			QuickTime::Movie *movie = openPanorama(rig);
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			const Common::Rect strip = movie->vr()->barRect();
			if (strip.isEmpty())
				return;

			movie->setControllerVisible(true);
			QuickTimeVrGlueTest::show(rig, movie);
			const float pan = movie->vr()->pan();
			const float tilt = movie->vr()->tilt();
			const int y = strip.top + strip.height() / 2;
			bool zoomed = false;

			// One of the buttons at the left of the bar zooms the view while it is held
			for (int x = 8; x < strip.width() / 2 && !zoomed; x += 16) {
				const float before = movie->vr()->fieldOfView();
				movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
				movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));

				for (int pass = 0; pass < 10; pass++) {
					rig.clock.advance(17);
					rig.runtime()->task();
				}

				movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, x, y));
				rig.clock.advance(17);
				rig.runtime()->task();
				zoomed = movie->vr()->fieldOfView() != before;
			}

			TS_ASSERT(zoomed);
			TS_ASSERT_EQUALS(movie->vr()->pan(), pan);
			TS_ASSERT_EQUALS(movie->vr()->tilt(), tilt);
		}
	}

	void testAnObjectIsZoomedByTheMatrixOfItsTrack() {
		if (!hasMovies())
			return;

		for (uint i = 0; i < 3; i++) {
			Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
			QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", "qt3.0_cd_mac/skull.mov");
			TS_ASSERT(movie != nullptr);
			if (!movie)
				return;

			QuickTimeVr::Player *player = movie->vr();
			QuickTime::Track *image = trackOfType(movie, MKTAG('v', 'i', 'd', 'e'));
			TS_ASSERT(image != nullptr);
			if (!player || !image)
				return;

			QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(image->matrix().m[0][0], 0x10000);

			float lowest = 0.0f, highest = 0.0f;
			TS_ASSERT_EQUALS(player->getLimits(QuickTimeVr::kViewFieldOfView, lowest, highest), (int32)QuickTimeVr::kErrNone);

			// Half the field of view is twice the size, about the middle of the picture
			player->setFieldOfView(highest / 2.0f);
			const Graphics::Surface *zoomed = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(image->matrix().m[0][0], 0x20000);

			QuickTimeModern::ModernMovie *modern = static_cast<QuickTimeModern::ModernMovie *>(movie);
			const uint32 imageId = player->node()->object.imageTrackId;
			TS_ASSERT(modern->trackById(imageId)->clip() != nullptr);

			Graphics::ManagedSurface zoomedCopy;
			zoomedCopy.copyFrom(*zoomed);

			// and the whole picture again when the zoom is let go
			player->setFieldOfView(highest);
			const Graphics::Surface *whole = QuickTimeVrGlueTest::show(rig, movie);
			TS_ASSERT_EQUALS(image->matrix().m[0][0], 0x10000);
			TS_ASSERT(modern->trackById(imageId)->clip() == nullptr);
			TS_ASSERT(!QuickTimeVrGlueTest::samePicture(zoomedCopy.rawSurface(), *whole));
		}
	}

	void testACubeOfThePanoramasThatWereMade() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		Rig rig(QuickTime::kVersion5_02);
		QuickTime::Movie *movie = rig.openFile("QUICKTIME_TEST_MOVIES", "qtvr/cube_solid_faces.mov");
		TS_ASSERT(movie != nullptr);
		if (!movie)
			return;

		QuickTimeVr::Player *player = movie->vr();
		TS_ASSERT(player != nullptr);
		if (!player)
			return;

		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 100);

		Graphics::ManagedSurface direct(picture->w, picture->h, picture->format);
		TS_ASSERT(player->draw(direct));
		TS_ASSERT(QuickTimeVrGlueTest::samePicture(*picture, direct.rawSurface()));
	}

	void testEveryMovieOfTheCorpusPlaysInEveryRelease() {
		if (!hasMovies())
			return;

		// The movies, and whether the picture of each is one that the engine can make today: a
		// movie of objects whose frames are MJPEG-B has no decoder here, and the first picture of
		// the chapel has the view centred wrongly
		static const struct {
			const char *name;
			bool picture;
		} kMovies[] = {
			{"qt3.0_cd_mac/QTVR1.mov", true}, {"qt3.0_cd_mac/QTVR2.mov", true}, {"qt3.0_cd_mac/QTVR3.mov", true},
			{"qt3.0_cd_mac/Sample.Pano.mov", true}, {"qt3.0_cd_mac/Sample.Object_flattened.mov", true}, {"qt3.0_cd_mac/qtvr_example.mov", true},
			{"qt3.0_cd_mac/skull.mov", true}, {"qt3.0_cd_mac/Leveled_Head.mov", true}, {"qt3.0_cd_mac/face.mov", true},
			{"qt3.0_cd_mac/Mars_Now.mov", true}, {"qt3.0_cd_mac/Sir_Real.mov", true}, {"qt2.12_qtvr32/KEYW_ITA.MOV", true},
			{"qt2.12_qtvr32/QTVR/CORRIDOR.MOV", true}, {"qt2.12_qtvr32/QTVR/SPIKE.MOV", true}, {"qt2.12_qtvr32/R37.MOV", true},
			{"qt2.12_qtvr32/chapel.mov", false}, {"qt2.12_qtvr32/The_Cube.mov", false}, {"qt2.12_qtvr32/interior.mov", true},
			{"qt2.12_qtvr32/1qtvr_cubehires_320.mov", true}, {"qt2.12_qtvr32/SkullCrusher.mov", true},
			{"qt5_cubic_qtvr/cube_pano_abandoned_parking.mov", true}
		};

		for (uint n = 0; n < ARRAYSIZE(kMovies); n++) {
			for (uint i = 0; i < 3; i++) {
				Rig rig(QuickTimeVrGlueTest::modernReleases()[i]);
				QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", kMovies[n].name);
				TS_ASSERT(movie != nullptr);
				if (!movie)
					continue;

				TS_ASSERT(movie->vr() != nullptr);
				if (!movie->vr())
					continue;

				const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
				TS_ASSERT(picture != nullptr);

				if (picture && kMovies[n].picture)
					TS_ASSERT(QuickTimeVrGlueTest::distinctPixels(*picture) > 100);
			}
		}
	}

private:
	QuickTimeVrGlueTest::GlueWorld *_world;
};

#endif
