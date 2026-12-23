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
#include "gk3/base/point.h"
#include "gk3/base/rect.h"
#include "gk3/base/string_tokenizer.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vec4.h"

namespace Gk3 {

static const char kBase64Alphabet[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static const byte kBase64InvalidSymbol = 0x40;
static const byte kBase64LastSymbol = 0x3F;

int32 Gk3Engine::base64Encode(const byte *data, int32 size, char *out) {
	if (size < 0) {
		warning("Gk3Engine::base64Encode(): negative size %d", size);
		size = 0;
	}

	char *cursor = out;
	int32 groups = (size + 2) / 3;
	int32 paddedSize = 3 * groups;

	for (int32 group = 0; group < groups; group++) {
		int32 offset = 3 * group;
		byte first = data[offset];
		byte second = (offset + 1 < size) ? data[offset + 1] : 0;
		byte third = (offset + 2 < size) ? data[offset + 2] : 0;

		*cursor++ = kBase64Alphabet[first >> 2];
		*cursor++ = kBase64Alphabet[((first & 3) << 4) | (second >> 4)];
		*cursor++ = kBase64Alphabet[((second & 0xF) << 2) | (third >> 6)];
		*cursor++ = kBase64Alphabet[third & 0x3F];
	}

	if (paddedSize == size + 1) {
		cursor[-1] = '=';
	} else if (paddedSize == size + 2) {
		cursor[-1] = '=';
		cursor[-2] = '=';
	}

	*cursor = '\0';
	return (int32)(cursor - out);
}

int32 Gk3Engine::base64Decode(const char *text, byte *out, int32 maxBytes) {
	byte table[256];

	memset(table, kBase64InvalidSymbol, sizeof(table));

	for (int32 i = 0; i < 64; i++)
		table[(byte)kBase64Alphabet[i]] = (byte)i;

	while (*text == ' ' || *text == '\t')
		text++;

	int32 textLength = (int32)strlen(text);
	int32 count = 0;
	while (table[(byte)text[count]] <= kBase64LastSymbol)
		count++;

	int32 total = 3 * ((count + 3) / 4);
	int32 length = count;

	if (total > maxBytes)
		length = 4 * maxBytes / 3;

	if (length < 0) {
		warning("Gk3Engine::base64Decode(): negative byte limit %d", maxBytes);
		length = 0;
	}

	int32 quads = (length + 3) >> 2;
	byte *cursor = out;

	for (int32 quad = 0; quad < quads; quad++) {
		byte symbols[4];

		for (int32 i = 0; i < 4; i++) {
			int32 index = 4 * quad + i;

			symbols[i] = (index < textLength) ? table[(byte)text[index]] : kBase64InvalidSymbol;
		}

		cursor[0] = (byte)((symbols[0] << 2) | (symbols[1] >> 4));
		cursor[1] = (byte)((symbols[1] << 4) | (symbols[2] >> 2));
		cursor[2] = (byte)((symbols[2] << 6) | symbols[3]);
		cursor += 3;
	}

	if ((length & 3) != 0) {
		int32 index = 4 * quads - 2;
		byte symbol = (index < textLength) ? table[(byte)text[index]] : kBase64InvalidSymbol;

		if (symbol > kBase64LastSymbol)
			return total - 2;

		return total - 1;
	}

	return total;
}

StringTokenizer::StringTokenizer(const char *delimiters, const char *text, bool anyChar) {
	reset(delimiters, text, anyChar);
}

bool StringTokenizer::reset(const char *delimiters, const char *text, bool anyChar) {
	_delimiters = delimiters;
	_text = text;
	_anyChar = anyChar;
	return anyChar;
}

bool StringTokenizer::getToken(Common::String *token, bool trim) {
	token->clear();

	if (!_text || !*_text)
		return false;

	const char *delimiter;

	if (_anyChar) {
		delimiter = _text + strcspn(_text, _delimiters);
		if (!*delimiter)
			delimiter = nullptr;
	} else {
		delimiter = strstr(_text, _delimiters);
	}

	if (!delimiter) {
		token->assign(_text);
		_text = nullptr;

		if (trim)
			token->trim();

		return true;
	}

	if (delimiter != _text) {
		const char *end = delimiter - 1;

		if (trim) {
			while (Common::isSpace(*_text))
				_text++;

			while (end >= _text && Common::isSpace(*end))
				end--;
		}

		if (end < _text) {
			warning("StringTokenizer::getToken(): token made only of white space");
		} else {
			*token = Common::String(_text, (uint32)(end - _text + 1));
			_text = end + 1;
		}
	}

	if (_anyChar)
		_text++;
	else
		_text += strlen(_delimiters);

	return true;
}

bool StringTokenizer::getInt(int32 *value, bool *ok) {
	Common::String token;

	if (ok)
		*ok = true;

	bool result = getToken(&token, true);
	if (result) {
		if (!token.empty())
			*value = atoi(token.c_str());
		else if (ok)
			*ok = false;
	}

	return result;
}

bool StringTokenizer::getFloat(float *value, bool *ok) {
	Common::String token;

	if (ok)
		*ok = true;

	bool result = getToken(&token, true);
	if (result) {
		if (!token.empty())
			*value = Gk3Engine::parseFloat(token.c_str());
		else if (ok)
			*ok = false;
	}

	return result;
}

static const double kMinNormalDouble = 2.2250738585072014e-308;

bool Gk3Engine::skipPastChar(const char **text, char delimiter) {
	if (*text == nullptr || delimiter == '\0') {
		warning("Gk3Engine::skipPastChar(): null text or null delimiter");
		return false;
	}

	*text = strchr(*text, delimiter);

	if (*text == nullptr)
		return false;

	(*text)++;
	return true;
}

const char *Gk3Engine::toString(bool value) {
	return value ? "true" : "false";
}

Common::String Gk3Engine::toString(char value) {
	return Common::String(&value, 1);
}

Common::String Gk3Engine::toString(uint8 value) {
	return toString((unsigned long)value);
}

Common::String Gk3Engine::toString(int16 value) {
	return toString((int32)value);
}

Common::String Gk3Engine::toString(uint16 value) {
	return toString((unsigned long)value);
}

Common::String Gk3Engine::toString(int32 value) {
	return Common::String::format("%d", value);
}

Common::String Gk3Engine::toString(unsigned long value) {
	return Common::String::format("%u", (uint32)value);
}

Common::String Gk3Engine::toString(uint32 value) {
	return Common::String::format("%u", value);
}

Common::String Gk3Engine::toString(float value) {
	return Common::String::format("%f", value);
}

Common::String Gk3Engine::toString(double value) {
	return Common::String::format("%f", value);
}

Common::String Gk3Engine::toString(const Vec3 *value) {
	return Common::String::format("%f,%f,%f", value->x, value->y, value->z);
}

Common::String Gk3Engine::toString(const Vec2 *value) {
	return Common::String::format("%f,%f", value->x, value->y);
}

Common::String Gk3Engine::toString(const Rect *value) {
	return Common::String::format("%d,%d,%d,%d", value->left, value->top, value->right, value->bottom);
}

Common::String Gk3Engine::toString(const Vec4 *value) {
	return Common::String::format("%f,%f,%f,%f", value->minX, value->minY, value->maxX, value->maxY);
}

Common::String Gk3Engine::toString(const Point *value) {
	return Common::String::format("%d,%d", value->x, value->y);
}

Common::String Gk3Engine::handleToString(uint32 handle) {
	Common::String result;

	if (handle) {
		Common::String high = toString((uint16)(handle >> 16));
		Common::String low = toString((uint16)handle);

		result = low + ":" + high;
	}

	return result;
}

bool Gk3Engine::handleFromString(const char *text, int *handle) {
	if (*text == '\0') {
		*handle = 0;
		return true;
	}

	int32 low;
	int32 high;

	if (!fromString(text, &low) || !skipPastChar(&text, ':') || !fromString(text, &high))
		return false;

	*handle = ((uint32)high << 16) | ((uint32)low & 0xFFFF);
	return true;
}

bool Gk3Engine::fromString(const char *text, bool *value) {
	if (text == nullptr || *text == '\0')
		return false;

	switch (*text) {
	case '0':
	case '1':
	case '2':
	case '3':
	case '4':
	case '5':
	case '6':
	case '7':
	case '8':
	case '9': {
		int32 number;

		if (!fromString(text, &number))
			return false;

		*value = number != 0;
		return true;
	}
	case 'F':
	case 'N':
	case 'f':
	case 'n':
		*value = false;
		return true;
	case 'T':
	case 'Y':
	case 't':
	case 'y':
		*value = true;
		return true;
	default:
		return false;
	}
}

bool Gk3Engine::fromString(const char *text, char *value) {
	if (text == nullptr) {
		warning("Gk3Engine::fromString(): null text");
		return false;
	}

	*value = *text;
	return *text != '\0';
}

bool Gk3Engine::fromString(const char *text, uint8 *value) {
	unsigned long number;

	if (!fromString(text, &number) || number > 0xFF)
		return false;

	*value = (uint8)number;
	return true;
}

bool Gk3Engine::fromString(const char *text, int16 *value) {
	int32 number;

	if (!fromString(text, &number) || number > 0x7FFF || number < -32768)
		return false;

	*value = (int16)number;
	return true;
}

bool Gk3Engine::fromString(const char *text, uint16 *value) {
	unsigned long number;

	if (!fromString(text, &number) || number > 0xFFFF)
		return false;

	*value = (uint16)number;
	return true;
}

bool Gk3Engine::fromString(const char *text, int32 *value) {
	if (text == nullptr) {
		warning("Gk3Engine::fromString(): null text");
		return false;
	}

	uint32 base = 10;

	if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		base = 16;
		text += 2;
	}

	*value = (int32)parseInteger(text, base, false);
	return true;
}

bool Gk3Engine::fromString(const char *text, unsigned long *value) {
	if (text == nullptr) {
		warning("Gk3Engine::fromString(): null text");
		return false;
	}

	uint32 base = 10;

	if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		base = 16;
		text += 2;
	}

	*value = parseInteger(text, base, true);
	return true;
}

bool Gk3Engine::fromString(const char *text, uint32 *value) {
	if (text == nullptr) {
		warning("Gk3Engine::fromString(): null text");
		return false;
	}

	uint32 base = 10;

	if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		base = 16;
		text += 2;
	}

	*value = parseInteger(text, base, true);
	return true;
}

bool Gk3Engine::fromString(const char *text, float *value) {
	double number;

	if (!fromString(text, &number))
		return false;

	*value = chopToFloat(number);
	return true;
}

bool Gk3Engine::fromString(const char *text, double *value) {
	if (text == nullptr) {
		warning("Gk3Engine::fromString(): null text");
		return false;
	}

	*value = parseDouble(text);
	return true;
}

bool Gk3Engine::fromString(const char *text, Vec3 *value) {
	return fromString(text, &value->x) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->y) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->z);
}

bool Gk3Engine::fromString(const char *text, Vec2 *value) {
	return fromString(text, &value->x) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->y);
}

bool Gk3Engine::fromString(const char *text, Rect *value) {
	return fromString(text, &value->left) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->top) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->right) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->bottom);
}

bool Gk3Engine::fromString(const char *text, Vec4 *value) {
	return fromString(text, &value->minX) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->minY) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->maxX) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->maxY);
}

bool Gk3Engine::fromString(const char *text, Point *value) {
	return fromString(text, &value->x) &&
		skipPastChar(&text, ',') &&
		fromString(text, &value->y);
}

uint32 Gk3Engine::parseInteger(const char *text, uint32 base, bool isUnsigned) {
	const char *current = text;
	while (Common::isSpace(*current))
		current++;

	bool negative = false;

	if (*current == '-') {
		negative = true;
		current++;
	} else if (*current == '+') {
		current++;
	}

	if (base == 16 && current[0] == '0' && (current[1] == 'x' || current[1] == 'X'))
		current += 2;

	uint32 limit = 0xFFFFFFFF / base;
	uint32 limitDigit = 0xFFFFFFFF % base;
	uint32 number = 0;
	bool hasDigits = false;
	bool overflow = false;

	while (true) {
		uint32 digit;

		if (*current >= '0' && *current <= '9')
			digit = *current - '0';
		else if (*current >= 'A' && *current <= 'Z')
			digit = *current - 'A' + 10;
		else if (*current >= 'a' && *current <= 'z')
			digit = *current - 'a' + 10;
		else
			break;

		if (digit >= base)
			break;

		hasDigits = true;

		if (number < limit || (number == limit && digit <= limitDigit))
			number = number * base + digit;
		else
			overflow = true;

		current++;
	}

	if (!hasDigits)
		return 0;

	if (overflow || (!isUnsigned && ((negative && number > 0x80000000) || (!negative && number > 0x7FFFFFFF)))) {
		if (isUnsigned)
			number = 0xFFFFFFFF;
		else
			number = negative ? 0x80000000 : 0x7FFFFFFF;
	}

	if (negative)
		number = 0 - number;

	return number;
}

double Gk3Engine::parseDouble(const char *text) {
	const char *current = text;
	while (Common::isSpace(*current))
		current++;

	Common::String number;

	if (*current == '+' || *current == '-') {
		number += *current;
		current++;
	}

	uint32 digitCount = 0;

	while (Common::isDigit(*current)) {
		number += *current;
		current++;
		digitCount++;
	}

	if (*current == '.') {
		number += *current;
		current++;

		while (Common::isDigit(*current)) {
			number += *current;
			current++;
			digitCount++;
		}
	}

	if (digitCount == 0)
		return 0.0;

	if (*current == 'e' || *current == 'E' || *current == 'd' || *current == 'D') {
		const char *exponent = current + 1;
		Common::String exponentSign;

		if (*exponent == '+' || *exponent == '-') {
			exponentSign += *exponent;
			exponent++;
		}

		if (Common::isDigit(*exponent)) {
			number += 'e';
			number += exponentSign;

			while (Common::isDigit(*exponent)) {
				number += *exponent;
				exponent++;
			}
		}
	}

	double result = strtod(number.c_str(), nullptr);
	if ((result > 0.0 && result < kMinNormalDouble) || (result < 0.0 && result > -kMinNormalDouble))
		result = 0.0;

	return result;
}

float Gk3Engine::parseFloat(const char *text) {
	return chopToFloat(parseDouble(text));
}

} // End of namespace Gk3
