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

#include "zerocomico/token_reader.h"
#include "common/str.h"
#include "common/textconsole.h"

namespace ZeroComico {

TokenReader::TokenReader(TextFileSource *fileSource) : _fileSource(fileSource) {
	int32 index;

	_currentStream = nullptr;
	_sourceKind = kTokenSourceStream;
	_memoryBase = nullptr;
	_memoryPosition = 0;
	_memoryLength = 0;
	_lineEndFlag = 0;
	_commentsDisabled = 0;
	_tokenLimit = 256;
	_valueReadEnabled = 1;
	_escapesEnabled = 1;
	_macrosEnabled = 1;
	_showDebug = false;
	_macroHead = nullptr;
	_macroTail = nullptr;
	_macroCount = 0;
	_includeDepth = 0;
	memset(_firstTokenBuffer, 0, sizeof(_firstTokenBuffer));

	for (index = 0; index < kMaxIncludeDepth; ++index) {
		_frames[index].macro = nullptr;
		_frames[index].sourceKind = kTokenSourceStream;
		_frames[index].memoryBase = nullptr;
		_frames[index].memoryPosition = 0;
		_frames[index].memoryLength = 0;
		_frames[index].currentStream = nullptr;
		_frames[index].isInclude = false;
		_frames[index].include = nullptr;
		_frames[index].paramCount = 0;
		memset(_frames[index].params, 0, sizeof(_frames[index].params));
	}
}

TokenReader::~TokenReader() {
	TokenMacro *macro = _macroHead;
	TokenMacro *next;
	uint32 index;

	while (macro != nullptr) {
		next = macro->next;
		delete[] macro->body;
		delete macro;
		macro = next;
	}

	if (_currentStream != nullptr) {
		delete[] _currentStream->data;
		delete _currentStream;
	}

	for (index = 0; index < _includeStack.size(); ++index) {
		if (_includeStack[index] != nullptr) {
			delete[] _includeStack[index]->data;
			delete _includeStack[index];
		}
	}
}

int32 TokenReader::readChar() {
	uint8 character;

	if (_sourceKind == kTokenSourceMemory) {
		if (_memoryBase == nullptr || _memoryPosition < 0 || _memoryPosition > _memoryLength) {
			warning("TokenReader::readChar(): read past the end of the memory source");
			++_memoryPosition;
			return 0;
		}

		character = (uint8)_memoryBase[_memoryPosition++];
		return character;
	}

	if (_currentStream == nullptr || _currentStream->cursor < 0 || _currentStream->cursor >= _currentStream->size) {
		warning("TokenReader::readChar(): read past the end of the stream");

		if (_currentStream != nullptr)
			++_currentStream->cursor;

		return 0;
	}

	character = (uint8)_currentStream->start[_currentStream->cursor++];
	return character;
}

int32 TokenReader::skipDefault() {
	return skip(-1);
}

void TokenReader::setCurrentStream(TokenInclude *stream) {
	_currentStream = stream;
}

TokenInclude *TokenReader::getCurrentStream() const {
	return _currentStream;
}

TokenInclude *TokenReader::openInclude(const char *path) {
	TokenInclude *record = new TokenInclude;
	Common::SeekableReadStream *file = nullptr;
	char *data;
	int32 size;

	record->data = nullptr;
	record->start = nullptr;
	record->size = 0;
	record->cursor = 0;

	if (_fileSource != nullptr)
		file = _fileSource->openTextFile(path);

	if (file == nullptr) {
		delete record;
		return nullptr;
	}

	size = (int32)file->size();
	data = new char[size];
	file->read(data, (uint32)size);
	delete file;
	record->data = data;
	record->start = data;
	record->size = size;
	record->cursor = 0;
	_includeStack.push_back(_currentStream);
	setCurrentStream(record);
	return record;
}

void TokenReader::closeInclude(TokenInclude *stream) {
	delete[] stream->data;
	delete stream;

	if (_includeStack.empty()) {
		setCurrentStream(nullptr);
		return;
	}

	setCurrentStream(_includeStack.back());
	_includeStack.pop_back();
}

int32 TokenReader::tell() {
	if (_sourceKind == kTokenSourceMemory)
		return _memoryPosition;

	if (_currentStream == nullptr) {
		warning("TokenReader::tell(): no current stream");
		return 0;
	}

	return _currentStream->cursor;
}

int32 TokenReader::seek(int32 position) {
	if (_sourceKind == kTokenSourceMemory) {
		_memoryPosition = position;
		return position;
	}

	if (_currentStream == nullptr) {
		warning("TokenReader::seek(): no current stream");
		return 0;
	}

	_currentStream->cursor = position;
	return position;
}

int32 TokenReader::skip(int32 offset) {
	if (_sourceKind == kTokenSourceMemory) {
		_memoryPosition += offset;
		return offset;
	}

	if (_currentStream == nullptr) {
		warning("TokenReader::skip(): no current stream");
		return 0;
	}

	_currentStream->cursor += offset;
	return _currentStream->cursor;
}

bool TokenReader::readBytes(void *dest, int32 count) {
	if (_sourceKind == kTokenSourceMemory) {
		if (_memoryBase == nullptr || _memoryPosition < 0 || _memoryPosition + count > _memoryLength + 1) {
			warning("TokenReader::readBytes(): read past the end of the memory source");
			memset(dest, 0, count);
			_memoryPosition += count;
			return true;
		}

		memcpy(dest, _memoryBase + _memoryPosition, count);
		_memoryPosition += count;
		return true;
	}

	if (_currentStream == nullptr || _currentStream->cursor < 0 || _currentStream->cursor + count > _currentStream->size) {
		warning("TokenReader::readBytes(): read past the end of the stream");
		memset(dest, 0, count);

		if (_currentStream != nullptr)
			_currentStream->cursor += count;

		return true;
	}

	memcpy(dest, _currentStream->start + _currentStream->cursor, count);
	_currentStream->cursor += count;
	return true;
}

bool TokenReader::atEnd() {
	if (_sourceKind == kTokenSourceMemory)
		return _memoryPosition >= _memoryLength;

	if (_currentStream == nullptr) {
		warning("TokenReader::atEnd(): no current stream");
		return true;
	}

	return _currentStream->cursor >= _currentStream->size;
}

char *TokenReader::readFirstToken(const char *text) {
	TokenSourceKind savedKind;

	if (text == nullptr || text[0] == 0)
		return nullptr;

	savedKind = _sourceKind;
	setMemorySource(text, (int32)strlen(text));

	if (getToken(0, _firstTokenBuffer) < 0 || _firstTokenBuffer[0] == 0)
		return nullptr;

	_sourceKind = savedKind;
	return _firstTokenBuffer;
}

int32 TokenReader::setMemorySource(const char *text, int32 length) {
	_sourceKind = kTokenSourceMemory;
	_memoryBase = text;
	_memoryPosition = 0;
	_memoryLength = length;
	return length;
}

void TokenReader::unget() {
	--_memoryPosition;
}

int32 TokenReader::setLimit(int32 which, int32 value) {
	if (which == 5) {
		_tokenLimit = value;
		return value;
	}

	return 0;
}

int32 TokenReader::setMode(int32 mode, void *value) {
	int32 result = mode - 1;

	switch (mode) {
	case 1:
		_commentsDisabled = 0;
		break;

	case 2:
	case 3:
	case 4:
		warning("TokenReader::setMode(): custom source functions are not supported");
		break;

	case 6:
		_valueReadEnabled = 0;
		break;

	case 7:
		_valueReadEnabled = 1;
		break;

	case 8:
		result = 1;
		_valueReadEnabled = 1;
		_commentsDisabled = 0;
		_sourceKind = kTokenSourceStream;
		_escapesEnabled = 1;
		break;

	case 9:
		_escapesEnabled = 1;
		break;

	case 10:
		_escapesEnabled = 0;
		break;

	case 11:
		_macrosEnabled = 1;
		break;

	case 12:
		_macrosEnabled = 0;
		break;

	default:
		break;
	}

	return result;
}

int32 TokenReader::readRawToken(int32 mode, char *dest) {
	int32 count = 0;
	char *out = dest;
	bool outsideQuotes = true;
	uint8 character;
	uint8 next;
	uint8 escape;

	if ((_lineEndFlag & mode) != 0)
		return -1;

	if (atEnd())
		return -9;

	while (true) {
		character = (uint8)readChar();

		if (outsideQuotes) {
			while (_commentsDisabled == 0 && character == '/') {
				next = (uint8)readChar();

				if (next == '*') {
					if (!skipUntilString(mode, "*/"))
						return -4;

					character = (uint8)readChar();
					continue;
				}

				if (next == character) {
					if (!skipUntilString(0, "\n"))
						return -2;

					if (mode != 0) {
						_lineEndFlag = 1;
						return -3;
					}

					character = (uint8)readChar();
					continue;
				}

				skipDefault();
				break;
			}

			switch (character) {
			case 10:
			case 13:
				if (((count == 0 ? 1 : 0) & mode) != 0) {
					_lineEndFlag = 1;
					return -6;
				}

				// fall through
			case 9:
			case 32:
			case 40:
			case 41:
			case 44:
			case 124:
				if (count != 0) {
					_lineEndFlag = 0;

					if (character == 10)
						_lineEndFlag = 1;

					*out = 0;
					return count + 1;
				}

				break;

			case 34:
				outsideQuotes = false;
				break;

			default:
				if (count++ >= _tokenLimit)
					return -7;

				*out++ = (char)character;

				if (atEnd()) {
					_lineEndFlag = 0;
					*out = 0;
					return count + 1;
				}

				break;
			}
		} else {
			if (character == '"') {
				*out = 0;
				return count + 1;
			}

			if (character == '\\' && _escapesEnabled != 0) {
				escape = (uint8)readChar();

				switch (escape) {
				case '"':
					character = '"';
					break;

				case '\\':
					character = '\\';
					break;

				case 'n':
					character = 10;
					break;

				case 't':
					character = 9;
					break;

				default:
					character = '/';
					break;
				}
			}

			if (count++ >= _tokenLimit)
				return -8;

			*out++ = (char)character;

			if (atEnd()) {
				_lineEndFlag = 0;
				*out = 0;
				return count + 1;
			}
		}

		if (atEnd())
			return -9;
	}
}

bool TokenReader::skipUntilString(int32 mode, const char *pattern) {
	const char *current = pattern;
	int32 character;

	if (!atEnd()) {
		while (*current != 0) {
			character = readChar();
			if (character == (int32)(int8)*current)
				++current;
			else
				current = pattern;

			if (mode != 0 && character == 10)
				return false;

			if (atEnd())
				return *current == 0;
		}
	}

	return *current == 0;
}

bool TokenReader::readUntilChar(char *dest, char stop) {
	char *out = dest;
	int32 character;

	if (atEnd()) {
		*dest = 0;
		return false;
	}

	while (true) {
		character = readChar();
		if (character == (int32)stop)
			break;

		*out++ = (char)character;

		if (atEnd()) {
			*out = 0;
			return false;
		}
	}

	*out = 0;
	return true;
}

bool TokenReader::readInt(int32 *value, int32 mode) {
	char token[kTokenBufferSize];

	token[0] = 0;
	token[1] = 0;

	if (_valueReadEnabled != 0) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		if (token[1] != 'x' && token[1] != 'X') {
			sscanf(token, "%d", (int *)value);
			return true;
		}

		sscanf(token, "%x", (unsigned int *)value);
	}

	return true;
}

bool TokenReader::readIntClamped(int32 *value, int32 minimum, int32 maximum, int32 mode) {
	bool result = readInt(value, mode);
	int32 clamped = *value;
	if (clamped < minimum)
		clamped = minimum;

	*value = clamped;

	if (clamped <= maximum)
		*value = clamped;
	else
		*value = maximum;

	return result;
}

bool TokenReader::readIntVector(int32 *values, int32 count, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (!readInt(values, mode)) {
		++index;
		++values;

		if (index >= count)
			return true;
	}

	return false;
}

bool TokenReader::readIntVectorClamped(int32 *values, int32 count, int32 minimum, int32 maximum, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (!readIntClamped(values, minimum, maximum, mode)) {
		++index;
		++values;

		if (index >= count)
			return true;
	}

	return false;
}

bool TokenReader::readFloatClamped(float *value, float minimum, float maximum, int32 mode) {
	bool result = readFloat(value, mode);
	float clamped = *value;
	if (!(clamped >= minimum))
		clamped = minimum;

	*value = clamped;

	if (clamped > maximum)
		clamped = maximum;

	*value = clamped;
	return result;
}

bool TokenReader::readFloat(float *value, int32 mode) {
	char token[kTokenBufferSize];

	if (_valueReadEnabled != 0) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		*value = (float)atof(token);
	}

	return true;
}

bool TokenReader::readFloatVectorClamped(float *values, int32 count, float minimum, float maximum, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (true) {
		readFloatClamped(values, minimum, maximum, mode);
		++index;
		++values;

		if (index >= count)
			return true;
	}
}

bool TokenReader::readFloatVector(float *values, int32 count, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (true) {
		readFloat(values, mode);
		++index;
		++values;

		if (index >= count)
			return true;
	}
}

int32 TokenReader::findTokenIndexMode(int32 mode, char *token, const char *first, ...) {
	int32 index = 0;
	int32 result = -2;
	const char *current = first;
	va_list arguments;

	if (getToken(mode, token) < 0)
		return -1;

	va_start(arguments, first);

	while (current != nullptr) {
		if (scumm_stricmp(current, token) == 0)
			result = index;

		current = va_arg(arguments, const char *);
		++index;
	}

	va_end(arguments);
	return result;
}

int32 TokenReader::findTokenIndex(char *token, const char *first, ...) {
	int32 index = 0;
	int32 result = -2;
	const char *current = first;
	va_list arguments;

	if (getToken(0, token) < 0)
		return -1;

	va_start(arguments, first);

	while (current != nullptr) {
		if (scumm_stricmp(current, token) == 0)
			result = index;

		current = va_arg(arguments, const char *);
		++index;
	}

	va_end(arguments);
	return result;
}

bool TokenReader::readUnsigned(uint32 *value, int32 mode) {
	char token[kTokenBufferSize];

	token[0] = 0;
	token[1] = 0;

	if (_valueReadEnabled != 0) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		if (token[1] != 'x' && token[1] != 'X') {
			sscanf(token, "%ud", (unsigned int *)value);
			return true;
		}

		sscanf(token, "%ux", (unsigned int *)value);
	}

	return true;
}

bool TokenReader::readUnsignedClamped(uint32 *value, uint32 minimum, uint32 maximum, int32 mode) {
	bool result = readUnsigned(value, mode);
	uint32 clamped = *value;
	if (clamped < minimum)
		clamped = minimum;

	*value = clamped;

	if (clamped <= maximum)
		*value = clamped;
	else
		*value = maximum;

	return result;
}

bool TokenReader::readUnsignedVector(uint32 *values, int32 count, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (!readUnsigned(values, mode)) {
		++index;
		++values;

		if (index >= count)
			return true;
	}

	return false;
}

bool TokenReader::readUnsignedVectorClamped(uint32 *values, int32 count, uint32 minimum, uint32 maximum, int32 mode) {
	int32 index = 0;

	if (_valueReadEnabled == 0)
		return true;

	if (count <= 0)
		return true;

	while (!readUnsignedClamped(values, minimum, maximum, mode)) {
		++index;
		++values;

		if (index >= count)
			return true;
	}

	return false;
}

bool TokenReader::matchWildcardLower(const char *pattern, char *subject) {
	const char *pat = pattern;
	const char *str = subject;
	const char *found;
	char segment[1024];
	char *lower = subject;
	char character;
	int32 length;

	while (true) {
		character = *lower;
		if (character >= 'A' && character <= 'Z')
			character += 32;

		*lower = character;

		if (character == 0)
			break;

		++lower;
	}

	while (true) {
		while (true) {
			while (true) {
				character = *pat;
				length = 0;

				if (character != '?')
					break;

				++pat;

				if (*str == 0)
					return true;

				++str;

				if (*str == 0)
					return *pat != 0 && *pat != '*';
			}

			if (character != '*')
				break;

			++pat;
		}

		if (character == 0)
			break;

		do {
			if (character == 0 || character == '?')
				break;

			if (length >= 1023) {
				warning("TokenReader::matchWildcardLower(): pattern segment too long");
				return true;
			}

			++pat;

			if (character >= 'A' && character <= 'Z')
				character += 32;

			segment[length] = character;
			character = *pat;
			++length;
			segment[length] = 0;
		} while (character != '*');

		found = strstr(str, segment);
		if (found == nullptr)
			return true;

		if (pat - length == pattern && *pat != 0 && found != subject)
			return true;

		str = found + length;
		if (*str == 0 && *pat == 0)
			return false;
	}

	if (pat == pattern)
		return *str != 0;

	if (*(pat - 1) != '*')
		return *str != 0;

	return false;
}

bool TokenReader::matchWildcardLowerAlt(const char *pattern, char *subject) {
	const char *pat = pattern;
	const char *str = subject;
	const char *found;
	char segment[1024];
	char *lower = subject;
	char character;
	int32 length;

	while (true) {
		character = *lower;
		if (character >= 'A' && character <= 'Z')
			character += 32;

		*lower = character;

		if (character == 0)
			break;

		++lower;
	}

	while (true) {
		while (true) {
			while (true) {
				character = *pat;
				length = 0;

				if (character != '?')
					break;

				++pat;

				if (*str == 0)
					return true;

				++str;

				if (*str == 0)
					return *pat != 0 && *pat != '*';
			}

			if (character != '*')
				break;

			++pat;
		}

		if (character == 0)
			break;

		do {
			if (character == 0 || character == '?')
				break;

			if (length >= 1023) {
				warning("TokenReader::matchWildcardLowerAlt(): pattern segment too long");
				return true;
			}

			++pat;

			if (character >= 'A' && character <= 'Z')
				character += 32;

			segment[length] = character;
			character = *pat;
			++length;
			segment[length] = 0;
		} while (character != '*');

		found = strstr(str, segment);
		if (found == nullptr)
			return true;

		if (pat - length == pattern && *pat != 0 && found != subject)
			return true;

		str = found + length;
		if (*str == 0 && *pat == 0)
			return false;
	}

	if (pat == pattern)
		return *str != 0;

	if (*(pat - 1) != '*')
		return *str != 0;

	return false;
}

bool TokenReader::charInSet(char character, const char *set) {
	const char *current = set;

	if (*current == 0)
		return false;

	while (character != *current) {
		++current;

		if (*current == 0)
			return false;
	}

	return true;
}

bool TokenReader::anyLineMatchesAlt(const char *text, char *subject) {
	char token[kTokenBufferSize];

	setMemorySource(text, (int32)strlen(text));

	while (true) {
		if (getToken(0, token) < 0) {
			setMode(8, nullptr);
			return true;
		}

		if (!matchWildcardLowerAlt(token, subject))
			break;
	}

	setMode(8, nullptr);
	return false;
}

bool TokenReader::anyLineMatches(const char *text, char *subject) {
	char token[kTokenBufferSize];

	setMemorySource(text, (int32)strlen(text));

	while (true) {
		if (getToken(0, token) < 0) {
			setMode(8, nullptr);
			return true;
		}

		if (!matchWildcardLower(token, subject))
			break;
	}

	setMode(8, nullptr);
	return false;
}

int32 TokenReader::getBoundedToken(int32 mode, char *dest) {
	int32 savedLimit = _tokenLimit;

	if (_tokenLimit > kTokenBufferSize - 2)
		_tokenLimit = kTokenBufferSize - 2;

	int32 result = getToken(mode, dest);

	_tokenLimit = savedLimit;
	return result;
}

int32 TokenReader::getToken(int32 mode, char *dest) {
	int32 token;

	while (true) {
		while (true) {
			token = readRawToken(mode, dest);
			if (token >= 0)
				break;

			if (_includeDepth == 0 || !atEnd())
				return token;

			popInclude(_includeDepth - 1);
			--_includeDepth;
		}

		if (_macrosEnabled == 0)
			break;

		if (dest[0] == '#') {
			if (_showDebug)
				warning("instance_op: %s", dest);

			substituteMacroParam(dest);
			break;
		}

		if (dest[0] == '$') {
			if (_showDebug)
				warning("string_op: %s", dest);

			break;
		}

		if (dest[0] != '%')
			break;

		if (_showDebug)
			warning("macro_op: %s", dest);

		processMacroCommand(dest);
	}

	if (_showDebug) {
		warning(".......................");
		warning("t: %s", dest);
	}

	return token;
}

bool TokenReader::processMacroCommand(char *token) {
	const char *command = token + 1;
	char argument[kTokenBufferSize];
	char text[kTokenBufferSize];
	TokenMacro *macro;
	TokenIncludeFrame *frame;
	int32 length;
	int32 capacity;
	int32 index;
	char *newBody;

	if (scumm_stricmp(command, "show_debug") == 0) {
		_showDebug = true;
		return true;
	}

	if (scumm_stricmp(command, "hide_debug") == 0) {
		_showDebug = false;
		return true;
	}

	if (scumm_stricmp(command, "macro") == 0) {
		macro = new TokenMacro;
		macro->name[0] = 0;
		macro->prev = nullptr;
		macro->next = nullptr;
		macro->paramCount = 0;
		memset(macro->params, 0, sizeof(macro->params));
		macro->bodyCapacity = 0;
		macro->bodyLength = 0;
		macro->body = nullptr;

		text[0] = 0;
		readRawToken(0, text);

		if (strlen(text) >= sizeof(macro->name))
			warning("TokenReader::processMacroCommand(): macro name '%s' truncated", text);

		Common::strlcpy(macro->name, text, sizeof(macro->name));
		macro->paramCount = 0;

		while (true) {
			if (readRawToken(0, argument) < 0) {
				delete macro;
				return false;
			}

			if (argument[0] == '%')
				break;

			if (strlen(argument) >= sizeof(macro->params[0]))
				warning("TokenReader::processMacroCommand(): parameter '%s' truncated", argument);

			Common::strlcpy(macro->params[macro->paramCount], argument, sizeof(macro->params[0]));
			++macro->paramCount;

			if (atEnd())
				break;

			if (macro->paramCount >= 16) {
				warning("TOOLS: Too many params in macro %s", macro->name);
				delete macro;
				return false;
			}
		}

		macro->bodyLength = 0;

		if (!atEnd()) {
			while (true) {
				length = readRawToken(0, argument);
				if (length < 0) {
					delete[] macro->body;
					delete macro;
					return false;
				}

				if (argument[0] == '%' && scumm_stricmp(argument + 1, "end") == 0)
					break;

				capacity = macro->bodyCapacity;
				if (capacity < macro->bodyLength + length + 1) {
					while (capacity < macro->bodyLength + length + 1)
						capacity = (capacity / 0x2000 + 1) << 13;

					macro->bodyCapacity = capacity;
					newBody = new char[capacity];

					if (macro->body != nullptr) {
						memcpy(newBody, macro->body, macro->bodyLength);
						delete[] macro->body;
					}

					macro->body = newBody;

					if (_showDebug)
						warning("Alloc %d bytes per macro %s", macro->bodyCapacity, macro->name);
				}

				memcpy(macro->body + macro->bodyLength, argument, strlen(argument) + 1);

				if (_showDebug)
					warning("m:  %s / %d", macro->body + macro->bodyLength, length);

				macro->bodyLength += length;
				macro->body[macro->bodyLength - 1] = ' ';

				if (atEnd())
					break;
			}
		}

		if (macro->body == nullptr) {
			warning("TokenReader::processMacroCommand(): macro %s has an empty body", macro->name);
			macro->bodyCapacity = 1;
			macro->body = new char[1];
		}

		macro->body[macro->bodyLength] = 0;

		if (_macroHead != nullptr) {
			_macroTail->next = macro;
			macro->prev = _macroTail;
			macro->next = nullptr;
			_macroTail = macro;
			++_macroCount;
		} else {
			_macroHead = macro;
			_macroTail = macro;
			macro->next = nullptr;
			macro->prev = nullptr;
			_macroCount = 1;
		}

		if (_showDebug) {
			warning(".....macro %s params: %d len: %d", macro->name, macro->paramCount, macro->bodyLength);
			warning(".....body: %s", macro->body);
			warning(".....end:  %s .....", macro->name);
		}

		return true;
	}

	if (scumm_stricmp(command, "call") == 0) {
		argument[0] = 0;
		getToken(0, argument);
		macro = _macroHead;
		while (macro != nullptr && scumm_stricmp(argument, macro->name) != 0)
			macro = macro->next;

		if (macro == nullptr) {
			skipUntilString(0, "\n");
			warning("TOOL: Macro %s not found", argument);
			return true;
		}

		if (_includeDepth >= kMaxIncludeDepth) {
			warning("TokenReader::processMacroCommand(): include depth exceeded");
			return false;
		}

		frame = &_frames[_includeDepth];

		for (index = 0; index < macro->paramCount; ++index) {
			if (_showDebug)
				warning("------- param: %d for %s", index, macro->name);

			if (getToken(0, text) >= 0) {
				if (strlen(text) >= sizeof(frame->params[0]))
					warning("TokenReader::processMacroCommand(): argument '%s' truncated", text);

				Common::strlcpy(frame->params[index], text, sizeof(frame->params[0]));
			}

			if (_showDebug)
				warning("------- ");
		}

		frame->paramCount = macro->paramCount;
		frame->macro = macro;
		frame->sourceKind = _sourceKind;
		frame->memoryBase = _memoryBase;
		frame->memoryPosition = _memoryPosition;
		frame->memoryLength = _memoryLength;
		frame->currentStream = _currentStream;
		frame->isInclude = false;
		setMemorySource(macro->body, macro->bodyLength);
		++_includeDepth;
		return true;
	}

	if (scumm_stricmp(command, "include") == 0) {
		if (_includeDepth >= kMaxIncludeDepth) {
			warning("TokenReader::processMacroCommand(): include depth exceeded");
			return false;
		}

		argument[0] = 0;
		readRawToken(0, argument);
		frame = &_frames[_includeDepth];
		frame->sourceKind = _sourceKind;
		frame->memoryBase = _memoryBase;
		frame->memoryPosition = _memoryPosition;
		frame->memoryLength = _memoryLength;
		frame->currentStream = _currentStream;
		frame->include = openInclude(argument);
		frame->isInclude = true;

		if (_showDebug)
			warning(".......include %s", argument);

		++_includeDepth;
	}

	return true;
}

void TokenReader::popInclude(int32 index) {
	TokenIncludeFrame *frame = &_frames[index];
	if (frame->isInclude && frame->include != nullptr) {
		closeInclude(frame->include);

		if (_showDebug)
			warning("Close Include file");
	}

	_sourceKind = frame->sourceKind;
	_memoryBase = frame->memoryBase;
	_memoryPosition = frame->memoryPosition;
	_memoryLength = frame->memoryLength;
	_currentStream = frame->currentStream;

	if (_showDebug && frame->macro != nullptr)
		warning("Return from macro %s", frame->macro->name);
}

bool TokenReader::substituteMacroParam(char *token) {
	TokenIncludeFrame *frame;
	TokenMacro *macro;
	int32 index = 0;

	if (_includeDepth <= 0) {
		warning("TokenReader::substituteMacroParam(): no macro is active");
		return true;
	}

	frame = &_frames[_includeDepth - 1];
	macro = frame->macro;
	if (macro == nullptr) {
		warning("TokenReader::substituteMacroParam(): the active frame has no macro");
		return true;
	}

	if (macro->paramCount > 0) {
		do {
			if (scumm_stricmp(macro->params[index], token + 1) == 0)
				break;

			++index;
		} while (index < macro->paramCount);
	}

	if (macro->paramCount == index)
		warning("TOOL: Param %s not found in macro %s", token, macro->name);
	else
		memcpy(token, frame->params[index], strlen(frame->params[index]) + 1);

	return true;
}

} // End of namespace ZeroComico
