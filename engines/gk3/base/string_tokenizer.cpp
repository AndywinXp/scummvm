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

#include "gk3/base/string_tokenizer.h"

namespace Gk3 {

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
			token->assign(_text, end - _text + 1);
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
			*value = atof(token.c_str());
		else if (ok)
			*ok = false;
	}

	return result;
}

} // End of namespace Gk3
