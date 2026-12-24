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

#include "common/stablemap.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config.h"
#include "gk3/dev/report_system.h"
#include "gk3/graphics/surface_processors.h"
#include "gk3/persist/class_info.h"
#include "gk3/persist/persist.h"
#include "gk3/resources/data_source.h"
#include "gk3/resources/file_mgrs.h"

namespace Gk3 {

ConfigParser::ConfigParser(const char *filename, const char *basename) : _filename(filename) {
	ClassInfo::registerObject("ConfigParser", this);

	if (!basename) {
		uint32 position = (uint32)_filename.rfind('.');

		if (position == Common::String::npos)
			_basename = _filename;
		else
			_basename = _filename.substr(0, position);
	} else {
		_basename = basename;
	}
}

ConfigParser::ConfigParser(int dynamicCtor) {
	ClassInfo::registerObject("ConfigParser", this);
}

ConfigParser::~ConfigParser() {
	ClassInfo::unregisterObject("ConfigParser", this);
}

ConfigParser *ConfigParser::createInstance() {
	return new ConfigParser(0);
}

void ConfigParser::serializeFieldsCallback(ConfigParser *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfigParser::serializeFields(Persist *persist, int version) {
	Persist::persistString(persist, "mFilename", &_filename);
	Persist::persistString(persist, "mBasename", &_basename);
}

ClassInfo *ConfigParser::initClassInfo() {
	return new ClassInfo("ConfigParser", 1, 36, 100, reinterpret_cast<CreateInstanceFunction>(&ConfigParser::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConfigParser::serializeFieldsCallback), nullptr, 0, nullptr);
}

void *ConfigParser::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConfigParser", kInstanceKindHeap);
}

void ConfigParser::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

bool ConfigParser::load(bool reset) {
	bool result = true;

	if (reset)
		clear();

	FileMgr *fileMgr = g_engine->getFileMgr();
	int fileHandle = 0;
	FileViewHolder view;

	fileMgr->open(&fileHandle, _filename.c_str(), 1);
	view.createView(fileHandle, 0, -1);

	const char *data = (const char *)fileMgr->getViewPointer(view.getViewHandle(), nullptr);
	int32 size = fileMgr->getViewSize(view.getViewHandle());

	if (_filename.findFirstOf("/\\:") != Common::String::npos && size == 0)
		data = nullptr;

	if (data) {
		ConfigScanner scanner(this, data, size);
		scanner.parse();
	} else {
		result = false;
	}

	view.release();

	if (fileHandle)
		fileMgr->close(fileHandle);

	return result;
}

void ConfigParser::clear() {
}

bool ConfigParser::onSection(const Common::String &section) {
	return true;
}

bool ConfigParser::addEntry(const Common::String &section, const Common::String &key, const Common::String &value) {
	return true;
}

ConfigScanner::ConfigScanner(ConfigParser *owner, const char *data, int32 size) : _owner(owner), _cur(data), _end(data + size), _line(1), _column(1) {
}

ConfigScanner::~ConfigScanner() {
}

char ConfigScanner::getCurrent() const {
	if (_cur >= _end)
		return 0;

	return *_cur;
}

char ConfigScanner::getFollowing() const {
	if (_cur + 1 >= _end)
		return 0;

	return _cur[1];
}

bool ConfigScanner::nextChar(char *out) {
	if (_cur >= _end)
		return false;

	*out = *_cur;
	_cur++;

	if (*out == '\n') {
		_line++;
		_column = 1;
	} else {
		_column++;
	}

	return *out != 0;
}

bool ConfigScanner::skip(int32 count) {
	int32 skipped = 0;
	char skippedChar;

	if (count > 0) {
		while (nextChar(&skippedChar)) {
			skipped++;

			if (skipped >= count)
				return true;
		}

		return false;
	}

	return true;
}

bool ConfigScanner::skipUntil(const char *stopChars, bool consume) {
	char current = getCurrent();
	if (current == 0)
		return false;

	if (strchr(stopChars, current)) {
		if (consume)
			skip(1);

		return true;
	}

	const char *next = _cur + 1;
	while (next < _end) {
		char nextCharacter = *next;

		if (nextCharacter == 0)
			return false;

		if (strchr(stopChars, nextCharacter)) {
			if (!skip(1))
				return false;

			if (consume)
				return skip(1);

			return true;
		}

		if (!skip(1))
			return false;

		next = _cur + 1;
	}

	return false;
}

bool ConfigScanner::skipWhitespace(bool *sawNewline) {
	char current;

	if (sawNewline)
		*sawNewline = false;

	while (nextChar(&current)) {
		if (current == '\n' || current == '\r') {
			if (sawNewline)
				*sawNewline = true;
		} else if (current != '\t' && current != '\v' && current != ' ') {
			_cur--;
			_column--;
			return true;
		}
	}

	return false;
}

bool ConfigScanner::skipLine() {
	if (!skipUntil("\n", false))
		return false;

	if (!skip(1))
		return false;

	const char *next = _cur + 1;
	if (next >= _end)
		return false;

	if (*next == '\r')
		return skip(1);

	return true;
}

void ConfigScanner::parse() {
	Common::String section;
	Common::String key;
	Common::String value;

	while (getCurrent() != 0) {
		if (!skipWhitespace(nullptr))
			return;

		Tail tail = kTailNone;
		char current = getCurrent();
		char following = getFollowing();
		const char *tokenStart = _cur;

		if (current == ';' || (current == '/' && following == '/'))
			tail = kTailSkipLine;
		else if (current == '/' && following == '*')
			tail = kTailComment;

		if (tail == kTailNone) {
			while (true) {
				if (!skipUntil("/;=[\n", false))
					return;

				current = getCurrent();
				following = getFollowing();

				if (current == ';') {
					tail = kTailSkipLine;
					break;
				}

				if (current == '/' && following == '/') {
					tail = kTailSkipLine;
					break;
				}

				if (current == '/' && following == '*') {
					tail = kTailComment;
					break;
				}

				if (current != '/')
					break;

				skip(1);
			}
		}

		if (tail == kTailNone && current == '[') {
			bool sawNewline = false;

			skip(1);

			if (!skipWhitespace(&sawNewline))
				return;

			if (!sawNewline) {
				current = getCurrent();
				following = getFollowing();
				tokenStart = _cur;

				if (current == ';' || (current == '/' && following == '/'))
					tail = kTailSkipLine;
				else if (current == '/' && following == '*')
					tail = kTailComment;

				if (tail == kTailNone) {
					while (true) {
						if (!skipUntil("/;]\n", false))
							return;

						current = getCurrent();
						following = getFollowing();

						if (current == ';') {
							tail = kTailSkipLine;
							break;
						}

						if (current == '/' && following == '/') {
							tail = kTailSkipLine;
							break;
						}

						if (current == '/' && following == '*') {
							tail = kTailComment;
							break;
						}

						if (current == '/') {
							skip(1);
							continue;
						}

						if (current == ']') {
							const char *last = _cur - 1;

							while (Common::isSpace(*last))
								last--;

							section = Common::String(tokenStart, (uint32)(last - tokenStart) + 1);

							if (!_owner->onSection(section) && Gk3Engine::isDeveloperMode())
								warning("ConfigScanner::parse(): There was an error with section '[%s]' in file '%s' at %d:%d.", section.c_str(), _owner->getFilename().c_str(), _line, _column);

							tail = kTailSkipLine;
						}

						break;
					}
				}
			}
		} else if (tail == kTailNone && current == '=') {
			if (_cur == tokenStart) {
				if (Common::isSpace(*(_cur - 1)) && Gk3Engine::isDeveloperMode())
					warning("ConfigScanner::parse(): empty key in file '%s' at %d:%d.", _owner->getFilename().c_str(), _line, _column);

				key.clear();
			} else {
				const char *last = _cur - 1;

				while (Common::isSpace(*last))
					last--;

				key = Common::String(tokenStart, (uint32)(last - tokenStart) + 1);
			}

			bool valueNewline = false;

			skip(1);

			if (!skipWhitespace(&valueNewline))
				return;

			if (valueNewline) {
				value.clear();
			} else {
				current = getCurrent();
				following = getFollowing();

				if (current == ';' || (current == '/' && following == '/'))
					tail = kTailSkipLine;
				else if (current == '/' && following == '*')
					tail = kTailComment;

				if (tail == kTailNone) {
					const char *valueStart = _cur;
					const char *valueLast = _cur;
					bool pendingSpace = false;

					while (true) {
						current = getCurrent();

						if (current == 0 || current == '\n')
							break;

						if (Common::isSpace(current)) {
							pendingSpace = true;
						} else {
							if (pendingSpace) {
								if (getCurrent() == ';')
									break;

								if (getCurrent() == '/' && getFollowing() == '/')
									break;
							}

							valueLast = _cur;
							pendingSpace = false;
						}

						skip(1);
					}

					value = Common::String(valueStart, (uint32)(valueLast - valueStart) + 1);
				}
			}

			if (tail == kTailNone && !_owner->addEntry(section, key, value) && Gk3Engine::isDeveloperMode())
				warning("ConfigScanner::parse(): There was an error with data '%s' in '[%s]:%s' of file '%s' at %d:%d.", value.c_str(), section.c_str(), key.c_str(), _owner->getFilename().c_str(), _line, _column);
		}

		if (tail == kTailSkipLine) {
			if (!skipLine())
				return;
		} else if (tail == kTailComment) {
			while (true) {
				if (!skipUntil("*", true))
					return;

				if (getCurrent() == '/')
					break;
			}
		}
	}
}

ConfigFile::ConfigFile(const char *filename, const char *basename) : ConfigParser(filename, basename) {
	ClassInfo::registerObject("ConfigFile", this);

	clearSections();
}

ConfigFile::ConfigFile(int dynamicCtor) : ConfigParser(dynamicCtor) {
	ClassInfo::registerObject("ConfigFile", this);

	clearSections();
}

ConfigFile::~ConfigFile() {
	ClassInfo::unregisterObject("ConfigFile", this);
}

ConfigFile *ConfigFile::createInstance() {
	return new ConfigFile(0);
}

void ConfigFile::serializeFieldsCallback(ConfigFile *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void ConfigFile::serializeFields(Persist *persist, int version) {
	if (g_engine->isChineseBuild()) {
		if (!persist->isSaving())
			load(true);

		return;
	}

	Common::String sectionName;

	if (_currentSection != _sections.end())
		sectionName = _currentSection->first;

	Persist::persistString(persist, "sectionName", &sectionName);

	if (!persist->isSaving()) {
		load(true);
		setSection(sectionName.c_str());
	}
}

ClassInfo *ConfigFile::initClassInfo() {
	static const char *const parents[] = {"ConfigParser"};

	return new ClassInfo("ConfigFile", 2, 60, 101, reinterpret_cast<CreateInstanceFunction>(&ConfigFile::createInstance), reinterpret_cast<PersistCallbackFunction>(&ConfigFile::serializeFieldsCallback), nullptr, 1, parents);
}

void *ConfigFile::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "ConfigFile", kInstanceKindHeap);
}

void ConfigFile::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

bool ConfigFile::load(bool reset) {
	bool result = ConfigParser::load(reset);

	setSection("");
	return result;
}

void ConfigFile::clear() {
	ConfigParser::clear();
	clearSections();
}

void ConfigFile::clearSections() {
	_sections.clear();
	_sections[Common::String("")];
	_currentSection = _sections.begin();
}

bool ConfigFile::setSection(const char *section) {
	if (_currentSection != _sections.end()) {
		if (_currentSection->first.compareToIgnoreCase(section) == 0)
			return true;
	}

	_currentSection = _sections.find(Common::String(section));
	if (_currentSection != _sections.end())
		return true;

	_currentSection = _sections.find(Common::String(""));
	return false;
}

void ConfigFile::mergeFrom(ConfigFile *other, bool overwrite) {
	for (ConfigFileSectionMap::iterator section = other->_sections.begin(); section != other->_sections.end(); ++section) {
		ConfigFileSectionMap::iterator existing = _sections.find(section->first);
		if (existing == _sections.end()) {
			_sections.insert(*section);
			continue;
		}

		for (ConfigFileKeyMap::iterator entry = section->second.begin(); entry != section->second.end(); ++entry) {
			if (overwrite)
				existing->second[entry->first] = entry->second;
			else
				existing->second.insert(*entry);
		}
	}
}

bool ConfigFile::addEntry(const Common::String &section, const Common::String &key, const Common::String &value) {
	bool result = true;
	ConfigFileKeyMap &keys = _sections[section];
	if (keys.find(key) != keys.end()) {
		result = false;

		if (Gk3Engine::isDeveloperMode())
			warning("ConfigFile::addEntry(): Found duplicate element '%s'. Overwriting old one...", key.c_str());
	}

	keys[key] = value;
	return result;
}

bool ConfigFile::hasKey(const char *key) {
	if (_currentSection == _sections.end()) {
		warning("ConfigFile::hasKey(): no current section");
		return false;
	}

	return _currentSection->second.find(Common::String(key)) != _currentSection->second.end();
}

bool ConfigFile::getString(const char *key, Common::String *value) {
	if (_currentSection == _sections.end()) {
		warning("ConfigFile::getString(): no current section");
		return false;
	}

	ConfigFileKeyMap::iterator entry = _currentSection->second.find(Common::String(key));
	if (entry == _currentSection->second.end())
		return false;

	*value = entry->second;
	return true;
}

Common::String ConfigFile::getString(const char *key, const char *defaultValue) {
	Common::String value;

	if (!getString(key, &value))
		value = defaultValue;

	return value;
}

bool ConfigFile::getInt(const char *key, int32 *value) {
	Common::String text;

	if (getString(key, &text) && text.size() != 0) {
		*value = atoi(text.c_str());
		return true;
	}

	return false;
}

bool ConfigFile::getBool(const char *key, bool *value) {
	Common::String text;
	return getString(key, &text) && Gk3Engine::fromString(text.c_str(), value);
}

bool ConfigFile::getFloat(const char *key, float *value) {
	Common::String text;

	if (getString(key, &text) && text.size() != 0) {
		*value = Gk3Engine::parseFloat(text.c_str());
		return true;
	}

	return false;
}

bool ConfigFile::getColor(const char *key, uint32 *color) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer("/", text.c_str(), false);
		int32 red = 0;
		int32 green = 0;
		int32 blue = 0;
		if (tokenizer.getInt(&red, &ok) && ok && tokenizer.getInt(&green, &ok) && ok && tokenizer.getInt(&blue, &ok) && ok)
			*color = (uint8)red | ((uint8)green << 8) | ((uint8)blue << 16);
		else
			ok = false;
	}

	return ok;
}

bool ConfigFile::getPoint(const char *key, int32 *point) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",", text.c_str(), false);
		int32 x = 0;
		int32 y = 0;
		if (tokenizer.getInt(&x, &ok) && ok && tokenizer.getInt(&y, &ok) && ok) {
			point[0] = x;
			point[1] = y;
		} else {
			ok = false;
		}
	}

	return ok;
}

bool ConfigFile::getSize(const char *key, int32 *size) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",Xx", text.c_str(), true);
		int32 width = 0;
		int32 height = 0;
		if (tokenizer.getInt(&width, &ok) && ok && tokenizer.getInt(&height, &ok) && ok) {
			size[0] = width;
			size[1] = height;
		} else {
			ok = false;
		}
	}

	return ok;
}

bool ConfigFile::getRect(const char *key, Rect *rect) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",", text.c_str(), false);
		int32 left = 0;
		int32 top = 0;
		int32 right = 0;
		int32 bottom = 0;
		if (tokenizer.getInt(&left, &ok) && ok && tokenizer.getInt(&top, &ok) && ok && tokenizer.getInt(&right, &ok) && ok && tokenizer.getInt(&bottom, &ok) && ok) {
			rect->left = left;
			rect->top = top;
			rect->right = right;
			rect->bottom = bottom;
		} else {
			ok = false;
		}
	}

	return ok;
}

bool ConfigFile::getRectF(const char *key, float *rect) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",", text.c_str(), false);
		float left = 0;
		float top = 0;
		float right = 0;
		float bottom = 0;
		if (tokenizer.getFloat(&left, &ok) && ok && tokenizer.getFloat(&top, &ok) && ok && tokenizer.getFloat(&right, &ok) && ok && tokenizer.getFloat(&bottom, &ok) && ok) {
			rect[0] = left;
			rect[1] = top;
			rect[2] = right;
			rect[3] = bottom;
		} else {
			ok = false;
		}
	}

	return ok;
}

bool ConfigFile::getPointF(const char *key, float *point) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",", text.c_str(), false);
		float x = 0;
		float y = 0;
		if (tokenizer.getFloat(&x, &ok) && ok && tokenizer.getFloat(&y, &ok) && ok) {
			point[0] = x;
			point[1] = y;
		} else {
			ok = false;
		}
	}

	return ok;
}

bool ConfigFile::getVector3(const char *key, float *vector) {
	Common::String text;
	bool ok = false;

	if (getString(key, &text) && text.size() != 0) {
		StringTokenizer tokenizer(",", text.c_str(), false);
		float x = 0;
		float y = 0;
		float z = 0;
		if (tokenizer.getFloat(&x, &ok) && ok && tokenizer.getFloat(&y, &ok) && ok && tokenizer.getFloat(&z, &ok) && ok) {
			vector[0] = x;
			vector[1] = y;
			vector[2] = z;
		} else {
			ok = false;
		}
	}

	return ok;
}

int32 ConfigFile::getInt(const char *key, int32 defaultValue) {
	int32 value = 0;
	if (getInt(key, &value))
		return value;

	return defaultValue;
}

bool ConfigFile::getBool(const char *key, bool defaultValue) {
	bool value = false;
	if (getBool(key, &value))
		return value;

	return defaultValue;
}

float ConfigFile::getFloat(const char *key, float defaultValue) {
	float value = 0;
	if (getFloat(key, &value))
		return value;

	return defaultValue;
}

uint32 ConfigFile::getColor(const char *key, uint32 defaultValue) {
	uint32 value = 0;
	if (getColor(key, &value))
		return value;

	return defaultValue;
}

int32 *ConfigFile::getPoint(int32 *out, const char *key, const int32 *defaultValue) {
	int32 point[2] = { 0, 0 };

	if (getPoint(key, point)) {
		out[0] = point[0];
		out[1] = point[1];
	} else {
		out[0] = defaultValue[0];
		out[1] = defaultValue[1];
	}

	return out;
}

int32 *ConfigFile::getSize(int32 *out, const char *key, const int32 *defaultValue) {
	int32 size[2] = { 0, 0 };

	if (getSize(key, size)) {
		out[0] = size[0];
		out[1] = size[1];
	} else {
		out[0] = defaultValue[0];
		out[1] = defaultValue[1];
	}

	return out;
}

Rect *ConfigFile::getRect(Rect *out, const char *key, const Rect *defaultValue) {
	Rect rect;

	if (!getRect(key, &rect))
		rect = *defaultValue;

	*out = rect;
	return out;
}

float *ConfigFile::getRectF(float *out, const char *key, const float *defaultValue) {
	float rect[4] = { 0, 0, 0, 0 };

	if (!getRectF(key, rect)) {
		rect[0] = defaultValue[0];
		rect[1] = defaultValue[1];
		rect[2] = defaultValue[2];
		rect[3] = defaultValue[3];
	}

	out[0] = rect[0];
	out[1] = rect[1];
	out[2] = rect[2];
	out[3] = rect[3];
	return out;
}

float *ConfigFile::getPointF(float *out, const char *key, const float *defaultValue) {
	float point[2] = { 0, 0 };

	if (!getPointF(key, point)) {
		point[0] = defaultValue[0];
		point[1] = defaultValue[1];
	}

	out[0] = point[0];
	out[1] = point[1];
	return out;
}

float *ConfigFile::getVector3(float *out, const char *key, const float *defaultValue) {
	float vector[3] = { 0, 0, 0 };

	if (!getVector3(key, vector)) {
		vector[0] = defaultValue[0];
		vector[1] = defaultValue[1];
		vector[2] = defaultValue[2];
	}

	out[0] = vector[0];
	out[1] = vector[1];
	out[2] = vector[2];
	return out;
}

void ConfigFile::getBlitFx(void *effect, const char *name) {
	BlitFx *blitFx = static_cast<BlitFx *>(effect);
	Common::String prefix(name);
	Common::String function = getString((prefix + "Function").c_str(), "");

	blitFx->function = Gk3Engine::stringsEqualIgnoreCase(function.c_str(), "Add");
	blitFx->srcOpacity = getFloat((prefix + "Source Opacity").c_str(), 1.0f);
	blitFx->dstOpacity = getFloat((prefix + "Destination Opacity").c_str(), 1.0f);

	Common::String alphaChannel = getString((prefix + "Alpha Channel").c_str(), "");
	if (alphaChannel.size() != 0)
		blitFx->alphaChannel = g_engine->getBitmap8(alphaChannel.c_str(), 0);
	else
		blitFx->alphaChannel = 0;

	if (alphaChannel.size() != 0 && function.size() == 0)
		blitFx->function = 1;
}

int32 ConfigFile::getSectionNames(Common::Array<Common::String> *names) {
	for (ConfigFileSectionMap::iterator section = _sections.begin(); section != _sections.end(); ++section)
		names->push_back(section->first);

	return (int32)_sections.size();
}

int32 ConfigFile::getSectionLines(Common::Array<Common::String> *lines) {
	if (_currentSection == _sections.end()) {
		warning("ConfigFile::getSectionLines(): no current section");
		return 0;
	}

	for (ConfigFileKeyMap::iterator entry = _currentSection->second.begin(); entry != _currentSection->second.end(); ++entry)
		lines->push_back(entry->first);

	return (int32)_currentSection->second.size();
}

int32 ConfigFile::getSectionKeys(Common::Array<Common::String> *keys) {
	if (_currentSection == _sections.end()) {
		warning("ConfigFile::getSectionKeys(): no current section");
		return 0;
	}

	for (ConfigFileKeyMap::iterator entry = _currentSection->second.begin(); entry != _currentSection->second.end(); ++entry)
		keys->push_back(entry->first);

	return (int32)_currentSection->second.size();
}

bool ConfigDupCheck::reportDuplicateKeys() {
	if (!load(nullptr)) {
		Gk3Engine::report(__FILE__, __LINE__, 6, 0, "Unable to load file %s\n", getFileName());
		return false;
	}

	ReportScope *scope = nullptr;
	GConfigSection *sectionIterator;

	for (const char *section = getFirstSectionName(&sectionIterator); section; section = getNextSectionName(&sectionIterator)) {
		restoreSection(&sectionIterator);

		Common::StableMap<Common::String, bool, StringLessNoCase> keys;
		GConfigEntry *entryIterator;

		for (const char *key = getFirstKey(&entryIterator); key; key = getNextKey(&entryIterator)) {
			if (!entryIterator->value)
				continue;

			Common::String keyText = key;

			if (keys.find(keyText) != keys.end()) {
				if (!scope)
					scope = new ReportScope(__FILE__, __LINE__, 6, nullptr);

				scope->print("Duplicate found in section '%s': key is '%s'\n", section, key);
			} else {
				keys[keyText] = true;
			}
		}
	}

	delete scope;
	return true;
}

StaticConfig::StaticConfig() : ConfigFile("game.cfg", "game") {
	ClassInfo::registerObject("StaticConfig", this);

	_currentMagic = 1;
	ConfigFile::load(true);
	mergeLocalConfig();
}

StaticConfig::StaticConfig(int dynamicCtor) : ConfigFile(dynamicCtor) {
	ClassInfo::registerObject("StaticConfig", this);

	_currentMagic = 0;
}

StaticConfig::~StaticConfig() {
	ClassInfo::unregisterObject("StaticConfig", this);
}

StaticConfig *StaticConfig::createInstance() {
	return new StaticConfig(0);
}

void StaticConfig::serializeFieldsCallback(StaticConfig *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void StaticConfig::serializeFields(Persist *persist, int version) {
	const uint16 defaultZero = 0;

	Persist::persistValue(persist, "mCurrentMagic", &_currentMagic, &defaultZero);

	if (!persist->isSaving()) {
		clear();
		mergeLocalConfig();
	}
}

ClassInfo *StaticConfig::initClassInfo() {
	static const char *const parents[] = {"ConfigFile"};

	return new ClassInfo("StaticConfig", 1, 260, 200, reinterpret_cast<CreateInstanceFunction>(&StaticConfig::createInstance), reinterpret_cast<PersistCallbackFunction>(&StaticConfig::serializeFieldsCallback), nullptr, 1, parents);
}

void *StaticConfig::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "StaticConfig", kInstanceKindHeap);
}

void StaticConfig::operator delete(void *block) {
	ClassInfo::freeObject(block);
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
