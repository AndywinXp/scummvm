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

#include "gk3/sheep/s_token.h"

namespace Gk3 {

SToken::SToken() : id(0), line(0), column(0), symbolIndex(0), codeOffset(0), next(nullptr), valueType(0), value(0) {
}

int32 SToken::getConstantAs(int32 type, void *out) const {
	switch (type) {
	case 1:
		return getConstantAsInt((int32 *)out);
	case 2:
		return getConstantAsFloat((float *)out);
	case 3:
		return getConstantAsString((int32 *)out);
	default:
		break;
	}

	return 2;
}

int32 SToken::getConstantAsInt(int32 *out) const {
	int32 result = 2;
	int32 type = constantTokenType(id);

	if (type == 1) {
		result = 0;
		*out = value;
	} else if (type == 2) {
		float floatValue;

		result = 1;
		memcpy(&floatValue, &value, sizeof(floatValue));

		if (floatValue > -9.0e18f && floatValue < 9.0e18f) {
			*out = (int32)(int64)floatValue;
		} else {
			warning("SToken::getConstantAsInt(): float constant out of range");
			*out = 0;
		}
	}

	return result;
}

int32 SToken::getConstantAsFloat(float *out) const {
	int32 result = 2;
	int32 type = constantTokenType(id);

	if (type == 1) {
		result = 0;
		*out = (float)(double)value;
	} else if (type == 2) {
		float floatValue;

		result = 0;
		memcpy(&floatValue, &value, sizeof(floatValue));
		*out = floatValue;
	}

	return result;
}

int32 SToken::getConstantAsString(int32 *out) const {
	int32 result = 2;

	if (constantTokenType(id) == 3) {
		result = 0;
		*out = symbolIndex;
	}

	return result;
}

int32 SToken::set(int32 tokenId, int32 tokenLine, int32 tokenColumn, int32 tokenCodeOffset) {
	line = tokenLine;
	column = tokenColumn;
	id = tokenId;
	codeOffset = tokenCodeOffset;
	return tokenId;
}

void SToken::linkCopy(const SToken *source) {
	SToken *copy = new SToken(*source);

	next = copy;
}

void SToken::appendCopy(const SToken *source) {
	SToken *last = this;

	while (last->next)
		last = last->next;

	last->linkCopy(source);
}

void SToken::freeChain() {
	SToken *current = next;

	while (current) {
		SToken *following = current->next;

		delete current;
		current = following;
	}

	next = nullptr;
}

int32 SToken::constantTokenType(int32 tokenId) {
	if (tokenId == 258)
		return 2;

	if (tokenId == 259)
		return 3;

	return 1;
}

int32 SToken::typeKeywordTokenType(int32 tokenId) {
	if (tokenId == 269)
		return 2;

	if (tokenId == 270)
		return 3;

	return 1;
}

bool SToken::isConstantToken(int32 tokenId) {
	return tokenId >= 257 && tokenId <= 259;
}

} // End of namespace Gk3
