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

#include "video/quicktime/vr/bar_art.h"

#include "common/hashmap.h"
#include "common/util.h"
#include "graphics/font.h"
#include "graphics/fontman.h"

namespace QuickTimeVr {

namespace {

// The resource of the sheet of buttons: the picture with the id -19996 of the resource fork of the
// controller
const uint16 kSheetId = 45540;

struct SheetLayout {
	int cellWidth;         // the distance from the cell of a button to the next
	int firstCell;         // the cells that come before the cell of the first button
	int backgroundTop;     // the row of the strip of background
	int backgroundLeft;    // where the strip starts and ends
	int backgroundRight;
	int endWidth;          // the width of the end pieces of the strip
	int edgeColumn;        // the column that the controller copies to the edges of the bar, -1 for none
};

const SheetLayout kSheetLayouts[] = {
	{17, 0, 272, 0, 136, 4, -1},
	{16, 0, 224, 16, 128, 4, -1},
	{16, 3, 80, 0, 178, 1, 177}
};

const int kCellHeight = 16;

}

/**
 * Puts the pixels of the bar into a picture of any format. A picture with a
 * palette gets the colour of the palette that is nearest.
 */
class BarArt::Painter {
public:
	Painter(Graphics::ManagedSurface &surface, const Common::Rect &area) : _surface(surface), _area(area), _clip(area), _indexed(false) {
		_clip.clip(Common::Rect(surface.w, surface.h));

		if (surface.format.bytesPerPixel == 1 && surface.hasPalette()) {
			surface.grabPalette(_palette, 0, 256);
			_indexed = true;
		}
	}

	void put(int x, int y, byte red, byte green, byte blue) {
		const int surfaceX = _area.left + x;
		const int surfaceY = _area.top + y;

		if (x < 0 || y < 0 || !_clip.contains(surfaceX, surfaceY))
			return;

		const Graphics::PixelFormat &format = _surface.format;

		if (format.bytesPerPixel == 1) {
			if (_indexed)
				_surface.setPixel(surfaceX, surfaceY, nearest(red, green, blue));

			return;
		}

		_surface.setPixel(surfaceX, surfaceY, format.RGBToColor(red, green, blue));
	}

	bool paintable() const { return _surface.format.bytesPerPixel != 1 || _indexed; }

private:
	int nearest(byte red, byte green, byte blue) {
		const uint32 key = ((uint32)red << 16) | ((uint32)green << 8) | blue;

		if (_cache.contains(key))
			return _cache[key];

		int best = 0;
		int bestDistance = 0x7FFFFFFF;

		for (int i = 0; i < 256; i++) {
			const int dr = (int)_palette[i * 3] - red;
			const int dg = (int)_palette[i * 3 + 1] - green;
			const int db = (int)_palette[i * 3 + 2] - blue;
			const int distance = dr * dr + dg * dg + db * db;

			if (distance < bestDistance) {
				bestDistance = distance;
				best = i;
			}
		}

		_cache[key] = best;
		return best;
	}

	Graphics::ManagedSurface &_surface;
	Common::Rect _area;
	Common::Rect _clip;
	bool _indexed;
	byte _palette[256 * 3];
	Common::HashMap<uint32, int> _cache;
};

BarArt::BarArt(QuickTime::Version version, const QuickTime::ResourcePack &resources)
	: _layout(version >= QuickTime::kVersion5_02 ? QuickTime::kBarPicture :
			(version >= QuickTime::kVersion4_12 ? QuickTime::kBarGreyRound : QuickTime::kBarWhiteIcons)), _sheet(nullptr) {
	memset(_palette, 0, sizeof(_palette));

	Graphics::Surface *sheet = resources.loadSurface(version, "PICT", QuickTime::ResourcePack::kBitmap, kSheetId, _palette);

	// The sheet of the newest release has colours of its own; the others have a palette
	const int bytes = _layout == QuickTime::kBarPicture ? 4 : 1;

	if (sheet && sheet->format.bytesPerPixel == bytes) {
		_sheet = sheet;
	} else if (sheet) {
		sheet->free();
		delete sheet;
	}

	if (_sheet && _layout == QuickTime::kBarWhiteIcons)
		setSystemColors(0xC0C0C0, 0x000000);
}

BarArt::~BarArt() {
	if (_sheet) {
		_sheet->free();
		delete _sheet;
	}
}

// The sheet of the oldest release is drawn with a table of colours that the controller of the
// system makes: white, four tints of the colour of the buttons that end in it, ten shades that end
// in black, and the colour of the text. A colour has 16 bits there; the sheet keeps the high eight.
void BarArt::setSystemColors(uint32 face, uint32 text) {
	if (!_sheet || _layout != QuickTime::kBarWhiteIcons)
		return;

	_palette[0] = _palette[1] = _palette[2] = 0xFF;

	for (int channel = 0; channel < 3; channel++) {
		const int shift = 16 - 8 * channel;
		const int32 buttons = (int32)(((face >> shift) & 0xFF) * 257u);

		int32 tint = buttons + 3 * 0xFFFF;

		for (int entry = 1; entry <= 4; entry++) {
			_palette[entry * 3 + channel] = (byte)(((uint16)(tint >> 2)) >> 8);
			tint += buttons - 0xFFFF;
		}

		uint32 shade = 10u * (uint32)buttons;

		for (int entry = 5; entry <= 14; entry++) {
			_palette[entry * 3 + channel] = (byte)(((uint16)(shade / 11)) >> 8);
			shade -= (uint32)buttons;
		}

		_palette[15 * 3 + channel] = (byte)((text >> shift) & 0xFF);
	}
}

void BarArt::sheetColor(int x, int y, byte &red, byte &green, byte &blue) const {
	red = green = blue = 0;

	if (!_sheet || x < 0 || y < 0 || x >= _sheet->w || y >= _sheet->h)
		return;

	if (_sheet->format.bytesPerPixel == 1) {
		const byte index = *((const byte *)_sheet->getBasePtr(x, y));

		red = _palette[index * 3];
		green = _palette[index * 3 + 1];
		blue = _palette[index * 3 + 2];
		return;
	}

	uint8 alpha;

	_sheet->format.colorToARGB(*((const uint32 *)_sheet->getBasePtr(x, y)), alpha, red, green, blue);
}

void BarArt::copyCells(Painter &painter, const Common::Rect &source, int x, int y) const {
	for (int row = 0; row < source.height(); row++) {
		for (int column = 0; column < source.width(); column++) {
			byte red, green, blue;

			sheetColor(source.left + column, source.top + row, red, green, blue);
			painter.put(x + column, y + row, red, green, blue);
		}
	}
}

// The bar of 4.1.2 has a black line at each end, and the one of the newest release has the last
// column of the sheet there
void BarArt::drawEdges(Painter &painter, const Common::Rect &rect, int width, int sheetRow) const {
	const SheetLayout &sheet = kSheetLayouts[_layout];

	if (_layout == QuickTime::kBarWhiteIcons)
		return;

	for (int row = 0; row < rect.height(); row++) {
		byte red = 0;
		byte green = 0;
		byte blue = 0;

		if (sheet.edgeColumn >= 0)
			sheetColor(sheet.edgeColumn, sheetRow + row, red, green, blue);

		if (rect.left == 0)
			painter.put(rect.left, rect.top + row, red, green, blue);

		if (rect.right == width)
			painter.put(rect.right - 1, rect.top + row, red, green, blue);
	}
}

void BarArt::drawButton(Painter &painter, int part, const Common::Rect &rect, int state, int level, int width) const {
	const SheetLayout &sheet = kSheetLayouts[_layout];
	const bool volume = part == kBarVolume;
	int cell = part + sheet.firstCell;
	int row = state;

	// The speaker of the volume button is in more rows of the sheet, and in the newest release in
	// more columns
	if (_layout == QuickTime::kBarPicture)
		cell -= volume ? level : 0;
	else if (volume)
		row += 4 * level;

	const Common::Rect source(cell * sheet.cellWidth, row * kCellHeight, cell * sheet.cellWidth + rect.width(), row * kCellHeight + kCellHeight);

	copyCells(painter, source, rect.left, rect.top);
	drawEdges(painter, rect, width, row * kCellHeight);
}

void BarArt::drawBackground(Painter &painter, const Common::Rect &rect, int width) const {
	const SheetLayout &sheet = kSheetLayouts[_layout];
	const int pieceWidth = rect.width();
	const bool narrow = pieceWidth < 2 * sheet.endWidth;
	const Common::Rect leftEnd(sheet.backgroundLeft, sheet.backgroundTop, sheet.backgroundLeft + (narrow ? pieceWidth / 2 : sheet.endWidth),
		sheet.backgroundTop + kCellHeight);

	copyCells(painter, leftEnd, rect.left, rect.top);

	// The middle is the part of the strip between the ends, repeated; the last repeat is cut to
	// what is left
	const int middleLeft = sheet.backgroundLeft + sheet.endWidth;
	const int middleRight = sheet.backgroundRight - sheet.endWidth;
	const int middleWidth = middleRight - middleLeft;

	for (int x = rect.left + sheet.endWidth; x <= rect.right - sheet.endWidth && middleWidth > 0; x += middleWidth) {
		int copied = middleWidth;

		if (x + middleWidth > rect.right - sheet.endWidth)
			copied = rect.right - sheet.endWidth - x;

		copyCells(painter, Common::Rect(middleLeft, sheet.backgroundTop, middleLeft + copied, sheet.backgroundTop + kCellHeight), x, rect.top);
	}

	const int rightWidth = narrow ? pieceWidth - pieceWidth / 2 : sheet.endWidth;
	const Common::Rect rightEnd(sheet.backgroundRight - rightWidth, sheet.backgroundTop, sheet.backgroundRight, sheet.backgroundTop + kCellHeight);

	copyCells(painter, rightEnd, rect.right - rightWidth, rect.top);

	// At the ends of the bar the sheet gives the edge from its first rows
	drawEdges(painter, rect, width, 0);
}

void BarArt::drawText(Painter &painter, const Common::Rect &rect, const BarLook &look) const {
	if (look.text.empty())
		return;

	const Graphics::Font *font = FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);

	if (!font)
		return;

	// The text is drawn four pixels from the left of its place, with its baseline four from the
	// bottom, and is cut a little inside the place
	Common::Rect clip(rect.left + 2, rect.top + 1, rect.right - 2, rect.bottom - 1);

	clip.clip(Common::Rect(look.width, kBarHeight));

	if (clip.isEmpty())
		return;

	const int left = rect.left + 4 - clip.left;
	const int top = rect.bottom - 4 - font->getFontAscent() - clip.top;
	Graphics::Surface mask;

	mask.create(clip.width(), clip.height(), Graphics::PixelFormat::createFormatCLUT8());
	mask.fillRect(Common::Rect(mask.w, mask.h), 0);
	font->drawString(&mask, look.text, left, top, clip.width() - left, 1, Graphics::kTextAlignLeft, 0, false);

	// The colour of the text is the last entry of the table of colours, and a dimmed text is half
	// of it and half of a light grey
	byte color[3];

	for (int channel = 0; channel < 3; channel++) {
		if (_layout == QuickTime::kBarPicture)
			color[channel] = look.dimmed ? 0xB2 : 0;
		else if (look.dimmed)
			color[channel] = (byte)((_palette[15 * 3 + channel] >> 1) + (_palette[4 * 3 + channel] >> 1));
		else
			color[channel] = _palette[15 * 3 + channel];
	}

	for (int y = 0; y < mask.h; y++) {
		const byte *row = (const byte *)mask.getBasePtr(0, y);

		for (int x = 0; x < mask.w; x++) {
			if (row[x])
				painter.put(clip.left + x, clip.top + y, color[0], color[1], color[2]);
		}
	}

	mask.free();
}

void BarArt::draw(Graphics::ManagedSurface &surface, const Common::Rect &area, const BarRects &rects, const BarLook &look) const {
	if (!_sheet)
		return;

	Painter painter(surface, area);

	if (!painter.paintable())
		return;

	// The buttons are drawn one after the other, and each reaches one pixel into the next: the last
	// one drawn is on top
	for (int part = kBarVolume; part < kBarStatus; part++) {
		const Common::Rect &rect = rects.part[part];

		if (look.state[part] == 0 || rect.width() <= 0)
			continue;

		drawButton(painter, part, rect, look.state[part], part == kBarVolume ? look.volumeLevel : 0, look.width);
	}

	const Common::Rect &status = rects.part[kBarStatus];

	if (status.width() > 0) {
		drawBackground(painter, status, look.width);
		drawText(painter, status, look);
	}

	Common::Rect touched = area;

	touched.clip(Common::Rect(surface.w, surface.h));

	if (!touched.isEmpty())
		surface.addDirtyRect(touched);
}

} // End of namespace QuickTimeVr
