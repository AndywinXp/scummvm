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
#include "video/quicktime/vr/player.h"

namespace QuickTimeVr {

static const QuickTime::OSType kUserControllerType = MKTAG('c', 't', 'y', 'p');
static const QuickTime::OSType kUserNavigation = MKTAG('N', 'A', 'V', 'G');
static const QuickTime::OSType kControllerPanorama1 = MKTAG('S', 'T', 'p', 'n');
static const QuickTime::OSType kControllerObject1 = MKTAG('s', 't', 'n', 'a');

PlayerKind choosePlayerKind(QuickTime::Version version, const QuickTime::MovieInfo &info) {
	if (version >= QuickTime::kVersion3_0)
		return detectFormat(info) == kFormatNone ? kPlayerNone : kPlayerVr2;

	const QuickTime::UserDataItem *controller = findUserData(info, kUserControllerType);
	if (controller) {
		if (controller->data.size() < 4)
			return kPlayerNone;

		QuickTime::OSType name = READ_BE_UINT32(&controller->data[0]);
		if (name == kControllerPanorama1 && version == QuickTime::kVersion2_12)
			return kPlayerLegacyPanorama;

		if (name == kControllerObject1 && version == QuickTime::kVersion2_12)
			return kPlayerLegacyObject;

		return kPlayerNone;
	}

	if (findUserData(info, kUserNavigation) && (version == QuickTime::kVersion2_01 || version == QuickTime::kVersion2_12))
		return kPlayerNavigation;

	return kPlayerNone;
}

Player *createPlayer(const PlayerOptions &options) {
	if (!options.source || !options.tiles || !options.host)
		return nullptr;

	PlayerKind kind = choosePlayerKind(options.version, options.source->info());
	if (kind == kPlayerNone)
		return nullptr;

	if (kind == kPlayerVr2)
		return createVr2Player(options);

	return createLegacyPlayer(options, kind);
}

Player *createVr2Player(const PlayerOptions &options) {
	// The player of the second format is the work of the controller package.
	return nullptr;
}

} // End of namespace QuickTimeVr
