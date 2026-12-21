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

#include "gk3/config/config_parser.h"
#include "gk3/config/config_scanner.h"

namespace Gk3 {

ConfigScanner::ConfigScanner(ConfigParser *owner, const char *data, int32 size) : _owner(owner), _cur(data), _end(data + size), _line(1), _column(1) {
}

ConfigScanner::~ConfigScanner() {
}

char ConfigScanner::getCurrent() const {
	if (_cur >= _end)
		return 0;

	return *_cur;
}

char ConfigScanner::getFollowing() const {
	if (_cur + 1 >= _end)
		return 0;

	return _cur[1];
}

bool ConfigScanner::nextChar(char *out) {
	if (_cur >= _end)
		return false;

	*out = *_cur;
	_cur++;

	if (*out == '\n') {
		_line++;
		_column = 1;
	} else {
		_column++;
	}

	return *out != 0;
}

bool ConfigScanner::skip(int32 count) {
	int32 skipped = 0;
	char skippedChar;

	if (count > 0) {
		while (nextChar(&skippedChar)) {
			skipped++;

			if (skipped >= count)
				return true;
		}

		return false;
	}

	return true;
}

bool ConfigScanner::skipUntil(const char *stopChars, bool consume) {
	char current = getCurrent();
	if (current == 0)
		return false;

	if (strchr(stopChars, current)) {
		if (consume)
			skip(1);

		return true;
	}

	const char *next = _cur + 1;
	while (next < _end) {
		char nextCharacter = *next;

		if (nextCharacter == 0)
			return false;

		if (strchr(stopChars, nextCharacter)) {
			if (!skip(1))
				return false;

			if (consume)
				return skip(1);

			return true;
		}

		if (!skip(1))
			return false;

		next = _cur + 1;
	}

	return false;
}

bool ConfigScanner::skipWhitespace(bool *sawNewline) {
	char current;

	if (sawNewline)
		*sawNewline = false;

	while (nextChar(&current)) {
		if (current == '\n' || current == '\r') {
			if (sawNewline)
				*sawNewline = true;
		} else if (current != '\t' && current != '\v' && current != ' ') {
			_cur--;
			_column--;
			return true;
		}
	}

	return false;
}

bool ConfigScanner::skipLine() {
	if (!skipUntil("\n", false))
		return false;

	if (!skip(1))
		return false;

	const char *next = _cur + 1;
	if (next >= _end)
		return false;

	if (*next == '\r')
		return skip(1);

	return true;
}

void ConfigScanner::parse() {
	Common::String section;
	Common::String key;
	Common::String value;

	while (getCurrent() != 0) {
		if (!skipWhitespace(nullptr))
			return;

		Tail tail = kTailNone;
		char current = getCurrent();
		char following = getFollowing();
		const char *tokenStart = _cur;

		if (current == ';' || (current == '/' && following == '/'))
			tail = kTailSkipLine;
		else if (current == '/' && following == '*')
			tail = kTailComment;

		if (tail == kTailNone) {
			while (true) {
				if (!skipUntil("/;=[\n", false))
					return;

				current = getCurrent();
				following = getFollowing();

				if (current == ';') {
					tail = kTailSkipLine;
					break;
				}

				if (current == '/' && following == '/') {
					tail = kTailSkipLine;
					break;
				}

				if (current == '/' && following == '*') {
					tail = kTailComment;
					break;
				}

				if (current != '/')
					break;

				skip(1);
			}
		}

		if (tail == kTailNone && current == '[') {
			bool sawNewline = false;

			skip(1);

			if (!skipWhitespace(&sawNewline))
				return;

			if (!sawNewline) {
				current = getCurrent();
				following = getFollowing();
				tokenStart = _cur;

				if (current == ';' || (current == '/' && following == '/'))
					tail = kTailSkipLine;
				else if (current == '/' && following == '*')
					tail = kTailComment;

				if (tail == kTailNone) {
					while (true) {
						if (!skipUntil("/;]\n", false))
							return;

						current = getCurrent();
						following = getFollowing();

						if (current == ';') {
							tail = kTailSkipLine;
							break;
						}

						if (current == '/' && following == '/') {
							tail = kTailSkipLine;
							break;
						}

						if (current == '/' && following == '*') {
							tail = kTailComment;
							break;
						}

						if (current == '/') {
							skip(1);
							continue;
						}

						if (current == ']') {
							const char *last = _cur - 1;

							while (Common::isSpace(*last))
								last--;

							section = Common::String(tokenStart, (uint32)(last - tokenStart) + 1);

							if (!_owner->onSection(section))
								warning("ConfigScanner::parse(): There was an error with section '[%s]' in file '%s' at %d:%d.", section.c_str(), _owner->getFilename().c_str(), _line, _column);

							tail = kTailSkipLine;
						}

						break;
					}
				}
			}
		} else if (tail == kTailNone && current == '=') {
			if (_cur == tokenStart) {
				if (Common::isSpace(*(_cur - 1)))
					warning("ConfigScanner::parse(): empty key in file '%s' at %d:%d.", _owner->getFilename().c_str(), _line, _column);

				key.clear();
			} else {
				const char *last = _cur - 1;

				while (Common::isSpace(*last))
					last--;

				key = Common::String(tokenStart, (uint32)(last - tokenStart) + 1);
			}

			bool valueNewline = false;

			skip(1);

			if (!skipWhitespace(&valueNewline))
				return;

			if (valueNewline) {
				value.clear();
			} else {
				current = getCurrent();
				following = getFollowing();

				if (current == ';' || (current == '/' && following == '/'))
					tail = kTailSkipLine;
				else if (current == '/' && following == '*')
					tail = kTailComment;

				if (tail == kTailNone) {
					const char *valueStart = _cur;
					const char *valueLast = _cur;
					bool pendingSpace = false;

					while (true) {
						current = getCurrent();

						if (current == 0 || current == '\n')
							break;

						if (Common::isSpace(current)) {
							pendingSpace = true;
						} else {
							if (pendingSpace) {
								if (getCurrent() == ';')
									break;

								if (getCurrent() == '/' && getFollowing() == '/')
									break;
							}

							valueLast = _cur;
							pendingSpace = false;
						}

						skip(1);
					}

					value = Common::String(valueStart, (uint32)(valueLast - valueStart) + 1);
				}
			}

			if (tail == kTailNone && !_owner->addEntry(section, key, value))
				warning("ConfigScanner::parse(): There was an error with data '%s' in '[%s]:%s' of file '%s' at %d:%d.", value.c_str(), section.c_str(), key.c_str(), _owner->getFilename().c_str(), _line, _column);
		}

		if (tail == kTailSkipLine) {
			if (!skipLine())
				return;
		} else if (tail == kTailComment) {
			while (true) {
				if (!skipUntil("*", true))
					return;

				if (getCurrent() == '/')
					break;
			}
		}
	}
}

} // End of namespace Gk3
