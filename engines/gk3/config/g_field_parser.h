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

#ifndef GK3_CONFIG_G_FIELD_PARSER_H
#define GK3_CONFIG_G_FIELD_PARSER_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/config/string_less_no_case.h"

namespace Gk3 {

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

#endif // GK3_CONFIG_G_FIELD_PARSER_H
