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
#include "gk3/base/math_types.h"
#include "gk3/resources/streams.h"

namespace Gk3 {

static const int32 kLineBufferSize = 1000;
static const int32 kTokenBufferSize = 80;
static const int32 kIntLineBufferSize = 600;

static const char *const kBlitFunctionNames[2] = { "None", "Add" };
static const char *const kNoneOldNames[2] = { "None", "Old" };
static const char *const kShadowTypeNames[3] = { "None", "Blobby", "Model" };
static const char *const kSceneShadeModeNames[5] = { "Hide", "WireframeNoFill", "Wireframe", "Plain", "LMaps" };
static const char *const kModelShadeModeNames[6] = { "Hide", "WireframeNoFill", "Wireframe", "Plain", "Flat", "Diffuse" };
static const char *const kSurfaceQualityNames[3] = { "Low", "Normal", "High" };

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

bool Gk3Engine::copyTokenChecked(const char *fileName, int32 lineNumber, char *destination, const char *token, int32 size, int32 length) {
	bool result = copyStringTruncating(destination, token, size, length);
	if (!result && isDeveloperMode())
		warning("Token too long in '%s' line %d (cannot be longer than %d chars). Token is '%20s'...", fileName, lineNumber, size, token);

	return result;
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

	*value = parseFloat(token);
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

Common::String Gk3Engine::unescapeString(const Common::String &text) {
	Common::String result;
	uint32 length = text.size();

	for (uint32 i = 0; i < length; i++) {
		if (text[i] == '\\' && i + 1 < length) {
			i++;

			switch (text[i]) {
			case '\\':
				result += '\\';
				break;

			case 'n':
				result += '\n';
				break;

			case 'r':
				result += '\r';
				break;

			case 't':
				result += '\t';
				break;

			default:
				result += '\\';
				result += text[i];
				break;
			}
		} else {
			result += text[i];
		}
	}

	return result;
}

const char *Gk3Engine::blitFunctionToString(int value) {
	if (value < 0 || value >= 2) {
		warning("Gk3Engine::blitFunctionToString(): value %d out of range", value);
		return "";
	}

	return kBlitFunctionNames[value];
}

bool Gk3Engine::parseBlitFunction(const char *text, int *value) {
	for (int i = 0; i < 2; i++) {
		if (scumm_stricmp(text, kBlitFunctionNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::noneOldToString(int value) {
	if (value < 0 || value >= 2) {
		warning("Gk3Engine::noneOldToString(): value %d out of range", value);
		return "";
	}

	return kNoneOldNames[value];
}

bool Gk3Engine::parseNoneOld(const char *text, int *value) {
	for (int i = 0; i < 2; i++) {
		if (scumm_stricmp(text, kNoneOldNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::shadowTypeToString(int value) {
	if (value < 0 || value >= 3) {
		warning("Gk3Engine::shadowTypeToString(): value %d out of range", value);
		return "";
	}

	return kShadowTypeNames[value];
}

bool Gk3Engine::parseShadowType(const char *text, int *value) {
	for (int i = 0; i < 3; i++) {
		if (scumm_stricmp(text, kShadowTypeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::sceneShadeModeToString(int value) {
	if (value < 0 || value >= 5) {
		warning("Gk3Engine::sceneShadeModeToString(): value %d out of range", value);
		return "";
	}

	return kSceneShadeModeNames[value];
}

bool Gk3Engine::parseSceneShadeMode(const char *text, int *value) {
	for (int i = 0; i < 5; i++) {
		if (scumm_stricmp(text, kSceneShadeModeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::modelShadeModeToString(int value) {
	if (value < 0 || value >= 6) {
		warning("Gk3Engine::modelShadeModeToString(): value %d out of range", value);
		return "";
	}

	return kModelShadeModeNames[value];
}

bool Gk3Engine::parseModelShadeMode(const char *text, int *value) {
	for (int i = 0; i < 6; i++) {
		if (scumm_stricmp(text, kModelShadeModeNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

const char *Gk3Engine::surfaceQualityToString(int value) {
	if (value < 0 || value >= 3) {
		warning("Gk3Engine::surfaceQualityToString(): value %d out of range", value);
		return "";
	}

	return kSurfaceQualityNames[value];
}

bool Gk3Engine::parseSurfaceQuality(const char *text, int *value) {
	for (int i = 0; i < 3; i++) {
		if (scumm_stricmp(text, kSurfaceQualityNames[i]) == 0) {
			*value = i;
			return true;
		}
	}

	return false;
}

void Gk3Engine::splitFileExtension(const char *path, Common::String *baseName, Common::String *extension) {
	*baseName = path;

	uint32 position = baseName->findLastOf('.');
	if (position != Common::String::npos) {
		*extension = baseName->substr(position);
		baseName->erase(position);
	}
}

} // End of namespace Gk3
