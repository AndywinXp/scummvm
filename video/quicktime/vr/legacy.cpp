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

#include "video/quicktime/vr/legacy.h"

#include "video/quicktime/vr/legacy_navigation.h"
#include "video/quicktime/vr/legacy_object.h"
#include "video/quicktime/vr/legacy_panorama.h"

namespace QuickTimeVr {

Player *createLegacyPlayer(const PlayerOptions &options, PlayerKind kind) {
	// A release makes the players that it had.

	switch (kind) {
	case kPlayerLegacyPanorama:
		return options.version == QuickTime::kVersion2_12 ? LegacyPanoramaPlayer::create(options) : nullptr;
	case kPlayerLegacyObject:
		return options.version == QuickTime::kVersion2_12 ? LegacyObjectPlayer::create(options) : nullptr;
	case kPlayerNavigation:
		return (options.version == QuickTime::kVersion2_01 || options.version == QuickTime::kVersion2_12) ? LegacyNavigationPlayer::create(options) :
				nullptr;
	default:
		return nullptr;
	}
}

} // End of namespace QuickTimeVr
