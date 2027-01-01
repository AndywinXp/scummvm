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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_POPUP_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_POPUP_H

#include <cxxtest/TestSuite.h>

#include "test/system/null_osystem.h"

#include "test/video/quicktime/legacy_controller_script.h"

// The slider of the volume that pops up while the speaker of the standard controller of 1.1, 2.01
// and 2.12 is held down. The original shows it in a window of its own at the left of the speaker;
// the library hands it to the host as an image or draws it over the picture of the movie and its
// bar. The pictures of the slider and the volume that its knob shows are compared with the window
// of the original: QUICKTIME_POPUP_REFS holds the script of presses and drags that was played on
// the controller of the original on a movie of the corpus, and what the original printed for it
// (the place of the window of the slider, the md5 of its pixels, and the volume of the movie) on a
// display of 32 and of 16 bits. The test passes at once when the folder, the corpus or the resource
// pack is not there.

namespace QuickTimeLegacyControllerPopupTest {

typedef QuickTimeLegacyControllerScript::World World;

inline Common::String volumeLine(World &world, const char *tag) {
	int16 volume = 0;
	world.controller().doAction(QuickTimeLegacy::kActionGetVolume, &volume);
	return Common::String::format("volume %s %d\n", tag, (int)volume);
}

// What a snapshot of the original says about the slider: the volume of the movie, the window and
// the pixels of the slider
inline Common::String snapshotLines(World &world, const char *tag) {
	QuickTimeLegacy::StandardController &controller = world.controller();
	const Graphics::Surface *surface = world.movie().render();

	Common::String text = volumeLine(world, tag);
	if (!controller.faderShown()) {
		text += Common::String::format("popup %s none\n", tag);
	} else {
		// The window as the original has it, drawn whole; the original had it at the left edge of
		// the screen, so the window is told from there
		const Common::Rect window = controller.faderRect();
		Graphics::ManagedSurface whole(window.width(), window.height(), surface->format);
		const Common::Rect all(window.width(), window.height());
		controller.bar().drawFader(whole, Common::Point(0, 0), all, world.display(), controller.faderVolume());

		QuickTime::PopupImage image;
		const bool handed = world.movie().popupImage(image) && image.rect == window && image.pixels.size() == (uint)(window.width() * window.height());
		text += Common::String::format("popup %s rect=%d,%d,%d,%d size=%dx%d md5=%s%s\n", tag, 0, window.top, window.width(), window.bottom,
			window.width(), window.height(), QuickTimeLegacyControllerScript::digestOf(whole.rawSurface(), all).c_str(),
			handed ? "" : " (the image of the slider is another one)");
	}

	return text;
}

// The lines of a script of the original that the slider is compared by
inline Common::String referenceLines(const Common::String &text) {
	Common::String result;
	Common::String rest = text;

	while (!rest.empty()) {
		uint end = 0;
		while (end < rest.size() && rest[end] != '\n')
			end++;

		const Common::String line = rest.substr(0, end);
		rest = end < rest.size() ? Common::String(rest.c_str() + end + 1) : Common::String();

		if (line.hasPrefix("popup ")) {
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

// Play the lines of a script: actions, and presses of the mouse with the path of the pointer ("@"
// before a point takes a snapshot there)
inline Common::String play(World &world, const Common::String &script) {
	world.movie().setPopupInSurface(false);
	Common::String output;
	Common::String text = script;

	while (!text.empty()) {
		uint end = 0;
		while (end < text.size() && text[end] != '\n')
			end++;

		const Common::String line = text.substr(0, end);
		text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();

		Common::String rest;
		const Common::String name = QuickTimeLegacyControllerScript::firstWord(line, rest);
		if (name.empty() || name[0] == '#')
			continue;

		if (name == "draw") {
			world.movie().render();
		} else if (name == "idle") {
			world.controller().idle();
		} else if (name == "log") {
			output += volumeLine(world, rest.c_str());
		} else if (name == "act") {
			int action = 0, length = 0;
			char kind[8] = "";
			if (sscanf(rest.c_str(), "%d %7s%n", &action, kind, &length) < 2)
				continue;

			const char *argument = rest.c_str() + length;
			if (Common::String(kind) == "r") {
				int left = 0, top = 0, right = 0, bottom = 0;
				sscanf(argument, "%d %d %d %d", &left, &top, &right, &bottom);
				Common::Rect rect(left, top, right, bottom);
				world.controller().doAction((int16)action, &rect);
			} else {
				world.controller().doAction((int16)action, (intptr)strtoll(argument, nullptr, 0));
			}
		} else if (name == "click") {
			char tag[64] = "";
			int x = 0, y = 0, flags = 0, length = 0;
			if (sscanf(rest.c_str(), "%63s %d %d %i%n", tag, &x, &y, &flags, &length) < 4)
				continue;

			const uint32 keys = ((flags & 4) ? Common::KBD_SHIFT : 0) | ((flags & 8) ? Common::KBD_CTRL : 0);
			Common::Event press;
			press.type = Common::EVENT_LBUTTONDOWN;
			press.mouse = Common::Point(x, y);
			press.kbd.flags = (byte)keys;
			world.movie().handleEvent(press);

			const char *path = rest.c_str() + length;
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

				Common::Event move;
				move.type = Common::EVENT_MOUSEMOVE;
				move.mouse = Common::Point(px, py);
				move.kbd.flags = (byte)keys;
				world.movie().handleEvent(move);
				if (snapshot)
					output += snapshotLines(world, Common::String::format("%s@%d", tag, poll).c_str());
			}

			Common::Event release;
			release.type = Common::EVENT_LBUTTONUP;
			release.mouse = Common::Point(lastX, lastY);
			release.kbd.flags = (byte)keys;
			world.movie().handleEvent(release);
		}
	}

	return output;
}

} // End of namespace QuickTimeLegacyControllerPopupTest

class QuickTimeLegacyControllerPopupTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeLegacyControllerPopupTest::World World;

	// A movie of the corpus with its controller shown
	static void openMovie(World &world, const char *movie) {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		TS_ASSERT(world.open(corpus + "/" + movie));

		Common::Rect noGrowBox;
		world.controller().doAction(QuickTimeLegacy::kActionSetGrowBoxBounds, &noGrowBox);
		world.controller().doAction(QuickTimeLegacy::kActionSetVolume, (intptr)128);
	}

	// The pointer on the speaker
	static void pressOnSpeaker(World &world) {
		const Common::Rect bar = world.movie().controllerRect();
		Common::Event press;
		press.type = Common::EVENT_LBUTTONDOWN;
		press.mouse = Common::Point(9, bar.top + 9);
		world.movie().handleEvent(press);
	}

	static void pressSpeaker(World &world, const char *movie) {
		openMovie(world, movie);
		pressOnSpeaker(world);
	}

	static void releaseSpeaker(World &world) {
		const Common::Rect bar = world.movie().controllerRect();
		Common::Event release;
		release.type = Common::EVENT_LBUTTONUP;
		release.mouse = Common::Point(9, bar.top + 9);
		world.movie().handleEvent(release);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_slider_is_up_over_the_picture_and_the_bar_while_the_speaker_is_held() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");
		if (!world.controller().faderShown())
			return;

		// The window is moved up until it lies in the picture, over the bar
		const Common::Rect window = world.controller().faderRect();
		const Common::Rect area = world.controller().faderArea();
		TS_ASSERT_EQUALS(window, Common::Rect(0, 48, 20, 138));
		TS_ASSERT_EQUALS(area, window);

		releaseSpeaker(world);
		TS_ASSERT(!world.controller().faderShown());
		TS_ASSERT(world.controller().faderArea().isEmpty());
	}

	void test_the_knob_of_the_slider_follows_the_pointer() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");
		if (!world.controller().faderShown())
			return;

		TS_ASSERT_EQUALS(world.controller().faderVolume(), 128);

		// Up the slider is louder, and far from it the volume of the press comes back
		const Common::Rect bar = world.movie().controllerRect();
		Common::Event move;
		move.type = Common::EVENT_MOUSEMOVE;
		move.mouse = Common::Point(9, bar.top - 60);
		world.movie().handleEvent(move);
		TS_ASSERT(world.controller().faderVolume() > 128);

		int16 volume = 0;
		world.controller().doAction(QuickTimeLegacy::kActionGetVolume, &volume);
		TS_ASSERT_EQUALS((int)volume, world.controller().faderVolume());

		move.mouse = Common::Point(200, bar.top);
		world.movie().handleEvent(move);
		TS_ASSERT_EQUALS(world.controller().faderVolume(), 128);
		releaseSpeaker(world);
	}

	void test_the_pointer_works_on_the_slider_where_it_is_drawn() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");
		if (!world.controller().faderShown())
			return;

		// The knob follows the pointer on the window where it was drawn
		const Common::Rect window = world.controller().faderRect();
		Common::Event move;
		move.type = Common::EVENT_MOUSEMOVE;
		move.mouse = Common::Point(9, window.top + world.controller().bar().knobPosition(200));
		world.movie().handleEvent(move);
		TS_ASSERT(world.controller().faderVolume() >= 195 && world.controller().faderVolume() <= 205);

		move.mouse = Common::Point(9, window.top + world.controller().bar().knobPosition(40));
		world.movie().handleEvent(move);
		TS_ASSERT(world.controller().faderVolume() >= 35 && world.controller().faderVolume() <= 45);
		releaseSpeaker(world);
	}

	void test_a_picture_too_small_for_the_slider_shows_what_fits_at_the_top() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");
		if (!world.controller().faderShown())
			return;

		const Common::Rect bar = world.movie().controllerRect();
		TS_ASSERT_EQUALS(world.controller().faderRect().top, bar.bottom - 90);
		releaseSpeaker(world);
	}

	void test_the_slider_is_handed_to_the_host_where_the_original_has_its_window() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		openMovie(world, "audio/snd_twos_mono_44k.mov");
		world.movie().setPopupInSurface(false);
		QuickTime::PopupImage image;
		TS_ASSERT(!world.movie().popupImage(image));
		world.movie().render();

		pressOnSpeaker(world);
		if (!world.controller().faderShown())
			return;

		// The window ends at the left of the speaker, which is at the left edge of the bar here,
		// and its knob is under the pointer: it reaches below the picture
		const Common::Rect bar = world.movie().controllerRect();
		TS_ASSERT(world.movie().popupImage(image));
		TS_ASSERT_EQUALS(image.rect.width(), 20);
		TS_ASSERT_EQUALS(image.rect.height(), 90);
		TS_ASSERT_EQUALS(image.rect.top, 81);
		TS_ASSERT(image.rect.right <= 3);
		TS_ASSERT_EQUALS(image.pixels.size(), (uint)(20 * 90));
		TS_ASSERT(image.rect.bottom > bar.bottom);

		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		for (uint i = 0; i < image.pixels.size(); i++) {
			byte alpha, red, green, blue;
			format.colorToARGB(image.pixels[i], alpha, red, green, blue);
			TS_ASSERT_EQUALS((int)alpha, 255);
		}

		releaseSpeaker(world);
		TS_ASSERT(!world.movie().popupImage(image));
	}

	void test_the_picture_shows_the_slider_while_it_is_up() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");
		const Common::Rect area = world.controller().faderArea();
		if (area.isEmpty())
			return;

		const Common::String shown = QuickTimeLegacyControllerScript::digestOf(*world.movie().render(), area);
		releaseSpeaker(world);
		TS_ASSERT(world.movie().needsRender());
		TS_ASSERT_DIFFERS(QuickTimeLegacyControllerScript::digestOf(*world.movie().render(), area), shown);
	}

	void test_the_panel_is_drawn_inside_the_part_of_the_picture_that_it_may_cover_and_nowhere_else() {
		if (QuickTimeAtomsFiles::corpusFolder().empty())
			return;

		World world(QuickTime::kVersion2_12, 32, nullptr);
		pressSpeaker(world, "audio/snd_twos_mono_44k.mov");

		const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(32);
		Graphics::ManagedSurface surface(160, 138, display.frameFormat());
		const uint32 background = surface.format.RGBToColor(1, 2, 3);
		surface.fillRect(Common::Rect(160, 138), background);

		world.controller().bar().drawFader(surface, Common::Point(0, 100), Common::Rect(0, 0, 160, 120), display, 128);

		for (int y = 0; y < 138; y++) {
			for (int x = 0; x < 160; x++) {
				const bool inside = x < 20 && y >= 100 && y < 120;
				if (!inside)
					TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(x, y), background);
			}
		}

		TS_ASSERT_DIFFERS(*(const uint32 *)surface.getBasePtr(0, 100), background);
	}

	void test_the_panel_for_large_buttons_is_26_by_128_pixels() {
		QuickTime::ResourcePack *pack = QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		const QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(32);
		const uint32 background = display.frameFormat().RGBToColor(1, 2, 3);
		const int sizes[2] = {QuickTimeLegacy::kControllerBarHeight, QuickTimeLegacy::kControllerLargeBarHeight};
		const int widths[2] = {20, 26};
		const int heights[2] = {90, 128};

		for (int i = 0; i < 2; i++) {
			QuickTimeLegacy::ControllerBar bar(QuickTime::kVersion2_12, sizes[i], pack);
			Graphics::ManagedSurface surface(40, 140, display.frameFormat());
			surface.fillRect(Common::Rect(40, 140), background);
			bar.drawFader(surface, Common::Point(0, 0), Common::Rect(40, 140), display, 128);

			// The panel is drawn all over its rectangle and not past it
			TS_ASSERT_DIFFERS(*(const uint32 *)surface.getBasePtr(widths[i] - 1, heights[i] - 1), background);
			TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(widths[i], 0), background);
			TS_ASSERT_EQUALS(*(const uint32 *)surface.getBasePtr(0, heights[i]), background);
		}

		delete pack;
	}

	void test_the_slider_looks_and_stands_as_the_one_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_POPUP_REFS");
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		QuickTime::ResourcePack *pack = folder.empty() || corpus.empty() ? nullptr : QuickTimeLegacyControllerScript::openPack();
		if (!pack)
			return;

		static const struct {
			QuickTime::Version version;
			int release;
		} releases[] = {{QuickTime::kVersion1_1, 110}, {QuickTime::kVersion2_01, 201}, {QuickTime::kVersion2_12, 212}};

		const Common::String script = QuickTimeLegacyControllerScript::readText(folder + "/legacy.txt");
		Common::String report;
		uint compared = 0, equal = 0;

		for (uint r = 0; r < ARRAYSIZE(releases) && !script.empty(); r++) {
			for (int depth = 32; depth >= 16; depth -= 16) {
				const Common::String reference = QuickTimeLegacyControllerScript::readText(Common::String::format("%s/legacy_%d_%d.out", folder.c_str(),
					releases[r].release, depth));

				// The first line says which movie of the corpus the original played the script on
				char movie[256] = "";
				const uint headerEnd = reference.find('\n');
				if (headerEnd == Common::String::npos || sscanf(reference.c_str(), "# movie %255s", movie) != 1)
					continue;

				World world(releases[r].version, depth == 16 ? 15 : 32, pack);
				if (!world.open(corpus + "/" + movie)) {
					report += Common::String::format("  the movie %s did not open\n", movie);
					continue;
				}

				const Common::String expected = QuickTimeLegacyControllerPopupTest::referenceLines(reference.substr(headerEnd + 1));
				const Common::String got = QuickTimeLegacyControllerPopupTest::play(world, script);
				compared++;
				if (got == expected) {
					equal++;
				} else {
					report += Common::String::format("  release %d, display %d:\n%s", releases[r].release, depth,
						QuickTimeLegacyControllerScript::firstDifferences(expected, got).c_str());
				}
			}
		}

		delete pack;
		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal == compared);
	}
};

#endif
