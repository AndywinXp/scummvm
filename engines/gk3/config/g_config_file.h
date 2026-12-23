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

#ifndef GK3_CONFIG_G_CONFIG_FILE_H
#define GK3_CONFIG_G_CONFIG_FILE_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;
class GFileMgr;
class GStream;
class GWriter;
class Persist;

struct GConfigEntry {
	GConfigEntry *next;
	GConfigEntry *prev;
	char *key;
	char *value;
};

struct GConfigSection {
	GConfigSection *next;
	GConfigSection *prev;
	GConfigEntry entries;
	char *name;
};

class GConfigFile {
public:
	explicit GConfigFile(const char *name);
	explicit GConfigFile(int dynamicCtor);
	virtual ~GConfigFile();

	virtual bool onSectionAdded(GConfigSection *section);

	bool addSection(const char *section);
	void addEntry(const char *key, const char *value);
	bool load(GFileMgr *fileMgr);
	bool parse(GStream *stream);
	bool save(GFileMgr *fileMgr);
	bool write(GWriter *writer);
	GConfigSection *findSection(const char *section);
	GConfigEntry *findEntry(const char *key);
	void setEntry(const char *key, const char *value);
	const char *getFileName() const { return _fileName; }
	const char *getSectionName() const;
	bool setSection(const char *section);
	void setString(const char *key, const char *value);
	void setInt(const char *key, int32 value);
	void setFloat(const char *key, float value);
	const char *getString(const char *key, const char *defaultValue);
	int32 getInt(const char *key, int32 defaultValue);
	float getFloat(const char *key, float defaultValue);
	bool getBool(const char *key, int32 defaultValue);
	int32 getByte(const char *key, uint8 defaultValue);
	void removeAllSections();
	void restoreSection(GConfigSection **saved);
	const char *getFirstSectionName(GConfigSection **iterator);
	const char *getNextSectionName(GConfigSection **iterator);
	const char *getFirstKey(GConfigEntry **iterator);

	static const char *getNextKey(GConfigEntry **iterator);
	static void deleteEntry(GConfigEntry *entry);
	static void deleteAllEntries(GConfigSection *section);
	static void deleteSection(GConfigSection *section);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(GConfigFile *object, Persist *persist, int version);
	static GConfigFile *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

private:
	friend class SoundTrackPauseCookie;

	GConfigFile(const GConfigFile &other);
	GConfigFile &operator=(const GConfigFile &other);

	void initLists();
	bool parseHandle(int handle);
	bool writeHandle(int handle);
	static char *duplicateText(const char *text);

	char _fileName[260];
	GConfigSection _sectionList;
	GConfigSection *_currentSection;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_G_CONFIG_FILE_H
