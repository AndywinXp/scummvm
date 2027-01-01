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

#ifndef VIDEO_QUICKTIME_VR_LEGACY_H
#define VIDEO_QUICKTIME_VR_LEGACY_H

#include "video/quicktime/vr/player.h"

namespace QuickTimeVr {

/**
 * Make the player of a movie of the first file format for the releases before
 * 3.0: the panorama player and the object player of 2.12 and the navigation
 * controller of 2.01 and 2.12.
 *
 * @param options  What the host decided; the ini values of the options are the
 *                 Resolution and MaxCacheRows of the original.
 * @param kind     kPlayerLegacyPanorama, kPlayerLegacyObject or kPlayerNavigation.
 * @return the player, 0 for another kind or when the movie cannot be played
 */
Player *createLegacyPlayer(const PlayerOptions &options, PlayerKind kind);

} // End of namespace QuickTimeVr

#endif
