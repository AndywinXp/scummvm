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

#ifndef TEST_VIDEO_QUICKTIME_VR_CONTROLLER_POPUP_H
#define TEST_VIDEO_QUICKTIME_VR_CONTROLLER_POPUP_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/md5.h"
#include "common/memstream.h"

#include "test/video/quicktime/vr_glue_support.h"
#include "video/quicktime/modern/controller_bar.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

#undef getenv

// The slider of the volume that pops up while the volume button of the controller of a QuickTime VR
// movie is held down. As for the standard controller, the original shows it in a window of its own
// at the left of the button; the library hands it to the host as an image or draws it over the
// picture of the movie and its bar. The pictures of the slider and the volume that its thumb shows
// are compared with the window of the original: QUICKTIME_POPUP_REFS holds the script of presses
// and drags that was played on the controller of a panorama of the corpus (QUICKTIME_VR_MOVIES) in
// 3.0, 4.1.2 and 5.02, and what the original printed for it. The window of the 3.0 controller of
// the original shows no slider at all, so for 3.0 only the window and the volume are compared. The
// tests that need the data or the resource pack pass at once without them.

namespace QuickTimeVrControllerPopupTest {

typedef QuickTimeVrGlueTest::Rig Rig;

static Common::String digestOf(const Graphics::Surface &surface, const Common::Rect &area) {
	Common::Array<byte> rgb;
	for (int y = area.top; y < area.bottom && y < surface.h; y++) {
		for (int x = area.left; x < area.right && x < surface.w; x++) {
			byte red, green, blue;
			QuickTimeVrGlueTest::colorOf(surface, nullptr, x, y, red, green, blue);
			rgb.push_back(red);
			rgb.push_back(green);
			rgb.push_back(blue);
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());
	return Common::computeStreamMD5AsString(stream);
}

// The part of the picture that the slider covers: its window of the original, as far as the picture
// reaches
static Common::Rect sliderArea(const Common::Rect &bar, const QuickTimeVr::BarPopup &popup) {
	Common::Rect area = popup.window;
	area.translate(bar.left, bar.top);
	area.clip(Common::Rect(bar.left, 0, bar.right, bar.bottom));
	return area;
}

// What a snapshot of the original says about the slider: the volume of the movie, the window and
// the pixels of the slider
static Common::String snapshotLines(QuickTime::Movie *movie, const char *tag, bool pixels, QuickTime::Version version) {
	const Graphics::Surface *surface = movie->render();
	const Common::Rect bar = movie->controllerRect();
	QuickTimeVr::BarPopup popup;
	Common::String text = Common::String::format("volume %s %d\n", tag, (int)movie->volume());

	if (!movie->vr()->barPopup(popup)) {
		text += Common::String::format("popup %s none\n", tag);
		return text;
	}

	Common::Rect window = popup.window;
	window.translate(bar.left, bar.top);
	text += Common::String::format("popup %s rect=%d,%d,%d,%d size=%dx%d", tag, window.left, window.top, window.right, window.bottom, window.width(),
		window.height());
	if (!pixels)
		return text + "\n";

	// The window drawn whole; the picture shows the part of it that it reaches
	QuickTimeModern::ControllerBar art(version, QuickTimeVrGlueTest::resourcePack());
	QuickTimeModern::ControllerPopup slider;
	slider.width = popup.window.width();
	slider.height = popup.window.height();
	slider.thumbHeight = popup.thumbHeight;
	slider.span = popup.span;
	slider.markReach = 2;

	Graphics::ManagedSurface whole(window.width(), window.height(), surface->format);
	const Common::Rect all(window.width(), window.height());
	art.drawPopup(whole, Common::Point(0, 0), all, slider, popup.volume, popup.maxVolume);

	// The movie hands the slider to the host: the same pixels at the place of the original, whose
	// window was at the left edge of the screen for the script
	QuickTime::PopupImage image;
	const bool handed = movie->popupImage(image) && image.rect.top == window.top && image.rect.width() == window.width() &&
		image.rect.height() == window.height() && image.pixels.size() == (uint)(window.width() * window.height());
	return text + Common::String::format(" md5=%s%s\n", digestOf(whole.rawSurface(), all).c_str(),
		handed ? "" : " (the image of the slider is another one)");
}

// The lines of a script of the original that the slider is compared by
static Common::String referenceLines(const Common::String &text, bool pixels) {
	Common::String result;
	Common::String rest = text;

	while (!rest.empty()) {
		uint end = 0;
		while (end < rest.size() && rest[end] != '\n')
			end++;

		Common::String line = rest.substr(0, end);
		rest = end < rest.size() ? Common::String(rest.c_str() + end + 1) : Common::String();

		if (line.hasPrefix("popup ")) {
			if (!pixels && line.contains(" md5="))
				line = line.substr(0, line.find(" md5="));

			result += line + "\n";
		} else if (line.hasPrefix("log ")) {
			char tag[64] = "";
			const char *volume = strstr(line.c_str(), " volume=");
			if (sscanf(line.c_str(), "log %63s", tag) == 1 && volume)
				result += Common::String::format("volume %s %d\n", tag, atoi(volume + 8));
		}
	}

	return result;
}

// Play the lines of a script: the flags of the bar, the volume of the movie, and presses of the
// mouse with the path of the pointer ("@" before a point takes a snapshot there)
static Common::String play(Rig &rig, QuickTime::Movie *movie, const Common::String &script, bool pixels, QuickTime::Version version) {
	Common::String output;
	Common::String text = script;

	while (!text.empty()) {
		uint end = 0;
		while (end < text.size() && text[end] != '\n')
			end++;

		const Common::String line = text.substr(0, end);
		text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();

		char command[32] = "";
		int used = 0;
		if (line.empty() || line[0] == '#' || sscanf(line.c_str(), "%31s%n", command, &used) < 1)
			continue;

		const char *rest = line.c_str() + used;
		while (*rest == ' ')
			rest++;

		const Common::String name(command);
		if (name == "draw") {
			QuickTimeVrGlueTest::show(rig, movie);
		} else if (name == "act") {
			int action = 0, length = 0;
			char kind[8] = "";
			if (sscanf(rest, "%d %7s%n", &action, kind, &length) < 2)
				continue;

			const long long value = strtoll(rest + length, nullptr, 0);
			if (action == 38)
				movie->vr()->setBarFlags((uint32)value);
			else if (action == 14)
				movie->setVolume((int16)value);
		} else if (name == "click") {
			char tag[64] = "";
			int x = 0, y = 0, modifiers = 0, length = 0;
			if (sscanf(rest, "%63s %d %d %i%n", tag, &x, &y, &modifiers, &length) < 4)
				continue;

			// The keys that the original was told of with the press
			const int keys = (modifiers & 0x200) ? Common::KBD_SHIFT : 0;
			if (keys)
				movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYDOWN, Common::KEYCODE_LSHIFT, keys));

			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, x, y));
			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, x, y));

			const char *path = rest + length;
			int poll = 0, lastX = x, lastY = y;
			while (*path) {
				while (*path == ' ')
					path++;

				if (!*path)
					break;

				const bool snapshot = *path == '@';
				if (snapshot)
					path++;

				int px = 0, py = 0, taken = 0;
				if (sscanf(path, "%d,%d%n", &px, &py, &taken) < 2)
					break;

				path += taken;
				poll++;
				lastX = px;
				lastY = py;

				movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, px, py));
				rig.clock.advance(17);
				rig.runtime()->task();
				if (snapshot)
					output += snapshotLines(movie, Common::String::format("%s@%d", tag, poll).c_str(), pixels, version);
			}

			movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, lastX, lastY));
			if (keys)
				movie->handleEvent(QuickTimeVrGlueTest::keyEvent(Common::EVENT_KEYUP, Common::KEYCODE_LSHIFT, 0));

			rig.clock.advance(17);
			rig.runtime()->task();
		}
	}

	return output;
}

static Common::String readText(const Common::String &path) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return Common::String();

	return Common::String((const char *)bytes.data(), bytes.size());
}

static Common::String firstDifferences(const Common::String &expected, const Common::String &got) {
	Common::String report;
	Common::String a = expected, b = got;
	uint shown = 0;

	while ((!a.empty() || !b.empty()) && shown < 4) {
		uint endA = 0, endB = 0;
		while (endA < a.size() && a[endA] != '\n')
			endA++;

		while (endB < b.size() && b[endB] != '\n')
			endB++;

		const Common::String lineA = a.substr(0, endA), lineB = b.substr(0, endB);
		if (lineA != lineB) {
			report += "    original: " + lineA + "\n    library:  " + lineB + "\n";
			shown++;
		}

		a = endA < a.size() ? Common::String(a.c_str() + endA + 1) : Common::String();
		b = endB < b.size() ? Common::String(b.c_str() + endB + 1) : Common::String();
	}

	return report;
}

} // End of namespace QuickTimeVrControllerPopupTest

class QuickTimeVrControllerPopupTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeVrGlueTest::Rig Rig;

	QuickTimeVrGlueTest::GlueWorld *_world;

public:
	void setUp() {
		_world = new QuickTimeVrGlueTest::GlueWorld();
	}

	void tearDown() {
		delete _world;
	}

	void test_the_slider_of_a_panorama_with_sound_is_drawn_over_the_view_and_the_bar_and_the_view_comes_back() {
		if (!QuickTimeVrGlueTest::resourcePack())
			return;

		Rig rig(QuickTime::kVersion5_02, 32, QuickTimeVrGlueTest::resourcePack());
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube(true, 200));
		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		const Common::Rect bar = movie->controllerRect();
		const Common::Rect view(0, 0, picture->w, bar.top);
		const Common::String before = QuickTimeVrControllerPopupTest::digestOf(*picture, view);

		const int y = bar.top + bar.height() / 2;
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 8, y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 8, y));

		QuickTimeVr::BarPopup popup;
		TS_ASSERT(movie->vr()->barPopup(popup));
		TS_ASSERT_EQUALS(popup.window.width(), 15);
		TS_ASSERT_EQUALS(popup.window.height(), 71);

		// The window of the original lies over the view and the bar, as far as the picture reaches
		const Common::Rect area = QuickTimeVrControllerPopupTest::sliderArea(bar, popup);
		TS_ASSERT_EQUALS(area, Common::Rect(0, bar.top + popup.window.top, 15, bar.bottom));
		TS_ASSERT_EQUALS(bar.top + popup.window.top, bar.bottom - 71);
		TS_ASSERT(movie->needsRender());
		TS_ASSERT_DIFFERS(QuickTimeVrControllerPopupTest::digestOf(*movie->render(), view), before);

		// The view comes back when the button is let go
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 8, y));
		TS_ASSERT(!movie->vr()->barPopup(popup));
		TS_ASSERT(movie->needsRender());
		picture = QuickTimeVrGlueTest::show(rig, movie);
		TS_ASSERT_EQUALS(QuickTimeVrControllerPopupTest::digestOf(*picture, view), before);
	}

	void test_the_slider_is_handed_to_the_host_where_the_original_has_its_window() {
		if (!QuickTimeVrGlueTest::resourcePack())
			return;

		Rig rig(QuickTime::kVersion5_02, 32, QuickTimeVrGlueTest::resourcePack());
		QuickTime::Movie *movie = rig.open(QuickTimeVrGlueTest::syntheticCube(true, 200));
		TS_ASSERT(movie != nullptr);
		if (!movie || !movie->vr())
			return;

		movie->setControllerVisible(true);
		movie->setPopupInSurface(false);
		const Graphics::Surface *picture = QuickTimeVrGlueTest::show(rig, movie);
		const Common::Rect bar = movie->controllerRect();
		const Common::Rect view(0, 0, picture->w, bar.top);
		const Common::String before = QuickTimeVrControllerPopupTest::digestOf(*picture, view);

		QuickTime::PopupImage image;
		TS_ASSERT(!movie->popupImage(image));

		const int y = bar.top + bar.height() / 2;
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_MOUSEMOVE, 8, y));
		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONDOWN, 8, y));

		// The window of the original has its thumb under the pointer, so it reaches below the
		// picture and ends at the left of the button
		TS_ASSERT(movie->popupImage(image));
		TS_ASSERT_EQUALS(image.rect.width(), 15);
		TS_ASSERT_EQUALS(image.rect.height(), 71);
		TS_ASSERT(image.rect.bottom > bar.bottom);
		TS_ASSERT(image.rect.top < y && image.rect.bottom > y);
		TS_ASSERT_EQUALS(image.pixels.size(), (uint)(15 * 71));

		// The picture keeps its view
		TS_ASSERT_EQUALS(QuickTimeVrControllerPopupTest::digestOf(*movie->render(), view), before);

		movie->handleEvent(QuickTimeVrGlueTest::mouseEvent(Common::EVENT_LBUTTONUP, 8, y));
		TS_ASSERT(!movie->popupImage(image));
	}

	void test_the_slider_looks_and_stands_as_the_one_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_POPUP_REFS");
		const Common::String name = "qt3.0_cd_mac/Tropical_Paradise.mov";
		if (folder.empty() || !QuickTimeVrGlueTest::resourcePack())
			return;

		static const struct {
			QuickTime::Version version;
			int release;
		} releases[] = {{QuickTime::kVersion3_0, 300}, {QuickTime::kVersion4_12, 412}, {QuickTime::kVersion5_02, 502}};

		const Common::String script = QuickTimeVrControllerPopupTest::readText(folder + "/vr.txt");
		Common::String report;
		uint compared = 0, equal = 0;

		for (uint r = 0; r < ARRAYSIZE(releases) && !script.empty(); r++) {
			for (int depth = 32; depth >= 16; depth -= 16) {
				const Common::String reference = QuickTimeVrControllerPopupTest::readText(Common::String::format("%s/vr_%d_%d.out", folder.c_str(),
					releases[r].release, depth));
				if (reference.empty())
					continue;

				Rig rig(releases[r].version, depth == 16 ? 15 : 32, QuickTimeVrGlueTest::resourcePack());
				QuickTime::Movie *movie = rig.openFile("QUICKTIME_VR_MOVIES", name);
				if (!movie || !movie->vr())
					continue;

				movie->setControllerVisible(true);
				movie->setPopupInSurface(false);

				// The window of 3.0 shows no slider in the original: only its place and the volume
				// are compared
				const bool pixels = releases[r].version != QuickTime::kVersion3_0;
				const Common::String expected = QuickTimeVrControllerPopupTest::referenceLines(reference, pixels);
				const Common::String got = QuickTimeVrControllerPopupTest::play(rig, movie, script, pixels, releases[r].version);
				compared++;
				if (got == expected) {
					equal++;
				} else {
					report += Common::String::format("  release %d, display %d:\n%s", releases[r].release, depth,
						QuickTimeVrControllerPopupTest::firstDifferences(expected, got).c_str());
				}
			}
		}

		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal == compared);
	}
};

#endif
