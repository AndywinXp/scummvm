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

#ifndef VIDEO_QUICKTIME_VR_BAR_ART_H
#define VIDEO_QUICKTIME_VR_BAR_ART_H

#include "video/quicktime/vr/bar.h"

/**
 * @file
 * The pictures of the bar. The three releases keep them in a sheet of cells, one
 * for each button in each state and a strip of background; the sheet is read
 * from the resource pack and the cells are copied to the places that the layout
 * gives them.
 */

namespace QuickTimeVr {

/**
 * Draws the bar from the sheet of its pictures.
 */
class BarArt {
public:
	/**
	 * @param resources  The resource pack with the sheet.
	 */
	BarArt(QuickTime::Version version, const QuickTime::ResourcePack &resources);
	~BarArt();

	/** Whether the sheet was found. */
	bool valid() const { return _sheet != nullptr; }

	/**
	 * Set the colours that the system gives its buttons, which the sheet of 3.0
	 * is drawn with; the other releases keep the colours of their sheet.
	 *
	 * @param face  The colour of the buttons, 0xRRGGBB.
	 * @param text  The colour of the text, 0xRRGGBB.
	 */
	void setSystemColors(uint32 face, uint32 text);

	/**
	 * Draw a bar.
	 *
	 * @param surface  The picture to draw into; it needs 16, 24 or 32 bits for a pixel, or a
	 *                 palette.
	 * @param area     Where the bar goes in it.
	 * @param rects    Where its parts go, from the corner of the bar.
	 */
	void draw(Graphics::ManagedSurface &surface, const Common::Rect &area, const BarRects &rects, const BarLook &look) const;

private:
	class Painter;

	void sheetColor(int x, int y, byte &red, byte &green, byte &blue) const;
	void copyCells(Painter &painter, const Common::Rect &source, int x, int y) const;
	void drawButton(Painter &painter, int part, const Common::Rect &rect, int state, int level, int width) const;
	void drawBackground(Painter &painter, const Common::Rect &rect, int width) const;
	void drawEdges(Painter &painter, const Common::Rect &rect, int width, int sheetRow) const;
	void drawText(Painter &painter, const Common::Rect &rect, const BarLook &look) const;

	QuickTime::BarLayout _layout;
	Graphics::Surface *_sheet;
	byte _palette[256 * 3];
};

} // End of namespace QuickTimeVr

#endif
