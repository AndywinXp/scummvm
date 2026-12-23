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

#ifndef GK3_CONFIG_STATIC_CONFIG_H
#define GK3_CONFIG_STATIC_CONFIG_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/config/config_file.h"

namespace Gk3 {

class StaticConfig : public ConfigFile {
public:
	StaticConfig();
	explicit StaticConfig(int dynamicCtor);
	~StaticConfig() override;

	void clear() override;

	void mergeLocalConfig();
	void setSectionIfStale(uint32 cookie, const char *section);
	bool getBool(uint32 *cookie, const char *key, bool defaultValue);
	float getFloat(uint32 *cookie, const char *key, float defaultValue);
	Common::String getString(uint32 *cookie, const char *key, const char *defaultValue);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(StaticConfig *object, Persist *persist, int version);
	static StaticConfig *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	Common::Array<bool> _boolCache;
	Common::Array<float> _floatCache;
	Common::Array<Common::String> _stringCache;
	uint16 _currentMagic;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_STATIC_CONFIG_H
