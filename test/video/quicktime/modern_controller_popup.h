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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_POPUP_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_POPUP_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_controller.h"

#undef getenv

// The slider of the volume that pops up while the speaker of the standard controller is held down.
// The original shows it in a window of its own next to the speaker; the library hands it to the
// host as an image or draws it over the picture of the movie and its bar. The pictures of the
// slider and the volume that its thumb shows are compared with the window of the original:
// QUICKTIME_POPUP_REFS holds the script of presses and drags that was played on the controller of
// the original for 3.0, 4.1.2 and 5.02, and what the original printed for it (the place of the
// window of the slider, the md5 of its pixels, and the volume of the movie) on a display of 32 and
// of 16 bits. The test passes at once when the folder or the resource pack is not there.

namespace QuickTimeModernControllerPopupTest {

typedef QuickTimeModernControllerTest::ControllerWorld World;

static QuickTime::ResourcePack *openPack() {
	const Common::String name = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");
	Common::FSNode node(Common::Path(name.empty() ? Common::String("dists/engine-data/quicktime.dat") : name));
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return nullptr;

	QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(*stream);
	delete stream;
	return pack;
}

static Common::String digestOf(const Graphics::Surface &surface, const Common::Rect &area) {
	Common::Array<byte> rgb;
	for (int y = area.top; y < area.bottom && y < surface.h; y++) {
		for (int x = area.left; x < area.right && x < surface.w; x++) {
			const uint32 pixel = surface.format.bytesPerPixel == 4 ? *(const uint32 *)surface.getBasePtr(x, y) : *(const uint16 *)surface.getBasePtr(x, y);
			byte red, green, blue;
			surface.format.colorToRGB(pixel, red, green, blue);
			rgb.push_back(red);
			rgb.push_back(green);
			rgb.push_back(blue);
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());
	return Common::computeStreamMD5AsString(stream);
}

// What a snapshot of the original says about the slider: the window, the pixels of the slider and
// the volume of the movie. The movie keeps the slider out of its picture; the original had its
// window at the left edge of the screen, so the window is told from there
static Common::String snapshotLines(World &world, const char *tag) {
	QuickTimeModern::StandardController &controller = world.controller();
	const Graphics::Surface *surface = world.movie().render();
	const Common::Rect window = controller.volumePopupRect();
	Common::String text = Common::String::format("volume %s %d\n", tag, (int)world.movie().volume());

	QuickTime::PopupImage image;
	if (!controller.volumePopupShown()) {
		text += Common::String::format("popup %s none\n", tag);
	} else {
		// The window as the original has it, drawn whole
		Graphics::ManagedSurface whole(window.width(), window.height(), surface->format);
		const Common::Rect all(window.width(), window.height());
		controller.bar().drawPopup(whole, Common::Point(0, 0), all, controller.volumePopupVolume(), controller.volumePopupMaxVolume());

		const bool handed = world.movie().popupImage(image) && image.rect == window && image.pixels.size() == (uint)(window.width() * window.height());
		text += Common::String::format("popup %s rect=%d,%d,%d,%d size=%dx%d md5=%s%s\n", tag, 0, window.top, window.width(), window.bottom,
			window.width(), window.height(), digestOf(whole.rawSurface(), all).c_str(), handed ? "" : " (the image of the slider is another one)");
	}

	return text;
}

// The lines of a script of the original that the slider is compared by: the window and the pixels
// of the slider, and the volume of the movie
static Common::String referenceLines(const Common::String &text) {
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

// Play the lines of a script on the controller: the volume of the movie, and presses of the mouse
// with the path of the pointer ("@" before a point takes a snapshot there)
static Common::String play(World &world, const Common::String &script) {
	world.movie().setPopupInSurface(false);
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
			world.movie().render();
		} else if (name == "idle") {
			world.controller().idle();
		} else if (name == "act") {
			int action = 0, length = 0;
			char kind[8] = "";
			if (sscanf(rest, "%d %7s%n", &action, kind, &length) < 2)
				continue;

			world.controller().doAction((int16)action, (intptr)strtoll(rest + length, nullptr, 0));
		} else if (name == "click") {
			char tag[64] = "";
			int x = 0, y = 0, modifiers = 0, length = 0;
			if (sscanf(rest, "%63s %d %d %i%n", tag, &x, &y, &modifiers, &length) < 4)
				continue;

			QuickTimeModern::ControllerEvent press;
			press.where = Common::Point(x, y);
			press.modifiers = (uint16)modifiers;
			world.controller().doAction(QuickTimeModern::kActionMouseDown, &press);

			// The first point after the press is the first poll of the pointer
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

				world.mouse(Common::EVENT_MOUSEMOVE, px, py);
				world.controller().idle();
				if (snapshot)
					output += snapshotLines(world, Common::String::format("%s@%d", tag, poll).c_str());
			}

			world.mouse(Common::EVENT_LBUTTONUP, lastX, lastY);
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

// What a track does when it is asked to draw: it fills the picture with a colour, as a video track
// fills its frame
class FillPicture : public QuickTimeModernMovieTest::TaskHook {
public:
	FillPicture(QuickTimeModern::ModernMovie &movie, uint32 color) : _movie(movie), _color(color) {}

	void onTask(uint32 trackId, uint32 flags) override {
		if (trackId == 1 && (flags & QuickTimeModern::kTaskForce))
			_movie.compositor().surface().fillRect(Common::Rect(160, 120), _color);
	}

private:
	QuickTimeModern::ModernMovie &_movie;
	uint32 _color;
};

// A movie of the corpus in the runtime of a release, with its controller shown
class CorpusWorld {
public:
	CorpusWorld(QuickTime::Version version, QuickTime::ResourcePack *pack) : _runtime(nullptr), _movie(nullptr) {
		_options.timeSource = &_clock;
		_options.dropLateFrames = false;
		_options.display = QuickTime::DisplayModel::forDepth(32);
		_options.resources = pack;
		_runtime = QuickTime::Runtime::create(version, _options);
	}

	~CorpusWorld() { delete _runtime; }

	bool open(const Common::String &path) {
		Common::FSNode node{Common::Path(path)};
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		_movie = _runtime->openMovie(stream, DisposeAfterUse::YES);
		if (!_movie)
			return false;

		_movie->setControllerVisible(true);
		return true;
	}

	QuickTime::Movie &movie() { return *_movie; }
	void advance(uint32 ms) { _clock.advance(ms); }
	void task() { _runtime->task(); }

	void mouse(Common::EventType type, int x, int y) {
		Common::Event event;
		event.type = type;
		event.mouse = Common::Point(x, y);
		_movie->handleEvent(event);
	}

private:
	QuickTimeModernMovieTest::ManualClock _clock;
	QuickTime::Options _options;
	QuickTime::Runtime *_runtime;
	QuickTime::Movie *_movie;
};

} // End of namespace QuickTimeModernControllerPopupTest

class QuickTimeModernControllerPopupTestSuite : public CxxTest::TestSuite {
	typedef QuickTimeModernControllerTest::ControllerWorld World;

	// Hold the speaker of a controller whose speaker is at the bottom left of the picture
	static void pressSpeaker(World &world, uint16 modifiers = 0) {
		const Common::Rect speaker = world.controller().layout().element(QuickTimeModern::kElementSpeaker);
		QuickTimeModern::ControllerEvent press;
		press.where = Common::Point(speaker.left + speaker.width() / 2, speaker.top + speaker.height() / 2);
		press.modifiers = modifiers;
		world.controller().doAction(QuickTimeModern::kActionMouseDown, &press);
	}

	static void releaseSpeaker(World &world) {
		const Common::Rect speaker = world.controller().layout().element(QuickTimeModern::kElementSpeaker);
		world.mouse(Common::EVENT_LBUTTONUP, speaker.left + speaker.width() / 2, speaker.top + speaker.height() / 2);
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_slider_of_each_release_has_the_size_of_its_pictures() {
		const QuickTimeModern::ControllerPopup old = QuickTimeModern::ControllerPopup::forVersion(QuickTime::kVersion3_0);
		const QuickTimeModern::ControllerPopup middle = QuickTimeModern::ControllerPopup::forVersion(QuickTime::kVersion4_12);
		const QuickTimeModern::ControllerPopup newest = QuickTimeModern::ControllerPopup::forVersion(QuickTime::kVersion5_02);

		TS_ASSERT_EQUALS(old.width, 17);
		TS_ASSERT_EQUALS(old.height, 73);
		TS_ASSERT_EQUALS(middle.width, 17);
		TS_ASSERT_EQUALS(middle.height, 73);
		TS_ASSERT_EQUALS(newest.width, 15);
		TS_ASSERT_EQUALS(newest.height, 71);
	}

	void test_the_slider_is_up_while_the_speaker_is_held() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		TS_ASSERT(!world.controller().volumePopupShown());
		TS_ASSERT(world.controller().volumePopupRect().isEmpty());

		pressSpeaker(world);
		TS_ASSERT(world.controller().volumePopupShown());

		// The window has the thumb under the pointer at the volume that the movie had; it is moved
		// up until it lies in the picture, which ends where the bar does
		TS_ASSERT_EQUALS(world.controller().volumePopupRect(), Common::Rect(0, 63, 17, 136));

		releaseSpeaker(world);
		TS_ASSERT(!world.controller().volumePopupShown());
		TS_ASSERT(world.controller().volumePopupArea().isEmpty());
	}

	void test_the_slider_lies_where_the_original_has_it_over_the_picture_and_the_bar() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);

		// The window lies over the picture and the bar, wholly inside the picture
		TS_ASSERT_EQUALS(world.controller().volumePopupRect(), Common::Rect(0, 63, 17, 136));
		TS_ASSERT_EQUALS(world.controller().volumePopupArea(), Common::Rect(0, 63, 17, 136));

		releaseSpeaker(world);
	}

	void test_a_picture_too_small_for_the_slider_shows_what_fits_at_the_top() {
		World world(QuickTime::kVersion3_0, 160, 40, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);

		TS_ASSERT_EQUALS(world.controller().volumePopupRect(), Common::Rect(0, 0, 17, 73));
		TS_ASSERT_EQUALS(world.controller().volumePopupArea(), Common::Rect(0, 0, 17, 56));
		releaseSpeaker(world);
	}

	void test_a_movie_without_a_picture_shows_the_part_of_the_slider_that_the_bar_reaches() {
		World world(QuickTime::kVersion3_0, 0, 0, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);

		TS_ASSERT(world.controller().volumePopupShown());
		TS_ASSERT_EQUALS(world.controller().volumePopupArea(), Common::Rect(0, 0, 17, 16));
		releaseSpeaker(world);
	}

	void test_the_picture_shows_the_slider_while_it_is_up() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		const Graphics::Surface *surface = world.movie().render();
		const Common::String before = QuickTimeModernControllerPopupTest::digestOf(*surface, Common::Rect(0, 0, 17, 120));

		pressSpeaker(world);
		TS_ASSERT(world.movie().needsRender());
		TS_ASSERT_DIFFERS(QuickTimeModernControllerPopupTest::digestOf(*world.movie().render(), Common::Rect(0, 0, 17, 120)), before);

		// Nothing changes while the pointer stands still
		TS_ASSERT(!world.movie().needsRender());
		releaseSpeaker(world);
		TS_ASSERT(world.movie().needsRender());
	}

	void test_the_slider_is_drawn_inside_the_part_of_the_picture_that_it_may_cover_and_nowhere_else() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		Graphics::ManagedSurface surface(160, 136, format);
		const uint32 background = format.RGBToColor(1, 2, 3);
		surface.fillRect(Common::Rect(160, 136), background);

		world.controller().bar().drawPopup(surface, Common::Point(0, 100), Common::Rect(0, 0, 160, 120), 128, 256);

		// The slider is 17 pixels wide: the rows that the clip leaves out and the columns beside it
		// are as they were
		for (int y = 0; y < 136; y++) {
			for (int x = 0; x < 160; x++) {
				const bool inside = x < 17 && y >= 100 && y < 120;
				const bool changed = *(const uint32 *)surface.getBasePtr(x, y) != background;
				if (!inside)
					TS_ASSERT(!changed);
			}
		}

		TS_ASSERT_DIFFERS(*(const uint32 *)surface.getBasePtr(0, 100), background);
		TS_ASSERT_DIFFERS(*(const uint32 *)surface.getBasePtr(8, 119), background);
	}

	void test_the_thumb_of_the_slider_follows_the_volume_of_the_pointer() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);
		const Common::Rect speaker = world.controller().layout().element(QuickTimeModern::kElementSpeaker);
		const int centerX = speaker.left + speaker.width() / 2;
		const int centerY = speaker.top + speaker.height() / 2;

		// The slider was moved up into the picture, so the pointer is low in it and not over the thumb;
		// the pointer makes the volume that it makes in the window of the original, where the thumb is
		// under it: at the first look the thumb shows the volume of the movie, which the movie keeps
		// until the pointer moves
		TS_ASSERT(world.controller().volumePopupVolume() > 124 && world.controller().volumePopupVolume() < 132);
		TS_ASSERT_EQUALS((int)world.movie().volume(), 128);

		// Up the slider is louder; away from it the volume of the press comes back
		world.mouse(Common::EVENT_MOUSEMOVE, centerX, centerY - 40);
		TS_ASSERT(world.controller().volumePopupVolume() > 128);
		TS_ASSERT_EQUALS(world.controller().volumePopupVolume(), (int)world.movie().volume());

		world.mouse(Common::EVENT_MOUSEMOVE, 120, centerY);
		TS_ASSERT_EQUALS(world.controller().volumePopupVolume(), 128);
		releaseSpeaker(world);
	}

	void test_what_the_slider_covered_is_drawn_again_when_it_closes() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		const uint32 picture = world.movie().compositor().surface().format.RGBToColor(10, 20, 30);
		QuickTimeModernControllerPopupTest::FillPicture fill(world.movie(), picture);
		world.environment().hook = &fill;
		world.environment().knobs[1].taskResult = QuickTimeModern::kResultDrew;

		const Graphics::Surface *surface = world.movie().render();
		TS_ASSERT_EQUALS(*(const uint32 *)surface->getBasePtr(1, 48), picture);

		pressSpeaker(world);
		const Common::Rect area = world.controller().volumePopupArea();
		surface = world.movie().render();
		TS_ASSERT_DIFFERS(*(const uint32 *)surface->getBasePtr(area.left + 1, area.top + 1), picture);

		// The tracks that show the area draw it again at the next picture
		releaseSpeaker(world);
		TS_ASSERT(world.movie().needsRender());
		surface = world.movie().render();
		TS_ASSERT_EQUALS(*(const uint32 *)surface->getBasePtr(area.left + 1, area.top + 1), picture);
		// The last row of the picture, above the bar, is drawn again; the rows of the bar are the
		// bar's
		TS_ASSERT_EQUALS(*(const uint32 *)surface->getBasePtr(area.right - 1, world.movie().controllerRect().top - 1), picture);
		world.environment().hook = nullptr;
	}

	void test_a_movie_of_the_corpus_gets_its_picture_back_when_the_slider_closes() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		QuickTime::ResourcePack *pack = corpus.empty() ? nullptr : QuickTimeModernControllerPopupTest::openPack();
		if (!pack)
			return;

		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		uint opened = 0;
		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			QuickTimeModernControllerPopupTest::CorpusWorld world(versions[v], pack);
			if (!world.open(corpus + "/audio/snd_twos_mono_44k.mov"))
				continue;

			opened++;

			const Graphics::Surface *surface = world.movie().render();
			const Common::Rect bar = world.movie().controllerRect();
			const Common::Rect picture(0, 0, surface->w, bar.top);
			const Common::String before = QuickTimeModernControllerPopupTest::digestOf(*surface, picture);
			const Common::String barBefore = QuickTimeModernControllerPopupTest::digestOf(*surface, bar);
			const Common::Point speaker(8, bar.top + 8);

			world.mouse(Common::EVENT_LBUTTONDOWN, speaker.x, speaker.y);
			TS_ASSERT(world.movie().needsRender());
			const Common::String held = QuickTimeModernControllerPopupTest::digestOf(*world.movie().render(), picture);
			TS_ASSERT_DIFFERS(held, before);

			world.mouse(Common::EVENT_LBUTTONUP, speaker.x, speaker.y);
			TS_ASSERT(world.movie().needsRender());
			surface = world.movie().render();
			TS_ASSERT_EQUALS(QuickTimeModernControllerPopupTest::digestOf(*surface, picture), before);
			TS_ASSERT_EQUALS(QuickTimeModernControllerPopupTest::digestOf(*surface, bar), barBefore);
		}

		TS_ASSERT_EQUALS(opened, (uint)ARRAYSIZE(versions));
		delete pack;
	}

	void test_a_movie_that_plays_gets_its_picture_back_when_the_slider_closes() {
		const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
		QuickTime::ResourcePack *pack = corpus.empty() ? nullptr : QuickTimeModernControllerPopupTest::openPack();
		if (!pack)
			return;

		// Two movies play in step; the pointer holds the speaker of the first one for a while
		QuickTimeModernControllerPopupTest::CorpusWorld played(QuickTime::kVersion4_12, pack);
		QuickTimeModernControllerPopupTest::CorpusWorld control(QuickTime::kVersion4_12, pack);
		if (played.open(corpus + "/audio/snd_twos_mono_44k.mov") && control.open(corpus + "/audio/snd_twos_mono_44k.mov")) {
			const Graphics::Surface *shown = played.movie().render();
			const Graphics::Surface *expected = control.movie().render();
			const Common::Rect bar = played.movie().controllerRect();
			const Common::Rect picture(0, 0, shown->w, bar.top);
			played.movie().setRate(0x10000);
			control.movie().setRate(0x10000);

			for (int step = 0; step < 12; step++) {
				if (step == 3) {
					played.mouse(Common::EVENT_LBUTTONDOWN, 8, bar.top + 8);
					played.mouse(Common::EVENT_MOUSEMOVE, 8, bar.top - 10);
				} else if (step == 6) {
					played.mouse(Common::EVENT_LBUTTONUP, 8, bar.top - 10);
				}

				played.advance(40);
				control.advance(40);
				played.task();
				control.task();
				shown = played.movie().needsRender() ? played.movie().render() : shown;
				expected = control.movie().needsRender() ? control.movie().render() : expected;

				const Common::String shownDigest = QuickTimeModernControllerPopupTest::digestOf(*shown, picture);
				const bool same = shownDigest == QuickTimeModernControllerPopupTest::digestOf(*expected, picture);
				TSM_ASSERT_EQUALS(Common::String::format("step %d", step).c_str(), same, step < 3 || step >= 6);
			}
		}

		delete pack;
	}

	void test_the_pointer_works_on_the_window_of_the_original_when_the_slider_is_moved_into_the_picture() {
		World world(QuickTime::kVersion3_0, 160, 120, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);
		const QuickTimeModern::ControllerPopup popup = QuickTimeModern::ControllerPopup::forVersion(QuickTime::kVersion3_0);
		const Common::Rect speaker = world.controller().layout().element(QuickTimeModern::kElementSpeaker);
		const int pressY = speaker.top + speaker.height() / 2;

		// The slider is drawn at 63, inside the picture; the window of the original, where the thumb
		// is under the pointer, reaches below it. The top of the track of that window is the loudest
		// place and its end the quietest
		TS_ASSERT_EQUALS(world.controller().volumePopupRect().top, 63);
		const int thumbY = popup.thumbHeight + popup.span / 2;
		world.mouse(Common::EVENT_MOUSEMOVE, 8, pressY - (thumbY - popup.thumbHeight));
		TS_ASSERT(world.movie().volume() > 240);
		world.mouse(Common::EVENT_MOUSEMOVE, 8, pressY + (popup.thumbHeight + popup.span - thumbY));
		TS_ASSERT(world.movie().volume() < 16);
		world.mouse(Common::EVENT_MOUSEMOVE, 8, pressY);
		TS_ASSERT(world.movie().volume() > 100 && world.movie().volume() < 156);

		releaseSpeaker(world);
	}

	void test_the_slider_is_handed_to_the_host_where_the_original_has_its_window() {
		static const QuickTime::Version versions[] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};
		static const int gaps[] = {3, 3, 1};

		for (uint v = 0; v < ARRAYSIZE(versions); v++) {
			World world(versions[v], 160, 120, 1800, true, 32, nullptr, 128);
			world.movie().setPopupInSurface(false);
			QuickTime::PopupImage image;
			TS_ASSERT(!world.movie().popupImage(image));

			const Graphics::Surface *surface = world.movie().render();
			const Common::Rect bar = world.movie().controllerRect();
			const Common::String before = QuickTimeModernControllerPopupTest::digestOf(*surface, Common::Rect(0, 0, 160, bar.top));
			pressSpeaker(world);

			// The slider reaches below the picture, with the thumb under the pointer, and ends at
			// the left of the speaker
			const Common::Rect speaker = world.controller().layout().element(QuickTimeModern::kElementSpeaker);
			const QuickTimeModern::ControllerPopup popup = QuickTimeModern::ControllerPopup::forVersion(versions[v]);
			TS_ASSERT(world.movie().popupImage(image));
			TS_ASSERT_EQUALS(image.rect.width(), popup.width);
			TS_ASSERT_EQUALS(image.rect.height(), popup.height);
			TS_ASSERT_EQUALS(image.rect.right, speaker.left - gaps[v]);
			TS_ASSERT_EQUALS(image.rect.top, speaker.top + speaker.height() / 2 - (popup.thumbHeight + popup.span - popup.span * 126 / 256));
			TS_ASSERT_EQUALS(image.pixels.size(), (uint)(popup.width * popup.height));

			const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
			for (uint i = 0; i < image.pixels.size(); i++) {
				byte alpha, red, green, blue;
				format.colorToARGB(image.pixels[i], alpha, red, green, blue);
				TS_ASSERT_EQUALS((int)alpha, 255);
			}

			// The picture has no slider
			surface = world.movie().render();
			TS_ASSERT_EQUALS(QuickTimeModernControllerPopupTest::digestOf(*surface, Common::Rect(0, 0, 160, bar.top)), before);

			releaseSpeaker(world);
			TS_ASSERT(!world.movie().popupImage(image));
		}
	}

	void test_the_picture_shows_the_slider_that_the_host_would_get() {
		World world(QuickTime::kVersion5_02, 160, 120, 1800, true, 32, nullptr, 128);
		pressSpeaker(world);

		QuickTime::PopupImage image;
		TS_ASSERT(world.movie().popupImage(image));
		const Graphics::Surface *surface = world.movie().render();
		const Common::Rect area = world.controller().volumePopupArea();
		TS_ASSERT_EQUALS(image.rect, area);

		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		for (int y = 0; y < area.height(); y += 7) {
			for (int x = 0; x < area.width(); x++) {
				byte alpha, red, green, blue, shownRed, shownGreen, shownBlue;
				format.colorToARGB(image.pixels[y * area.width() + x], alpha, red, green, blue);
				surface->format.colorToRGB(*(const uint32 *)surface->getBasePtr(area.left + x, area.top + y), shownRed, shownGreen, shownBlue);
				TS_ASSERT_EQUALS((int)shownRed, (int)red);
				TS_ASSERT_EQUALS((int)shownGreen, (int)green);
				TS_ASSERT_EQUALS((int)shownBlue, (int)blue);
			}
		}

		releaseSpeaker(world);
	}

	void test_the_slider_looks_and_stands_as_the_one_of_the_original() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_POPUP_REFS");
		QuickTime::ResourcePack *pack = folder.empty() ? nullptr : QuickTimeModernControllerPopupTest::openPack();
		if (!pack)
			return;

		static const struct {
			QuickTime::Version version;
			int release;
		} releases[] = {{QuickTime::kVersion3_0, 300}, {QuickTime::kVersion4_12, 412}, {QuickTime::kVersion5_02, 502}};

		const Common::String script = QuickTimeModernControllerPopupTest::readText(folder + "/modern.txt");
		Common::String report;
		uint compared = 0, equal = 0;

		for (uint r = 0; r < ARRAYSIZE(releases) && !script.empty(); r++) {
			for (int depth = 32; depth >= 16; depth -= 16) {
				const Common::String expected = QuickTimeModernControllerPopupTest::referenceLines(
					QuickTimeModernControllerPopupTest::readText(Common::String::format("%s/modern_%d_%d.out", folder.c_str(), releases[r].release, depth)));
				if (expected.empty())
					continue;

				World world(releases[r].version, 160, 120, 1800, true, depth == 16 ? 15 : 32, pack, 255);
				TS_ASSERT(world.opened());
				if (!world.opened())
					continue;

				const Common::String got = QuickTimeModernControllerPopupTest::play(world, script);
				compared++;
				if (got == expected) {
					equal++;
				} else {
					report += Common::String::format("  release %d, display %d:\n%s", releases[r].release, depth,
						QuickTimeModernControllerPopupTest::firstDifferences(expected, got).c_str());
				}
			}
		}

		delete pack;
		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal == compared);
	}
};

#endif
