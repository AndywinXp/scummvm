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
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/vec3.h"
#include "gk3/resources/g_stream.h"

namespace Gk3 {

static const int32 kLineBufferSize = 1000;
static const int32 kTokenBufferSize = 80;
static const int32 kIntLineBufferSize = 600;

char *Gk3Engine::skipWhitespace(char *text) {
	char *current = text;
	while (*current && Common::isSpace(*current))
		current++;

	return current;
}

char *Gk3Engine::getNextToken(char *destination, int32 size, char *source) {
	*destination = 0;

	if (!source)
		return nullptr;

	char *token = skipWhitespace(source);
	char *current = token;
	if (!*current)
		return nullptr;

	while (*current && *current != ',')
		current++;

	if (*current) {
		*current = 0;
		current++;
	}

	copyStringTruncating(destination, token, size, -1);
	return current;
}

char *Gk3Engine::parseNextInt(int32 *value, char *source) {
	char token[kTokenBufferSize];

	*value = 0;

	char *next = getNextToken(token, kTokenBufferSize, source);
	if (!next || (!Common::isDigit(token[0]) && token[0] != '-'))
		return nullptr;

	const char *current = token;
	bool negative = *current == '-';
	uint32 number = 0;

	if (negative)
		current++;

	while (Common::isDigit(*current)) {
		number = number * 10 + (*current - '0');
		current++;
	}

	*value = negative ? (int32)(0 - number) : (int32)number;
	return next;
}

char *Gk3Engine::parseNextFloat(float *value, char *source) {
	char token[kTokenBufferSize];

	*value = 0.0f;

	char *next = getNextToken(token, kTokenBufferSize, source);
	if (!next)
		return nullptr;

	const char *current = token;
	while (Common::isSpace(*current))
		current++;

	if (*current == '+' || *current == '-')
		current++;

	if (!Common::isDigit(*current) && !(*current == '.' && Common::isDigit(current[1])))
		return nullptr;

	*value = (float)parseDouble(token);
	return next;
}

char *Gk3Engine::parseNextVec3(Vec3 *value, char *source) {
	char *next = parseNextFloat(&value->x, source);

	if (next) {
		next = parseNextFloat(&value->y, next);

		if (next)
			return parseNextFloat(&value->z, next);
	}

	return next;
}

bool Gk3Engine::readConfigLine(GStream *stream, char *destination, int32 size, int32 *lineNumber, bool stripComments) {
	char line[kLineBufferSize];

	if (size < 1) {
		warning("Gk3Engine::readConfigLine(): invalid buffer size %d", size);
		return false;
	}

	*destination = 0;

	if (!stream->readLine(line, kLineBufferSize - 1))
		return false;

	while (true) {
		(*lineNumber)++;

		char *start = skipWhitespace(line);
		if (start != line)
			memmove(line, start, strlen(start) + 1);

		int32 end = (int32)strlen(line);
		while (end > 0 && Common::isSpace(line[end - 1])) {
			end--;
			line[end] = 0;
		}

		if (!stripComments)
			break;

		if (line[0]) {
			int32 comment = 0;
			while (line[comment] && !(line[comment] == '/' && line[comment + 1] == '/'))
				comment++;

			if (line[comment]) {
				int32 before = comment - 1;
				while (before > 0 && Common::isSpace(line[before]))
					before--;

				line[before + 1] = 0;
			}

			if (line[0])
				break;
		}

		if (!stream->readLine(line, kLineBufferSize - 1))
			return false;
	}

	int32 copied = 0;
	while (copied < size - 1 && line[copied]) {
		destination[copied] = line[copied];
		copied++;
	}

	while (copied < size) {
		destination[copied] = 0;
		copied++;
	}

	return true;
}

bool Gk3Engine::readInt(GStream *stream, int32 *value, int32 *lineNumber) {
	char buffer[kIntLineBufferSize];

	if (!readConfigLine(stream, buffer, kIntLineBufferSize, lineNumber, true))
		return false;

	const char *current = buffer;
	while (Common::isSpace(*current))
		current++;

	bool negative = *current == '-';

	if (*current == '-' || *current == '+')
		current++;

	if (!Common::isDigit(*current))
		return false;

	uint32 number = 0;

	while (Common::isDigit(*current)) {
		number = number * 10 + (*current - '0');
		current++;
	}

	*value = negative ? (int32)(0 - number) : (int32)number;
	return true;
}

} // End of namespace Gk3
