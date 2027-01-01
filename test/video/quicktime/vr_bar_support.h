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

#ifndef TEST_VIDEO_QUICKTIME_VR_BAR_SUPPORT_H
#define TEST_VIDEO_QUICKTIME_VR_BAR_SUPPORT_H

// What the tests of the bar, of the overlay and of the cursors share: a host that writes down what
// the bar asks of it, and a resource pack made in the test whose pictures have a different colour
// in every cell, so that a test can tell which cell was drawn where.

#include <cxxtest/TestSuite.h>

#include "common/array.h"
#include "common/md5.h"
#include "common/memstream.h"
#include "common/ptr.h"
#include "common/str.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/display.h"
#include "video/quicktime/resources.h"
#include "video/quicktime/vr/bar.h"

namespace QuickTimeVrBarTest {

// A host that keeps what the bar did to it in a log, and answers what the bar asks as the test set
// it
class FakeHost : public QuickTimeVr::BarHost {
public:
	FakeHost()
		: now(1000), modifierFlags(0), keys(false), sound(false), volumeValue(256), back(false), zoom(true), hotAvailable(true), hotShown(false),
		  translate(false), translateOn(false) {}

	uint32 ticks() const override { return now; }
	int modifiers() const override { return modifierFlags; }
	bool keysEnabled() const override { return keys; }
	bool hasSound() const override { return sound; }
	int volume() const override { return volumeValue; }

	void setVolume(int volume) override {
		volumeValue = volume;
		log += Common::String::format("volume %d;", volume);
	}

	bool canGoBack() const override { return back; }
	void goBack() override { log += "back;"; }
	bool canZoom() const override { return zoom; }

	void holdZoom(QuickTimeVr::BarZoom direction) override {
		static const char *const names[] = {"none", "in", "out"};

		log += Common::String::format("zoom %s;", names[direction]);
	}

	bool hotSpotsAvailable() const override { return hotAvailable; }
	bool hotSpotsShown() const override { return hotShown; }

	void showHotSpots(bool shown, bool always) override {
		hotShown = shown;
		log += Common::String::format("hot %s%s;", shown ? "on" : "off", shown && always ? " always" : "");
	}

	bool canTranslate() const override { return translate; }
	bool translating() const override { return translateOn; }

	void setTranslating(bool translating) override {
		translateOn = translating;
		log += translating ? "translate on;" : "translate off;";
	}

	void helpPressed() override { log += "help;"; }

	void sizeBoxDragged(const Common::Point &distance, int modifiers) override {
		log += Common::String::format("size %d,%d;", distance.x, distance.y);
	}

	void statusChanged(const Common::String &text) override { log += "status '" + text + "';"; }
	void showArrow() override { arrows++; }

	uint32 now;
	int modifierFlags;
	bool keys;
	bool sound;
	int volumeValue;
	bool back;
	bool zoom;
	bool hotAvailable;
	bool hotShown;
	bool translate;
	bool translateOn;
	int arrows = 0;
	Common::String log;
};

// The colour that a test gives the cell with an index: every index has its own
inline void cellColor(int index, byte &red, byte &green, byte &blue) {
	red = (byte)index;
	green = (byte)(255 - index);
	blue = (byte)((index * 37) & 255);
}

// The indexes of the colours of the strips of background of the sheets
enum {
	kBackgroundLeft = 200,
	kBackgroundMiddle = 201,
	kBackgroundRight = 202,
	kEdgeColumn = 203
};

/**
 * The index of the colour that the cell of a button has in the sheet of a
 * release: the first index of a cell plus the row of its state. The sheets of
 * the first two releases have a column of cells for each button with a row for
 * each state, and the newest has a cell for each button in the columns after
 * three that the speaker takes, with a row for each state.
 */
inline int cellIndex(QuickTime::BarLayout layout, int part, int row, int level) {
	if (layout == QuickTime::kBarPicture) {
		const int column = 3 + part - (part == QuickTimeVr::kBarVolume ? level : 0);

		return 16 + column * 5 + row;
	}

	return 16 + part * 16 + row + (part == QuickTimeVr::kBarVolume ? 4 * level : 0);
}

// The help texts that the test pack has: "Text <number>" for the plain ones and "Keys <number>" for
// the others
inline void helpData(bool withKeys, Common::Array<byte> &data) {
	data.clear();
	data.push_back(0);
	data.push_back(11);

	for (int i = 1; i <= 11; i++) {
		const Common::String text = Common::String::format(withKeys ? "Keys %d" : "Text %d", i);

		data.push_back((byte)text.size());

		for (uint j = 0; j < text.size(); j++)
			data.push_back((byte)text[j]);
	}
}

/**
 * A resource pack with the sheets of buttons of the three releases and the help
 * texts, made from cells that can be told apart.
 */
class TestPack {
public:
	/**
	 * @param sheets  Whether the pack has the sheets of buttons; without them the
	 *                texts and a cursor are its only resources.
	 */
	explicit TestPack(bool sheets = true) {
		QuickTime::ResourcePackWriter writer;

		if (sheets) {
			addSheet(writer, QuickTime::kVersion3_0, 136, 288, 17, 272, 0, 136, 4);
			addSheet(writer, QuickTime::kVersion4_12, 128, 256, 16, 224, 16, 128, 4);
			addNewestSheet(writer);
		}

		static const QuickTime::Version kReleases[3] = {QuickTime::kVersion3_0, QuickTime::kVersion4_12, QuickTime::kVersion5_02};

		for (int i = 0; i < 3; i++) {
			Common::Array<byte> help;
			Common::Array<byte> keys;

			helpData(false, help);
			helpData(true, keys);
			writer.addData(kReleases[i], "STR#", 45537, help.data(), help.size());
			writer.addData(kReleases[i], "STR#", 45538, keys.data(), keys.size());

			// The messages for a movie that cannot be shown
			Common::Array<byte> status;

			status.push_back(0);
			status.push_back(6);

			for (int j = 1; j <= 6; j++) {
				const Common::String text = Common::String::format("Status %d", j);

				status.push_back((byte)text.size());

				for (uint k = 0; k < text.size(); k++)
					status.push_back((byte)text[k]);
			}

			writer.addData(kReleases[i], "STR#", 45539, status.data(), status.size());
			addCursor(writer, kReleases[i]);
		}

		Common::MemoryWriteStreamDynamic out(DisposeAfterUse::YES);

		writer.write(out);
		_bytes.resize(out.size());
		memcpy(_bytes.data(), out.getData(), out.size());

		Common::MemoryReadStream stream(_bytes.data(), _bytes.size());

		_pack.reset(QuickTime::ResourcePack::open(stream));
	}

	const QuickTime::ResourcePack *pack() const { return _pack.get(); }
	QuickTime::ResourcePack *pack() { return _pack.get(); }

private:
	static void palette(byte *colors) {
		for (int i = 0; i < 256; i++)
			cellColor(i, colors[i * 3], colors[i * 3 + 1], colors[i * 3 + 2]);
	}

	// The cursor of the panorama, a small one with a hot spot in its middle
	static void addCursor(QuickTime::ResourcePackWriter &writer, QuickTime::Version release) {
		Graphics::Surface cursor;
		byte colors[4 * 3] = {0, 0, 0, 255, 255, 255, 255, 0, 255, 128, 128, 128};

		cursor.create(4, 4, Graphics::PixelFormat::createFormatCLUT8());
		cursor.fillRect(Common::Rect(4, 4), 1);

		QuickTime::ResourcePackImage image;

		image.surface = &cursor;
		image.storedDepth = 8;
		image.palette = colors;
		image.paletteCount = 4;
		image.hotX = 1;
		image.hotY = 2;
		TS_ASSERT(writer.addImage(release, "CURS", QuickTime::ResourcePack::kCursor, (uint16)-19000, image));
		cursor.free();
	}

	// The sheet of an older release: a cell of the size of a button for each button and state, and
	// the strip of the background
	void addSheet(QuickTime::ResourcePackWriter &writer, QuickTime::Version release, int width, int height, int cellWidth, int backgroundTop,
		int backgroundLeft, int backgroundRight, int end) {
		Graphics::Surface sheet;
		byte colors[256 * 3];

		palette(colors);
		sheet.create(width, height, Graphics::PixelFormat::createFormatCLUT8());
		sheet.fillRect(Common::Rect(width, height), 0);

		for (int part = 0; part < 8; part++) {
			for (int row = 0; row < 16; row++) {
				for (int y = 0; y < 16; y++) {
					for (int x = 0; x < cellWidth; x++)
						*((byte *)sheet.getBasePtr(part * cellWidth + x, row * 16 + y)) = (byte)(16 + part * 16 + row);
				}
			}
		}

		for (int y = 0; y < 16; y++) {
			for (int x = backgroundLeft; x < backgroundRight; x++) {
				byte index = kBackgroundMiddle;

				if (x < backgroundLeft + end)
					index = kBackgroundLeft;
				else if (x >= backgroundRight - end)
					index = kBackgroundRight;

				*((byte *)sheet.getBasePtr(x, backgroundTop + y)) = index;
			}
		}

		QuickTime::ResourcePackImage image;

		image.surface = &sheet;
		image.storedDepth = 8;
		image.palette = colors;
		image.paletteCount = 256;
		TS_ASSERT(writer.addImage(release, "PICT", QuickTime::ResourcePack::kBitmap, 45540, image));
		sheet.free();
	}

	// The sheet of the newest release has true colours: cells for the buttons from the fourth
	// column on, and the strip of the background in its last row
	void addNewestSheet(QuickTime::ResourcePackWriter &writer) {
		const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
		Graphics::Surface sheet;

		sheet.create(178, 96, format);

		for (int y = 0; y < 96; y++) {
			for (int x = 0; x < 178; x++) {
				int index = kEdgeColumn;

				if (y >= 80 && x == 0)
					index = kBackgroundLeft;
				else if (y >= 80 && x < 177)
					index = kBackgroundMiddle;
				else if (y >= 80)
					index = kBackgroundRight;
				else if (x < 176)
					index = 16 + (x / 16) * 5 + y / 16;

				byte red, green, blue;

				cellColor(index, red, green, blue);
				*((uint32 *)sheet.getBasePtr(x, y)) = format.ARGBToColor(255, red, green, blue);
			}
		}

		QuickTime::ResourcePackImage image;

		image.surface = &sheet;
		image.storedDepth = 32;
		TS_ASSERT(writer.addImage(QuickTime::kVersion5_02, "PICT", QuickTime::ResourcePack::kBitmap, 45540, image));
		sheet.free();
	}

	Common::Array<byte> _bytes;
	Common::ScopedPtr<QuickTime::ResourcePack> _pack;
};

// The colour of a pixel of a picture as the red, green and blue bytes that the original's pictures
// are compared as
inline void pixelRgb(const Graphics::ManagedSurface &surface, int x, int y, byte &red, byte &green, byte &blue) {
	const uint32 value = surface.format.bytesPerPixel == 2 ? *((const uint16 *)surface.getBasePtr(x, y)) : *((const uint32 *)surface.getBasePtr(x, y));

	surface.format.colorToRGB(value, red, green, blue);
}

/**
 * The hash of the red, green and blue bytes of some rows of a picture, row after
 * row. A picture of 15 bits has its values of 5 bits scaled to 8 bits as
 * value * 255 / 31, which is how the pictures of the original were hashed.
 */
inline Common::String hashOfRows(const Graphics::ManagedSurface &surface, int top, int bottom, int width, int bits) {
	Common::Array<byte> rgb;

	for (int y = top; y < bottom; y++) {
		for (int x = 0; x < width; x++) {
			if (bits == 15) {
				const uint16 value = *((const uint16 *)surface.getBasePtr(x, y));

				rgb.push_back((byte)(((value >> 10) & 31) * 255 / 31));
				rgb.push_back((byte)(((value >> 5) & 31) * 255 / 31));
				rgb.push_back((byte)((value & 31) * 255 / 31));
			} else {
				byte red, green, blue;

				pixelRgb(surface, x, y, red, green, blue);
				rgb.push_back(red);
				rgb.push_back(green);
				rgb.push_back(blue);
			}
		}
	}

	Common::MemoryReadStream stream(rgb.data(), rgb.size());

	return Common::computeStreamMD5AsString(stream);
}

} // End of namespace QuickTimeVrBarTest

#endif
