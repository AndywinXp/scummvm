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

#ifndef VIDEO_QUICKTIME_VR_HOST_CURSOR_H
#define VIDEO_QUICKTIME_VR_HOST_CURSOR_H

#include "common/events.h"
#include "graphics/cursor.h"

#include "video/quicktime/vr/player.h"

namespace QuickTimeVr {

/**
 * The cursor of the host while a player of QuickTime VR has the pointer.
 *
 * The original sets the cursor of the window itself, on its pointer messages and at idle, and the
 * window goes back to its own cursor when the pointer leaves. Here the cursor and its palette are
 * pushed on the cursor manager when the player first asks for a cursor, replaced as it changes,
 * and popped together when the player gives the pointer back to the host.
 */
class HostCursor {
public:
	HostCursor();
	~HostCursor();

	/**
	 * Whether the cursors are put on the cursor manager, which is the default.
	 */
	void setManaged(bool managed);

	/** Whether a cursor of the player is on the cursor manager now. */
	bool shown() const { return _shown; }

	/**
	 * Show the picture of a cursor that the player chose.
	 *
	 * @param image  The cursor, which the player keeps; 0 gives the cursor back to the host.
	 */
	void show(const Graphics::Cursor *image);

	/** Give the cursor and its palette back to the host. */
	void restore();

	/**
	 * Follow a pointer event that went to the player. A move of the pointer outside the picture
	 * while no button is held tells the player that it has left.
	 *
	 * @param inside  Whether the pointer is over the picture, or over the bar of the player.
	 */
	void trackPointer(Player &player, const Common::Event &event, bool inside);

private:
	bool _managed;
	bool _shown;
	bool _buttonHeld;
	const Graphics::Cursor *_image;
};

} // End of namespace QuickTimeVr

#endif
