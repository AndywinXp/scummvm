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
#include "common/debug.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/config/g_config_file.h"
#include "gk3/config/g_field_parser.h"
#include "gk3/config/persist_config_file.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_text_reader.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_stream.h"
#include "gk3/resources/g_writer.h"

namespace Gk3 {

GConfigFile::GConfigFile(const char *name) {
	ClassInfo::registerObject("GConfigFile", this);

	initLists();
	Common::strcpy_s(_fileName, name);
}

GConfigFile::GConfigFile(int dynamicCtor) {
	ClassInfo::registerObject("GConfigFile", this);

	initLists();
}

GConfigFile::~GConfigFile() {
	removeAllSections();

	ClassInfo::unregisterObject("GConfigFile", this);
}

GConfigFile *GConfigFile::createInstance() {
	return new GConfigFile(0);
}

void GConfigFile::serializeFieldsCallback(GConfigFile *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GConfigFile::serializeFields(Persist *persist, int version) {
	Common::String text;

	if (persist->isSaving()) {
		GStringWriter writer(&text);

		write(&writer);
		persist->persistString("data", &text, true);
	} else {
		persist->persistString("data", &text, true);

		GMemoryStream stream(text.c_str(), (int32)text.size() + 1);

		parse(&stream);
	}
}

ClassInfo *GConfigFile::initClassInfo() {
	return new ClassInfo("GConfigFile", 1, 300, 500, reinterpret_cast<CreateInstanceFunction>(&GConfigFile::createInstance), reinterpret_cast<PersistCallbackFunction>(&GConfigFile::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *GConfigFile::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GConfigFile", kInstanceKindHeap);
}

bool GConfigFile::onSectionAdded(GConfigSection *section) {
	return true;
}

void GConfigFile::initLists() {
	_sectionList.prev = &_sectionList;
	_fileName[0] = 0;
	_sectionList.next = &_sectionList;
	_sectionList.name = nullptr;
	_sectionList.entries.prev = &_sectionList.entries;
	_sectionList.entries.next = &_sectionList.entries;
	_sectionList.entries.key = nullptr;
	_sectionList.entries.value = nullptr;
	_currentSection = nullptr;
}

char *GConfigFile::duplicateText(const char *text) {
	uint32 length = (uint32)strlen(text);
	char *copy = new char[length + 1];

	memcpy(copy, text, length + 1);
	return copy;
}

bool GConfigFile::addSection(const char *section) {
	GConfigSection *node = new GConfigSection();

	node->name = duplicateText(section);
	node->entries.next = &node->entries;
	node->entries.prev = &node->entries;
	node->entries.key = nullptr;
	node->entries.value = nullptr;
	node->next = &_sectionList;
	node->prev = _sectionList.prev;
	_sectionList.prev = node;
	node->prev->next = node;

	bool result = onSectionAdded(node);

	_currentSection = node;
	return result;
}

void GConfigFile::addEntry(const char *key, const char *value) {
	if (!_currentSection) {
		warning("GConfigFile::addEntry(): no current section");
		return;
	}

	GConfigEntry *entry = new GConfigEntry();
	GConfigEntry *head = &_currentSection->entries;

	entry->key = key ? duplicateText(key) : nullptr;
	entry->value = value ? duplicateText(value) : nullptr;
	entry->next = head;
	entry->prev = head->prev;
	head->prev = entry;
	entry->prev->next = entry;
}

bool GConfigFile::load(GFileMgr *fileMgr) {
	GFileMgr *manager = g_engine->getFileMgr();
	int handle = 0;

	if (fileMgr && fileMgr != manager)
		warning("GConfigFile::load(): only the engine file manager is supported");

	manager->open(&handle, _fileName, 1);
	if (!handle)
		return false;

	bool result = parseHandle(handle);

	manager->close(handle);
	return result;
}

bool GConfigFile::parseHandle(int handle) {
	GFileStream stream(handle);

	return parse(&stream);
}

bool GConfigFile::parse(GStream *stream) {
	removeAllSections();

	if (!addSection(""))
		return true;

	_currentSection = _sectionList.next;

	char lineBuffer[6000];
	Common::Array<char> longLine;
	int32 length = stream->readLine(lineBuffer, 6000);

	while (length > 0) {
		char *line = lineBuffer;

		if (length == 5999 && lineBuffer[5998] != '\n') {
			if (longLine.size() < 12000)
				longLine.resize(12000, 0);
			else if (longLine.size() > 12000)
				longLine.resize(12000);

			memcpy(&longLine[0], lineBuffer, 5999);

			bool firstPass = true;

			while (true) {
				if (!firstPass)
					longLine.resize(longLine.size() * 2, 0);

				firstPass = false;

				int32 size = longLine.size();
				length += stream->readLine(&longLine[length], size - length);

				if (length != size - 1 || longLine[length - 1] == '\n')
					break;
			}

			line = &longLine[0];
		}

		char *start = line;
		while (Common::isSpace(*start))
			start++;

		if (*start != 0) {
			if (*start == '[') {
				char *bracket = strchr(start, ']');

				if (!bracket) {
					warning("GConfigFile::parse(): Error in INI section header: \"%s\"", line);
				} else {
					while (bracket > start && Common::isSpace(bracket[-1]))
						bracket--;

					*bracket = 0;

					if (!addSection(start + 1))
						return true;
				}
			} else if (*start == ';' || (*start == '/' && start[1] == '/')) {
				char *last = start + strlen(start);

				while (last > start && Common::isSpace(last[-1]))
					last--;

				*last = 0;
				addEntry(nullptr, start);
			} else {
				char *equals = strchr(start, '=');

				if (!equals || equals == start) {
					if (equals == start)
						start++;

					char *last = start + strlen(start);

					while (last > start && Common::isSpace(last[-1]))
						last--;

					*last = 0;
					addEntry(start, nullptr);
				} else {
					char *value = equals + 1;

					while (equals > start && Common::isSpace(equals[-1]))
						equals--;

					*equals = 0;

					while (Common::isSpace(*value))
						value++;

					char *last = value + strlen(value);

					while (last > value && Common::isSpace(last[-1]))
						last--;

					*last = 0;
					addEntry(start, value);
				}
			}
		}

		length = stream->readLine(lineBuffer, 6000);
	}

	_currentSection = _sectionList.next;
	return true;
}

bool GConfigFile::save(GFileMgr *fileMgr) {
	GFileMgr *manager = g_engine->getFileMgr();
	int handle = 0;

	if (fileMgr && fileMgr != manager)
		warning("GConfigFile::save(): only the engine file manager is supported");

	manager->open(&handle, _fileName, 2);
	if (!handle)
		return false;

	bool result = writeHandle(handle);

	manager->close(handle);
	return result;
}

bool GConfigFile::writeHandle(int handle) {
	GFileWriter writer(handle);

	return write(&writer);
}

bool GConfigFile::write(GWriter *writer) {
	for (GConfigSection *section = _sectionList.next; section != &_sectionList; section = section->next) {
		Common::String line;

		if (section->name[0]) {
			line = Common::String("[") + section->name + "]";

			if (line.size() >= 6000)
				warning("GConfigFile::write(): section line is longer than 5999 characters");

			writer->write(line.c_str(), line.size(), 1);
			writer->write("\r\n", 2, 1);
		}

		for (GConfigEntry *entry = section->entries.next; ; entry = entry->next) {
			if (entry->key) {
				line = entry->key;

				if (entry->value)
					line = line + "=" + entry->value;
			} else if (entry->value) {
				line = entry->value;
			} else {
				break;
			}

			if (line.size() >= 6000)
				warning("GConfigFile::write(): entry line is longer than 5999 characters");

			writer->write(line.c_str(), line.size(), 1);
			writer->write("\r\n", 2, 1);
		}

		writer->write("\r\n", 2, 1);
	}

	return true;
}

GConfigSection *GConfigFile::findSection(const char *section) {
	for (GConfigSection *node = _sectionList.next; node != &_sectionList; node = node->next) {
		if (scumm_stricmp(node->name, section) == 0)
			return node;
	}

	return nullptr;
}

GConfigEntry *GConfigFile::findEntry(const char *key) {
	if (!_currentSection) {
		warning("GConfigFile::findEntry(): no current section");
		return nullptr;
	}

	for (GConfigEntry *entry = _currentSection->entries.next; ; entry = entry->next) {
		if (entry->key) {
			if (scumm_stricmp(entry->key, key) == 0)
				return entry;
		} else if (!entry->value) {
			return nullptr;
		}
	}
}

void GConfigFile::setEntry(const char *key, const char *value) {
	if (!key || !value) {
		warning("GConfigFile::setEntry(): null key or value");
		return;
	}

	GConfigEntry *entry = findEntry(key);

	if (!entry) {
		addEntry(key, value);
		return;
	}

	GConfigEntry *replacement = new GConfigEntry();

	replacement->key = duplicateText(key);
	replacement->value = duplicateText(value);
	replacement->prev = entry->prev;
	replacement->next = entry->next;
	entry->prev->next = replacement;
	replacement->next->prev = replacement;

	delete[] entry->key;
	delete[] entry->value;
	delete entry;
}

const char *GConfigFile::getSectionName() const {
	if (_currentSection)
		return _currentSection->name;

	return nullptr;
}

bool GConfigFile::setSection(const char *section) {
	_currentSection = findSection(section);
	if (!_currentSection)
		return addSection(section);

	return true;
}

void GConfigFile::setString(const char *key, const char *value) {
	setEntry(key, value);
}

void GConfigFile::setInt(const char *key, int32 value) {
	Common::String text = Common::String::format("%d", value);

	setEntry(key, text.c_str());
}

void GConfigFile::setFloat(const char *key, float value) {
	Common::String text = Common::String::format("%f", value);

	setEntry(key, text.c_str());
}

const char *GConfigFile::getString(const char *key, const char *defaultValue) {
	GConfigEntry *entry = findEntry(key);
	if (entry)
		return entry->value;

	return defaultValue;
}

int32 GConfigFile::getInt(const char *key, int32 defaultValue) {
	GConfigEntry *entry = findEntry(key);
	if (!entry)
		return defaultValue;

	if (!entry->value) {
		warning("GConfigFile::getInt(): entry '%s' has no value", key);
		return defaultValue;
	}

	long value = strtol(entry->value, nullptr, 0);

	if (value > 0x7FFFFFFF)
		value = 0x7FFFFFFF;
	else if (value < -0x7FFFFFFF - 1)
		value = -0x7FFFFFFF - 1;

	return (int32)value;
}

float GConfigFile::getFloat(const char *key, float defaultValue) {
	GConfigEntry *entry = findEntry(key);
	if (!entry)
		return defaultValue;

	if (!entry->value) {
		warning("GConfigFile::getFloat(): entry '%s' has no value", key);
		return defaultValue;
	}

	return (float)strtod(entry->value, nullptr);
}

bool GConfigFile::getBool(const char *key, int32 defaultValue) {
	return getInt(key, defaultValue) != 0;
}

int32 GConfigFile::getByte(const char *key, uint8 defaultValue) {
	return getInt(key, defaultValue);
}

void GConfigFile::deleteEntry(GConfigEntry *entry) {
	entry->prev->next = entry->next;
	entry->next->prev = entry->prev;

	delete[] entry->key;
	delete[] entry->value;
	delete entry;
}

void GConfigFile::deleteAllEntries(GConfigSection *section) {
	while (section->entries.next != &section->entries)
		deleteEntry(section->entries.next);
}

void GConfigFile::deleteSection(GConfigSection *section) {
	deleteAllEntries(section);
	section->prev->next = section->next;
	section->next->prev = section->prev;

	delete[] section->name;
	delete section;
}

void GConfigFile::removeAllSections() {
	while (_sectionList.next != &_sectionList)
		deleteSection(_sectionList.next);
}

void GConfigFile::restoreSection(GConfigSection **saved) {
	_currentSection = *saved;
}

const char *GConfigFile::getFirstSectionName(GConfigSection **iterator) {
	*iterator = _sectionList.next;

	if (*iterator == &_sectionList)
		return nullptr;

	return (*iterator)->name;
}

const char *GConfigFile::getNextSectionName(GConfigSection **iterator) {
	if (*iterator != &_sectionList)
		*iterator = (*iterator)->next;

	if (*iterator == &_sectionList)
		return nullptr;

	return (*iterator)->name;
}

const char *GConfigFile::getFirstKey(GConfigEntry **iterator) {
	if (!_currentSection) {
		warning("GConfigFile::getFirstKey(): no current section");
		*iterator = nullptr;
		return nullptr;
	}

	*iterator = _currentSection->entries.next;

	while (!(*iterator)->key && (*iterator)->value)
		*iterator = (*iterator)->next;

	return (*iterator)->key;
}

const char *GConfigFile::getNextKey(GConfigEntry **iterator) {
	if ((*iterator)->key || (*iterator)->value)
		*iterator = (*iterator)->next;

	while (!(*iterator)->key && (*iterator)->value)
		*iterator = (*iterator)->next;

	return (*iterator)->key;
}

PersistConfigFile::PersistConfigFile(PersistTextReader *owner) : GConfigFile(""), _owner(owner) {
}

bool PersistConfigFile::onSectionAdded(GConfigSection *section) {
	return _owner->indexSection(section->name, section);
}

GFieldParser::GFieldParser() {
}

GFieldParser::~GFieldParser() {
}

char GFieldParser::getCharAt(const Common::String *text, uint32 position) {
	if (position >= text->size())
		return 0;

	return (*text)[position];
}

void GFieldParser::parse(const char *text) {
	_fields.clear();

	if (!text) {
		_text = "";
		return;
	}

	_text = text;

	Common::String copy(text);

	stripComments(&copy);

	uint32 length = copy.size();
	if (length != 0) {
		uint32 start = 0;
		uint32 fieldEnd;

		do {
			fieldEnd = findFieldEnd(&copy, start);

			Common::String field = copy.substr(start, fieldEnd - start);
			Common::String key;
			Common::String value;

			splitField(&field, &key, &value);

			if (key.size() != 0)
				_fields[key] = value;

			start = fieldEnd + 1;
		} while (fieldEnd + 1 < length);
	}
}

const char *GFieldParser::getFieldName(int index) {
	int position = 0;
	FieldMap::iterator field = _fields.begin();

	if (field == _fields.end())
		return nullptr;

	while (position != index) {
		position++;
		++field;

		if (field == _fields.end())
			return nullptr;
	}

	return field->first.c_str();
}

const char *GFieldParser::getFieldValue(int index) {
	int position = 0;
	FieldMap::iterator field = _fields.begin();

	if (field == _fields.end())
		return nullptr;

	while (position != index) {
		position++;
		++field;

		if (field == _fields.end())
			return nullptr;
	}

	return field->second.c_str();
}

const char *GFieldParser::getFieldValueByName(const char *name, const char *defaultValue) {
	FieldMap::iterator field = _fields.find(Common::String(name));
	if (field == _fields.end())
		return defaultValue;

	return field->second.c_str();
}

void GFieldParser::dump() {
	int32 count = _fields.size();

	debug("------------------------------------------");
	debug("GFieldParser::Dump(%s)", _text.c_str());

	for (int i = 0; i < count; i++)
		debug("Field(%s) Value(%s)", getFieldName(i), getFieldValue(i));
}

uint32 GFieldParser::findFieldEnd(Common::String *text, uint32 start) {
	uint32 position = (uint32)text->findFirstOf(";\"", start);
	if (position == Common::String::npos)
		return text->size();

	if (getCharAt(text, position) == '"') {
		uint32 closing = skipQuotedString(text, position, text->size());

		if (closing > position)
			return findFieldEnd(text, closing);
	}

	return position;
}

void GFieldParser::splitField(Common::String *field, Common::String *key, Common::String *value) {
	key->clear();
	value->clear();

	uint32 equals = (uint32)field->findFirstOf('=', 0);
	if (equals == Common::String::npos) {
		*key = *field;
		return;
	}

	*key = field->substr(0, equals);
	*value = field->substr(equals + 1, field->size() - equals - 1);
}

void GFieldParser::stripComments(Common::String *text) {
	uint32 position = 0;

	while (true) {
		uint32 slash = (uint32)text->findFirstOf('/', position);
		if (slash == Common::String::npos)
			return;

		uint32 commentEnd = findCommentEnd(text, slash, text->size());
		if (commentEnd != slash)
			text->erase(slash, commentEnd - slash);

		position = slash + 1;
	}
}

uint32 GFieldParser::skipQuotedString(Common::String *text, uint32 position, uint32 end) {
	if (getCharAt(text, position) == '"')
		return findClosingQuote(text, position, end);

	return position;
}

uint32 GFieldParser::findCommentEnd(Common::String *text, uint32 position, uint32 end) {
	if (position < end - 1 && getCharAt(text, position) == '/') {
		if (getCharAt(text, position + 1) == '/')
			return end;

		if (getCharAt(text, position + 1) == '*') {
			uint32 star = position + 1;

			while (true) {
				star = (uint32)text->findFirstOf('*', star + 1);
				if (star == Common::String::npos)
					return end;

				if (getCharAt(text, star + 1) == '/')
					return star + 2;
			}
		}
	}

	return position;
}

uint32 GFieldParser::findClosingQuote(Common::String *text, uint32 position, uint32 end) {
	if (getCharAt(text, position) != '"')
		return position;

	while (true) {
		uint32 quote = (uint32)text->findFirstOf('"', position + 1);
		if (quote == Common::String::npos)
			return end;

		if (getCharAt(text, quote - 1) != '\\')
			return quote + 1;

		position = quote;
	}
}

} // End of namespace Gk3
