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

#include "common/debug.h"

#include "gk3/config/g_field_parser.h"

namespace Gk3 {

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
