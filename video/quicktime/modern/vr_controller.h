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

#ifndef VIDEO_QUICKTIME_MODERN_VR_CONTROLLER_H
#define VIDEO_QUICKTIME_MODERN_VR_CONTROLLER_H

#include "video/quicktime/modern/movie_controller.h"

namespace QuickTimeModern {

class VrSupport;

/**
 * The controller of a QuickTime VR movie: it replaces the standard one, whose
 * bar is made for movies that play.
 *
 * It hands the mouse and the keys of the host to the player, with the positions
 * moved to the coordinates of the view, and lets the player act at the end of
 * every task of the movie (a drag that goes on, the pointer that is over a hot
 * spot). The bar of the player lies under the picture of the movie; a player
 * that has none (it was given no resources) makes a controller with no bar.
 */
class VrController : public MovieController {
public:
	/**
	 * @param support  The support of the movie; it must outlive the controller.
	 */
	explicit VrController(VrSupport &support);

	/**
	 * Show or hide the bar. The first time the bar is shown the keys are
	 * switched on, as a host that shows the controller of its movie wants them
	 * to work.
	 */
	void setVisible(bool visible) override;
	bool isVisible() const override { return _visible; }

	Common::Rect barRect() const override;
	int extraHeight() const override;
	int widthWithoutPicture() const override;
	bool needsDraw() const override;
	void drawBar(Graphics::ManagedSurface &surface) override;

	/**
	 * Handle a mouse or key event of the host. A mouse position is in the
	 * coordinates of the picture of the movie.
	 */
	bool handleEvent(const Common::Event &event) override;

	/**
	 * Let the player act. A task that the movie runs to make the picture of a
	 * movie that stands is not the host asking for time to pass: the player
	 * does not act then.
	 */
	void idle() override;

	void movieChanged() override {}
	void layoutChanged() override {}

private:
	VrSupport &_support;
	bool _visible;
	bool _keysSwitchedOn;
};

} // End of namespace QuickTimeModern

#endif
