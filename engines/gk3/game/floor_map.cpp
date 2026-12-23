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

#include "gk3/gk3.h"
#include "gk3/config/config_file.h"
#include "gk3/game/floor_map.h"

namespace Gk3 {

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

} // End of namespace Gk3
