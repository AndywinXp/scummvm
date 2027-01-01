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

#ifndef VIDEO_QUICKTIME_VR_CURSORS_H
#define VIDEO_QUICKTIME_VR_CURSORS_H

#include "video/quicktime/vr/player.h"

/**
 * @file
 * Which cursor the pointer shows, as the original chose it: the families of
 * cursors by the ids of their resources, and the rules that pick one of a family
 * from what the user is doing. The player hands the choice to the host as a
 * CursorRef; the host finds the picture in the resource pack.
 */

namespace QuickTimeVr {

/**
 * The first id of each family of cursors. The cursors of a family have the ids
 * that follow it.
 */
enum CursorFamily {
	kCursorsHotSpot = -32000,   // Nine: links, other hot spots and addresses, each for the pointer over it, pressing it and releasing it.
	kCursorsZoom = -31500,      // Seven: zoom in, zoom out, both, their two limits, and the translation of an object with its limit.
	kCursorsPanorama = -19000,  // Twenty-six: the hand over a panorama, and the cursors of a drag in each direction.
	kCursorsGrabber = -18500,   // Two: the open and the closed hand of an object that is turned by dragging it.
	kCursorsTilt = -18000,      // Forty: the arrows of an object that is turned by the edges of its picture.
	kCursorsJoystick = -17500,  // Eighteen: the arrows of an object that is steered from outside its centre.
	kCursorsAbsolute = -17000   // One: the cursor of an object that follows the position of the pointer.
};

/**
 * What the pointer does to a hot spot, which picks one of its three cursors.
 */
enum HotSpotCursorPhase {
	kPhaseOver = 0,
	kPhasePressed = 1,
	kPhaseReleased = 2
};

/** The meanings of the cursors of the zoom family, by their place in it. */
enum ZoomCursor {
	kCursorZoomIn = 0,
	kCursorZoomOut = 1,
	kCursorZoomBoth = 2,
	kCursorZoomInLimit = 3,
	kCursorZoomOutLimit = 4,
	kCursorTranslate = 5,
	kCursorTranslateLimit = 6
};

/**
 * The cursors of an object are in four families, which the pointer rules pick
 * by this kind.
 */
enum ObjectCursorKind {
	kObjectCursorGrabber = 0,
	kObjectCursorTilt = 1,
	kObjectCursorJoystick = 2,
	kObjectCursorAbsolute = 3,
	kObjectCursorZoom = 4
};

CursorRef resourceCursor(int32 resourceId);

/** The ordinary arrow of the host. */
CursorRef arrowCursor();

/**
 * The cursor of a hot spot.
 *
 * @param type      The type of the hot spot: links, addresses and the rest have
 *                  their own cursors.
 * @param customId  The cursor that the hot spot names for this phase, 0 for the
 *                  ones of its type.
 * @param phase     A HotSpotCursorPhase.
 */
CursorRef hotSpotCursor(QuickTime::OSType type, int32 customId, int phase);

CursorRef zoomCursor(int index);

/** A cursor of the panorama family: index 0 is the one over the picture. */
CursorRef panoramaCursor(int index);

/**
 * The place in the panorama family of the cursor of a drag.
 *
 * It shows the direction of the drag, and a different arrow when the view is at
 * the limit that the drag pushes against.
 *
 * @param deltaH  The distance of the pointer to the left of where it was pressed,
 *                after the dead zone: positive turns the view to the right.
 * @param deltaV  The distance above it, positive tilts the view up.
 * @param status  The ConstraintBits of the limits that the view is at.
 * @return the index to give panoramaCursor(): the cursor of a drag in place
 */
int panoramaDragCursorIndex(int deltaH, int deltaV, uint32 status);

/**
 * The place in the tilt family of the arrow for a tilt.
 *
 * @param tilt  In radians.
 * @return an even number from 2 to 18: higher for a lower tilt
 */
int tiltCursorBase(float tilt);

/**
 * The cursor of an object by the rule that chose its family.
 *
 * @param kind   An ObjectCursorKind.
 * @param index  The place in the family. In the zoom family a negative index asks
 *               for the arrow.
 * @return false when the family has no cursor at that place
 */
bool objectCursor(int kind, int index, CursorRef &cursor);

} // End of namespace QuickTimeVr

#endif
