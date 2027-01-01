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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_BADGE_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_BADGE_H

#include "common/array.h"
#include "common/rect.h"
#include "common/scummsys.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/resources.h"
#include "video/quicktime/types.h"

namespace QuickTimeModern {

/**
 * The badge of the standard controller: the small movie icon that stands at the bottom left of a
 * movie whose controller is hidden when the movie is stopped, and that brings the controller up when
 * it is clicked. It holds the icon of the release from the resource pack; the icon has a mask, and
 * the parts of the picture that the mask leaves out are not part of the badge.
 */
class ControllerBadge {
public:
	/**
	 * @param resources  The resource pack, or 0: the badge is then empty and is never shown.
	 */
	ControllerBadge(QuickTime::Version version, const QuickTime::ResourcePack *resources);

	bool isEmpty() const { return _pixels.empty(); }
	int width() const { return _width; }
	int height() const { return _height; }

	/** The smallest rectangle that holds the mask, in the coordinates of the icon. */
	const Common::Rect &maskBounds() const { return _bounds; }

	/** Whether a point of the icon is inside its mask. */
	bool inMask(int x, int y) const;

	/**
	 * Draw the icon. What lies outside the surface, and what the mask leaves out, is left alone.
	 *
	 * @param origin    Where the top left corner of the icon goes.
	 * @param inverted  The colours of the part inside the mask are inverted: the badge is held.
	 */
	void draw(Graphics::ManagedSurface &surface, const Common::Point &origin, bool inverted) const;

private:
	int _width;
	int _height;
	Common::Array<uint32> _pixels;   // One 0xAARRGGBB word per pixel; an alpha of 0 is outside the mask.
	Common::Rect _bounds;
};

} // End of namespace QuickTimeModern

#endif
