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

#include "common/str.h"
#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vec4.h"

namespace Gk3 {

static const float kDegreesToRadians = 0.017453292f;
static const double kMaxAngleDegrees = 1.0e9;

bool Gk3Engine::isBlankLine(const char *text) {
	const char *current = text;
	while (*current == ' ' || *current == '\t' || *current == '\n' || *current == '\r')
		current++;

	return *current == '\0';
}

bool Gk3Engine::isCommentLine(const char *text) {
	return text[0] == '/' && text[1] == '/';
}

int Gk3Engine::parseNoun(const char *name) {
	int noun = 0;

	stringToNoun(name, &noun);
	return noun;
}

bool Gk3Engine::isValidTimeblock(int timeblock) {
	return timeblock >= 0 && timeblock <= 17;
}

bool Gk3Engine::isDay1Timeblock(int timeblock) {
	return timeblock >= 1 && timeblock < 6;
}

bool Gk3Engine::isDay2Timeblock(int timeblock) {
	return timeblock >= 6 && timeblock < 12;
}

bool Gk3Engine::isDay3Timeblock(int timeblock) {
	return timeblock >= 12;
}

char *Gk3Engine::splitTokens(char *text, const char *delimiters) {
	char *current = text ? text : _splitCursor;
	if (!current)
		return nullptr;

	while (*current && strchr(delimiters, *current))
		current++;

	if (!*current) {
		_splitCursor = current;
		return nullptr;
	}

	char *start = current;

	while (*current && !strchr(delimiters, *current))
		current++;

	if (*current) {
		*current = '\0';
		current++;
	}

	_splitCursor = current;
	return start;
}

char *Gk3Engine::nextCommaToken(char *line) {
	if (line)
		_commaTokenCursor = line;

	if (!_commaTokenCursor)
		return nullptr;

	while (Common::isSpace(*_commaTokenCursor))
		_commaTokenCursor++;

	char *start = _commaTokenCursor;
	bool insideBraces = false;
	bool finished = false;
	while (*_commaTokenCursor && !finished) {
		switch (*_commaTokenCursor) {
		case '\n':
			*_commaTokenCursor = '\0';
			finished = true;
			break;
		case ',':
			if (!insideBraces) {
				*_commaTokenCursor = '\0';
				finished = true;
			}

			break;
		case '{':
			insideBraces = true;
			break;
		case '}':
			insideBraces = false;
			break;
		default:
			break;
		}

		_commaTokenCursor++;
	}

	if (!*_commaTokenCursor)
		_commaTokenCursor = nullptr;

	return start;
}

void Gk3Engine::setLineSource(const char *fileName, int32 lineNumber) {
	_lineFileName = fileName;
	_lineNumber = lineNumber;
}

bool Gk3Engine::parseFirstToken(char *token, char *destination) {
	char *part = splitTokens(token, ",=\n");
	if (!part)
		return false;

	while (*part && Common::isSpace(*part))
		part++;

	int32 end = (int32)strlen(part) - 1;
	while (end > 0 && Common::isSpace(part[end]))
		end--;

	part[end + 1] = '\0';
	Common::strlcpy(destination, part, kLineTokenSize);
	return true;
}

bool Gk3Engine::parseNextToken(char *destination) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	while (*part && Common::isSpace(*part))
		part++;

	int32 end = (int32)strlen(part) - 1;
	while (end > 0 && Common::isSpace(part[end]))
		end--;

	part[end + 1] = '\0';
	Common::strlcpy(destination, part, kLineTokenSize);
	return true;
}

bool Gk3Engine::parseFloat(float *value) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	*value = (float)parseDouble(part);
	return true;
}

bool Gk3Engine::parseAngle(float *value) {
	if (!parseFloat(value))
		return false;

	double angle = *value;
	if (angle >= kMaxAngleDegrees || angle <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle(): angle %f is out of range", angle);
		angle = 0.0;
	}

	while (angle >= 180.0)
		angle -= 360.0;

	while (angle <= -180.0)
		angle += 360.0;

	*value = (float)(angle * kDegreesToRadians);
	return true;
}

bool Gk3Engine::parseVec2(Vec2 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float x = (float)parseDouble(first);
	char *second = splitTokens(nullptr, "}");
	if (!second)
		return false;

	float y = (float)parseDouble(second);

	value->x = x;
	value->y = y;
	return true;
}

bool Gk3Engine::parseAngle2(Vec2 *value) {
	if (!parseVec2(value))
		return false;

	double first = value->x;
	if (first >= kMaxAngleDegrees || first <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle2(): angle %f is out of range", first);
		first = 0.0;
	}

	while (first >= 180.0)
		first -= 360.0;

	while (first <= -180.0)
		first += 360.0;

	value->x = (float)(first * kDegreesToRadians);

	double second = value->y;
	if (second >= kMaxAngleDegrees || second <= -kMaxAngleDegrees) {
		warning("Gk3Engine::parseAngle2(): angle %f is out of range", second);
		second = 0.0;
	}

	while (second >= 180.0)
		second -= 360.0;

	while (second <= -180.0)
		second += 360.0;

	value->y = (float)(second * kDegreesToRadians);
	return true;
}

bool Gk3Engine::parseVec3(Vec3 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float x = (float)parseDouble(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	float y = (float)parseDouble(second);
	char *third = splitTokens(nullptr, "}");
	if (!third)
		return false;

	float z = (float)parseDouble(third);

	value->x = x;
	value->y = y;
	value->z = z;
	return true;
}

bool Gk3Engine::parseRect4(Vec4 *value) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	float minX = (float)parseDouble(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	float minY = (float)parseDouble(second);
	char *third = splitTokens(nullptr, ",");
	if (!third)
		return false;

	float maxX = (float)parseDouble(third);
	char *fourth = splitTokens(nullptr, "}");
	if (!fourth)
		return false;

	float maxY = (float)parseDouble(fourth);

	value->minX = minX;
	value->minY = minY;
	value->maxY = maxY;
	value->maxX = maxX;
	value->sortCorners();
	return true;
}

bool Gk3Engine::parseInt(int32 *value) {
	char *part = splitTokens(nullptr, ",\n");
	if (!part)
		return false;

	*value = atoi(part);
	return true;
}

bool Gk3Engine::parseInt2(int32 *values) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	int32 x = atoi(first);
	char *second = splitTokens(nullptr, "}");
	if (!second)
		return false;

	int32 y = atoi(second);

	values[0] = x;
	values[1] = y;
	return true;
}

bool Gk3Engine::parseRect(Rect *rect) {
	char *rest = splitTokens(nullptr, "{");
	if (!rest)
		return false;

	char *first = splitTokens(rest, ",");
	if (!first)
		return false;

	int32 left = atoi(first);
	char *second = splitTokens(nullptr, ",");
	if (!second)
		return false;

	int32 top = atoi(second);
	char *third = splitTokens(nullptr, ",");
	if (!third)
		return false;

	int32 right = atoi(third);
	char *fourth = splitTokens(nullptr, "}");
	if (!fourth)
		return false;

	int32 bottom = atoi(fourth);

	rect->left = left;
	rect->top = top;
	rect->right = right;
	rect->bottom = bottom;
	return true;
}

} // End of namespace Gk3
