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

#include "common/archive.h"
#include "common/array.h"
#include "common/file.h"
#include "common/path.h"
#include "common/scummsys.h"
#include "common/stream.h"
#include "common/str.h"
#include "common/textconsole.h"

#include "zerocomico/jfx_stream.h"
#include "zerocomico/e3d/system.h"
#include "zerocomico/e3d/tokenizer.h"

namespace ZeroComico {
namespace E3d {

static const int32 kMacroNameSize = 32;
static const int32 kMacroParamSize = 32;
static const int32 kFrameParamSize = 64;
static const int32 kMaxMacroParams = 16;
static const int32 kWildcardBufferSize = 1024;
static const int32 kBufferGrowStep = 4096;
static const int32 kDuplicateFormattedSize = 32;

static char *mutableText(Common::String &text) {
	return const_cast<char *>(text.c_str());
}

static Common::String slashesToForward(const char *path) {
	Common::String result(path);

	for (uint32 i = 0; i < result.size(); i++) {
		if (result[i] == '\\')
			result.setChar('/', i);
	}

	return result;
}

bool containsChar(const char *text, int character) {
	const char *current = text;
	char value = *current;

	if (!value)
		return false;

	while (value != character) {
		value = *++current;

		if (!value)
			return false;
	}

	return true;
}

int PathTools::splitExtension(char *path, char *name, char *extension) {
	char value = *path;
	int32 index = 0;

	if (*path) {
		char *current = path;

		do {
			if (value == '.')
				break;

			current[name - path] = *current;
			value = current[1];
			index++;
			current++;
		} while (value);
	}

	name[index] = 0;

	if (path[index] == '.') {
		memcpy(extension, path + index + 1, strlen(path + index + 1) + 1);
		return 1;
	}

	*extension = 0;
	return 0;
}

uint32 PathTools::setBasePath(const char *path) {
	_basePath = path;
	return (uint32)strlen(path) + 1;
}

int PathTools::changeDirectory(const char *path) {
	if (path == nullptr)
		return 0;

	_currentDirectory = path;
	return 1;
}

char *PathTools::getCurrentDirectory() {
	return mutableText(_currentDirectory);
}

char *PathTools::replaceExtension(const char *path, const char *extension) {
	_resourceDirectory = path;

	int32 length = (int32)_resourceDirectory.size();
	int32 position = length;
	bool found = false;

	while (position != 0) {
		position--;

		if (_resourceDirectory[position] == '.') {
			found = true;
			break;
		}
	}

	if (!found) {
		if (extension)
			_resourceDirectory = Common::String(path) + extension;
		else
			_resourceDirectory = path;

		return mutableText(_resourceDirectory);
	}

	if (extension)
		_resourceDirectory = Common::String(path, position) + extension;
	else
		_resourceDirectory = Common::String(path, position);

	return mutableText(_resourceDirectory);
}

char *PathTools::slashesToBackslashes(char *path) {
	char *current = path + 1;

	if (*path) {
		do {
			if (*current == '/')
				*current = '\\';
		} while (*current++);
	}

	return current;
}

char *PathTools::getResourceDirectory(const char *path) {
	_resourceDirectory = _basePath + "/" + path;

	int32 index = (int32)_resourceDirectory.size();

	if (index <= 0)
		return nullptr;

	while (true) {
		char value = index < (int32)_resourceDirectory.size() ? _resourceDirectory[index] : 0;

		if (value == '/' || value == '\\' || value == ':')
			break;

		index--;

		if (index <= 0)
			return nullptr;
	}

	_resourceDirectory = Common::String(_resourceDirectory.c_str(), index + 1);
	slashesToBackslashes(mutableText(_resourceDirectory));
	return mutableText(_resourceDirectory);
}

char *PathTools::getFileName(const char *path) {
	int32 index = (int32)strlen(path);

	if (index <= 0)
		return const_cast<char *>(path);

	while (true) {
		char value = path[index];

		if (value == '/' || value == '\\' || value == ':')
			break;

		index--;

		if (index <= 0)
			return const_cast<char *>(path);
	}

	return const_cast<char *>(path + index + 1);
}

const char *PathTools::getExtension(const char *path) {
	const char *current = path + strlen(path);

	if (current == path)
		return path;

	while (true) {
		current--;

		if (*current == '.')
			break;

		if (current == path)
			return path;
	}

	return current;
}

void PathTools::setMirrorDirectory(const char *path) {
	if (path)
		_mirrorDirectory = path;
	else
		_mirrorDirectory.clear();
}

bool PathTools::mirrorFile(const char *path) {
	if (_mirrorDirectory.empty())
		return false;

	Common::String name = slashesToForward(path);

	if (!_currentDirectory.empty() && !name.empty() && name[0] != '/')
		name = slashesToForward(_currentDirectory.c_str()) + "/" + name;

	Common::SeekableReadStream *source = SearchMan.createReadStreamForMember(JfxStream::withoutVirtualRoot(Common::Path(name)));

	if (source == nullptr)
		return false;

	Common::DumpFile target;

	if (!target.open(Common::Path(slashesToForward((_mirrorDirectory + "\\" + path).c_str())), true)) {
		delete source;
		return false;
	}

	byte block[4096];
	uint32 count = source->read(block, sizeof(block));

	while (count > 0) {
		target.write(block, count);
		count = source->read(block, sizeof(block));
	}

	delete source;
	return true;
}

Tokenizer::Tokenizer() {
	_macros = nullptr;
	_paths = nullptr;
	init();
}

int Tokenizer::init() {
	_flags = kTokenizerComments | kTokenizerEscapes | kTokenizerMacros | kTokenizerModeText;
	_stream = &_streamData;
	_streamData.mapping = nullptr;
	_streamData.file = nullptr;
	_streamData.outFile = nullptr;
	_streamData.cursor = nullptr;
	_streamData.begin = nullptr;
	_streamData.size = 0;
	_buffer = nullptr;
	_atLineEnd = 0;
	_bufferSize = 1024;
	return bindAccessors();
}

bool Tokenizer::openWrite(const char *path) {
	TokenizerStream *current = _stream;
	Common::DumpFile *target = new Common::DumpFile();

	if (!target->open(Common::Path(slashesToForward(path)), true)) {
		delete target;
		current->outFile = nullptr;
		return false;
	}

	current->outFile = target;
	_flags = (_flags & 0xFFFFFF1E) | kTokenizerKindFile | kTokenizerOpen;
	bindAccessors();
	return true;
}

bool Tokenizer::openResource(const char *path) {
	TokenizerStream *current = _stream;
	const void **block = FileMapping::open(path, _paths);

	current->mapping = block;

	if (!block)
		return false;

	char *start = (char *)block[1];

	current->cursor = start;
	current->begin = start;
	current->size = (uint32)(uintptr)block[2];
	_flags = (_flags & 0xFFFFFF1E) | kTokenizerKindMapped | kTokenizerOpen;

	if (_paths != nullptr && !_paths->_mirrorDirectory.empty())
		_paths->mirrorFile(path);

	bindAccessors();
	return true;
}

bool Tokenizer::openStream(Common::SeekableReadStream *file, int size) {
	TokenizerStream *current = _stream;

	if (!file)
		return false;

	current->file = file;

	if (size < 0) {
		int32 position = (int32)file->pos();

		file->seek(0, SEEK_END);
		current->size = (uint32)file->pos();
		file->seek(position, SEEK_SET);
	} else {
		current->size = size;
	}

	_flags = (_flags & 0xFFFFFF1E) | kTokenizerKindFile | kTokenizerOpen;
	bindAccessors();
	return true;
}

bool Tokenizer::openText(const char *text, int size) {
	TokenizerStream *current = _stream;
	int32 length = size;

	current->cursor = const_cast<char *>(text);
	current->begin = const_cast<char *>(text);

	if (size < 0)
		length = (int32)strlen(text) + 1;

	current->size = length;
	_flags = (_flags & 0xFFFFFC1F) | kTokenizerKindMemory | kTokenizerModeText;
	close();
	bindAccessors();
	return true;
}

bool Tokenizer::openBinaryBuffer(const char *data, int size) {
	openText(data, size);
	_flags = (_flags & 0xFFFFFCFF) | kTokenizerModeBinary;
	return true;
}

uint32 Tokenizer::close() {
	uint32 result = _flags;
	TokenizerStream *current = _stream;

	if ((_flags & kTokenizerOpen) != 0) {
		int kind = ((uint8)result >> 5) - 1;

		if (kind == 0) {
			delete current->file;
			delete current->outFile;
		} else if (kind == 1) {
			FileMapping::close(current->mapping);
		}

		result = 0;
		_flags = (_flags & 0xFFFFFC1E) | kTokenizerModeText;
		current->mapping = nullptr;
		current->file = nullptr;
		current->outFile = nullptr;
		current->cursor = nullptr;
		current->begin = nullptr;
		current->size = 0;
	}

	return result;
}

int Tokenizer::bindAccessors() {
	int result = (_flags >> 5) & 7;

	switch (result) {
	case 0:
		result = 0;
		_readFn = nullptr;
		_writeFn = nullptr;
		_skipFn = nullptr;
		_seekFn = nullptr;
		_tellFn = nullptr;
		_eofFn = nullptr;
		break;

	case 1:
		_readFn = fileRead;
		_writeFn = fileWrite;
		_skipFn = fileSkip;
		_seekFn = fileSeek;
		_tellFn = fileTell;
		_eofFn = fileEof;
		break;

	case 2:
	case 3:
		_readFn = memRead;
		_writeFn = memWrite;
		_skipFn = memSkip;
		_seekFn = memSeek;
		_tellFn = memTell;
		_eofFn = memEof;
		break;

	default:
		return result;
	}

	return result;
}

bool Tokenizer::memEof(Tokenizer *tokenizer) {
	return tokenizer->_stream->cursor >= &tokenizer->_stream->begin[tokenizer->_stream->size];
}

bool Tokenizer::memRead(Tokenizer *tokenizer, void *data, uint32 count) {
	TokenizerStream *current = tokenizer->_stream;

	if (current->cursor == nullptr) {
		warning("Tokenizer::memRead(): no memory buffer");
		return false;
	}

	memcpy(data, current->cursor, count);
	current->cursor += count;
	return true;
}

bool Tokenizer::memWrite(Tokenizer *tokenizer, void *data, uint32 count) {
	TokenizerStream *current = tokenizer->_stream;

	if (current->cursor == nullptr) {
		warning("Tokenizer::memWrite(): no memory buffer");
		return false;
	}

	memcpy(current->cursor, data, count);
	current->cursor += count;
	return true;
}

int Tokenizer::memSkip(Tokenizer *tokenizer, int offset) {
	TokenizerStream *current = tokenizer->_stream;
	char *position = current->cursor + offset;

	current->cursor = position;

	if (position < current->begin)
		current->cursor = current->begin;

	return 0;
}

int Tokenizer::memSeek(Tokenizer *tokenizer, int position) {
	TokenizerStream *current = tokenizer->_stream;

	current->cursor = current->begin + position;
	return 0;
}

int Tokenizer::memTell(Tokenizer *tokenizer) {
	return (int)(tokenizer->_stream->cursor - tokenizer->_stream->begin);
}

bool Tokenizer::fileEof(Tokenizer *tokenizer) {
	if (tokenizer->_stream->file == nullptr)
		return true;

	return tokenizer->_stream->file->eos();
}

bool Tokenizer::fileRead(Tokenizer *tokenizer, void *data, uint32 count) {
	if (tokenizer->_stream->file == nullptr) {
		warning("Tokenizer::fileRead(): no input stream");
		return false;
	}

	return count != 0 && tokenizer->_stream->file->read(data, count) == count;
}

bool Tokenizer::fileWrite(Tokenizer *tokenizer, void *data, uint32 count) {
	if (tokenizer->_stream->outFile == nullptr) {
		warning("Tokenizer::fileWrite(): no output stream");
		return false;
	}

	return count != 0 && tokenizer->_stream->outFile->write(data, count) == count;
}

int Tokenizer::fileSkip(Tokenizer *tokenizer, int offset) {
	if (tokenizer->_stream->file == nullptr) {
		warning("Tokenizer::fileSkip(): no input stream");
		return -1;
	}

	return tokenizer->_stream->file->seek(offset, SEEK_CUR) ? 0 : -1;
}

int Tokenizer::fileSeek(Tokenizer *tokenizer, int position) {
	if (tokenizer->_stream->file == nullptr) {
		warning("Tokenizer::fileSeek(): no input stream");
		return -1;
	}

	return tokenizer->_stream->file->seek(position, SEEK_SET) ? 0 : -1;
}

int Tokenizer::fileTell(Tokenizer *tokenizer) {
	if (tokenizer->_stream->file == nullptr) {
		warning("Tokenizer::fileTell(): no input stream");
		return -1;
	}

	return (int)tokenizer->_stream->file->pos();
}

bool Tokenizer::readTypedValues(char ***values, int flag) {
	char format[kTokenBufferSize];
	char token[kTokenBufferSize];

	format[0] = 0;

	if (getToken(0, format) < 0)
		return false;

	int32 slotCount = 0;

	for (const char *current = format; *current; current++) {
		switch (*current) {
		case 'F':
		case 'I':
		case 'S':
		case 'f':
		case 'i':
		case 's':
			slotCount++;
			break;

		default:
			break;
		}
	}

	if (!*values) {
		*values = new char *[slotCount];
		memset(*values, 0, slotCount * sizeof(char *));
	}

	char **slot = *values;
	const char *specifier = format;

	while (getToken(0, token) >= 0 && scumm_stricmp(token, "}") != 0) {
		if (scumm_stricmp(token, "{") == 0)
			continue;

		switch (*specifier) {
		case 'F':
		case 'f': {
			float floatValue = (float)atof(token);

			memcpy(slot, &floatValue, sizeof(floatValue));
			specifier++;
			slot++;
			break;
		}

		case 'I':
		case 'i':
			*slot = (char *)(intptr)atoi(token);
			specifier++;
			slot++;
			break;

		case 'S':
		case 's':
			if (!*slot)
				*slot = new char[256];

			if (strlen(token) >= 256)
				warning("Tokenizer::readTypedValues(): string value of %d characters is cut to 255", (int)strlen(token));

			Common::strlcpy(*slot, token, 256);
			specifier++;
			slot++;
			break;

		default:
			break;
		}
	}

	return true;
}

bool writeFormatted(Tokenizer *tokenizer, const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);

	Common::String text = Common::String::vformat(format, arguments);

	va_end(arguments);
	tokenizer->_writeFn(tokenizer, const_cast<char *>(text.c_str()), (uint32)text.size());
	return true;
}

int32 Tokenizer::getSize() {
	return _stream->size;
}

void *Tokenizer::getMemoryPointer() {
	uint32 kind = _flags & kTokenizerKindMask;

	if (kind == 64 || kind == 96)
		return _stream->cursor;

	return nullptr;
}

void *Tokenizer::loadRemaining(int flag) {
	if (!_buffer)
		freeBuffer();

	uint32 size = flag;

	if (flag < 0)
		size = getSize();

	void *memory = getMemoryPointer();

	if (memory != nullptr)
		return memory;

	int position = _tellFn(this);

	if (position != 0)
		warning("Tokenizer::loadRemaining(): the read of %u bytes starts at position %d", size, position);

	_buffer = new char[size + position];

	if (_readFn(this, _buffer, size)) {
		_seekFn(this, position);
		return nullptr;
	}

	freeBuffer();
	return nullptr;
}

int Tokenizer::freeBuffer() {
	if (_buffer) {
		delete[] _buffer;
		_buffer = nullptr;
	}

	return 0;
}

bool Tokenizer::readCompressed(char *destination, uint32 size, int flag) {
	void *remaining = loadRemaining(flag);
	JfxStream *decoder = new JfxStream();
	uint32 available = flag < 0 ? (uint32)getSize() : (uint32)flag;
	byte *decoded = nullptr;

	if (remaining != nullptr)
		decoded = decoder->decode((const byte *)remaining, available, (byte *)destination, size);

	delete decoder;

	if (!decoded)
		return freeBuffer() != 0;

	freeBuffer();
	_skipFn(this, flag);
	return true;
}

int Tokenizer::writeCompressed(char *source, int size) {
	JfxStream *encoder = new JfxStream();
	Common::Array<byte> output;

	encoder->encode((const byte *)source, (uint32)size, output);
	delete encoder;

	int32 count = (int32)output.size();

	if (count > 0)
		_writeFn(this, output.data(), (uint32)count);

	return count;
}

char *getFirstToken(const char *text, char *buffer) {
	Tokenizer tokenizer;

	if (!text || !*text)
		return nullptr;

	tokenizer.openText(text, -1);
	buffer[0] = 0;

	if (tokenizer.getToken(0, buffer) < 0 || !buffer[0]) {
		tokenizer.close();
		return nullptr;
	}

	tokenizer.close();
	return buffer;
}

bool Tokenizer::skipUntil(uint8 stopAtNewline, const char *pattern) {
	const char *position = pattern;
	uint8 value = stopAtNewline;

	if (!_eofFn(this)) {
		while (*position) {
			_readFn(this, &value, 1);

			if (value == *position)
				position++;
			else
				position = pattern;

			if (stopAtNewline && value == 10)
				return false;

			if (_eofFn(this))
				return *position == 0;
		}
	}

	return *position == 0;
}

int readKeywordIndexAt(Tokenizer *tokenizer, int mode, char *buffer, const char *firstKeyword, ...) {
	int32 index = 0;

	if (tokenizer->getToken(mode, buffer) < 0)
		return -1;

	const char *keyword = firstKeyword;
	int result = -2;

	if (firstKeyword) {
		va_list arguments;

		va_start(arguments, firstKeyword);

		do {
			if (scumm_stricmp(keyword, buffer) == 0)
				result = index;

			keyword = va_arg(arguments, const char *);
			index++;
		} while (keyword);

		va_end(arguments);
	}

	return result;
}

int readKeywordIndex(Tokenizer *tokenizer, char *buffer, const char *firstKeyword, ...) {
	int32 index = 0;

	if (tokenizer->getToken(0, buffer) < 0)
		return -1;

	const char *keyword = firstKeyword;
	int result = -2;

	if (firstKeyword) {
		va_list arguments;

		va_start(arguments, firstKeyword);

		do {
			if (scumm_stricmp(keyword, buffer) == 0)
				result = index;

			keyword = va_arg(arguments, const char *);
			index++;
		} while (keyword);

		va_end(arguments);
	}

	return result;
}

bool Tokenizer::readUntil(uint8 *destination, uint8 delimiter) {
	if (_eofFn(this)) {
		*destination = 0;
		return false;
	}

	int stop = (char)delimiter;
	uint8 *current = destination;
	uint8 value = delimiter;

	while (true) {
		_readFn(this, &value, 1);

		if (value == stop)
			break;

		*current++ = value;

		if (_eofFn(this)) {
			*current = 0;
			return false;
		}
	}

	*current = 0;
	return true;
}

bool Tokenizer::readLine(char *destination) {
	bool atEnd = _eofFn(this);
	char *current = destination;
	uint8 value = 0;

	if (atEnd) {
		*current = 0;
		return false;
	}

	while (true) {
		_readFn(this, &value, 1);

		if (value == 10)
			break;

		if (value == 13) {
			_readFn(this, &value, 1);
			break;
		}

		*current++ = (char)value;

		if (_eofFn(this)) {
			*current = 0;
			return false;
		}
	}

	*current = 0;
	return true;
}

int Tokenizer::readRawToken(int mode, char *destination) {
	uint32 currentFlags = _flags;
	uint8 pending = _atLineEnd;
	int32 count = 0;
	char value = 0;

	_flags = currentFlags & 0xFFFFFFEF;

	if ((pending & (uint8)mode) != 0)
		return -1;

	int32 limit = _bufferSize;

	if (limit < 0)
		limit = 1024;

	if (_eofFn(this))
		return -9;

	char *current = destination;

	while (true) {
		_readFn(this, &value, 1);
		currentFlags = _flags;

		if ((_flags & kTokenizerQuoted) == 0) {
			while (true) {
				if ((currentFlags & kTokenizerComments) == 0 || value != 47)
					break;

				char next = 0;

				_readFn(this, &next, 1);

				if (next == 42) {
					if (!skipUntil((uint8)mode, "*/"))
						return -4;

					_readFn(this, &value, 1);
					currentFlags = _flags;

					if ((_flags & kTokenizerQuoted) != 0)
						goto quotedCharacter;

					continue;
				}

				if (next == 47) {
					if (!skipUntil(0, "\n"))
						return -2;

					if ((uint8)mode) {
						_atLineEnd = 1;
						return -3;
					}

					_readFn(this, &value, 1);
					currentFlags = _flags;

					if ((_flags & kTokenizerQuoted) != 0)
						goto quotedCharacter;

					continue;
				}

				_skipFn(this, -1);
				break;
			}

			switch (value) {
			case 9:
			case 32:
			case 40:
			case 41:
			case 44:
				if (count)
					goto finishToken;

				goto nextCharacter;

			case 10:
			case 13:
				if (!(uint8)mode) {
					if (count)
						goto finishToken;

					goto nextCharacter;
				}

				if (!count) {
					_atLineEnd = 1;
					return -6;
				}

				goto finishToken;

			case 34:
				_flags |= kTokenizerQuoted;
				goto nextCharacter;

			default:
				if (count++ >= limit)
					return -7;

				*current++ = value;

				if (_eofFn(this)) {
					_atLineEnd = 0;
					*current = 0;
					return count + 1;
				}

				goto nextCharacter;
			}
		}

quotedCharacter:
		if (value == 34) {
			*current = 0;
			return count + 1;
		}

		if (value == 92 && (_flags & kTokenizerEscapes) != 0) {
			char escape = 0;

			_readFn(this, &escape, 1);

			switch (escape) {
			case '"':
				value = 34;
				break;

			case '\\':
				value = 92;
				break;

			case 'n':
				value = 10;
				break;

			case 't':
				value = 9;
				break;

			default:
				value = 47;
				break;
			}
		}

		if (count++ >= limit)
			return -8;

		*current++ = value;

		if (_eofFn(this)) {
			_atLineEnd = 0;
			*current = 0;
			return count + 1;
		}

nextCharacter:
		if (_eofFn(this))
			return -9;

		continue;

finishToken:
		_atLineEnd = 0;

		if (value == 10) {
			_atLineEnd = 1;
			*current = 0;
			return count + 1;
		}

		*current = 0;
		return count + 1;
	}
}

bool Tokenizer::readInt(int *value, int mode) {
	if ((_flags & kTokenizerModeMask) == kTokenizerModeText) {
		char token[kTokenBufferSize];
		unsigned int parsed = 0;

		token[0] = 0;
		token[1] = 0;

		if (getToken(mode, token) >= 0) {
			if (token[1] == 'x' || token[1] == 'X')
				sscanf(token + 2, "%x", &parsed);
			else
				sscanf(token, "%ud", &parsed);

			*value = (int)parsed;
			return true;
		}

		return false;
	}

	_readFn(this, value, 4);
	return true;
}

bool Tokenizer::readUnsigned(uint32 *value, int mode) {
	if ((_flags & kTokenizerModeMask) == kTokenizerModeText) {
		char token[kTokenBufferSize];
		unsigned int parsed = 0;

		token[0] = 0;
		token[1] = 0;

		if (getToken(mode, token) >= 0) {
			if (token[1] == 'x' || token[1] == 'X')
				sscanf(token + 2, "%x", &parsed);
			else
				sscanf(token, "%ud", &parsed);

			*value = parsed;
			return true;
		}

		return false;
	}

	_readFn(this, value, 4);
	return true;
}

bool Tokenizer::readFloat(float *value, int mode) {
	if ((_flags & kTokenizerModeMask) == kTokenizerModeText) {
		char token[kTokenBufferSize];

		token[0] = 0;

		if (getToken(mode, token) >= 0) {
			int32 length = (int32)strlen(token);
			float scale = 1.0f;

			if (length == 0) {
				warning("Tokenizer::readFloat(): empty token");
			} else {
				char *last = &token[length - 1];

				if (*last == '%') {
					*last = 0;
					scale = 0.0099999998f;

					if (last > token && *(last - 1) == '%') {
						*(last - 1) = 0;
						scale = 0.001f;
					}
				}

				if (*last == 99) {
					scale = 0.0039215689f;
					*last = 0;
				}
			}

			*value = (float)(atof(token) * scale);
			return true;
		}

		return false;
	}

	_readFn(this, value, 4);
	return true;
}

bool Tokenizer::readFloatScaled(float *value, float scale, int mode) {
	bool result;

	if ((_flags & kTokenizerModeMask) == kTokenizerModeText) {
		char token[kTokenBufferSize];

		token[0] = 0;

		if (getToken(mode, token) >= 0) {
			*value = (float)atof(token);
			result = true;
			*value = *value / scale;
		} else {
			return false;
		}
	} else {
		_readFn(this, value, 4);
		result = true;
		*value = *value / scale;
	}

	return result;
}

TokenizerMacros::TokenizerMacros() {
	_macroFrames = nullptr;
	_macroDepth = 0;
	_macroMaxParams = 16;
	_macroMaxDepth = 128;
	_macrosEnabled = 1;
	_macroDebug = 0;
	_macroChar = 37;
	_paramChar = 35;
	_stringChar = 36;
	initMacroTable();
	initMacroFrames();
}

TokenizerMacros::~TokenizerMacros() {
	destroyMacroFrames();
	resetMacros();
	delete[] _macroFrames;
	_macroFrames = nullptr;
}

int TokenizerMacros::initMacroTable() {
	_macros._count = 0;
	_macros._tail = nullptr;
	_macros._head = nullptr;
	_macros._indexTable = nullptr;
	return 0;
}

int TokenizerMacros::initMacroFrames() {
	constructMacroFrames();
	return 0;
}

void *TokenizerMacros::constructMacroFrames() {
	_macroFrames = new TokenizerFrame[kMaxFrames]();
	return _macroFrames;
}

void TokenizerMacros::destroyMacroFrames() {
	if (_macroFrames == nullptr)
		return;

	for (int32 i = 0; i < kMaxFrames; i++)
		_macroFrames[i].tokenizer.close();
}

void TokenizerMacros::resetMacros() {
	TokenizerMacro *macro = (TokenizerMacro *)_macros._head;

	if (_macroFrames != nullptr)
		memset((void *)_macroFrames, 0, sizeof(TokenizerFrame) * kMaxFrames);

	_macroDepth = 0;
	_macrosEnabled = 1;
	_macroChar = 37;
	_paramChar = 35;
	_stringChar = 36;
	_macroMaxParams = 16;
	_macroMaxDepth = 128;

	while (macro) {
		TokenizerMacro *next = (TokenizerMacro *)macro->next;

		delete[] macro->body;
		macro->paramCount = 0;
		memset(macro->params, 0, sizeof(macro->params));
		macro->bodyCapacity = 0;
		macro->bodyLength = 0;
		macro->body = nullptr;
		delete macro;
		macro = next;
	}

	if (_macros._indexTable) {
		delete[] _macros._indexTable;
		_macros._indexTable = nullptr;
	}

	_macros._head = nullptr;
	_macros._tail = nullptr;
	_macros._count = 0;
}

int Tokenizer::getToken(int mode, char *destination) {
	int token;

	while (true) {
		while (true) {
			token = readRawToken(mode, destination);

			if (token >= 0)
				break;

			if (_macros == nullptr || !_macros->_macroDepth || !_eofFn(this))
				return token;

			_macros->leaveMacro(_macros->_macroDepth - 1);
			_macros->_macroDepth--;
		}

		if (_macros == nullptr || !_macros->_macrosEnabled || (_flags & kTokenizerMacros) == 0)
			break;

		int first = *destination;

		if (first != _macros->_macroChar) {
			if (first == _macros->_paramChar) {
				if (_macros->_macroDebug)
					warning("instance_op: %s", destination);

				_macros->substituteParam(this, destination);
			}

			if (first == _macros->_stringChar) {
				if (_macros->_macroDebug)
					warning("string_op: %s", destination);

				stringOperator();
			}

			break;
		}

		if (_macros->_macroDebug)
			warning("macro_op: %s", destination);

		_macros->handleDirective(this, destination);
	}

	if (_macros != nullptr && _macros->_macroDebug) {
		warning(".......................");
		warning("t: %s", destination);
	}

	return token;
}

int TokenizerMacros::setMacroOption(int option, int value) {
	int result = -1;

	switch (option) {
	case 1:
		result = _macroChar;

		if (value >= 0)
			_macroChar = value;

		break;

	case 2:
		result = _paramChar;

		if (value >= 0)
			_paramChar = value;

		break;

	case 3:
		result = _stringChar;

		if (value >= 0)
			_stringChar = value;

		break;

	case 4:
		result = _macroMaxParams;

		if (value >= 0)
			_macroMaxParams = value;

		break;

	case 5:
		result = _macroMaxDepth;

		if (value >= 0)
			_macroMaxDepth = value;

		break;

	case 6:
		result = _macrosEnabled;

		if (value >= 0)
			_macrosEnabled = value;

		break;

	default:
		return result;
	}

	return result;
}

bool TokenizerMacros::handleDirective(Tokenizer *tokenizer, char *line) {
	const char *directive = line + 1;

	if (scumm_stricmp(directive, "show_debug") == 0) {
		_macroDebug = 1;
		return true;
	}

	if (scumm_stricmp(directive, "hide_debug") == 0) {
		_macroDebug = 0;
		return true;
	}

	if (scumm_stricmp(directive, "macro") == 0) {
		TokenizerMacro *macro = new TokenizerMacro();
		char token[Tokenizer::kTokenBufferSize];

		token[0] = 0;
		tokenizer->readRawToken(0, token);

		if (strlen(token) >= (size_t)kMacroNameSize)
			warning("TokenizerMacros::handleDirective(): macro name '%s' is cut to %d characters", token, kMacroNameSize - 1);

		Common::strlcpy(macro->name, token, kMacroNameSize);
		macro->paramCount = 0;

		int32 limit = _macroMaxParams;

		if (limit <= 0) {
			warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, limit);
			delete macro;
			return false;
		}

		while (tokenizer->readRawToken(0, token) >= 0) {
			bool endOfParams = token[0] == _macroChar;

			if (!endOfParams) {
				if (strlen(token) >= (size_t)kMacroParamSize)
					warning("TokenizerMacros::handleDirective(): parameter '%s' of macro %s is cut to %d characters", token, macro->name, kMacroParamSize - 1);

				Common::strlcpy(macro->params[macro->paramCount], token, kMacroParamSize);
				macro->paramCount++;
				endOfParams = tokenizer->_eofFn(tokenizer);
			}

			if (endOfParams) {
				macro->bodyLength = 0;

				if (!tokenizer->_eofFn(tokenizer)) {
					while (true) {
						int32 length = tokenizer->readRawToken(0, token);

						if (length < 0) {
							delete[] macro->body;
							delete macro;
							return false;
						}

						if ((tokenizer->_flags & kTokenizerQuoted) != 0)
							length += 2;

						if (token[0] != _macroChar || scumm_stricmp(token + 1, "end") != 0) {
							if (macro->bodyCapacity < macro->bodyLength + length + 1) {
								int32 newCapacity = (macro->bodyCapacity / kBufferGrowStep + 1) * kBufferGrowStep;
								char *grown = new char[newCapacity];

								macro->bodyCapacity = newCapacity;

								if (macro->body) {
									memcpy(grown, macro->body, macro->bodyLength);
									delete[] macro->body;
								}

								macro->body = grown;

								if (_macroDebug)
									warning("Alloc %d bytes per macro %s", macro->bodyCapacity, macro->name);
							}

							if ((tokenizer->_flags & kTokenizerQuoted) != 0)
								Common::sprintf_s(macro->body + macro->bodyLength, macro->bodyCapacity - macro->bodyLength, "\"%s\"", token);
							else
								Common::strlcpy(macro->body + macro->bodyLength, token, macro->bodyCapacity - macro->bodyLength);

							if (_macroDebug)
								warning("m:  %s / %d", macro->body + macro->bodyLength, length);

							macro->bodyLength += length;
							macro->body[macro->bodyLength - 1] = 32;

							if (!tokenizer->_eofFn(tokenizer))
								continue;
						}

						break;
					}
				}

				if (macro->body == nullptr) {
					warning("TokenizerMacros::handleDirective(): macro %s has no body", macro->name);
					delete macro;
					return false;
				}

				macro->body[macro->bodyLength] = 0;

				if (_macros._head) {
					_macros._tail->next = macro;
					macro->prev = _macros._tail;
					macro->next = nullptr;
					_macros._tail = macro;
					_macros._count++;
				} else {
					_macros._head = macro;
					_macros._tail = macro;
					macro->next = nullptr;
					macro->prev = nullptr;
					_macros._count = 1;
				}

				if (_macroDebug) {
					warning(".....macro %s params: %d len: %d", macro->name, macro->paramCount, macro->bodyLength);
					warning(".....body: %s", macro->body);
					warning(".....end:  %s .....", macro->name);
				}

				return true;
			}

			limit = _macroMaxParams;

			if (macro->paramCount >= _macroMaxParams || macro->paramCount >= kMaxMacroParams) {
				warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, limit);
				delete macro;
				return false;
			}
		}

		delete macro;
		return false;
	}

	if (scumm_stricmp(directive, "call") == 0) {
		char name[Tokenizer::kTokenBufferSize];

		name[0] = 0;
		tokenizer->getToken(0, name);

		TokenizerMacro *found = (TokenizerMacro *)_macros._head;

		while (found != nullptr && scumm_stricmp(name, found->name) != 0)
			found = (TokenizerMacro *)found->next;

		if (found == nullptr) {
			tokenizer->skipUntil(0, "\n");
			warning("TOOL: Macro %s not found", name);
			return false;
		}

		if (_macroDepth >= kMaxFrames) {
			warning("TokenizerMacros::handleDirective(): macro nesting deeper than %d", (int)kMaxFrames);
			return false;
		}

		TokenizerFrame *frame = &_macroFrames[_macroDepth];

		frame->tokenizer.init();
		frame->tokenizer._macros = tokenizer->_macros;
		frame->tokenizer._paths = tokenizer->_paths;

		for (int32 i = 0; i < found->paramCount; i++) {
			if (_macroDebug)
				warning("------- param: %d for %s", i, found->name);

			tokenizer->getToken(0, name);

			if (strlen(name) >= (size_t)kFrameParamSize)
				warning("TokenizerMacros::handleDirective(): argument '%s' is cut to %d characters", name, kFrameParamSize - 1);

			Common::strlcpy(frame->params[i], name, kFrameParamSize);

			if (_macroDebug)
				warning("------- ");
		}

		frame->macro = found;
		frame->owner = tokenizer;
		frame->savedStream = tokenizer->_stream;
		frame->tokenizer.openText(found->body, found->bodyLength);
		tokenizer->_stream = frame->tokenizer._stream;
		_macroDepth++;
		return true;
	}

	if (scumm_stricmp(directive, "include") == 0) {
		char name[Tokenizer::kTokenBufferSize];

		name[0] = 0;
		tokenizer->readRawToken(0, name);

		if (_macroDepth >= kMaxFrames) {
			warning("TokenizerMacros::handleDirective(): macro nesting deeper than %d", (int)kMaxFrames);
			return false;
		}

		TokenizerFrame *frame = &_macroFrames[_macroDepth];

		frame->tokenizer.init();
		frame->tokenizer._macros = tokenizer->_macros;
		frame->tokenizer._paths = tokenizer->_paths;
		frame->owner = tokenizer;
		frame->savedStream = tokenizer->_stream;
		frame->tokenizer.openResource(name);
		tokenizer->_stream = frame->tokenizer._stream;

		if (_macroDebug)
			warning(".......include %s", name);

		_macroDepth++;
	}

	return true;
}

int TokenizerMacros::leaveMacro(int level) {
	TokenizerFrame *frame = &_macroFrames[level];

	frame->tokenizer.close();
	frame->owner->_stream = frame->savedStream;

	int result = _macroDebug;

	if (_macroDebug) {
		const TokenizerMacro *macro = frame->macro;

		if (macro)
			warning("Return from macro %s", macro->name);
	}

	return result;
}

bool TokenizerMacros::substituteParam(Tokenizer *tokenizer, char *token) {
	if (_macroDepth <= 0) {
		warning("TokenizerMacros::substituteParam(): no macro is active");
		return false;
	}

	TokenizerFrame *frame = &_macroFrames[_macroDepth - 1];
	TokenizerMacro *macro = frame->macro;

	if (macro == nullptr) {
		warning("TokenizerMacros::substituteParam(): the active source is not a macro");
		return false;
	}

	int32 index = 0;

	if (macro->paramCount > 0) {
		const char *name = macro->params[0];

		do {
			if (scumm_stricmp(name, token + 1) == 0)
				break;

			index++;
			name += kMacroParamSize;
		} while (index < macro->paramCount);
	}

	if (macro->paramCount == index) {
		warning("TOOL: Param %s not found in macro %s", token, macro->name);
		return false;
	}

	memcpy(token, frame->params[index], strlen(frame->params[index]) + 1);
	return true;
}

bool Tokenizer::stringOperator() {
	return true;
}

char *findSubstringIgnoreCase(char *text, const char *pattern) {
	Common::String upperText(text);
	Common::String upperPattern(pattern);

	upperText.toUppercase();
	upperPattern.toUppercase();

	const char *found = strstr(upperText.c_str(), upperPattern.c_str());

	if (found)
		return &text[found - upperText.c_str()];

	return nullptr;
}

bool compareWildcard(char *pattern, char *text) {
	const char *patternPosition = pattern;
	const char *textPosition = text;
	char chunk[kWildcardBufferSize];

	while (true) {
		char current;
		int32 length;

		while (true) {
			while (true) {
				current = *patternPosition;
				length = 0;

				if (current != 63)
					break;

				patternPosition++;

				if (!*textPosition)
					return true;

				if (!*++textPosition)
					return *patternPosition && *patternPosition != 42;
			}

			if (current != 42)
				break;

			patternPosition++;
		}

		if (!current)
			break;

		bool star = false;

		do {
			if (!current)
				break;

			if (current == 63)
				break;

			patternPosition++;

			if (length < kWildcardBufferSize - 1) {
				chunk[length] = current;
				length++;
			} else {
				warning("compareWildcard(): the pattern chunk is cut to %d characters", kWildcardBufferSize - 1);
			}

			current = *patternPosition;
			star = *patternPosition == 42;
			chunk[length] = 0;
		} while (!star);

		const char *found = strstr(textPosition, chunk);

		if (&patternPosition[-length] == pattern && *patternPosition) {
			if (!found)
				return true;

			if (found != text)
				return true;
		}

		if (!found) {
			if (length)
				return true;
		}

		char following = found[length];

		textPosition = &found[length];

		if (!following && !*patternPosition)
			return false;
	}

	if (patternPosition == pattern)
		return *textPosition != 0;

	if (*(patternPosition - 1) != 42)
		return *textPosition != 0;

	return false;
}

bool compareWildcardIgnoreCase(char *pattern, char *text) {
	const char *patternPosition = pattern;
	char lowerText[kWildcardBufferSize];
	char chunk[kWildcardBufferSize];
	int32 copied = 0;

	while (true) {
		int value = (unsigned char)text[copied];

		if (value >= 65 && value <= 90)
			value += 32;

		if (copied >= kWildcardBufferSize - 1) {
			warning("compareWildcardIgnoreCase(): the text is cut to %d characters", kWildcardBufferSize - 1);
			lowerText[copied] = 0;
			break;
		}

		lowerText[copied] = (char)value;

		if (!(char)value)
			break;

		copied++;
	}

	const char *textPosition = lowerText;

	while (true) {
		char current;
		int32 length;

		while (true) {
			while (true) {
				current = *patternPosition;
				length = 0;

				if (current != 63)
					break;

				patternPosition++;

				if (!*textPosition)
					return true;

				if (!*++textPosition)
					return *patternPosition && *patternPosition != 42;
			}

			if (current != 42)
				break;

			patternPosition++;
		}

		if (!current)
			break;

		bool star = false;

		do {
			if (!current || current == 63)
				break;

			patternPosition++;

			if (current >= 65 && current <= 90)
				current += 32;

			if (length < kWildcardBufferSize - 1) {
				chunk[length] = current;
				length++;
			} else {
				warning("compareWildcardIgnoreCase(): the pattern chunk is cut to %d characters", kWildcardBufferSize - 1);
			}

			current = *patternPosition;
			star = *patternPosition == 42;
			chunk[length] = 0;
		} while (!star);

		const char *found = strstr(textPosition, chunk);

		if (&patternPosition[-length] == pattern && *patternPosition) {
			if (!found)
				return true;

			if (found != lowerText)
				return true;
		}

		if (!found) {
			if (length)
				return true;
		}

		char following = found[length];

		textPosition = &found[length];

		if (!following && !*patternPosition)
			return false;
	}

	if (patternPosition == pattern)
		return *textPosition != 0;

	if (*(patternPosition - 1) != 42)
		return *textPosition != 0;

	return false;
}

bool isCharInSet(char character, const char *set) {
	const char *current = set;
	char value = *current;

	if (!value)
		return false;

	while (character != value) {
		value = *++current;

		if (!value)
			return false;
	}

	return true;
}

bool compareWildcardListIgnoreCase(const char *patternList, char *text) {
	Tokenizer tokenizer;
	char token[Tokenizer::kTokenBufferSize];

	tokenizer.openText(patternList, -1);
	tokenizer._flags &= ~8u;
	token[0] = 0;

	do {
		if (tokenizer.getToken(0, token) < 0) {
			tokenizer.close();
			return true;
		}
	} while (compareWildcardIgnoreCase(token, text));

	tokenizer.close();
	return false;
}

bool compareWildcardList(const char *patternList, char *text) {
	Tokenizer tokenizer;
	char token[Tokenizer::kTokenBufferSize];

	tokenizer.openText(patternList, -1);
	tokenizer._flags &= ~8u;
	token[0] = 0;

	do {
		if (tokenizer.getToken(0, token) < 0) {
			tokenizer.close();
			return true;
		}
	} while (compareWildcard(token, text));

	tokenizer.close();
	return false;
}

char *duplicateFormatted(const char *format, ...) {
	char text[kDuplicateFormattedSize];
	va_list arguments;

	va_start(arguments, format);

	int written = vsnprintf(text, sizeof(text), format, arguments);

	va_end(arguments);

	if (written < 0 || written >= kDuplicateFormattedSize)
		warning("duplicateFormatted(): the text is cut to %d characters", kDuplicateFormattedSize - 1);

	char *result = new char[kDuplicateFormattedSize];

	if (format)
		Common::strlcpy(result, text, kDuplicateFormattedSize);

	return result;
}

const char *PathTools::formatTemp(const char *format, ...) {
	va_list arguments;

	va_start(arguments, format);
	_temporaryText = Common::String::vformat(format, arguments);
	va_end(arguments);
	return _temporaryText.c_str();
}

const void **FileMapping::open(const char *path, PathTools *paths) {
	Common::String name = slashesToForward(path);

	if (paths != nullptr && !paths->_currentDirectory.empty() && !name.empty() && name[0] != '/')
		name = slashesToForward(paths->_currentDirectory.c_str()) + "/" + name;

	Common::SeekableReadStream *source = JfxStream::loadFile(Common::Path(name).normalize());

	if (source == nullptr)
		return nullptr;

	int32 size = (int32)source->size();
	byte *data = new byte[size + 4];

	memset(data, 0, size + 4);

	if (size > 0 && (int32)source->read(data, size) != size)
		warning("FileMapping::open(): short read on '%s'", name.c_str());

	delete source;

	const void **block = new const void *[5];

	block[0] = nullptr;
	block[1] = data;
	block[2] = (const void *)(uintptr)size;
	block[3] = nullptr;
	block[4] = nullptr;
	return block;
}

int FileMapping::close(void *mapping) {
	const void **block = (const void **)mapping;

	if (block == nullptr) {
		warning("FileMapping::close(): no mapping");
		return 0;
	}

	delete[] (byte *)block[1];
	delete[] block;
	return 0;
}

char *findChar(char character, char *text) {
	char *current = text;
	char value = *current;

	if (!value)
		return nullptr;

	while (character != value) {
		value = *++current;

		if (!value)
			return nullptr;
	}

	return current;
}

int NameList::append(NameListNode *node, const char *name) {
	int result = 0;

	if (name)
		Common::strlcpy(node->name, name, sizeof(node->name));

	if (_head) {
		_tail->next = node;
		node->prev = _tail;
		node->next = nullptr;
		_tail = node;
		_count++;
		result = _count;
	} else {
		_head = node;
		_tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		_count = 1;
	}

	return result;
}

} // End of namespace E3d
} // End of namespace ZeroComico
