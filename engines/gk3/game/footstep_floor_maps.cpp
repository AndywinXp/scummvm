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
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/floor_map.h"
#include "gk3/game/footstep_map.h"
#include "gk3/game/footstep_sounds.h"

namespace Gk3 {

static const float kRandMaxReciprocal = 3.0518509e-5f;

FloorMap::FloorMap() {
	_defaultFloorType = "UnknownFloorType";
}

FloorMap::~FloorMap() {
}

bool FloorMap::load(const char *name) {
	Common::String fileName = Common::String(name) + ".txt";
	ConfigFile config(fileName.c_str(), name);
	if (!config.load(true))
		return true;

	if (!config.setSection("FloorMap")) {
		if (Gk3Engine::isDeveloperMode())
			warning("FloorMap::load(): section [FloorMap] not found in floor mapping file %s", name);

		return false;
	}

	Common::Array<Common::String> lines;
	config.getSectionLines(&lines);

	for (uint32 i = 0; i < lines.size(); i++) {
		Common::String value = config.getString(lines[i].c_str(), "");
		int32 start = 0;
		int32 position = (int32)value.find(',');
		if (position > 0) {
			do {
				_floorTypes[value.substr(start, position - start)] = lines[i];
				start = position + 1;
				position = (int32)value.find(',', start);
			} while (position > start);
		}

		_floorTypes[value.substr(start, value.size() - start)] = lines[i];
	}

	return true;
}

const char *FloorMap::getFloorType(const char *textureName) {
	Common::StableMap<Common::String, Common::String, StringLessNoCase>::iterator it = _floorTypes.find(textureName);
	if (it == _floorTypes.end())
		return _defaultFloorType.c_str();

	return it->second.c_str();
}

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

FootstepSounds::FootstepSounds() {
}

FootstepSounds::~FootstepSounds() {
}

bool FootstepSounds::loadSection(ConfigFile *file, const char *section) {
	if (!file->setSection(section))
		return false;

	Common::Array<Common::String> keys;

	file->getSectionLines(&keys);

	for (uint32 i = 0; i < keys.size(); i++) {
		Common::String text = file->getString(keys[i].c_str(), "");
		Common::Array<Common::String> values;
		int32 start = 0;
		int32 comma = (int32)text.find(',');
		if (comma > 0) {
			do {
				values.push_back(text.substr(start, comma - start));
				start = comma + 1;
				comma = (int32)text.find(',', start);
			} while (comma > start);
		}

		values.push_back(text.substr(start, text.size() - start));

		// Common::MultiMap stores equal keys in reverse insertion order, so the values go in backwards
		for (int32 j = (int32)values.size() - 1; j >= 0; j--)
			insertSound(keys[i], values[j]);
	}

	return true;
}

void FootstepSounds::insertSound(const Common::String &key, const Common::String &value) {
	_sounds.insert(Common::Pair<Common::String, Common::String>(key, value));
}

const Common::String *FootstepSounds::pickSound(const Common::String &key) {
	SoundMap::iterator it = _sounds.lower_bound(key);
	if (it == _sounds.end())
		return nullptr;

	int32 count = (int32)_sounds.count(key);
	if (count <= 0)
		return nullptr;

	int32 steps = (int32)((double)g_engine->getRandomValue() * kRandMaxReciprocal * (double)count);
	for (int32 i = 0; i < steps; i++)
		++it;

	return &it->second;
}

} // End of namespace Gk3
