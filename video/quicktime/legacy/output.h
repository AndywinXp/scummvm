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

#ifndef VIDEO_QUICKTIME_LEGACY_OUTPUT_H
#define VIDEO_QUICKTIME_LEGACY_OUTPUT_H

#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/display.h"

namespace QuickTimeLegacy {

/**
 * The picture of a movie.
 *
 * One surface the size of the movie box, in the pixel format of the display
 * model, that the visual players draw into in the order of the update; the
 * palette of the indexed models; and what changed since the host last called
 * render().
 *
 * The coordinates of the methods are movie coordinates: the box has its own
 * origin, and the top left corner of the box is the first pixel of the surface.
 * The surface is the only place where the players draw, so a player writes
 * pixels there and reports the area with damage() (fill() and fillOutside()
 * report their own).
 *
 * The pixels hold, at the depths 1, 2, 4 and 8, the index in the palette; at 15
 * and 16 bits a word of the format of the model; at 24 bits three bytes red,
 * green and blue; at 32 bits a word 0xAARRGGBB.
 */
class MovieOutput {
public:
	explicit MovieOutput(const QuickTime::DisplayModel &display);

	/** Return the display model of the output, whose palette is palette(). */
	const QuickTime::DisplayModel &display() const { return _display; }

	/**
	 * Set the movie box and size the surface to it.
	 *
	 * The surface is a new one in display().frameFormat(): its content is the
	 * background and the whole box is damaged. A box that is empty, inverted or
	 * too large to allocate leaves the surface empty.
	 */
	void setBox(const Common::Rect &box);
	const Common::Rect &box() const { return _box; }
	Graphics::ManagedSurface &surface() { return _surface; }
	const Graphics::ManagedSurface &surface() const { return _surface; }

	/**
	 * Return the color behind the movie where no track draws, in the display
	 * format; it starts as white.
	 */
	uint32 background() const { return _background; }
	void setBackground(uint32 color) { _background = color; }

	/**
	 * Return the color of the display format that is nearest to an RGB color.
	 *
	 * For a direct model this is the pixel value of the color. For an indexed
	 * model it is the index of the entry of the palette that is nearest in
	 * squared distance (the lowest index of equal ones).
	 */
	uint32 colorOf(byte red, byte green, byte blue) const;

	/**
	 * Fill an area with a color, in the display format, and damage it.
	 *
	 * The area is clipped to the box.
	 */
	void fill(const Common::Rect &area, uint32 color);

	/**
	 * Fill with the background every pixel of the box that none of the
	 * rectangles covers, and damage what was filled.
	 *
	 * This is the part of UpdateMovie that clears the exposed part of the box.
	 *
	 * @param covered  The rectangles of the tracks, in movie coordinates.
	 */
	void fillOutside(const Common::Rect *covered, uint count);

	/**
	 * Mark an area as changed.
	 *
	 * needsRender() stays true until render() of the movie has handed the
	 * surface out. The area is clipped to the box; an area outside the box
	 * changes nothing.
	 */
	void damage(const Common::Rect &area);
	bool needsRender() const { return _damaged; }
	void clearDamage();

	/**
	 * Return the union of the damaged areas since the last clearDamage(), in
	 * movie coordinates.
	 */
	const Common::Rect &damagedArea() const { return _damagedArea; }

	/**
	 * Return the palette of the indexed models, 256 RGB triplets.
	 *
	 * Entries beyond the colors of the model are 0.
	 */
	const byte *palette() const { return _display.palette; }

	/**
	 * Replace entries of the palette.
	 *
	 * A palette that differs from the current one counts the seed up, sets
	 * paletteChanged() and damages the whole box, since the pixels of the
	 * surface are indexes; the video media compares seeds to know when a
	 * decoder must be set up again. A call that changes nothing, or any call at
	 * a direct depth, leaves everything as it was.
	 *
	 * The palette of display() changes with it: a FrameConverter built from
	 * display() has to be told with displayPaletteChanged().
	 *
	 * @param rgb    Red, green and blue bytes of @p count entries.
	 * @param start  The first entry to replace.
	 * @param count  The number of entries; clipped to the 256 of the palette.
	 */
	void setPalette(const byte *rgb, uint start, uint count);
	uint16 paletteSeed() const { return _paletteSeed; }
	bool paletteChanged() const { return _paletteChanged; }
	void clearPaletteChanged() { _paletteChanged = false; }

private:
	QuickTime::DisplayModel _display;
	Common::Rect _box;
	Graphics::ManagedSurface _surface;
	uint32 _background;
	bool _damaged;
	Common::Rect _damagedArea;
	uint16 _paletteSeed;
	bool _paletteChanged;

	void fillSpan(int x1, int x2, int y, uint32 color);
	void extendDamage(const Common::Rect &area);
};

} // End of namespace QuickTimeLegacy

#endif
