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

#include "gk3/game/cleanup_state.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

CleanupState::CleanupState() : _interruptPos(Vec3::zero), _endAnim(0), _setFlag(-1), _clearFlag(-1), _endAtIPos(false), _iPosExists(false), _clearMood(false) {
}

bool CleanupState::persist(Persist *persist, const char *name) {
	const Common::String defaultEmpty;
	const int defaultAnimRef = 0;
	const int defaultFlagIndex = -1;
	const bool defaultFalse = false;

	persist->beginObject(name);

	bool result = Persist::persistVec3(persist, "mg3InterruptPos", &_interruptPos) != 0;

	if (!Persist::persistString(persist, "msInterruptPos", &_interruptPosName, &defaultEmpty))
		result = false;

	if (!persist->persistAnimHandle("mhEndAnim", &_endAnim, &defaultAnimRef))
		result = false;

	if (!Persist::persistString(persist, "msNewIdle", &_newIdle, &defaultEmpty))
		result = false;

	if (!Persist::persistBool(persist, "mbEndAtIPos", &_endAtIPos))
		result = false;

	if (!persist->persistFlagName("msSetFlag", &_setFlag, &defaultFlagIndex))
		result = false;

	if (!persist->persistFlagName("msClearFlag", &_clearFlag, &defaultFlagIndex))
		result = false;

	if (!Persist::persistBool(persist, "mbIPosExists", &_iPosExists, &defaultFalse))
		result = false;

	if (!Persist::persistBool(persist, "mbClearMood", &_clearMood, &defaultFalse))
		result = false;

	persist->endObject();

	Common::String mapName = Common::String(name) + "-mAnimMap";

	persist->serializeMapStringToString(mapName.c_str(), &_animMap, 1);
	return result;
}

} // End of namespace Gk3
