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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_EVENTS_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_EVENTS_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/modern_controller.h"

#undef getenv

// The mouse of the standard controller against the original QuickTime engine: a script of presses,
// drags, steps and volume changes is played on a movie of the engine and on the real controller of
// each release (scrub, steps and volume in QUICKTIME_CONTROLLER_REFERENCE/events, with what the
// original answered for 3.0, 4.1.2 and 5.02 on a display of 32 and of 16 bits). What is compared is
// the time, the rate and the volume of the movie and the pictures of the bar while the mouse button
// is down. The test passes at once when the folder or the resource pack is not there.

namespace QuickTimeModernControllerEventsTest {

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

static Common::String barDigest(const Graphics::Surface &surface, const Common::Rect &area) {
	Common::Array<byte> rgb;
	for (int y = area.top; y < area.bottom; y++) {
		for (int x = area.left; x < area.right; x++) {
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

// What the script tool of the original prints for the state of a movie
static Common::String stateLine(World &world, const char *tag) {
	QuickTimeModern::ModernMovie &movie = world.movie();
	const Common::Rect bounds(0, 0, movie.box().width(), movie.box().height() + 16);
	return Common::String::format("log %s time=%d rate=%d volume=%d bounds=%d,%d,%d,%d info=0x%x ctlflags=0x%x\n", tag, (int)movie.getCurrentTime(),
		(int)movie.rate(), (int)movie.volume(), bounds.left, bounds.top, bounds.right, bounds.bottom, world.controller().info(), world.controller().flags());
}

// Play the lines of a script: draw, idle, goto, act, log and click with the path of the pointer
// ("@" before a point takes a snapshot there)
static Common::String play(World &world, const Common::String &script) {
	// The original's window of the slider is the one that its volumes belong to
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
		} else if (name == "goto") {
			const int target = atoi(rest);
			output += Common::String::format("goto %s -> %d\n", rest, (int)world.goTo(target));
		} else if (name == "log") {
			output += stateLine(world, rest);
		} else if (name == "act") {
			int action = 0, length = 0;
			char kind[8] = "";
			if (sscanf(rest, "%d %7s%n", &action, kind, &length) < 2)
				continue;

			const char *argument = rest + length;
			const Common::String type(kind);
			QuickTime::ComponentResult result = 0;
			if (type == "o") {
				int size = atoi(argument);
				byte buffer[256];
				memset(buffer, 0, sizeof(buffer));
				size = MIN(size, 256);
				result = world.controller().doAction((int16)action, buffer);
				output += Common::String::format("act %d out:", action);
				for (int i = 0; i < size; i++)
					output += Common::String::format(" %02x", buffer[i]);

				output += "\n";
			} else {
				result = world.controller().doAction((int16)action, (intptr)strtoll(argument, nullptr, 0));
			}

			output += Common::String::format("act %d %s %s -> %d\n", action, kind, argument, (int)result);
		} else if (name == "click") {
			char tag[64] = "";
			int x = 0, y = 0, modifiers = 0, length = 0;
			if (sscanf(rest, "%63s %d %d %i%n", tag, &x, &y, &modifiers, &length) < 4)
				continue;

			QuickTimeModern::ControllerEvent press;
			press.where = Common::Point(x, y);
			press.modifiers = (uint16)modifiers;
			const QuickTime::ComponentResult result = world.controller().doAction(QuickTimeModern::kActionMouseDown, &press);

			// The following points are the polls of the pointer; the first one is the point of the
			// press itself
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
				if (snapshot) {
					const Common::String label = Common::String::format("%s@%d", tag, poll);
					const Graphics::Surface *surface = world.movie().render();
					const Common::Rect bar = world.movie().controllerRect();

					// The slider of the volume lies over the picture here; the original shows it in
					// a window of its own
					Graphics::ManagedSurface shown(surface->w, surface->h, surface->format);
					shown.blitFrom(*surface);
					world.controller().drawBarOnly(shown);
					output += Common::String::format("frame %s size=%dx%d barTop=%d bar=%s\n", label.c_str(), surface->w, surface->h, bar.top,
						barDigest(shown.rawSurface(), bar).c_str());
					output += stateLine(world, label.c_str());
				}
			}

			world.mouse(Common::EVENT_LBUTTONUP, lastX, lastY);
			output += Common::String::format("click %s at %d,%d mods=0x%x -> %d\n", tag, x, y, modifiers, (int)result);
		}
	}

	return output;
}

} // End of namespace QuickTimeModernControllerEventsTest

class QuickTimeModernControllerEventsTestSuite : public CxxTest::TestSuite {
	// The movie that a script is played on: its first line says "# movie width height duration
	// sound"
	struct Movie {
		int width, height, duration, sound;
	};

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
				report += "    original: " + lineA + "\n    port:     " + lineB + "\n";
				shown++;
			}

			a = endA < a.size() ? Common::String(a.c_str() + endA + 1) : Common::String();
			b = endB < b.size() ? Common::String(b.c_str() + endB + 1) : Common::String();
		}

		return report;
	}

	void compare(const char *script, QuickTime::Version version, int release, int depth, QuickTime::ResourcePack *pack, const Common::String &folder,
		Common::String &report, uint &compared, uint &equal) {
		const Common::String scriptText = readText(folder + "/events/" + script + ".txt");
		const Common::String expected = readText(Common::String::format("%s/events/%s_%d_%d.out", folder.c_str(), script, release, depth));
		Movie movie = {160, 120, 1200, 0};
		if (scriptText.empty() || expected.empty() ||
			sscanf(scriptText.c_str(), "# movie %d %d %d %d", &movie.width, &movie.height, &movie.duration, &movie.sound) != 4)
			return;

		QuickTimeModernControllerTest::ControllerWorld world(version, movie.width, movie.height, movie.duration, movie.sound != 0, depth == 16 ? 15 : 32,
			pack, 255);
		TS_ASSERT(world.opened());
		if (!world.opened())
			return;

		const Common::String got = QuickTimeModernControllerEventsTest::play(world, scriptText);
		compared++;
		if (got == expected) {
			equal++;
		} else {
			report += Common::String::format("  %s, release %d, display %d:\n%s", script, release, depth, firstDifferences(expected, got).c_str());
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_a_movie_that_stands_is_scrubbed_from_the_first_task_of_a_held_thumb() {
		QuickTimeModernControllerTest::ControllerWorld world;
		QuickTimeModern::ModernMovie &movie = world.movie();
		const Common::Rect thumb = world.controller().bar().thumbRect(world.controller().layout(), 0, movie.duration());
		const Common::Point where(thumb.left + thumb.width() / 2, thumb.top + thumb.height() / 2);

		QuickTimeModern::ControllerEvent press;
		press.where = where;
		press.modifiers = 0;
		world.controller().doAction(QuickTimeModern::kActionMouseDown, &press);
		TS_ASSERT(!(movie.playHints() & QuickTimeModern::kHintScrubMode));

		world.controller().idle();
		TS_ASSERT(movie.playHints() & QuickTimeModern::kHintScrubMode);

		world.mouse(Common::EVENT_LBUTTONUP, where.x, where.y);
		TS_ASSERT(!(movie.playHints() & QuickTimeModern::kHintScrubMode));
	}

	void test_a_thumb_that_is_let_go_at_once_does_not_scrub_a_movie_that_stands() {
		QuickTimeModernControllerTest::ControllerWorld world;
		QuickTimeModern::ModernMovie &movie = world.movie();
		const Common::Rect thumb = world.controller().bar().thumbRect(world.controller().layout(), 0, movie.duration());
		const Common::Point where(thumb.left + thumb.width() / 2, thumb.top + thumb.height() / 2);

		QuickTimeModern::ControllerEvent press;
		press.where = where;
		press.modifiers = 0;
		world.controller().doAction(QuickTimeModern::kActionMouseDown, &press);
		world.mouse(Common::EVENT_LBUTTONUP, where.x, where.y);
		world.controller().idle();

		TS_ASSERT(!(movie.playHints() & QuickTimeModern::kHintScrubMode));
	}

	void test_the_mouse_moves_the_movie_and_draws_the_bar_as_the_original_controller_does() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = folder.empty() ? nullptr : QuickTimeModernControllerEventsTest::openPack();
		if (!pack)
			return;

		static const struct {
			QuickTime::Version version;
			int release;
		} releases[] = {{QuickTime::kVersion3_0, 300}, {QuickTime::kVersion4_12, 412}, {QuickTime::kVersion5_02, 502}};
		static const char *const scripts[] = {"scrub", "steps", "volume"};

		Common::String report;
		uint compared = 0, equal = 0;
		for (uint r = 0; r < ARRAYSIZE(releases); r++) {
			for (uint s = 0; s < ARRAYSIZE(scripts); s++) {
				compare(scripts[s], releases[r].version, releases[r].release, 32, pack, folder, report, compared, equal);
				compare(scripts[s], releases[r].version, releases[r].release, 16, pack, folder, report, compared, equal);
			}
		}

		delete pack;
		TSM_ASSERT(Common::String::format("%u scripts played, %u equal:\n%s", compared, equal, report.c_str()).c_str(), compared > 0 && equal == compared);
	}
};

#endif
