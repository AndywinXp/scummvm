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

#ifndef GK3_BASE_STRING_TOKENIZER_H
#define GK3_BASE_STRING_TOKENIZER_H

#include "common/scummsys.h"
#include "common/str.h"

namespace Gk3 {

class StringTokenizer {
public:
	StringTokenizer(const char *delimiters, const char *text, bool anyChar);
	virtual ~StringTokenizer() {}

	bool reset(const char *delimiters, const char *text, bool anyChar);
	virtual bool getToken(Common::String *token, bool trim);
	bool getInt(int32 *value, bool *ok);
	bool getFloat(float *value, bool *ok);

	const char *getText() const { return _text; }

private:
	const char *_delimiters;
	const char *_text;
	bool _anyChar;
};

} // End of namespace Gk3

#endif // GK3_BASE_STRING_TOKENIZER_H
