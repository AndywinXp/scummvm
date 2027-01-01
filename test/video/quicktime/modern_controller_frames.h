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

#ifndef TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_FRAMES_H
#define TEST_VIDEO_QUICKTIME_MODERN_CONTROLLER_FRAMES_H

#define FORBIDDEN_SYMBOL_EXCEPTION_getenv

#include <cxxtest/TestSuite.h>

#include "common/fs.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "test/system/null_osystem.h"

#include "test/video/quicktime/atoms_files.h"
#include "video/quicktime/display.h"
#include "video/quicktime/modern/controller_bar.h"
#include "video/quicktime/resources.h"

// The bar of the standard controller against the bar that the original QuickTime engine draws for
// the same movie: the md5 of the 16 rows of the bar of a picture of 32 or 16 bits (bar_300.tsv,
// bar_412.tsv and bar_502.tsv in QUICKTIME_CONTROLLER_REFERENCE, one line for each movie, depth and
// state of the controller). The resource pack is dists/engine-data/quicktime.dat or the file that
// QUICKTIME_RESOURCE_PACK names. The tests pass at once when the folder or the pack is not there.

#undef getenv

namespace QuickTimeModernControllerFramesTest {

static QuickTime::ResourcePack *openPack() {
#if NULL_OSYSTEM_IS_AVAILABLE
	const Common::String name = QuickTimeAtomsFiles::environmentValue("QUICKTIME_RESOURCE_PACK");
	Common::FSNode node(Common::Path(name.empty() ? Common::String("dists/engine-data/quicktime.dat") : name));
	Common::SeekableReadStream *stream = node.createReadStream();
	if (!stream)
		return nullptr;

	QuickTime::ResourcePack *pack = QuickTime::ResourcePack::open(*stream);
	delete stream;
	return pack;
#else
	return nullptr;
#endif
}

// The md5 of the red, green and blue bytes of the rows of a picture; a 16 bit pixel is expanded as
// the pictures of the original are
static Common::String digest(const Graphics::ManagedSurface &surface) {
	Common::Array<byte> rgb;
	for (int y = 0; y < surface.h; y++) {
		for (int x = 0; x < surface.w; x++) {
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

} // End of namespace QuickTimeModernControllerFramesTest

class QuickTimeModernControllerFramesTestSuite : public CxxTest::TestSuite {
	// What a line of the list says: the movie, the display, the state of the controller and the md5
	// that the original gave
	struct Row {
		char movie[256];
		int depth;
		char tag[64];
		int width, height, sound, duration, movieTime, volume, pressed;
		char md5[64];
	};

	// The parts that the original drew again after the whole bar was drawn: the references move the
	// thumb and change the volume. The rows with a button held down are not here, they come with
	// the events that hold the button (the world test in modern_controller_events.h).
	static bool redrawnBefore(const char *tagName, bool moveRedrawsTrack, QuickTimeModern::ControllerRedrawList &list) {
		const Common::String tag(tagName);
		if (tag == "init")
			return true;

		if (moveRedrawsTrack)
			list.add(QuickTimeModern::kElementTrack);

		if (tag.hasPrefix("vol"))
			list.add(QuickTimeModern::kElementSpeaker);

		return tag == "mid" || tag == "end" || tag.hasPrefix("vol");
	}

	static bool parse(const Common::String &line, Row &row) {
		return sscanf(line.c_str(), "%255[^\t]\t%d\t%63[^\t]\t%d\t%d\t%d\t%d\t%d\t%d\t%d\t%63s", row.movie, &row.depth, row.tag, &row.width, &row.height,
			&row.sound, &row.duration, &row.movieTime, &row.volume, &row.pressed, row.md5) == 11;
	}

	void compareRelease(const char *file, QuickTime::Version version, QuickTime::ResourcePack *pack, const Common::String &folder, Common::String &report,
		uint &compared, uint &equal) {
		Common::Array<byte> bytes;
		if (!QuickTimeAtomsFiles::readWholeFile(folder + "/" + file, bytes))
			return;

		QuickTimeModern::ControllerBar bar(version, pack);
		Common::String text((const char *)bytes.data(), bytes.size());

		while (!text.empty()) {
			uint end = 0;
			while (end < text.size() && text[end] != '\n')
				end++;

			const Common::String line = text.substr(0, end);
			text = end < text.size() ? Common::String(text.c_str() + end + 1) : Common::String();

			Row row;
			if (line.empty() || line[0] == '#' || !parse(line, row))
				continue;

			// The bar is as wide as the movie; a movie that shows nothing has the bar of a standard
			// width
			const int width = row.width > 0 ? row.width : 160;
			QuickTime::DisplayModel display = QuickTime::DisplayModel::forDepth(row.depth == 16 ? 15 : row.depth);
			Graphics::ManagedSurface surface(width, QuickTimeModern::kControllerBarHeight, display.format);
			surface.fillRect(Common::Rect(width, QuickTimeModern::kControllerBarHeight), 0);

			QuickTimeModern::ControllerLayout layout;
			const Common::Rect barRect(0, 0, width, QuickTimeModern::kControllerBarHeight);
			if (version >= QuickTime::kVersion5_02)
				layout.placeSlots(barRect, 1, row.sound != 0, false);
			else
				layout.place(barRect, 1, row.sound != 0, false);

			QuickTimeModern::ControllerBarState state;
			state.hasSound = row.sound != 0;
			state.duration = row.duration;
			state.movieTime = row.movieTime;
			state.volume = (int16)row.volume;
			state.pressedElement = row.pressed;

			if (!redrawnBefore(row.tag, version >= QuickTime::kVersion4_12, state.redrawn))
				continue;
			bar.draw(surface, layout, state);

			compared++;
			if (QuickTimeModernControllerFramesTest::digest(surface) == row.md5) {
				equal++;
			} else {
				report += Common::String::format("  %s %s release %d depth %d: another bar\n", row.movie, row.tag, (int)version, row.depth);
			}
		}
	}

public:
	void setUp() {
		Common::install_null_g_system();
	}

	void tearDown() {
		Common::uninstall_null_g_system();
	}

	void test_the_bar_of_the_30_release_is_the_bar_that_the_original_draws() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = QuickTimeModernControllerFramesTest::openPack();
		if (folder.empty() || !pack) {
			delete pack;
			return;
		}

		Common::String report;
		uint compared = 0, equal = 0;
		compareRelease("bar_300.tsv", QuickTime::kVersion3_0, pack, folder, report, compared, equal);
		delete pack;

		TSM_ASSERT_EQUALS(Common::String::format("%u bars compared, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal, compared);
	}

	void test_the_bar_of_the_412_release_is_the_bar_that_the_original_draws() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = QuickTimeModernControllerFramesTest::openPack();
		if (folder.empty() || !pack) {
			delete pack;
			return;
		}

		Common::String report;
		uint compared = 0, equal = 0;
		compareRelease("bar_412.tsv", QuickTime::kVersion4_12, pack, folder, report, compared, equal);
		delete pack;

		TSM_ASSERT_EQUALS(Common::String::format("%u bars compared, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal, compared);
	}

	void test_the_bar_of_the_502_release_is_the_bar_that_the_original_draws() {
		const Common::String folder = QuickTimeAtomsFiles::environmentValue("QUICKTIME_CONTROLLER_REFERENCE");
		QuickTime::ResourcePack *pack = QuickTimeModernControllerFramesTest::openPack();
		if (folder.empty() || !pack) {
			delete pack;
			return;
		}

		Common::String report;
		uint compared = 0, equal = 0;
		compareRelease("bar_502.tsv", QuickTime::kVersion5_02, pack, folder, report, compared, equal);
		delete pack;

		TSM_ASSERT_EQUALS(Common::String::format("%u bars compared, %u equal:\n%s", compared, equal, report.c_str()).c_str(), equal, compared);
	}
};

#endif
