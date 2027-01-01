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

#ifndef VIDEO_QUICKTIME_MODERN_MOVIE_CONTROLLER_H
#define VIDEO_QUICKTIME_MODERN_MOVIE_CONTROLLER_H

#include "common/events.h"
#include "common/rect.h"
#include "graphics/managed_surface.h"

#include "video/quicktime/runtime.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * What a movie asks of the controller that sits in front of it: the standard
 * controller with its bar, or the controller of a QuickTime VR movie.
 *
 * The movie owns one controller. It shows the bar of a visible controller
 * under its picture, hands it the events of the host and lets it act at the end
 * of every task.
 */
class MovieController {
public:
	virtual ~MovieController() {}

	virtual void setVisible(bool visible) = 0;
	virtual bool isVisible() const = 0;

	/**
	 * The rectangle of the bar in the coordinates of the picture of the movie,
	 * empty while the bar is hidden.
	 */
	virtual Common::Rect barRect() const = 0;

	/** How much taller than the movie its picture is when the bar is shown. */
	virtual int extraHeight() const = 0;

	/**
	 * The width of the picture of a movie that has nothing to show but the bar.
	 */
	virtual int widthWithoutPicture() const = 0;

	/**
	 * Whether the bar would look different from the last time it was drawn: the
	 * host draws the picture again.
	 */
	virtual bool needsDraw() const = 0;

	virtual void drawBar(Graphics::ManagedSurface &surface) = 0;

	/**
	 * Handle a mouse or key event; positions are in the coordinates of the
	 * picture.
	 *
	 * @return whether the controller used the event
	 */
	virtual bool handleEvent(const Common::Event &event) = 0;

	/**
	 * What the controller does between two events: the end of every task of the
	 * movie.
	 */
	virtual void idle() = 0;

	/** The movie moved or changed its rate without the controller. */
	virtual void movieChanged() = 0;

	/** The box of the movie changed. */
	virtual void layoutChanged() = 0;

	/** The slider of the volume, as Movie::popupImage() gives it. */
	virtual bool popupImage(QuickTime::PopupImage &image) { return false; }

	/** Whether drawBar() draws the slider of the volume. */
	virtual void setPopupInSurface(bool inSurface) {}

protected:
	/**
	 * Draw an area of the picture again after something that a controller put over
	 * it went away: the tracks that show the area draw it, what none of them shows
	 * is the background.
	 *
	 * @param area  In the coordinates of the picture of the movie.
	 */
	static void redrawArea(ModernMovie &movie, const Common::Rect &area);
};

} // End of namespace QuickTimeModern

#endif
