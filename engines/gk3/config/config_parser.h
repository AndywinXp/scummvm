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

#ifndef GK3_CONFIG_CONFIG_PARSER_H
#define GK3_CONFIG_CONFIG_PARSER_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class ConfigParser {
public:
	ConfigParser(const char *filename, const char *basename);
	explicit ConfigParser(int dynamicCtor);
	virtual ~ConfigParser();

	virtual bool load(bool reset);
	virtual void clear();
	virtual bool onSection(const Common::String &section);
	virtual bool addEntry(const Common::String &section, const Common::String &key, const Common::String &value);

	const Common::String &getFilename() const { return _filename; }
	const Common::String &getBasename() const { return _basename; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(ConfigParser *object, Persist *persist, int version);
	static ConfigParser *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

protected:
	Common::String _filename;
	Common::String _basename;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_CONFIG_PARSER_H
