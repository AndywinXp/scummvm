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

#ifndef GK3_CONFIG_CONFIG_SCANNER_H
#define GK3_CONFIG_CONFIG_SCANNER_H

#include "common/scummsys.h"

namespace Gk3 {

class ConfigParser;

class ConfigScanner {
public:
	ConfigScanner(ConfigParser *owner, const char *data, int32 size);
	virtual ~ConfigScanner();

	void parse();
	bool nextChar(char *out);
	bool skip(int32 count);
	bool skipUntil(const char *stopChars, bool consume);
	bool skipWhitespace(bool *sawNewline);
	bool skipLine();

private:
	enum Tail {
		kTailNone,
		kTailSkipLine,
		kTailComment
	};

	char getCurrent() const;
	char getFollowing() const;

	ConfigParser *_owner;
	const char *_cur;
	const char *_end;
	int32 _line;
	int32 _column;
};

} // End of namespace Gk3

#endif // GK3_CONFIG_CONFIG_SCANNER_H
