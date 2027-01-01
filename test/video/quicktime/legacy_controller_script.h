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

#ifndef TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_SCRIPT_H
#define TEST_VIDEO_QUICKTIME_LEGACY_CONTROLLER_SCRIPT_H

// What the tests of the standard controller of the legacy releases share: a movie of the corpus
// with its controller shown, and a player of scripts. A script is a list of lines (draw, idle,
// goto, act, key, click with the path of the pointer...) that was played on the original QuickTime
// engine and on the library; the original answered with the lines that the tests keep.

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include "common/algorithm.h"
#include "common/array.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/str.h"

#include "test/video/quicktime/atoms_files.h"
#include "test/video/quicktime/legacy_movie_fakes.h"
#include "video/quicktime/legacy/controller.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"
#include "video/quicktime/resources.h"

#undef getenv

namespace QuickTimeLegacyControllerScript {

/**
 * The pictures of the controller: the resource pack that the tests read, or nothing when it is not
 * there.
 */
inline QuickTime::ResourcePack *openPack() {
	const Common::String name = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");
	Common::FSNode node(Common::Path(name.empty() ? Common::String("dists/engine-data/quicktime.dat") : name));
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return nullptr;

	QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(*stream);
	delete stream;
	return pack;
}

/**
 * A movie of the corpus in the runtime of a release, with its controller shown, the grow box, the
 * keys off, the controller active.
 */
class World {
public:
	World(QuickTime::Version version, uint depth, QuickTime::ResourcePack *pack) : _runtime(nullptr), _movie(nullptr) {
		_options.timeSource = &_clock;
		_options.dropLateFrames = false;
		_options.display = QuickTime::DisplayModel::forDepth(depth);
		_options.resources = pack;
		_runtime = static_cast<QuickTimeLegacy::LegacyRuntime *>(QuickTime::Runtime::create(version, _options));
	}

	~World() { delete _runtime; }

	bool open(const Common::String &path) {
		Common::FSNode node{Common::Path(path)};
		Common::SeekableReadStream *stream = node.createReadStream();
		if (!stream)
			return false;

		_movie = static_cast<QuickTimeLegacy::LegacyMovie *>(_runtime->openMovie(stream, DisposeAfterUse::YES));
		if (!_movie)
			return false;

		// What a player does with a controller of the original engine
		_movie->setControllerVisible(true);
		Common::Rect growBox(0, 0, 1024, 768);
		controller().doAction(QuickTimeLegacy::kActionSetGrowBoxBounds, &growBox);
		controller().doAction(QuickTimeLegacy::kActionPlay, (intptr)0);
		controller().activate(true);
		controller().setVisible(true);
		_movie->setActive(true);
		controller().doAction(QuickTimeLegacy::kActionSetKeysEnabled, (intptr)0);
		return true;
	}

	QuickTimeLegacy::LegacyMovie &movie() { return *_movie; }
	QuickTimeLegacy::StandardController &controller() { return *_movie->controller(); }
	const QuickTime::DisplayModel &display() const { return _options.display; }
	QuickTimeLegacyTest::ManualClock &manualClock() { return _clock; }

private:
	QuickTimeLegacyTest::ManualClock _clock;
	QuickTime::Options _options;
	QuickTimeLegacy::LegacyRuntime *_runtime;
	QuickTimeLegacy::LegacyMovie *_movie;
};

inline Common::String digestOf(const Graphics::Surface &surface, const Common::Rect &area) {
	Common::Array<byte> rgb;
	for (int y = area.top; y < area.bottom && y < surface.h; y++) {
		for (int x = area.left; x < area.right && x < surface.w; x++) {
			uint32 pixel = 0;
			if (surface.format.bytesPerPixel == 4)
				pixel = *(const uint32 *)surface.getBasePtr(x, y);
			else if (surface.format.bytesPerPixel == 2)
				pixel = *(const uint16 *)surface.getBasePtr(x, y);
			else
				pixel = *(const byte *)surface.getBasePtr(x, y);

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

inline Common::String frameLine(World &world, const char *tag) {
	const Graphics::Surface *surface = world.movie().render();
	const Common::Rect bar = world.movie().controllerRect();

	// The slider of the volume lies over the picture here; the original shows it in a window of its
	// own
	Graphics::ManagedSurface shown(surface->w, surface->h, surface->format);
	shown.blitFrom(*surface);
	world.controller().drawBarOnly(shown, world.display());
	return Common::String::format("frame %s size=%dx%d barTop=%d bar=%s\n", tag, surface->w, surface->h, bar.top, digestOf(shown.rawSurface(), bar).c_str());
}

inline Common::String logLine(World &world, const char *tag, bool maskTime) {
	QuickTimeLegacy::LegacyMovie &movie = world.movie();
	QuickTimeLegacy::StandardController &controller = world.controller();
	const Common::Rect bounds = controller.controllerBounds();
	uint32 flags = 0;
	controller.doAction(QuickTimeLegacy::kActionGetFlags, &flags);
	int16 volume = 0;
	controller.doAction(QuickTimeLegacy::kActionGetVolume, &volume);
	const Common::String time = maskTime ? Common::String("*") : Common::String::format("%d", (int)movie.getCurrentTime());
	return Common::String::format("log %s time=%s rate=%d volume=%d bounds=%d,%d,%d,%d info=0x%x ctlflags=0x%x\n", tag, time.c_str(), (int)movie.rate(),
		(int)volume, bounds.left, bounds.top, bounds.right, bounds.bottom, controller.info(), flags);
}

inline Common::String firstWord(const Common::String &line, Common::String &rest) {
	uint start = 0;
	while (start < line.size() && line[start] == ' ')
		start++;

	uint end = start;
	while (end < line.size() && line[end] != ' ')
		end++;

	uint next = end;
	while (next < line.size() && line[next] == ' ')
		next++;

	rest = Common::String(line.c_str() + next);
	return line.substr(start, end - start);
}

/**
 * Play the lines of a script and answer the lines that the original prints for them.
 *
 * @param maskTime  Leave the time out of the state lines: the original runs in real time, so the
 *                  time of a movie that plays is not the same twice.
 */
inline Common::String play(World &world, const Common::String &script, bool maskTime) {
	// The original's window of the slider is the one that its volumes belong to
	world.movie().setPopupInSurface(false);
	Common::String output;
	QuickTimeLegacy::StandardController &controller = world.controller();
	QuickTimeLegacy::LegacyMovie &movie = world.movie();
	uint32 modifiers = 0;
	Common::String text = script;

	while (!text.empty()) {
		uint end = 0;
		while (end < text.size() && text[end] != '\n')
			end++;

		const Common::String line = text.substr(0, end);
		text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();

		Common::String rest;
		const Common::String name = firstWord(line, rest);
		if (name.empty() || name[0] == '#')
			continue;

		if (name == "draw") {
			movie.render();
		} else if (name == "idle") {
			int count = atoi(rest.c_str());
			for (int i = 0; i < MAX(count, 1); i++)
				controller.idle();
		} else if (name == "sleep") {
			world.manualClock().advance((uint32)atoi(rest.c_str()));
		} else if (name == "mods") {
			int shift = 0, control = 0;
			sscanf(rest.c_str(), "%d %d", &shift, &control);
			modifiers = (shift ? Common::KBD_SHIFT : 0) | (control ? Common::KBD_CTRL : 0);
			controller.setModifiers(modifiers);
		} else if (name == "goto") {
			QuickTimeLegacy::ControllerTime target((uint32)atoi(rest.c_str()), movie.timeScale());
			output += Common::String::format("goto %s -> %d\n", rest.c_str(), (int)controller.doAction(QuickTimeLegacy::kActionGoToTime, &target));
		} else if (name == "log") {
			output += logLine(world, rest.c_str(), maskTime);
		} else if (name == "logm") {
			output += logLine(world, rest.c_str(), true);
		} else if (name == "snap") {
			output += frameLine(world, rest.c_str());
			output += logLine(world, rest.c_str(), maskTime);
		} else if (name == "frame") {
			output += frameLine(world, rest.c_str());
		} else if (name == "visible") {
			movie.setControllerVisible(atoi(rest.c_str()) != 0);
			output += Common::String::format("visible %d\n", atoi(rest.c_str()));
		} else if (name == "activate") {
			output += Common::String::format("activate %d -> %d\n", atoi(rest.c_str()), (int)controller.activate(atoi(rest.c_str()) != 0));
		} else if (name == "bounds") {
			const Common::Rect bounds = controller.controllerBounds();
			output += Common::String::format("bounds %d,%d,%d,%d -> 0\n", bounds.left, bounds.top, bounds.right, bounds.bottom);
		} else if (name == "setbounds") {
			int left = 0, top = 0, right = 0, bottom = 0;
			sscanf(rest.c_str(), "%d %d %d %d", &left, &top, &right, &bottom);
			const QuickTime::ComponentResult result = controller.setControllerBounds(Common::Rect(left, top, right, bottom));
			output += Common::String::format("setbounds %d,%d,%d,%d -> %d\n", left, top, right, bottom, (int)result);
		} else if (name == "cando") {
			const int selector = atoi(rest.c_str());
			output += Common::String::format("cando %d -> %d\n", selector, controller.canDo((int16)selector) ? 1 : 0);
		} else if (name == "call") {
			const int selector = atoi(rest.c_str());
			output += Common::String::format("call %d -> 0x%x\n", selector, (unsigned)controller.dispatch(nullptr, (int16)selector, nullptr));
		} else if (name == "act") {
			int action = 0, length = 0;
			char kind[8] = "";
			if (sscanf(rest.c_str(), "%d %7s%n", &action, kind, &length) < 1)
				continue;

			const char *argument = rest.c_str() + length;
			const Common::String type(kind);
			QuickTime::ComponentResult result = 0;
			if (type == "t") {
				long long value = 0;
				int scale = movie.timeScale();
				sscanf(argument, "%lld %d", &value, &scale);
				QuickTimeLegacy::ControllerTime record((uint32)value, scale);
				result = controller.doAction((int16)action, &record);
			} else if (type == "r") {
				int left = 0, top = 0, right = 0, bottom = 0;
				sscanf(argument, "%d %d %d %d", &left, &top, &right, &bottom);
				Common::Rect rect(left, top, right, bottom);
				result = controller.doAction((int16)action, &rect);
			} else if (type == "o") {
				int size = MIN(atoi(argument), 256);
				byte buffer[256];
				memset(buffer, 0xAA, sizeof(buffer));
				Common::Rect rect((int16)0xAAAA, (int16)0xAAAA, (int16)0xAAAA, (int16)0xAAAA);
				if (action == QuickTimeLegacy::kActionGetTimeSliderRect) {
					result = controller.doAction((int16)action, &rect);
					WRITE_LE_UINT16(buffer, (uint16)rect.left);
					WRITE_LE_UINT16(buffer + 2, (uint16)rect.top);
					WRITE_LE_UINT16(buffer + 4, (uint16)rect.right);
					WRITE_LE_UINT16(buffer + 6, (uint16)rect.bottom);
				} else {
					result = controller.doAction((int16)action, buffer);
				}

				output += Common::String::format("act %d out:", action);
				for (int i = 0; i < size; i++)
					output += Common::String::format(" %02x", buffer[i]);

				output += "\n";
			} else {
				result = controller.doAction((int16)action, (intptr)strtoll(argument, nullptr, 0));
			}

			output += Common::String::format("act %d %s %s -> %d\n", action, kind, argument, (int)result);
		} else if (name == "key") {
			int key = 0, flags = 0;
			sscanf(rest.c_str(), "%i %i", &key, &flags);
			const QuickTime::ComponentResult result = controller.key((uint16)key, (int32)flags);
			output += Common::String::format("key 0x%x mods=0x%x -> %d\n", key, flags, (int)result);
		} else if (name == "msg") {
			unsigned message = 0, wParam = 0, lParam = 0;
			sscanf(rest.c_str(), "%i %i %i", &message, &wParam, &lParam);
			if (message >= 0xC000u)
				message = QuickTimeLegacy::StandardController::kPlayerMessageIdle;

			const QuickTime::ComponentResult result = controller.isPlayerMessage(message, wParam, lParam);
			output += Common::String::format("msg 0x%x 0x%x 0x%x -> %d\n", message, wParam, lParam, (int)result);
		} else if (name == "mcclick") {
			int x = 0, y = 0, flags = 0;
			unsigned when = 0;
			sscanf(rest.c_str(), "%d %d %i %u", &x, &y, &flags, &when);
			const QuickTime::ComponentResult result = controller.click(Common::Point(x, y), when, (uint16)flags);
			// The original answers a number for a selector that the release does not have; any
			// error is the same here
			const Common::String answer = result < 0 ? Common::String("ERR") : Common::String::format("%d", (int)result);
			output += Common::String::format("mcclick %d,%d mods=0x%x -> %s\n", x, y, flags, answer.c_str());
		} else if (name == "click") {
			char tag[64] = "";
			int x = 0, y = 0, flags = 0, length = 0;
			if (sscanf(rest.c_str(), "%63s %d %d %i%n", tag, &x, &y, &flags, &length) < 4)
				continue;

			const uint32 keys = ((flags & 4) ? Common::KBD_SHIFT : 0) | ((flags & 8) ? Common::KBD_CTRL : 0) | modifiers;
			Common::Event press;
			press.type = Common::EVENT_LBUTTONDOWN;
			press.mouse = Common::Point(x, y);
			press.kbd.flags = (byte)keys;
			movie.handleEvent(press);

			// The points that follow are the polls of the pointer: "@" takes a snapshot, "^n:" lets
			// the message loop turn n times first
			const char *path = rest.c_str() + length;
			int poll = 0, lastX = x, lastY = y;
			while (*path) {
				while (*path == ' ')
					path++;

				if (!*path)
					break;

				int turns = 0;
				if (*path == '^') {
					turns = atoi(path + 1);
					while (*path && *path != ':')
						path++;

					if (*path == ':')
						path++;
				}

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
				for (int i = 0; i < turns; i++) {
					world.manualClock().advance(100);
					controller.idle();
				}

				Common::Event move;
				move.type = Common::EVENT_MOUSEMOVE;
				move.mouse = Common::Point(px, py);
				move.kbd.flags = (byte)keys;
				movie.handleEvent(move);
				if (snapshot) {
					const Common::String label = Common::String::format("%s@%d", tag, poll);
					output += frameLine(world, label.c_str());
					output += logLine(world, label.c_str(), maskTime);
				}
			}

			Common::Event release;
			release.type = Common::EVENT_LBUTTONUP;
			release.mouse = Common::Point(lastX, lastY);
			release.kbd.flags = (byte)keys;
			movie.handleEvent(release);
			output += Common::String::format("click %s at %d,%d mods=0x%x -> 0\n", tag, x, y, flags);
		}
	}

	return output;
}

inline Common::String readText(const Common::String &path) {
	Common::Array<byte> bytes;
	if (!QuickTimeAtomsFiles::readWholeFile(path, bytes))
		return Common::String();

	return Common::String((const char *)bytes.data(), bytes.size());
}

inline Common::String firstDifferences(const Common::String &expected, const Common::String &got) {
	Common::String report;
	Common::String a = expected, b = got;
	uint shown = 0;

	while ((!a.empty() || !b.empty()) && shown < 3) {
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

// The scripts of a folder of reference files that belong to the families, played on the movies of
// the corpus. A reference file is the file
// expected/<script>.<movie letter>.<release>.<display depth>.out; its first line says
// "# movie <path> masktime=<0 or 1>" and the rest is what the original printed for the script in
// suite/<script>.txt.
inline void compareReferences(const Common::String &folder, const char *const *families, uint familyCount, QuickTime::ResourcePack *pack,
	uint &compared, uint &equal, Common::String &report) {
	const Common::String corpus = QuickTimeAtomsFiles::corpusFolder();
	Common::FSNode expectedFolder = Common::FSNode(Common::Path(folder + "/expected"));
	Common::FSList children;
	if (corpus.empty() || !expectedFolder.getChildren(children, Common::FSNode::kListFilesOnly))
		return;

	Common::Array<Common::String> names;
	for (uint i = 0; i < children.size(); i++)
		names.push_back(children[i].getName());
	Common::sort(names.begin(), names.end());

	for (uint i = 0; i < names.size(); i++) {
		const Common::String &name = names[i];
		bool wanted = false;
		for (uint f = 0; f < familyCount && !wanted; f++)
			wanted = name.hasPrefix(Common::String(families[f]) + "_");

		if (!wanted)
			continue;

		char script[64] = "";
		char letter[8] = "";
		int release = 0, depth = 0;
		Common::String dotted = name;
		for (uint c = 0; c < dotted.size(); c++) {
			if (dotted[c] == '.')
				dotted.setChar(' ', c);
		}

		if (sscanf(dotted.c_str(), "%63s %7s %d %d", script, letter, &release, &depth) != 4)
			continue;

		const Common::String reference = readText(folder + "/expected/" + name);
		const Common::String scriptText = readText(folder + "/suite/" + script + ".txt");
		char movie[256] = "";
		int mask = 0;
		const uint headerEnd = reference.find('\n');
		if (reference.empty() || scriptText.empty() || headerEnd == Common::String::npos || sscanf(reference.c_str(), "# movie %255s masktime=%d", movie, &mask) != 2)
			continue;

		QuickTime::Version version = QuickTime::kVersion2_12;
		if (release == 1)
			version = QuickTime::kVersion1_1;
		else if (release == 2)
			version = QuickTime::kVersion2_01;

		World world(version, depth == 16 ? 15 : 32, pack);
		if (!world.open(corpus + "/" + movie)) {
			report += Common::String::format("  %s: the movie %s did not open\n", name.c_str(), movie);
			continue;
		}

		const Common::String expected = reference.substr(headerEnd + 1);
		const Common::String got = play(world, scriptText, mask != 0);
		compared++;
		if (got == expected)
			equal++;
		else
			report += Common::String::format("  %s:\n%s", name.c_str(), firstDifferences(expected, got).c_str());
	}
}

} // End of namespace QuickTimeLegacyControllerScript

#endif
