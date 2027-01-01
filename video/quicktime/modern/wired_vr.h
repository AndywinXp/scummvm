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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_VR_H
#define VIDEO_QUICKTIME_MODERN_WIRED_VR_H

#include "video/quicktime/modern/wired.h"
#include "video/quicktime/vr/player.h"

namespace QuickTimeModern {

// The wired actions and operands of QuickTime VR: the view, the node and the hot spots of the player of the
// movie that the action is for.

/** What the answer of the player of a movie is when the movie holds no QuickTime VR. */
static const QuickTime::ComponentResult kWiredNoVrInstance = -30540;

/**
 * The player that an action or an operand of a track is for: the track that the atom names must be in the
 * movie, and the movie must hold QuickTime VR.
 *
 * @param atom    The action atom or the operand atom, with its `targ` atoms.
 * @param player  Receives the player.
 * @return 0, kTrackNotInMovie or kWiredNoVrInstance
 */
QuickTime::ComponentResult wiredVrPlayer(WiredContext &context, const WiredActionList &actions, WiredAtom atom, QuickTimeVr::Player *&player);

/**
 * Carry out one action of the group 4096 to 4103 on a player: the angles of the view (delta and wrap flags
 * and the limits of the node), the default view, a node, a hot spot, and from 5.02 the hot spots that are
 * shown and the centre of the view.
 */
QuickTime::ComponentResult wiredRunVrAction(WiredContext &context, QuickTimeVr::Player &player, int32 command, const WiredActionList &actions, WiredAtom action);

/**
 * The number of an operand of the group 4096 to 4102: the angles of the view and the node, and from 5.02
 * whether the hot spots are shown and the centre of the view.
 */
QuickTime::ComponentResult wiredEvaluateVrOperand(QuickTime::Version version, QuickTimeVr::Player &player, int32 operand, WiredValue &value);

/**
 * Run the script of an event of a node or of one of its hot spots. A hot spot keeps the scripts of its
 * events in `evnt` atoms of its own, named by the type of the event, and the node keeps them as atoms that
 * are named by the type itself. The actions run for the track of the nodes, and for the hot spot as the
 * object, and with no event record.
 *
 * @param info       The information of the node: its hot spots and their scripts.
 * @param hotSpotId  The hot spot, 0 for the node.
 * @return whether the node has a script for the event
 */
bool wiredRunNodeScript(WiredEngine &engine, ModernTrack *worldTrack, const QuickTime::AtomContainer &info, QuickTime::OSType type, uint32 hotSpotId);

} // End of namespace QuickTimeModern

#endif
