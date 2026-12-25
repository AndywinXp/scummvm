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

namespace {

const int32 kMacroNameSize = 32;
const int32 kMacroParamSize = 32;
const int32 kFrameParamSize = 64;
const int32 kMaxMacroParams = 16;
const int32 kWildcardBufferSize = 1024;
const int32 kBufferGrowStep = 4096;
const int32 kDuplicateFormattedSize = 32;

char *mutableText(Common::String &text) {
	return const_cast<char *>(text.c_str());
}

Common::String slashesToForward(const char *path) {
	Common::String result(path);

	for (uint32 i = 0; i < result.size(); i++) {
		if (result[i] == '\\')
			result.setChar('/', i);
	}

	return result;
}

} // End of anonymous namespace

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
	basePath = path;
	return (uint32)strlen(path) + 1;
}

int PathTools::changeDirectory(const char *path) {
	if (path == nullptr)
		return 0;

	currentDirectory = path;
	return 1;
}

char *PathTools::getCurrentDirectory() {
	return mutableText(currentDirectory);
}

char *PathTools::replaceExtension(const char *path, const char *extension) {
	resourceDirectory = path;

	int32 length = (int32)resourceDirectory.size();
	int32 position = length;
	bool found = false;

	while (position != 0) {
		position--;

		if (resourceDirectory[position] == '.') {
			found = true;
			break;
		}
	}

	if (!found) {
		if (extension)
			resourceDirectory = Common::String(path) + extension;
		else
			resourceDirectory = path;

		return mutableText(resourceDirectory);
	}

	if (extension)
		resourceDirectory = Common::String(path, position) + extension;
	else
		resourceDirectory = Common::String(path, position);

	return mutableText(resourceDirectory);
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
	resourceDirectory = basePath + "/" + path;

	int32 index = (int32)resourceDirectory.size();

	if (index <= 0)
		return nullptr;

	while (true) {
		char value = index < (int32)resourceDirectory.size() ? resourceDirectory[index] : 0;

		if (value == '/' || value == '\\' || value == ':')
			break;

		index--;

		if (index <= 0)
			return nullptr;
	}

	resourceDirectory = Common::String(resourceDirectory.c_str(), index + 1);
	slashesToBackslashes(mutableText(resourceDirectory));
	return mutableText(resourceDirectory);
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
		mirrorDirectory = path;
	else
		mirrorDirectory.clear();
}

bool PathTools::mirrorFile(const char *path) {
	if (mirrorDirectory.empty())
		return false;

	Common::String name = slashesToForward(path);

	if (!currentDirectory.empty() && !name.empty() && name[0] != '/')
		name = slashesToForward(currentDirectory.c_str()) + "/" + name;

	Common::SeekableReadStream *source = SearchMan.createReadStreamForMember(JfxStream::withoutVirtualRoot(Common::Path(name)));

	if (source == nullptr)
		return false;

	Common::DumpFile target;

	if (!target.open(Common::Path(slashesToForward((mirrorDirectory + "\\" + path).c_str())), true)) {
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
	macros = nullptr;
	paths = nullptr;
	init();
}

int Tokenizer::init() {
	flags = kTokenizerComments | kTokenizerEscapes | kTokenizerMacros | kTokenizerModeText;
	stream = &streamData;
	streamData.mapping = nullptr;
	streamData.file = nullptr;
	streamData.outFile = nullptr;
	streamData.cursor = nullptr;
	streamData.begin = nullptr;
	streamData.size = 0;
	buffer = nullptr;
	field48 = 0;
	bufferSize = 1024;
	return bindAccessors();
}

bool Tokenizer::openWrite(const char *path) {
	TokenizerStream *current = stream;
	Common::DumpFile *target = new Common::DumpFile();

	if (!target->open(Common::Path(slashesToForward(path)), true)) {
		delete target;
		current->outFile = nullptr;
		return false;
	}

	current->outFile = target;
	flags = (flags & 0xFFFFFF1E) | kTokenizerKindFile | kTokenizerOpen;
	bindAccessors();
	return true;
}

bool Tokenizer::openResource(const char *path) {
	TokenizerStream *current = stream;
	const void **block = FileMapping::open(path, paths);

	current->mapping = block;

	if (!block)
		return false;

	char *start = (char *)block[1];

	current->cursor = start;
	current->begin = start;
	current->size = (uint32)(uintptr)block[2];
	flags = (flags & 0xFFFFFF1E) | kTokenizerKindMapped | kTokenizerOpen;

	if (paths != nullptr && !paths->mirrorDirectory.empty())
		paths->mirrorFile(path);

	bindAccessors();
	return true;
}

bool Tokenizer::openStream(Common::SeekableReadStream *file, int size) {
	TokenizerStream *current = stream;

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

	flags = (flags & 0xFFFFFF1E) | kTokenizerKindFile | kTokenizerOpen;
	bindAccessors();
	return true;
}

bool Tokenizer::openText(const char *text, int size) {
	TokenizerStream *current = stream;
	int32 length = size;

	current->cursor = const_cast<char *>(text);
	current->begin = const_cast<char *>(text);

	if (size < 0)
		length = (int32)strlen(text) + 1;

	current->size = length;
	flags = (flags & 0xFFFFFC1F) | kTokenizerKindMemory | kTokenizerModeText;
	close();
	bindAccessors();
	return true;
}

bool Tokenizer::openBinaryBuffer(const char *data, int size) {
	openText(data, size);
	flags = (flags & 0xFFFFFCFF) | kTokenizerModeBinary;
	return true;
}

uint32 Tokenizer::close() {
	uint32 result = flags;
	TokenizerStream *current = stream;

	if ((flags & kTokenizerOpen) != 0) {
		int kind = ((uint8)result >> 5) - 1;

		if (kind == 0) {
			delete current->file;
			delete current->outFile;
		} else if (kind == 1) {
			FileMapping::close(current->mapping);
		}

		result = 0;
		flags = (flags & 0xFFFFFC1E) | kTokenizerModeText;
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
	int result = (flags >> 5) & 7;

	switch (result) {
	case 0:
		result = 0;
		readFn = nullptr;
		writeFn = nullptr;
		skipFn = nullptr;
		seekFn = nullptr;
		tellFn = nullptr;
		eofFn = nullptr;
		break;

	case 1:
		readFn = fileRead;
		writeFn = fileWrite;
		skipFn = fileSkip;
		seekFn = fileSeek;
		tellFn = fileTell;
		eofFn = fileEof;
		break;

	case 2:
	case 3:
		readFn = memRead;
		writeFn = memWrite;
		skipFn = memSkip;
		seekFn = memSeek;
		tellFn = memTell;
		eofFn = memEof;
		break;

	default:
		return result;
	}

	return result;
}

bool Tokenizer::memEof(Tokenizer *tokenizer) {
	return tokenizer->stream->cursor >= &tokenizer->stream->begin[tokenizer->stream->size];
}

bool Tokenizer::memRead(Tokenizer *tokenizer, void *data, uint32 count) {
	TokenizerStream *current = tokenizer->stream;

	if (current->cursor == nullptr) {
		warning("Tokenizer::memRead(): no memory buffer");
		return false;
	}

	memcpy(data, current->cursor, count);
	current->cursor += count;
	return true;
}

bool Tokenizer::memWrite(Tokenizer *tokenizer, void *data, uint32 count) {
	TokenizerStream *current = tokenizer->stream;

	if (current->cursor == nullptr) {
		warning("Tokenizer::memWrite(): no memory buffer");
		return false;
	}

	memcpy(current->cursor, data, count);
	current->cursor += count;
	return true;
}

int Tokenizer::memSkip(Tokenizer *tokenizer, int offset) {
	TokenizerStream *current = tokenizer->stream;
	char *position = current->cursor + offset;

	current->cursor = position;

	if (position < current->begin)
		current->cursor = current->begin;

	return 0;
}

int Tokenizer::memSeek(Tokenizer *tokenizer, int position) {
	TokenizerStream *current = tokenizer->stream;

	current->cursor = current->begin + position;
	return 0;
}

int Tokenizer::memTell(Tokenizer *tokenizer) {
	return (int)(tokenizer->stream->cursor - tokenizer->stream->begin);
}

bool Tokenizer::fileEof(Tokenizer *tokenizer) {
	if (tokenizer->stream->file == nullptr)
		return true;

	return tokenizer->stream->file->eos();
}

bool Tokenizer::fileRead(Tokenizer *tokenizer, void *data, uint32 count) {
	if (tokenizer->stream->file == nullptr) {
		warning("Tokenizer::fileRead(): no input stream");
		return false;
	}

	return count != 0 && tokenizer->stream->file->read(data, count) == count;
}

bool Tokenizer::fileWrite(Tokenizer *tokenizer, void *data, uint32 count) {
	if (tokenizer->stream->outFile == nullptr) {
		warning("Tokenizer::fileWrite(): no output stream");
		return false;
	}

	return count != 0 && tokenizer->stream->outFile->write(data, count) == count;
}

int Tokenizer::fileSkip(Tokenizer *tokenizer, int offset) {
	if (tokenizer->stream->file == nullptr) {
		warning("Tokenizer::fileSkip(): no input stream");
		return -1;
	}

	return tokenizer->stream->file->seek(offset, SEEK_CUR) ? 0 : -1;
}

int Tokenizer::fileSeek(Tokenizer *tokenizer, int position) {
	if (tokenizer->stream->file == nullptr) {
		warning("Tokenizer::fileSeek(): no input stream");
		return -1;
	}

	return tokenizer->stream->file->seek(position, SEEK_SET) ? 0 : -1;
}

int Tokenizer::fileTell(Tokenizer *tokenizer) {
	if (tokenizer->stream->file == nullptr) {
		warning("Tokenizer::fileTell(): no input stream");
		return -1;
	}

	return (int)tokenizer->stream->file->pos();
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
	tokenizer->writeFn(tokenizer, const_cast<char *>(text.c_str()), (uint32)text.size());
	return true;
}

int32 Tokenizer::getSize() {
	return stream->size;
}

void *Tokenizer::getMemoryPointer() {
	uint32 kind = flags & kTokenizerKindMask;

	if (kind == 64 || kind == 96)
		return stream->cursor;

	return nullptr;
}

void *Tokenizer::loadRemaining(int flag) {
	if (!buffer)
		freeBuffer();

	uint32 size = flag;

	if (flag < 0)
		size = getSize();

	void *memory = getMemoryPointer();

	if (memory != nullptr)
		return memory;

	int position = tellFn(this);

	if (position != 0)
		warning("Tokenizer::loadRemaining(): the read of %u bytes starts at position %d", size, position);

	buffer = new char[size + position];

	if (readFn(this, buffer, size)) {
		seekFn(this, position);
		return nullptr;
	}

	freeBuffer();
	return nullptr;
}

int Tokenizer::freeBuffer() {
	if (buffer) {
		delete[] buffer;
		buffer = nullptr;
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
	skipFn(this, flag);
	return true;
}

int Tokenizer::writeCompressed(char *source, int size) {
	JfxStream *encoder = new JfxStream();
	Common::Array<byte> output;

	encoder->encode((const byte *)source, (uint32)size, output);
	delete encoder;

	int32 count = (int32)output.size();

	if (count > 0)
		writeFn(this, output.data(), (uint32)count);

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

	if (!eofFn(this)) {
		while (*position) {
			readFn(this, &value, 1);

			if (value == *position)
				position++;
			else
				position = pattern;

			if (stopAtNewline && value == 10)
				return false;

			if (eofFn(this))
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
	if (eofFn(this)) {
		*destination = 0;
		return false;
	}

	int stop = (char)delimiter;
	uint8 *current = destination;
	uint8 value = delimiter;

	while (true) {
		readFn(this, &value, 1);

		if (value == stop)
			break;

		*current++ = value;

		if (eofFn(this)) {
			*current = 0;
			return false;
		}
	}

	*current = 0;
	return true;
}

bool Tokenizer::readLine(char *destination) {
	bool atEnd = eofFn(this);
	char *current = destination;
	uint8 value = 0;

	if (atEnd) {
		*current = 0;
		return false;
	}

	while (true) {
		readFn(this, &value, 1);

		if (value == 10)
			break;

		if (value == 13) {
			readFn(this, &value, 1);
			break;
		}

		*current++ = (char)value;

		if (eofFn(this)) {
			*current = 0;
			return false;
		}
	}

	*current = 0;
	return true;
}

int Tokenizer::readRawToken(int mode, char *destination) {
	uint32 currentFlags = flags;
	uint8 pending = field48;
	int32 count = 0;
	char value = 0;

	flags = currentFlags & 0xFFFFFFEF;

	if ((pending & (uint8)mode) != 0)
		return -1;

	int32 limit = bufferSize;

	if (limit < 0)
		limit = 1024;

	if (eofFn(this))
		return -9;

	char *current = destination;

	while (true) {
		readFn(this, &value, 1);
		currentFlags = flags;

		if ((flags & kTokenizerQuoted) == 0) {
			while (true) {
				if ((currentFlags & kTokenizerComments) == 0 || value != 47)
					break;

				char next = 0;

				readFn(this, &next, 1);

				if (next == 42) {
					if (!skipUntil((uint8)mode, "*/"))
						return -4;

					readFn(this, &value, 1);
					currentFlags = flags;

					if ((flags & kTokenizerQuoted) != 0)
						goto quotedCharacter;

					continue;
				}

				if (next == 47) {
					if (!skipUntil(0, "\n"))
						return -2;

					if ((uint8)mode) {
						field48 = 1;
						return -3;
					}

					readFn(this, &value, 1);
					currentFlags = flags;

					if ((flags & kTokenizerQuoted) != 0)
						goto quotedCharacter;

					continue;
				}

				skipFn(this, -1);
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
					field48 = 1;
					return -6;
				}

				goto finishToken;

			case 34:
				flags |= kTokenizerQuoted;
				goto nextCharacter;

			default:
				if (count++ >= limit)
					return -7;

				*current++ = value;

				if (eofFn(this)) {
					field48 = 0;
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

		if (value == 92 && (flags & kTokenizerEscapes) != 0) {
			char escape = 0;

			readFn(this, &escape, 1);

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

		if (eofFn(this)) {
			field48 = 0;
			*current = 0;
			return count + 1;
		}

nextCharacter:
		if (eofFn(this))
			return -9;

		continue;

finishToken:
		field48 = 0;

		if (value == 10) {
			field48 = 1;
			*current = 0;
			return count + 1;
		}

		*current = 0;
		return count + 1;
	}
}

bool Tokenizer::readInt(int *value, int mode) {
	if ((flags & kTokenizerModeMask) == kTokenizerModeText) {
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

	readFn(this, value, 4);
	return true;
}

bool Tokenizer::readUnsigned(uint32 *value, int mode) {
	if ((flags & kTokenizerModeMask) == kTokenizerModeText) {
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

	readFn(this, value, 4);
	return true;
}

bool Tokenizer::readFloat(float *value, int mode) {
	if ((flags & kTokenizerModeMask) == kTokenizerModeText) {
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

	readFn(this, value, 4);
	return true;
}

bool Tokenizer::readFloatScaled(float *value, float scale, int mode) {
	bool result;

	if ((flags & kTokenizerModeMask) == kTokenizerModeText) {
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
		readFn(this, value, 4);
		result = true;
		*value = *value / scale;
	}

	return result;
}

TokenizerMacros::TokenizerMacros() {
	macroFrames = nullptr;
	macroDepth = 0;
	macroMaxParams = 16;
	macroMaxDepth = 128;
	macrosEnabled = 1;
	macroDebug = 0;
	macroChar = 37;
	paramChar = 35;
	stringChar = 36;
	initMacroTable();
	initMacroFrames();
}

TokenizerMacros::~TokenizerMacros() {
	destroyMacroFrames();
	resetMacros();
	delete[] macroFrames;
	macroFrames = nullptr;
}

int TokenizerMacros::initMacroTable() {
	macros.count = 0;
	macros.tail = nullptr;
	macros.head = nullptr;
	macros.indexTable = nullptr;
	return 0;
}

int TokenizerMacros::initMacroFrames() {
	constructMacroFrames();
	return 0;
}

void *TokenizerMacros::constructMacroFrames() {
	macroFrames = new TokenizerFrame[kMaxFrames]();
	return macroFrames;
}

void TokenizerMacros::destroyMacroFrames() {
	if (macroFrames == nullptr)
		return;

	for (int32 i = 0; i < kMaxFrames; i++)
		macroFrames[i].tokenizer.close();
}

void TokenizerMacros::resetMacros() {
	TokenizerMacro *macro = (TokenizerMacro *)macros.head;

	if (macroFrames != nullptr)
		memset((void *)macroFrames, 0, sizeof(TokenizerFrame) * kMaxFrames);

	macroDepth = 0;
	macrosEnabled = 1;
	macroChar = 37;
	paramChar = 35;
	stringChar = 36;
	macroMaxParams = 16;
	macroMaxDepth = 128;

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

	if (macros.indexTable) {
		delete[] macros.indexTable;
		macros.indexTable = nullptr;
	}

	macros.head = nullptr;
	macros.tail = nullptr;
	macros.count = 0;
}

int Tokenizer::getToken(int mode, char *destination) {
	int token;

	while (true) {
		while (true) {
			token = readRawToken(mode, destination);

			if (token >= 0)
				break;

			if (macros == nullptr || !macros->macroDepth || !eofFn(this))
				return token;

			macros->leaveMacro(macros->macroDepth - 1);
			macros->macroDepth--;
		}

		if (macros == nullptr || !macros->macrosEnabled || (flags & kTokenizerMacros) == 0)
			break;

		int first = *destination;

		if (first != macros->macroChar) {
			if (first == macros->paramChar) {
				if (macros->macroDebug)
					warning("instance_op: %s", destination);

				macros->substituteParam(this, destination);
			}

			if (first == macros->stringChar) {
				if (macros->macroDebug)
					warning("string_op: %s", destination);

				stringOperator();
			}

			break;
		}

		if (macros->macroDebug)
			warning("macro_op: %s", destination);

		macros->handleDirective(this, destination);
	}

	if (macros != nullptr && macros->macroDebug) {
		warning(".......................");
		warning("t: %s", destination);
	}

	return token;
}

int TokenizerMacros::setMacroOption(int option, int value) {
	int result = -1;

	switch (option) {
	case 1:
		result = macroChar;

		if (value >= 0)
			macroChar = value;

		break;

	case 2:
		result = paramChar;

		if (value >= 0)
			paramChar = value;

		break;

	case 3:
		result = stringChar;

		if (value >= 0)
			stringChar = value;

		break;

	case 4:
		result = macroMaxParams;

		if (value >= 0)
			macroMaxParams = value;

		break;

	case 5:
		result = macroMaxDepth;

		if (value >= 0)
			macroMaxDepth = value;

		break;

	case 6:
		result = macrosEnabled;

		if (value >= 0)
			macrosEnabled = value;

		break;

	default:
		return result;
	}

	return result;
}

bool TokenizerMacros::handleDirective(Tokenizer *tokenizer, char *line) {
	const char *directive = line + 1;

	if (scumm_stricmp(directive, "show_debug") == 0) {
		macroDebug = 1;
		return true;
	}

	if (scumm_stricmp(directive, "hide_debug") == 0) {
		macroDebug = 0;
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

		int32 limit = macroMaxParams;

		if (limit <= 0) {
			warning("TOOLS: Too many params in macro %s ,(max=%d)", macro->name, limit);
			delete macro;
			return false;
		}

		while (tokenizer->readRawToken(0, token) >= 0) {
			bool endOfParams = token[0] == macroChar;

			if (!endOfParams) {
				if (strlen(token) >= (size_t)kMacroParamSize)
					warning("TokenizerMacros::handleDirective(): parameter '%s' of macro %s is cut to %d characters", token, macro->name, kMacroParamSize - 1);

				Common::strlcpy(macro->params[macro->paramCount], token, kMacroParamSize);
				macro->paramCount++;
				endOfParams = tokenizer->eofFn(tokenizer);
			}

			if (endOfParams) {
				macro->bodyLength = 0;

				if (!tokenizer->eofFn(tokenizer)) {
					while (true) {
						int32 length = tokenizer->readRawToken(0, token);

						if (length < 0) {
							delete[] macro->body;
							delete macro;
							return false;
						}

						if ((tokenizer->flags & kTokenizerQuoted) != 0)
							length += 2;

						if (token[0] != macroChar || scumm_stricmp(token + 1, "end") != 0) {
							if (macro->bodyCapacity < macro->bodyLength + length + 1) {
								int32 newCapacity = (macro->bodyCapacity / kBufferGrowStep + 1) * kBufferGrowStep;
								char *grown = new char[newCapacity];

								macro->bodyCapacity = newCapacity;

								if (macro->body) {
									memcpy(grown, macro->body, macro->bodyLength);
									delete[] macro->body;
								}

								macro->body = grown;

								if (macroDebug)
									warning("Alloc %d bytes per macro %s", macro->bodyCapacity, macro->name);
							}

							if ((tokenizer->flags & kTokenizerQuoted) != 0)
								Common::sprintf_s(macro->body + macro->bodyLength, macro->bodyCapacity - macro->bodyLength, "\"%s\"", token);
							else
								Common::strlcpy(macro->body + macro->bodyLength, token, macro->bodyCapacity - macro->bodyLength);

							if (macroDebug)
								warning("m:  %s / %d", macro->body + macro->bodyLength, length);

							macro->bodyLength += length;
							macro->body[macro->bodyLength - 1] = 32;

							if (!tokenizer->eofFn(tokenizer))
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

				if (macros.head) {
					macros.tail->next = macro;
					macro->prev = macros.tail;
					macro->next = nullptr;
					macros.tail = macro;
					macros.count++;
				} else {
					macros.head = macro;
					macros.tail = macro;
					macro->next = nullptr;
					macro->prev = nullptr;
					macros.count = 1;
				}

				if (macroDebug) {
					warning(".....macro %s params: %d len: %d", macro->name, macro->paramCount, macro->bodyLength);
					warning(".....body: %s", macro->body);
					warning(".....end:  %s .....", macro->name);
				}

				return true;
			}

			limit = macroMaxParams;

			if (macro->paramCount >= macroMaxParams || macro->paramCount >= kMaxMacroParams) {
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

		TokenizerMacro *found = (TokenizerMacro *)macros.head;

		while (found != nullptr && scumm_stricmp(name, found->name) != 0)
			found = (TokenizerMacro *)found->next;

		if (found == nullptr) {
			tokenizer->skipUntil(0, "\n");
			warning("TOOL: Macro %s not found", name);
			return false;
		}

		if (macroDepth >= kMaxFrames) {
			warning("TokenizerMacros::handleDirective(): macro nesting deeper than %d", (int)kMaxFrames);
			return false;
		}

		TokenizerFrame *frame = &macroFrames[macroDepth];

		frame->tokenizer.init();
		frame->tokenizer.macros = tokenizer->macros;
		frame->tokenizer.paths = tokenizer->paths;

		for (int32 i = 0; i < found->paramCount; i++) {
			if (macroDebug)
				warning("------- param: %d for %s", i, found->name);

			tokenizer->getToken(0, name);

			if (strlen(name) >= (size_t)kFrameParamSize)
				warning("TokenizerMacros::handleDirective(): argument '%s' is cut to %d characters", name, kFrameParamSize - 1);

			Common::strlcpy(frame->params[i], name, kFrameParamSize);

			if (macroDebug)
				warning("------- ");
		}

		frame->field58 = found->paramCount;
		frame->macro = found;
		frame->owner = tokenizer;
		frame->savedStream = tokenizer->stream;
		frame->tokenizer.openText(found->body, found->bodyLength);
		tokenizer->stream = frame->tokenizer.stream;
		macroDepth++;
		return true;
	}

	if (scumm_stricmp(directive, "include") == 0) {
		char name[Tokenizer::kTokenBufferSize];

		name[0] = 0;
		tokenizer->readRawToken(0, name);

		if (macroDepth >= kMaxFrames) {
			warning("TokenizerMacros::handleDirective(): macro nesting deeper than %d", (int)kMaxFrames);
			return false;
		}

		TokenizerFrame *frame = &macroFrames[macroDepth];

		frame->tokenizer.init();
		frame->tokenizer.macros = tokenizer->macros;
		frame->tokenizer.paths = tokenizer->paths;
		frame->owner = tokenizer;
		frame->savedStream = tokenizer->stream;
		frame->tokenizer.openResource(name);
		tokenizer->stream = frame->tokenizer.stream;

		if (macroDebug)
			warning(".......include %s", name);

		macroDepth++;
	}

	return true;
}

int TokenizerMacros::leaveMacro(int level) {
	TokenizerFrame *frame = &macroFrames[level];

	frame->tokenizer.close();
	frame->owner->stream = frame->savedStream;

	int result = macroDebug;

	if (macroDebug) {
		const TokenizerMacro *macro = frame->macro;

		if (macro)
			warning("Return from macro %s", macro->name);
	}

	return result;
}

bool TokenizerMacros::substituteParam(Tokenizer *tokenizer, char *token) {
	if (macroDepth <= 0) {
		warning("TokenizerMacros::substituteParam(): no macro is active");
		return false;
	}

	TokenizerFrame *frame = &macroFrames[macroDepth - 1];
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
	tokenizer.flags &= ~8u;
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
	tokenizer.flags &= ~8u;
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
	temporaryText = Common::String::vformat(format, arguments);
	va_end(arguments);
	return temporaryText.c_str();
}

const void **FileMapping::open(const char *path, PathTools *paths) {
	Common::String name = slashesToForward(path);

	if (paths != nullptr && !paths->currentDirectory.empty() && !name.empty() && name[0] != '/')
		name = slashesToForward(paths->currentDirectory.c_str()) + "/" + name;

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

	if (head) {
		tail->next = node;
		node->prev = tail;
		node->next = nullptr;
		tail = node;
		count++;
		result = count;
	} else {
		head = node;
		tail = node;
		node->next = nullptr;
		node->prev = nullptr;
		count = 1;
	}

	return result;
}

} // End of namespace E3d
} // End of namespace ZeroComico
