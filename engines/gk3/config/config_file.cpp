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

#include "gk3/gk3.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/config/config_file.h"
#include "gk3/graphics/blit_fx.h"

namespace Gk3 {

ConfigFile::ConfigFile(const char *filename, const char *basename) : ConfigParser(filename, basename) {
	clearSections();
}

ConfigFile::ConfigFile(int dynamicCtor) : ConfigParser(dynamicCtor) {
	clearSections();
}

ConfigFile::~ConfigFile() {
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
		*value = (float)atof(text.c_str());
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

} // End of namespace Gk3
