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

#include "zerocomico/text_stream.h"
#include "common/str.h"
#include "common/textconsole.h"
#include "zerocomico/zerocomico.h"

namespace ZeroComico {

TextStream::TextStream(TextStreamContext *context) : _context(context) {
	init();
}

TextStream::~TextStream() {
	close();
}

int32 TextStream::init() {
	_flags = kTextComments | kTextEscapes | kTextMacros | kTextModeText;
	_source = &_sourceData;
	_sourceData.ownedData = nullptr;
	_sourceData.start = nullptr;
	_sourceData.cursor = 0;
	_sourceData.size = 0;
	_buffer = nullptr;
	_pending = 0;
	_tokenLimit = 1024;
	return setupSlots();
}

bool TextStream::openFile(const char *path) {
	TextStreamSource *source = _source;
	TextFileSource *files = _context->getFileSource();
	Common::SeekableReadStream *file = nullptr;
	char *data = nullptr;
	int32 size = 0;

	if (files != nullptr)
		file = files->openTextFile(path);

	if (file != nullptr) {
		size = (int32)file->size();
		data = new char[size];
		file->read(data, (uint32)size);
		delete file;
	}

	source->ownedData = data;

	if (data == nullptr)
		return false;

	source->start = data;
	source->cursor = 0;
	source->size = size;
	_flags = (_flags & 0xFFFFFF5F) | 0x41;
	setupSlots();
	return true;
}

int32 TextStream::open(const char *path) {
	return openFile(path) ? 1 : 0;
}

bool TextStream::openMemory(const char *text, int32 length) {
	TextStreamSource *source = _source;
	int32 size = length;

	if (text == nullptr) {
		warning("TextStream::openMemory(): null text");
		text = "";
	}

	source->start = text;
	source->cursor = 0;

	if (length < 0)
		size = (int32)strlen(text) + 1;

	source->size = size;
	_flags = (_flags & 0xFFFFFD7F) | 0x160;
	close();
	setupSlots();
	return true;
}

bool TextStream::openMemoryBinary(const char *text, int32 length) {
	openMemory(text, length);
	_flags = (_flags & 0xFFFFFCFF) | kTextModeBinary;
	return true;
}

uint32 TextStream::close() {
	uint32 result = _flags;
	TextStreamSource *source = _source;
	int32 kind;

	if ((_flags & kTextOpen) != 0) {
		kind = (int32)((result & 0xFF) >> 5) - 1;
		if (kind == 1)
			delete[] source->ownedData;

		result = 0;
		_flags = (_flags & 0xFFFFFC1E) | kTextModeText;
		source->ownedData = nullptr;
		source->start = nullptr;
		source->cursor = 0;
		source->size = 0;
	}

	return result;
}

int32 TextStream::setupSlots() {
	int32 kind = (int32)((_flags >> 5) & 7);
	switch (kind) {
	case 0:
		_readFn = nullptr;
		_skipFn = nullptr;
		_seekFn = nullptr;
		_tellFn = nullptr;
		_atEndFn = nullptr;
		break;

	case 1:
		warning("TextStream::setupSlots(): file streams are not supported");
		_readFn = nullptr;
		_skipFn = nullptr;
		_seekFn = nullptr;
		_tellFn = nullptr;
		_atEndFn = nullptr;
		break;

	case 2:
	case 3:
		_readFn = memoryRead;
		_skipFn = memorySkip;
		_seekFn = memorySeek;
		_tellFn = memoryTell;
		_atEndFn = memoryAtEnd;
		break;

	default:
		break;
	}

	return kind;
}

bool TextStream::memoryAtEnd(TextStream *stream) {
	return stream->_source->cursor >= stream->_source->size;
}

bool TextStream::memoryRead(TextStream *stream, void *dest, uint32 size) {
	TextStreamSource *source = stream->_source;
	int32 available = source->size - source->cursor;
	uint32 count = size;

	if (source->start == nullptr || available < 0 || (uint32)available < size) {
		warning("TextStream::memoryRead(): read past the end of the stream");
		memset(dest, 0, size);
		count = 0;

		if (source->start != nullptr && available > 0)
			count = (uint32)available;
	}

	if (count != 0)
		memcpy(dest, source->start + source->cursor, count);

	source->cursor += (int32)size;
	return true;
}

int32 TextStream::memorySkip(TextStream *stream, int32 count) {
	TextStreamSource *source = stream->_source;

	source->cursor += count;

	if (source->cursor < 0)
		source->cursor = 0;

	return source->cursor;
}

int32 TextStream::memorySeek(TextStream *stream, int32 offset) {
	stream->_source->cursor = offset;
	return offset;
}

int32 TextStream::memoryTell(TextStream *stream) {
	return stream->_source->cursor;
}

int32 TextStream::getSize() {
	return _source->size;
}

const char *TextStream::getMemoryPointer() {
	uint32 kind = _flags & kTextKindMask;
	if ((kind == kTextKindLoaded || kind == kTextKindMemory) && _source->start != nullptr)
		return _source->start + _source->cursor;

	return nullptr;
}

const char *TextStream::ensureBuffer(int32 size) {
	const char *pointer;

	if (_buffer == nullptr)
		freeBuffer();

	if (size < 0)
		size = getSize();

	pointer = getMemoryPointer();
	if (pointer == nullptr)
		warning("TextStream::ensureBuffer(): the stream is not backed by memory");

	return pointer;
}

int32 TextStream::freeBuffer() {
	if (_buffer != nullptr) {
		delete[] _buffer;
		_buffer = nullptr;
	}

	return 0;
}

char *TextStream::firstToken(TextStreamContext *context, const char *text) {
	TextStream stream(context);

	if (text == nullptr || text[0] == 0)
		return nullptr;

	stream.openMemory(text, -1);

	if (stream.getToken(0, context->_firstTokenBuffer) < 0)
		return nullptr;

	if (context->_firstTokenBuffer[0] == 0)
		return nullptr;

	return context->_firstTokenBuffer;
}

bool TextStream::skipUntil(uint8 mode, const char *pattern) {
	const char *current = pattern;
	uint8 character = 0;

	if (!_atEndFn(this)) {
		while (*current != 0) {
			_readFn(this, &character, 1);

			if ((int32)character == (int32)(int8)*current)
				++current;
			else
				current = pattern;

			if (mode != 0 && character == 10)
				return false;

			if (_atEndFn(this))
				return *current == 0;
		}
	}

	return *current == 0;
}

int32 TextStream::findTokenIndexMode(TextStream *stream, int32 mode, char *token, const char *first, ...) {
	int32 index = 0;
	int32 result = -2;
	const char *current = first;
	va_list arguments;

	if (stream->getToken(mode, token) < 0)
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

int32 TextStream::findTokenIndex(TextStream *stream, char *token, const char *first, ...) {
	int32 index = 0;
	int32 result = -2;
	const char *current = first;
	va_list arguments;

	if (stream->getToken(0, token) < 0)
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

bool TextStream::readLine(char *dest, uint8 terminator) {
	char *out = dest;
	uint8 character = 0;

	if (_atEndFn(this)) {
		dest[0] = 0;
		return false;
	}

	while (true) {
		_readFn(this, &character, 1);

		if ((int32)character == (int32)(int8)terminator)
			break;

		*out++ = (char)character;

		if (_atEndFn(this)) {
			*out = 0;
			return false;
		}
	}

	*out = 0;
	return true;
}

bool TextStream::readTextLine(char *dest) {
	char *out = dest;
	uint8 character = 0;

	if (_atEndFn(this)) {
		dest[0] = 0;
		return false;
	}

	while (true) {
		_readFn(this, &character, 1);

		if (character == 10)
			break;

		if (character == 13) {
			_readFn(this, &character, 1);
			break;
		}

		*out++ = (char)character;

		if (_atEndFn(this)) {
			*out = 0;
			return false;
		}
	}

	*out = 0;
	return true;
}

int32 TextStream::readToken(uint8 mode, char *dest) {
	int32 count = 0;
	int32 limit;
	char *out = dest;
	uint8 character = 0;
	uint8 next = 0;
	uint8 escape = 0;

	_flags &= ~(uint32)kTextQuoted;

	if ((_pending & mode) != 0)
		return -1;

	limit = _tokenLimit;
	if (limit < 0)
		limit = 1024;

	if (_atEndFn == nullptr) {
		warning("TextStream::readToken(): the stream is not open");
		return -9;
	}

	if (_atEndFn(this))
		return -9;

	while (true) {
		_readFn(this, &character, 1);

		if ((_flags & kTextQuoted) == 0) {
			while ((_flags & kTextComments) != 0 && character == '/') {
				_readFn(this, &next, 1);

				if (next == '*') {
					if (!skipUntil(mode, "*/"))
						return -4;

					_readFn(this, &character, 1);
					continue;
				}

				if (next == character) {
					if (!skipUntil(0, "\n"))
						return -2;

					if (mode != 0) {
						_pending = 1;
						return -3;
					}

					_readFn(this, &character, 1);
					continue;
				}

				_skipFn(this, -1);
				break;
			}

			switch (character) {
			case 10:
			case 13:
				if (mode != 0 && count == 0) {
					_pending = 1;
					return -6;
				}

				// fall through
			case 9:
			case 32:
			case 40:
			case 41:
			case 44:
				if (count != 0) {
					_pending = 0;

					if (character == 10)
						_pending = 1;

					*out = 0;
					return count + 1;
				}

				break;

			case 34:
				_flags |= kTextQuoted;
				break;

			default:
				if (count++ >= limit)
					return -7;

				*out++ = (char)character;

				if (_atEndFn(this)) {
					_pending = 0;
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

			if (character == '\\' && (_flags & kTextEscapes) != 0) {
				_readFn(this, &escape, 1);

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

			if (count++ >= limit)
				return -8;

			*out++ = (char)character;

			if (_atEndFn(this)) {
				_pending = 0;
				*out = 0;
				return count + 1;
			}
		}

		if (_atEndFn(this))
			return -9;
	}
}

int32 TextStream::getBoundedToken(int32 mode, char *dest) {
	int32 savedLimit = _tokenLimit;

	if (_tokenLimit > kTokenBufferSize - 2)
		_tokenLimit = kTokenBufferSize - 2;

	int32 result = getToken(mode, dest);

	_tokenLimit = savedLimit;
	return result;
}

bool TextStream::readInt(int32 *value, int32 mode) {
	char token[kTokenBufferSize];
	unsigned int parsed = 0;
	int converted;

	token[0] = 0;
	token[1] = 0;

	if ((_flags & kTextModeMask) == kTextModeText) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		if (token[1] == 'x' || token[1] == 'X')
			converted = sscanf(token + 2, "%x", &parsed);
		else
			converted = sscanf(token, "%ud", &parsed);
		if (converted < 1)
			warning("TextStream::readInt():token '%s' is not a number", token);

		*value = (int32)parsed;
		return true;
	}

	_readFn(this, value, 4);
	return true;
}

bool TextStream::readUnsigned(uint32 *value, int32 mode) {
	char token[kTokenBufferSize];
	unsigned int parsed = 0;
	int converted;

	token[0] = 0;
	token[1] = 0;

	if ((_flags & kTextModeMask) == kTextModeText) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		if (token[1] == 'x' || token[1] == 'X')
			converted = sscanf(token + 2, "%x", &parsed);
		else
			converted = sscanf(token, "%ud", &parsed);
		if (converted < 1)
			warning("TextStream::readUnsigned():token '%s' is not a number", token);

		*value = (uint32)parsed;
		return true;
	}

	_readFn(this, value, 4);
	return true;
}

bool TextStream::readFloat(float *value, int32 mode) {
	char token[kTokenBufferSize];
	float factor = 1.0f;
	char *last;
	int32 length;

	if ((_flags & kTextModeMask) == kTextModeText) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		length = (int32)strlen(token);
		if (length == 0) {
			warning("TextStream::readFloat(): empty token");
			*value = 0.0f;
			return true;
		}

		last = token + length - 1;
		if (*last == '%') {
			*last = 0;
			factor = 0.0099999998f;

			if (last > token && *(last - 1) == '%') {
				*(last - 1) = 0;
				factor = 0.001f;
			}
		}

		if (*last == 'c') {
			factor = 0.0039215689f;
			*last = 0;
		}

		*value = (float)(atof(token) * (double)factor);
		return true;
	}

	_readFn(this, value, 4);
	return true;
}

bool TextStream::readIntClamped(int32 *value, int32 minimum, int32 maximum, int32 mode) {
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

bool TextStream::readIntVector(int32 *values, int32 count, int32 mode) {
	int32 remaining = count;

	if (count <= 0)
		return true;

	do {
		readInt(values++, mode);
		--remaining;
	} while (remaining != 0);

	return true;
}

bool TextStream::readIntVectorClamped(int32 *values, int32 count, int32 minimum, int32 maximum, int32 mode) {
	int32 index = 0;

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

bool TextStream::readUnsignedClamped(uint32 *value, uint32 minimum, uint32 maximum, int32 mode) {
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

bool TextStream::readUnsignedVector(uint32 *values, int32 count, int32 mode) {
	int32 remaining = count;

	if (count <= 0)
		return true;

	do {
		readUnsigned(values++, mode);
		--remaining;
	} while (remaining != 0);

	return true;
}

bool TextStream::readUnsignedVectorClamped(uint32 *values, int32 count, uint32 minimum, uint32 maximum, int32 mode) {
	int32 index = 0;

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

bool TextStream::readFloatClamped(float *value, float minimum, float maximum, int32 mode) {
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

bool TextStream::readFloatVector(float *values, int32 count, int32 mode) {
	int32 remaining = count;

	if (count <= 0)
		return true;

	do {
		readFloat(values++, mode);
		--remaining;
	} while (remaining != 0);

	return true;
}

bool TextStream::readFloatVectorClamped(float *values, int32 count, float minimum, float maximum, int32 mode) {
	int32 index = 0;

	if (count <= 0)
		return true;

	while (!readFloatClamped(values, minimum, maximum, mode)) {
		++index;
		++values;

		if (index >= count)
			return true;
	}

	return false;
}

bool TextStream::readFloatDivided(float *value, float divisor, int32 mode) {
	char token[kTokenBufferSize];

	if ((_flags & kTextModeMask) == kTextModeText) {
		if (getBoundedToken(mode, token) < 0)
			return false;

		*value = (float)atof(token);
	} else {
		_readFn(this, value, 4);
	}

	if (divisor == 0.0f) {
		warning("TextStream::readFloatDivided(): division by zero");
		return true;
	}

	*value = *value / divisor;
	return true;
}

int32 TextStream::getToken(int32 mode, char *dest) {
	int32 token;
	int32 first;

	while (true) {
		while (true) {
			token = readToken((uint8)mode, dest);
			if (token >= 0)
				break;

			if (_context->_includeDepth == 0 || !_atEndFn(this))
				return token;

			_context->popInclude(_context->_includeDepth - 1);
			--_context->_includeDepth;
		}

		if (!_context->_macrosEnabled || (_flags & kTextMacros) == 0)
			break;

		first = (int32)(int8)dest[0];
		if (first !=_context->_macroCharPercent) {
			if (first == _context->_macroCharHash) {
				if (_context->_macroDebug)
					warning("instance_op: %s", dest);

				_context->substituteMacroParam(this, dest);
			}

			if (first == _context->_macroCharDollar) {
				if (_context->_macroDebug)
					warning("string_op: %s", dest);
			}

			break;
		}

		if (_context->_macroDebug)
			warning("macro_op: %s", dest);

		_context->processMacroCommand(this, dest);
	}

	if (_context->_macroDebug) {
		warning(".......................");
		warning("t: %s", dest);
	}

	return token;
}

int32 TextStream::getToken(char *dest) {
	return getToken(0, dest);
}

bool TextStream::readHeaderToken(char *destination) {
	int32 result = getToken(destination);
	if (result < 0) {
		warning("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

bool TextStream::readTokenLogged(char *buffer) {
	int32 result = getToken(buffer);

	if (result < 0) {
		g_engine->_debugLog->logError("Errore nel parsing %d", DebugLog::parseErrorCode(result));

		return false;
	}

	return true;
}

bool TextStream::readTokenLoggedRaw(char *buffer) {
	int32 result = getToken(buffer);

	if (result < 0) {
		g_engine->_debugLog->logError("Errore nel parsing %d", result);

		return false;
	}

	return true;
}

bool TextStream::readBoundedTokenLogged(char *destination, uint32 size, const char *what) {
	char buffer[kTokenBufferSize];

	if (!readTokenLogged(buffer)) {
		return false;
	}

	DebugLog::copyBounded(destination, size, buffer, what);
	return true;
}

int32 TextStream::read(void *dest, int32 size) {
	if (_readFn == nullptr) {
		warning("TextStream::read(): the stream is not open");
		return 0;
	}

	return _readFn(this, dest, (uint32)size) ? 1 : 0;
}

int32 TextStream::isEof() {
	if (_atEndFn == nullptr) {
		warning("TextStream::isEof(): the stream is not open");
		return 1;
	}

	return _atEndFn(this) ? 1 : 0;
}

int32 TextStream::seek(int32 offset) {
	if (_seekFn == nullptr) {
		warning("TextStream::seek(): the stream is not open");
		return 0;
	}

	return _seekFn(this, offset);
}

int32 TextStream::tell() {
	if (_tellFn == nullptr) {
		warning("TextStream::tell(): the stream is not open");
		return 0;
	}

	return _tellFn(this);
}

int32 TextStream::setTokenLimit(int32 limit) {
	int32 previous = _tokenLimit;

	_tokenLimit = limit;
	return previous;
}

const char *TextStream::findSubstringNoCase(const char *source, const char *pattern) {
	Common::String upperSource(source);
	Common::String upperPattern(pattern);
	const char *found;

	upperSource.toUppercase();
	upperPattern.toUppercase();
	found = strstr(upperSource.c_str(), upperPattern.c_str());
	if (found == nullptr)
		return nullptr;

	return source + (found - upperSource.c_str());
}

bool TextStream::matchWildcard(const char *pattern, const char *subject) {
	const char *pat = pattern;
	const char *str = subject;
	const char *found;
	char segment[1024];
	char character;
	int32 length;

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
				warning("TextStream::matchWildcard(): pattern segment too long");
				return true;
			}

			++pat;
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

bool TextStream::matchWildcardNoCase(const char *pattern, const char *subject) {
	const char *pat = pattern;
	const char *str;
	const char *found;
	char lowered[1024];
	char segment[1024];
	char character;
	int32 length;
	int32 index = 0;

	while (true) {
		character = subject[index];
		if (character >= 'A' && character <= 'Z')
			character += 32;

		if (index >= 1023) {
			warning("TextStream::matchWildcardNoCase(): subject too long");
			lowered[index] = 0;
			break;
		}

		lowered[index] = character;

		if (character == 0)
			break;

		++index;
	}

	str = lowered;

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
				warning("TextStream::matchWildcardNoCase(): pattern segment too long");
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

		if (pat - length == pattern && *pat != 0 && found != lowered)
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

bool TextStream::charInSet(char character, const char *set) {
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

bool TextStream::matchesAnyPatternNoCase(TextStreamContext *context, const char *patterns, const char *subject) {
	TextStream stream(context);
	char token[kTokenBufferSize];

	stream.openMemory(patterns, -1);
	stream._flags &= ~(uint32)kTextMacros;

	while (true) {
		if (stream.getToken(0, token) < 0)
			return true;

		if (!matchWildcardNoCase(token, subject))
			return false;
	}
}

bool TextStream::matchesAnyPattern(TextStreamContext *context, const char *patterns, const char *subject) {
	TextStream stream(context);
	char token[kTokenBufferSize];

	stream.openMemory(patterns, -1);
	stream._flags &= ~(uint32)kTextMacros;

	while (true) {
		if (stream.getToken(0, token) < 0)
			return true;

		if (!matchWildcard(token, subject))
			return false;
	}
}

TextIncludeFrame::TextIncludeFrame(TextStreamContext *context) : macro(nullptr), owner(nullptr), stream(context), savedSource(nullptr), paramCount(0) {
	memset(params, 0, sizeof(params));
}

TextIncludeFrame::~TextIncludeFrame() {
}

TextStreamContext::TextStreamContext(TextFileSource *fileSource) : _fileSource(fileSource) {
	int32 index;

	for (index = 0; index < kMaxIncludeDepth; ++index)
		_frames[index] = new TextIncludeFrame(this);

	_includeDepth = 0;
	_macroHead = nullptr;
	_macroTail = nullptr;
	_macroCount = 0;
	_macroDebug = false;
	_macrosEnabled = 1;
	_macroCharPercent = '%';
	_macroCharHash = '#';
	_macroCharDollar = '$';
	_maxMacroParams = kMaxMacroParams;
	_macroSpareOption = 128;
	memset(_firstTokenBuffer, 0, sizeof(_firstTokenBuffer));
}

TextStreamContext::~TextStreamContext() {
	int32 index;

	resetMacroState();

	for (index = 0; index < kMaxIncludeDepth; ++index) {
		delete _frames[index];
		_frames[index] = nullptr;
	}
}

void TextStreamContext::resetMacroState() {
	TextMacro *macro = _macroHead;
	TextMacro *next;
	TextIncludeFrame *frame;
	int32 index;

	for (index = 0; index < kMaxIncludeDepth; ++index) {
		frame = _frames[index];
		frame->stream.close();
		frame->stream.init();
		frame->macro = nullptr;
		frame->owner = nullptr;
		frame->savedSource = nullptr;
		frame->paramCount = 0;
		memset(frame->params, 0, sizeof(frame->params));
	}

	_includeDepth = 0;
	_macrosEnabled = 1;
	_macroCharPercent = '%';
	_macroCharHash = '#';
	_macroCharDollar = '$';
	_maxMacroParams = kMaxMacroParams;
	_macroSpareOption = 128;

	while (macro != nullptr) {
		next = macro->next;
		delete[] macro->body;
		delete macro;
		macro = next;
	}

	_macroHead = nullptr;
	_macroTail = nullptr;
	_macroCount = 0;
}

int32 TextStreamContext::setMacroOption(int32 which, int32 value) {
	int32 result = -1;

	switch (which) {
	case 1:
		result = _macroCharPercent;

		if (value >= 0)
			_macroCharPercent = value;

		break;

	case 2:
		result = _macroCharHash;

		if (value >= 0)
			_macroCharHash = value;

		break;

	case 3:
		result = _macroCharDollar;

		if (value >= 0)
			_macroCharDollar = value;

		break;

	case 4:
		result = _maxMacroParams;

		if (value >= 0)
			_maxMacroParams = value;

		break;

	case 5:
		result = _macroSpareOption;

		if (value >= 0)
			_macroSpareOption = value;

		break;

	case 6:
		result = _macrosEnabled;

		if (value >= 0)
			_macrosEnabled = value;

		break;

	default:
		break;
	}

	return result;
}

bool TextStreamContext::processMacroCommand(TextStream *stream, char *token) {
	const char *command = token + 1;
	char argument[TextStream::kTokenBufferSize];
	char text[TextStream::kTokenBufferSize];
	TextMacro *macro;
	TextIncludeFrame *frame;
	int32 length;
	int32 added;
	int32 capacity;
	int32 index;
	char *newBody;

	if (scumm_stricmp(command, "show_debug") == 0) {
		_macroDebug = true;
		return true;
	}

	if (scumm_stricmp(command, "hide_debug") == 0) {
		_macroDebug = false;
		return true;
	}

	if (scumm_stricmp(command, "macro") == 0) {
		macro = new TextMacro;
		macro->name[0] = 0;
		macro->prev = nullptr;
		macro->next = nullptr;
		macro->paramCount = 0;
		memset(macro->params, 0, sizeof(macro->params));
		macro->bodyCapacity = 0;
		macro->bodyLength = 0;
		macro->body = nullptr;

		text[0] = 0;
		stream->readToken(0, text);

		if (strlen(text) >= sizeof(macro->name))
			warning("TextStreamContext::processMacroCommand(): macro name '%s' truncated", text);

		Common::strlcpy(macro->name, text, sizeof(macro->name));
		macro->paramCount = 0;

		if (_maxMacroParams <= 0) {
			warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, _maxMacroParams);
			delete macro;
			return false;
		}

		while (true) {
			if (stream->readToken(0, argument) < 0) {
				delete macro;
				return false;
			}

			if (argument[0] == (char)_macroCharPercent)
				break;

			if (macro->paramCount >= kMaxMacroParams) {
				warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, kMaxMacroParams);
				delete macro;
				return false;
			}

			if (strlen(argument) >= sizeof(macro->params[0]))
				warning("TextStreamContext::processMacroCommand(): parameter '%s' truncated", argument);

			Common::strlcpy(macro->params[macro->paramCount], argument, sizeof(macro->params[0]));
			++macro->paramCount;

			if (stream->_atEndFn(stream))
				break;

			if (macro->paramCount >= _maxMacroParams) {
				warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, _maxMacroParams);
				delete macro;
				return false;
			}
		}

		macro->bodyLength = 0;

		if (!stream->_atEndFn(stream)) {
			while (true) {
				length = stream->readToken(0, argument);
				if (length < 0) {
					delete[] macro->body;
					delete macro;
					return false;
				}

				added = length;

				if ((stream->_flags & kTextQuoted) != 0)
					added += 2;

				if (argument[0] == (char)_macroCharPercent && scumm_stricmp(argument + 1, "end") == 0)
					break;

				capacity = macro->bodyCapacity;
				if (capacity < macro->bodyLength + added + 1) {
					while (capacity < macro->bodyLength + added + 1)
						capacity = (capacity / 4096 + 1) << 12;

					macro->bodyCapacity = capacity;
					newBody = new char[capacity];

					if (macro->body != nullptr) {
						memcpy(newBody, macro->body, macro->bodyLength);
						delete[] macro->body;
					}

					macro->body = newBody;

					if (_macroDebug)
						warning("Alloc %d bytes per macro %s", macro->bodyCapacity, macro->name);
				}

				if ((stream->_flags & kTextQuoted) != 0) {
					macro->body[macro->bodyLength] = '"';
					memcpy(macro->body + macro->bodyLength + 1, argument, strlen(argument));
					macro->body[macro->bodyLength + 1 + strlen(argument)] = '"';
					macro->body[macro->bodyLength + 2 + strlen(argument)] = 0;
				} else {
					memcpy(macro->body + macro->bodyLength, argument, strlen(argument) + 1);
				}

				if (_macroDebug)
					warning("m:  %s / %d", macro->body + macro->bodyLength, added);

				macro->bodyLength += added;
				macro->body[macro->bodyLength - 1] = ' ';

				if (stream->_atEndFn(stream))
					break;
			}
		}

		if (macro->body == nullptr) {
			warning("TextStreamContext::processMacroCommand(): macro %s has an empty body", macro->name);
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

		if (_macroDebug) {
			warning(".....macro %s params: %d len: %d", macro->name, macro->paramCount, macro->bodyLength);
			warning(".....body: %s", macro->body);
			warning(".....end:  %s .....", macro->name);
		}

		return true;
	}

	if (scumm_stricmp(command, "call") == 0) {
		argument[0] = 0;
		stream->getToken(0, argument);
		macro = _macroHead;
		while (macro != nullptr && scumm_stricmp(argument, macro->name) != 0)
			macro = macro->next;

		if (macro == nullptr) {
			stream->skipUntil(0, "\n");
			warning("TOOL: Macro %s not found", argument);
			return false;
		}

		if (_includeDepth >= kMaxIncludeDepth) {
			warning("TextStreamContext::processMacroCommand(): include depth exceeded");
			return false;
		}

		frame = _frames[_includeDepth];
		frame->stream.init();

		for (index = 0; index < macro->paramCount; ++index) {
			if (_macroDebug)
				warning("------- param: %d for %s", index, macro->name);

			if (stream->getToken(0, text) >= 0) {
				if (strlen(text) >= sizeof(frame->params[0]))
					warning("TextStreamContext::processMacroCommand(): argument '%s' truncated", text);

				Common::strlcpy(frame->params[index], text, sizeof(frame->params[0]));
			}

			if (_macroDebug)
				warning("------- ");
		}

		frame->paramCount = macro->paramCount;
		frame->macro = macro;
		frame->owner = stream;
		frame->savedSource = stream->_source;
		frame->stream.openMemory(macro->body, macro->bodyLength);
		stream->_source = frame->stream._source;
		++_includeDepth;
		return true;
	}

	if (scumm_stricmp(command, "include") == 0) {
		if (_includeDepth >= kMaxIncludeDepth) {
			warning("TextStreamContext::processMacroCommand(): include depth exceeded");
			return false;
		}

		argument[0] = 0;
		stream->readToken(0, argument);
		frame = _frames[_includeDepth];
		frame->stream.init();
		frame->owner = stream;
		frame->savedSource = stream->_source;
		frame->stream.openFile(argument);
		stream->_source = frame->stream._source;

		if (_macroDebug)
			warning(".......include %s", argument);

		++_includeDepth;
	}

	return true;
}

void TextStreamContext::popInclude(int32 index) {
	TextIncludeFrame *frame = _frames[index];

	frame->stream.close();
	frame->owner->_source = frame->savedSource;

	if (_macroDebug && frame->macro != nullptr)
		warning("Return from macro %s", frame->macro->name);
}

bool TextStreamContext::substituteMacroParam(TextStream *stream, char *token) {
	TextIncludeFrame *frame;
	TextMacro *macro;
	int32 index = 0;

	if (_includeDepth <= 0) {
		warning("TextStreamContext::substituteMacroParam(): no macro is active");
		return false;
	}

	frame = _frames[_includeDepth - 1];
	macro = frame->macro;
	if (macro == nullptr) {
		warning("TextStreamContext::substituteMacroParam(): the active frame has no macro");
		return false;
	}

	if (macro->paramCount > 0) {
		do {
			if (scumm_stricmp(macro->params[index], token + 1) == 0)
				break;

			++index;
		} while (index < macro->paramCount);
	}

	if (macro->paramCount == index) {
		warning("TOOL: Param %s not found in macro %s", token, macro->name);
		return false;
	}

	memcpy(token, frame->params[index], strlen(frame->params[index]) + 1);
	return true;
}

} // End of namespace ZeroComico
