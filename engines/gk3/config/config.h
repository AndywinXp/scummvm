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

#ifndef GK3_CONFIG_CONFIG_H
#define GK3_CONFIG_CONFIG_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/base/geometry_types.h"

namespace Gk3 {

class ClassInfo;
class GFileMgr;
class GStream;
class GWriter;
class Persist;
class PersistTextReader;

struct StringLessNoCase {
	bool operator()(const Common::String &left, const Common::String &right) const {
		return left.compareToIgnoreCase(right) < 0;
	}
};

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
	static void operator delete(void *block);

protected:
	Common::String _filename;
	Common::String _basename;
};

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
	static void operator delete(void *block);

private:
	ConfigFile(const ConfigFile &other);
	ConfigFile &operator=(const ConfigFile &other);

	ConfigFileSectionMap _sections;
	ConfigFileSectionMap::iterator _currentSection;
};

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
	static void operator delete(void *block);

private:
	Common::Array<bool> _boolCache;
	Common::Array<float> _floatCache;
	Common::Array<Common::String> _stringCache;
	uint16 _currentMagic;
};

class ConfigScanner {
public:
	ConfigScanner(ConfigParser *owner, const char *data, int32 size);
	virtual ~ConfigScanner();

	void parse();
	bool nextChar(char *out);
	bool skip(int32 count);
	bool skipUntil(const char *stopChars, bool consume);
	bool skipWhitespace(bool *sawNewline);
	bool skipLine();

private:
	enum Tail {
		kTailNone,
		kTailSkipLine,
		kTailComment
	};

	char getCurrent() const;
	char getFollowing() const;

	ConfigParser *_owner;
	const char *_cur;
	const char *_end;
	int32 _line;
	int32 _column;
};

struct GConfigEntry {
	GConfigEntry *next = nullptr;
	GConfigEntry *prev = nullptr;
	char *key = nullptr;
	char *value = nullptr;
};

struct GConfigSection {
	GConfigSection *next = nullptr;
	GConfigSection *prev = nullptr;
	GConfigEntry entries;
	char *name = nullptr;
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
	static void operator delete(void *block);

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

class ConfigDupCheck : public GConfigFile {
public:
	explicit ConfigDupCheck(const char *name) : GConfigFile(name) {}

	bool reportDuplicateKeys();
};

class PersistConfigFile : public GConfigFile {
public:
	explicit PersistConfigFile(PersistTextReader *owner);

	bool onSectionAdded(GConfigSection *section) override;

private:
	PersistTextReader *_owner;
};

class GFieldParser {
public:
	GFieldParser();
	~GFieldParser();

	void parse(const char *text);
	const char *getFieldName(int index);
	const char *getFieldValue(int index);
	const char *getFieldValueByName(const char *name, const char *defaultValue);
	void dump();

	static uint32 findFieldEnd(Common::String *text, uint32 start);
	static void splitField(Common::String *field, Common::String *key, Common::String *value);
	static void stripComments(Common::String *text);
	static uint32 skipQuotedString(Common::String *text, uint32 position, uint32 end);
	static uint32 findCommentEnd(Common::String *text, uint32 position, uint32 end);
	static uint32 findClosingQuote(Common::String *text, uint32 position, uint32 end);

private:
	typedef Common::StableMap<Common::String, Common::String, StringLessNoCase> FieldMap;

	static char getCharAt(const Common::String *text, uint32 position);

	Common::String _text;
	FieldMap _fields;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_CONFIG_H
