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

#include "common/array.h"

#include "gk3/config/config_file.h"
#include "gk3/game/footstep_map.h"
#include "gk3/game/footstep_sounds.h"

namespace Gk3 {

FootstepMap::FootstepMap() : _defaultSoundName("foot") {
}

FootstepMap::~FootstepMap() {
	for (FootstepSetMap::iterator it = _footstepSets.begin(); it != _footstepSets.end(); ++it)
		delete it->second;
}

bool FootstepMap::load(const char *basename) {
	Common::String fileName = Common::String(basename) + ".txt";
	ConfigFile file(fileName.c_str(), basename);
	if (!file.load(true))
		return true;

	Common::Array<Common::String> sectionNames;

	file.getSectionNames(&sectionNames);

	for (uint32 i = 0; i < sectionNames.size(); i++) {
		if (sectionNames[i].empty())
			continue;

		FootstepSounds *sounds = new FootstepSounds();
		if (sounds->loadSection(&file, sectionNames[i].c_str()))
			_footstepSets[sectionNames[i]] = sounds;
		else
			delete sounds;
	}

	return true;
}

const Common::String &FootstepMap::getSoundName(const Common::String &shoeType, const Common::String &floorType) {
	FootstepSetMap::iterator footstepSet = _footstepSets.find(shoeType);
	if (footstepSet == _footstepSets.end())
		return _defaultSoundName;

	const Common::String *name = footstepSet->second->pickSound(floorType);
	if (!name)
		return _defaultSoundName;

	return *name;
}

} // End of namespace Gk3
