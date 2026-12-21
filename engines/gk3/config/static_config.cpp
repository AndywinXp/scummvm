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

#include "common/textconsole.h"

#include "gk3/config/static_config.h"

namespace Gk3 {

StaticConfig::StaticConfig() : ConfigFile("game.cfg", "game") {
	_currentMagic = 1;
	ConfigFile::load(true);
	mergeLocalConfig();
}

StaticConfig::StaticConfig(int dynamicCtor) : ConfigFile(dynamicCtor) {
	_currentMagic = 0;
}

StaticConfig::~StaticConfig() {
}

void StaticConfig::mergeLocalConfig() {
	ConfigFile local("local.cfg", "local");

	if (local.load(true))
		mergeFrom(&local, true);
}

void StaticConfig::clear() {
	_currentMagic++;

	if (_currentMagic == 0)
		_currentMagic = 1;
}

void StaticConfig::setSectionIfStale(uint32 cookie, const char *section) {
	if ((cookie >> 16) != _currentMagic)
		setSection(section);
}

bool StaticConfig::getBool(uint32 *cookie, const char *key, bool defaultValue) {
	if ((*cookie >> 16) == _currentMagic) {
		uint32 index = *cookie & 0xFFFF;

		if (index < _boolCache.size())
			return _boolCache[index];

		warning("StaticConfig::getBool(): cached index %u is out of range", index);
	}

	bool value = ConfigFile::getBool(key, defaultValue);

	*cookie = ((uint32)_currentMagic << 16) | (uint16)_boolCache.size();
	_boolCache.push_back(value);
	return value;
}

float StaticConfig::getFloat(uint32 *cookie, const char *key, float defaultValue) {
	if ((*cookie >> 16) == _currentMagic) {
		uint32 index = *cookie & 0xFFFF;

		if (index < _floatCache.size())
			return _floatCache[index];

		warning("StaticConfig::getFloat(): cached index %u is out of range", index);
	}

	float value = ConfigFile::getFloat(key, defaultValue);

	*cookie = ((uint32)_currentMagic << 16) | (uint16)_floatCache.size();
	_floatCache.push_back(value);
	return value;
}

Common::String StaticConfig::getString(uint32 *cookie, const char *key, const char *defaultValue) {
	if ((*cookie >> 16) == _currentMagic) {
		uint32 index = *cookie & 0xFFFF;

		if (index < _stringCache.size())
			return _stringCache[index];

		warning("StaticConfig::getString(): cached index %u is out of range", index);
	}

	Common::String value = ConfigFile::getString(key, defaultValue);

	*cookie = ((uint32)_currentMagic << 16) | (uint16)_stringCache.size();
	_stringCache.push_back(value);
	return value;
}

} // End of namespace Gk3
