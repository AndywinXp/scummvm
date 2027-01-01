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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_EVENTS_H
#define VIDEO_QUICKTIME_MODERN_WIRED_EVENTS_H

#include "common/events.h"

namespace QuickTimeModern {

class ModernMovie;

/**
 * Offer an event of the host to the wired actions of a movie before the controller does anything
 * with it: a click and the release of the button, a move of the pointer and a key. The position of
 * the event, which is in the picture of the movie, is put in the coordinates of the movie.
 *
 * @return whether a track took the event, which the controller then leaves alone; a movie that has
 *         no wired actions takes none
 */
bool wiredHandleHostEvent(ModernMovie &movie, const Common::Event &event);

/**
 * Tell the wired actions that the movie was tasked: the pointer may be over another object of a
 * track than it was, because the objects moved under it.
 */
void wiredPointerIdle(ModernMovie &movie);

} // End of namespace QuickTimeModern

#endif
