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

#ifndef VIDEO_QUICKTIME_VR_OVERLAY_H
#define VIDEO_QUICKTIME_VR_OVERLAY_H

#include "common/array.h"
#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/common/region.h"
#include "video/quicktime/types.h"

/**
 * @file
 * The display of the hot spots on the view, which the bar asks for with its
 * button: every hot spot that answers the pointer is tinted blue, framed in white
 * and in black inside the white, so that the user sees where to click.
 */

namespace QuickTimeVr {

/**
 * Which hot spot is at every pixel of the picture of a view: its id, or 0 for
 * none. The pixels of a row follow each other in a block of memory with some
 * bytes at the end of the row, as the original kept them.
 */
class HotSpotPicture {
public:
	HotSpotPicture();

	/** Make an empty picture of a size; no hot spot answers yet. */
	void create(int width, int height);

	int width() const { return _width; }
	int height() const { return _height; }

	void addRegion(uint32 id, const QuickTime::Region &region);

	void setId(int x, int y, byte id);

	/** The id at a place, 0 outside the picture. */
	byte id(int x, int y) const;

	/**
	 * Say whether the hot spots with an id answer the pointer: only those are
	 * shown.
	 */
	void setAnswering(uint32 id, bool answers);
	bool answering(uint32 id) const { return id < 256 && _answering[id]; }

	/**
	 * The id that the memory of the picture holds at a place counted from the start
	 * of its first row, which for a place after the end of a row is another pixel.
	 */
	byte memory(int offset) const;

	int rowBytes() const { return _rowBytes; }

private:
	int _width;
	int _height;
	int _rowBytes;
	Common::Array<byte> _ids;
	bool _answering[256];
};

/**
 * Draws the hot spots of a picture over the picture of the view, the way the
 * release does.
 *
 * On a picture with 8 bits for each channel the result is the one of the
 * original, pixel for pixel. The original draws the overlay before the picture
 * is reduced to a display with fewer bits, so its result depends on the dither
 * of that reduction and a picture that is already reduced cannot give it: the
 * colours are worked out here on the middle of the step that each value stands
 * for, which gives the original's value for four in five of them and the next
 * one for the others.
 */
class HotSpotOverlay {
public:
	explicit HotSpotOverlay(QuickTime::Version version) : _version(version) {}

	/**
	 * Draw the hot spots that answer.
	 *
	 * @param target   The picture of the movie.
	 * @param area     Where the picture of the view is in it; it is the size of the hot spot
	 *                 picture.
	 */
	void draw(Graphics::ManagedSurface &target, const Common::Rect &area, const HotSpotPicture &picture) const;

private:
	QuickTime::Version _version;
};

} // End of namespace QuickTimeVr

#endif
