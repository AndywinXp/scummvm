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

#ifndef TEST_VIDEO_QUICKTIME_VR_PICTURES_H
#define TEST_VIDEO_QUICKTIME_VR_PICTURES_H

#include <cxxtest/TestSuite.h>

#include "common/file.h"
#include "common/tokenizer.h"

#include "test/video/quicktime/vr_bar_support.h"
#include "test/video/quicktime/vr_glue_support.h"
#include "test/video/quicktime/vr_pictures_data.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/vr/bar.h"

// The pictures that the movies of QuickTime VR show through the movie at the three releases of the modern engine, at 32, 24 and 15 bits, against the pictures
// that the original engine drew for the same movie, the same views and the same display (the display of 16 bits of the original has five bits for each colour,
// which is 15 here): the first picture, three views set with the player and, for a panorama, the picture with the hot spots shown by a press on the bar and a
// picture in motion. The rows of the picture and the rows of the bar under it are each compared by the MD5 of their red, green and blue bytes. The movies are
// the ones of the corpus that QUICKTIME_VR_MOVIES names, and the bar needs the resource pack that QUICKTIME_RESOURCE_PACK names; without either the test passes
// at once.
//
// A difference that is understood does not fail the test: kUnderstood lists the cases and why they differ, and a case of it that becomes equal fails the test,
// so that the list is shortened when a cause is gone. For the look of a case: QUICKTIME_VR_PICTURES_LIST names a file that gets one line for each picture, in
// the layout of the data, QUICKTIME_VR_PICTURES_DUMP a folder that gets the picture of each case that differs (of every case when
// QUICKTIME_VR_PICTURES_DUMPALL is set), and QUICKTIME_VR_PICTURES_ONLY, _RELEASES and _DEPTHS (lists separated by commas) choose the cases that are run.

namespace QuickTimeVrPicturesTest {

struct MovieFile {
	const char *name;
	const char *path;
	bool panorama;
};

const MovieFile kMovies[] = {
	{"qtvr_example", "qt3.0_cd_mac/qtvr_example.mov", true},
	{"QTVR1", "qt3.0_cd_mac/QTVR1.mov", true},
	{"QTVR3", "qt3.0_cd_mac/QTVR3.mov", true},
	{"Sir_Real", "qt3.0_cd_mac/Sir_Real.mov", true},
	{"Tropical_Paradise", "qt3.0_cd_mac/Tropical_Paradise.mov", true},
	{"jpi_interior_vr", "qt3.0_cd_mac/jpi_interior_vr.mov", true},
	{"interior", "qt2.12_qtvr32/interior.mov", true},
	{"skull", "qt3.0_cd_mac/skull.mov", false},
	{"chapel", "qt2.12_qtvr32/chapel.mov", false},
	{"The_Cube", "qt2.12_qtvr32/The_Cube.mov", false},

	// The other movies of the corpus that the engine plays as QuickTime VR: panoramas of both file formats, and objects
	{"QTVR2", "qt3.0_cd_mac/QTVR2.mov", true},
	{"Sample.Pano", "qt3.0_cd_mac/Sample.Pano.mov", true},
	{"Mars_Now", "qt3.0_cd_mac/Mars_Now.mov", true},
	{"CORRIDOR", "qt2.12_qtvr32/QTVR/CORRIDOR.MOV", true},
	{"SPIKE", "qt2.12_qtvr32/QTVR/SPIKE.MOV", true},
	{"R37", "qt2.12_qtvr32/R37.MOV", true},
	{"aerial", "qt2.12_qtvr32/aerial.mov", true},
	{"gold", "qt2.12_qtvr32/gold.mov", true},
	{"Sample.Object_flattened", "qt3.0_cd_mac/Sample.Object_flattened.mov", false},
	{"Leveled_Head", "qt3.0_cd_mac/Leveled_Head.mov", false},
	{"face", "qt3.0_cd_mac/face.mov", false},
	{"KEYW_ITA", "qt2.12_qtvr32/KEYW_ITA.MOV", false},
	{"SkullCrusher", "qt2.12_qtvr32/SkullCrusher.mov", false}
};

/**
 * The views that are set after the first picture: the pan, the tilt and the
 * field of view, in degrees.
 */
struct ViewSpec {
	const char *name;
	float pan;
	float tilt;
	float fieldOfView;
};

const ViewSpec kViews[] = {{"view0", 45.0f, 5.0f, 35.0f}, {"view1", 45.0f, -3.0f, 35.0f}, {"view2", 300.0f, 2.0f, 25.0f}};

/**
 * A case that is known to differ from the original: the movies, the releases,
 * the depths and the pictures that it is about (lists separated by commas, "*"
 * for all), what differs (picture or bar) and why.
 */
struct Understood {
	const char *movie;
	const char *releases;
	const char *depths;
	const char *views;
	const char *what;
	const char *cause;
};

const Understood kUnderstood[] = {
	{"skull,Sample.Object_flattened,Leveled_Head,face,KEYW_ITA,SkullCrusher,The_Cube", "3", "32,24", "view0,view1,view2", "picture",
		"a zoomed object drawn to 24 or 32 bits at release 3.0: the movie scales the track with another resampling than the original's (a fifth of the "
		"pixels, by up to 120 levels); the pictures of the other releases and of 15 bits are the original's, and so is the zoomed picture of the chapel"},
	{"SkullCrusher", "3", "15", "view0,view1,view2", "picture",
		"a zoomed object of Sorenson Video 1 frames at release 3.0: the movie scales the track with another resampling than the original's"},
	{"SkullCrusher", "4,5", "15", "init,view0,view1,view2", "picture",
		"frames of Sorenson Video 1 drawn to 15 bits at the later releases: the display of the original adds a pattern of noise to the luma before it cuts "
		"the colours to 5 bits, where the transfer of the movie cuts them as they are"},
	// This entry goes when the engine decodes Motion-JPEG B
	{"The_Cube", "*", "*", "*", "picture",
		"the frames of the movie are Motion-JPEG B, which this engine cannot decode yet: the track draws nothing where the original shows the object"},
	{nullptr, nullptr, nullptr, nullptr, nullptr, nullptr}
};

/**
 * The picture of a row: the md5 of the rows of the picture and of the rows of
 * the bar under it.
 */
struct Digests {
	Common::String picture;
	Common::String bar;
	int width;
	int height;

	Digests() : width(0), height(0) {}
};

inline bool listContains(const Common::String &list, const Common::String &item) {
	if (list == "*")
		return true;

	Common::StringTokenizer tokens(list, ",");
	while (!tokens.empty()) {
		if (tokens.nextToken() == item)
			return true;
	}

	return false;
}

/**
 * Whether a case is in the table of what is understood, and if so why it
 * differs.
 *
 * @param what  "picture" or "bar".
 * @return the cause, 0 when the case is not in the table
 */
inline const char *understoodCause(const Common::String &movie, int release, int depth, const Common::String &view, const char *what) {
	for (uint i = 0; kUnderstood[i].movie; i++) {
		const Understood &entry = kUnderstood[i];

		if (!listContains(entry.movie, movie) || !listContains(entry.releases, Common::String::format("%d", release)) ||
		    !listContains(entry.depths, Common::String::format("%d", depth)) || !listContains(entry.views, view) || !listContains(entry.what, what))
			continue;

		return entry.cause;
	}

	return nullptr;
}

} // End of namespace QuickTimeVrPicturesTest

class QuickTimeVrPicturesTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;
	typedef QuickTimeVrPicturesTest::Digests Digests;

	static QuickTime::Version versionOf(int release) {
		return release == 3 ? QuickTime::kVersion3_0 : (release == 4 ? QuickTime::kVersion4_12 : QuickTime::kVersion5_02);
	}

	static bool chosen(const char *variable, const Common::String &item) {
		const Common::String list = QuickTimeAtomsFiles::environmentValue(variable);
		return list.empty() || QuickTimeVrPicturesTest::listContains(list, item);
	}

	static Digests digestsOf(const Graphics::Surface &picture, const byte *palette, int barHeight) {
		Digests digests;

		digests.width = picture.w;
		digests.height = picture.h - barHeight;
		digests.picture = QuickTimeVrGlueTest::rowsDigest(picture, palette, 0, picture.h - barHeight);
		digests.bar = barHeight > 0 ? QuickTimeVrGlueTest::rowsDigest(picture, palette, picture.h - barHeight, picture.h) : Common::String("-");
		return digests;
	}

	static const QuickTimeVrPicturesData::Row *expected(const Common::String &movie, int release, int depth, const Common::String &view) {
		for (uint i = 0; QuickTimeVrPicturesData::kRows[i].movie; i++) {
			const QuickTimeVrPicturesData::Row &row = QuickTimeVrPicturesData::kRows[i];

			if (movie == row.movie && release == row.release && depth == row.depth && view == row.view)
				return &row;
		}

		return nullptr;
	}

	// The picture of the movie after the loop of the host has run for a few passes
	static const Graphics::Surface *shown(Rig &rig, QuickTime::Movie *movie) {
		return QuickTimeVrGlueTest::show(rig, movie, 3);
	}

	static void dump(const Common::String &name, const Graphics::Surface &picture, const byte *palette) {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_PICTURES_DUMP");
		if (folder.empty())
			return;

		Common::DumpFile file;
		if (!file.open(Common::Path(folder + "/" + name + ".ppm")))
			return;

		const Common::String header = Common::String::format("P6\n%d %d\n255\n", picture.w, picture.h);
		file.write(header.c_str(), header.size());

		for (int y = 0; y < picture.h; y++) {
			for (int x = 0; x < picture.w; x++) {
				byte rgb[3];
				QuickTimeVrGlueTest::colorOf(picture, palette, x, y, rgb[0], rgb[1], rgb[2]);
				file.write(rgb, 3);
			}
		}
	}

	// What is made of a picture of a run: it is listed and compared with what the original drew
	void check(Common::DumpFile *list, const Common::String &movie, int release, int depth, const Common::String &view, const Graphics::Surface &picture,
	           const byte *palette, int barHeight) {
		const Digests digests = digestsOf(picture, palette, barHeight);

		if (list) {
			const Common::String line = Common::String::format("%d\t%s\t%d\t%s\t%d\t%d\t%s\t%s\n", release, movie.c_str(), depth, view.c_str(), digests.width,
			                                                   digests.height, digests.picture.c_str(), digests.bar.c_str());
			list->write(line.c_str(), line.size());
		}

		const Common::String name = Common::String::format("%s_%d_%d_%s", movie.c_str(), release, depth, view.c_str());
		const bool dumpAll = !QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_PICTURES_DUMPALL").empty();
		const QuickTimeVrPicturesData::Row *row = expected(movie, release, depth, view);

		if (!row) {
			if (dumpAll)
				dump(name, picture, palette);

			return;
		}

		const Common::String where = Common::String::format("%s at release %d, %d bits, %s", movie.c_str(), release, depth, view.c_str());
		const bool pictureEqual = digests.picture == row->picture;
		const bool barEqual = digests.bar == row->bar;

		report(where, "picture", movie, release, depth, view, pictureEqual);
		report(where, "bar", movie, release, depth, view, barEqual);

		if (!pictureEqual || !barEqual || dumpAll)
			dump(name, picture, palette);
	}

	void report(const Common::String &where, const char *what, const Common::String &movie, int release, int depth, const Common::String &view, bool equal) {
		const char *cause = QuickTimeVrPicturesTest::understoodCause(movie, release, depth, view, what);

		if (equal && cause)
			TS_FAIL((where + ": the " + what + " is now the original's, take the case out of the table of what is understood (" + cause + ")").c_str());
		else if (!equal && !cause)
			TS_FAIL((where + ": the " + what + " is not the original's").c_str());
	}

	// The pictures of a movie: the first one and the views
	void checkViews(Common::DumpFile *list, const QuickTimeVrPicturesTest::MovieFile &file, int release, int depth) {
		Rig rig(versionOf(release), depth, QuickTimeVrGlueTest::resourcePack());
		QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", file.path);

		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		const int barHeight = movie->controllerRect().height();
		const Graphics::Surface *picture = shown(rig, movie);

		TS_ASSERT(picture != nullptr);
		if (!picture)
			return;

		check(list, file.name, release, depth, "init", *picture, movie->palette(), barHeight);

		for (uint v = 0; v < ARRAYSIZE(QuickTimeVrPicturesTest::kViews); v++) {
			const QuickTimeVrPicturesTest::ViewSpec &view = QuickTimeVrPicturesTest::kViews[v];
			QuickTimeVr::Player *player = movie->vr();

			player->setPan(view.pan);
			player->setTilt(view.tilt);
			player->setFieldOfView(view.fieldOfView);
			player->update(QuickTimeVr::kImagingStatic);

			picture = shown(rig, movie);
			TS_ASSERT(picture != nullptr);
			if (!picture)
				return;

			check(list, file.name, release, depth, view.name, *picture, movie->palette(), barHeight);
		}
	}

	// The picture of a panorama with its hot spots shown: the middle of the button of the bar that shows them is pressed, and the earlier releases show them
	// while it is held
	void checkHotSpots(Common::DumpFile *list, const QuickTimeVrPicturesTest::MovieFile &file, int release, int depth) {
		Rig rig(versionOf(release), depth, QuickTimeVrGlueTest::resourcePack());
		QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", file.path);

		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		const int barHeight = movie->controllerRect().height();
		const Graphics::Surface *picture = shown(rig, movie);

		TS_ASSERT(picture != nullptr);
		if (!picture || barHeight == 0)
			return;

		QuickTimeVrBarTest::FakeHost layoutHost;
		QuickTimeVr::Bar layoutBar(rig.runtime()->version(), layoutHost, *QuickTimeVrGlueTest::resourcePack());
		const Common::Rect &hotRect = layoutBar.layout(picture->w).part[QuickTimeVr::kBarHotSpots];
		const Common::Point button((hotRect.left + hotRect.right) / 2, picture->h - barHeight / 2);

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, button.x, button.y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, button.x, button.y));

		// The original was told of the mouse by calls and its pointer was somewhere else, so that no button named itself after the release: here the pointer
		// leaves too
		if (release == 5) {
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, button.x, button.y));
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, -1000, -1000));
		}

		picture = shown(rig, movie);
		TS_ASSERT(picture != nullptr);
		if (picture)
			check(list, file.name, release, depth, "hot", *picture, movie->palette(), barHeight);
	}

	// The picture of a panorama that is made while its view moves, with the quality of a view in motion: the first view of the list, asked for as a picture in
	// motion and drawn once
	void checkMotion(Common::DumpFile *list, const QuickTimeVrPicturesTest::MovieFile &file, int release, int depth) {
		Rig rig(versionOf(release), depth, QuickTimeVrGlueTest::resourcePack());
		QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", file.path);

		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		const int barHeight = movie->controllerRect().height();
		TS_ASSERT(shown(rig, movie) != nullptr);

		const QuickTimeVrPicturesTest::ViewSpec &view = QuickTimeVrPicturesTest::kViews[0];
		QuickTimeVr::Player *player = movie->vr();

		player->setPan(view.pan);
		player->setTilt(view.tilt);
		player->setFieldOfView(view.fieldOfView);
		player->update(QuickTimeVr::kImagingMotion);

		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie, 1);
		TS_ASSERT(picture != nullptr);
		if (picture)
			check(list, file.name, release, depth, "motion", *picture, movie->palette(), barHeight);
	}

public:
	void setUp() { _world = new QuickTimeVrGlueTest::GlueWorld(); }
	void tearDown() { delete _world; }

	void testThePicturesAreTheOriginalsOrTheirDifferenceIsUnderstood() {
		if (QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_MOVIES").empty() || !QuickTimeVrGlueTest::resourcePack())
			return;

		Common::DumpFile list;
		const Common::String listPath = QuickTimeAtomsFiles::environmentValue("QUICKTIME_VR_PICTURES_LIST");
		bool listing = false;

		if (!listPath.empty() && list.open(Common::Path(listPath))) {
			const char *header = "release\tmovie\tdepth\tview\twidth\theight\tpicture_md5\tbar_md5\n";
			list.write(header, strlen(header));
			listing = true;
		}

		static const int kDepths[] = {32, 24, 15};

		for (int release = 3; release <= 5; release++) {
			if (!chosen("QUICKTIME_VR_PICTURES_RELEASES", Common::String::format("%d", release)))
				continue;

			for (uint m = 0; m < ARRAYSIZE(QuickTimeVrPicturesTest::kMovies); m++) {
				const QuickTimeVrPicturesTest::MovieFile &file = QuickTimeVrPicturesTest::kMovies[m];

				if (!chosen("QUICKTIME_VR_PICTURES_ONLY", file.name))
					continue;

				for (uint d = 0; d < ARRAYSIZE(kDepths); d++) {
					const int depth = kDepths[d];

					if (!chosen("QUICKTIME_VR_PICTURES_DEPTHS", Common::String::format("%d", depth)))
						continue;

					checkViews(listing ? &list : nullptr, file, release, depth);

					if (file.panorama) {
						checkHotSpots(listing ? &list : nullptr, file, release, depth);
						checkMotion(listing ? &list : nullptr, file, release, depth);
					}
				}
			}
		}
	}

private:
	QuickTimeVrGlueTest::GlueWorld *_world;
};

#endif
