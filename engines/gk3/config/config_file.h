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

#ifndef GK3_CONFIG_CONFIG_FILE_H
#define GK3_CONFIG_CONFIG_FILE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/rect.h"
#include "gk3/config/config_parser.h"
#include "gk3/config/string_less_no_case.h"

namespace Gk3 {

typedef Common::StableMap<Common::String, Common::String, StringLessNoCase> ConfigFileKeyMap;
typedef Common::StableMap<Common::String, ConfigFileKeyMap, StringLessNoCase> ConfigFileSectionMap;

class ConfigFile : public ConfigParser {
public:
	ConfigFile(const char *filename, const char *basename);
	explicit ConfigFile(int dynamicCtor);
	~ConfigFile() override;

	bool load(bool reset) override;
	void clear() override;
	bool addEntry(const Common::String &section, const Common::String &key, const Common::String &value) override;

	void clearSections();
	bool setSection(const char *section);
	void mergeFrom(ConfigFile *other, bool overwrite);
	bool hasKey(const char *key);

	bool getString(const char *key, Common::String *value);
	bool getInt(const char *key, int32 *value);
	bool getBool(const char *key, bool *value);
	bool getFloat(const char *key, float *value);
	bool getColor(const char *key, uint32 *color);
	bool getPoint(const char *key, int32 *point);
	bool getSize(const char *key, int32 *size);
	bool getRect(const char *key, Rect *rect);
	bool getRectF(const char *key, float *rect);
	bool getPointF(const char *key, float *point);
	bool getVector3(const char *key, float *vector);

	Common::String getString(const char *key, const char *defaultValue);
	int32 getInt(const char *key, int32 defaultValue);
	bool getBool(const char *key, bool defaultValue);
	float getFloat(const char *key, float defaultValue);
	uint32 getColor(const char *key, uint32 defaultValue);
	int32 *getPoint(int32 *out, const char *key, const int32 *defaultValue);
	int32 *getSize(int32 *out, const char *key, const int32 *defaultValue);
	Rect *getRect(Rect *out, const char *key, const Rect *defaultValue);
	float *getRectF(float *out, const char *key, const float *defaultValue);
	float *getPointF(float *out, const char *key, const float *defaultValue);
	float *getVector3(float *out, const char *key, const float *defaultValue);

	void getBlitFx(void *effect, const char *name);

	int32 getSectionNames(Common::Array<Common::String> *names);
	int32 getSectionLines(Common::Array<Common::String> *lines);
	int32 getSectionKeys(Common::Array<Common::String> *keys);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConfigFile *object, Persist *persist, int version);
	static ConfigFile *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	ConfigFile(const ConfigFile &other);
	ConfigFile &operator=(const ConfigFile &other);

	ConfigFileSectionMap _sections;
	ConfigFileSectionMap::iterator _currentSection;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_CONFIG_FILE_H
