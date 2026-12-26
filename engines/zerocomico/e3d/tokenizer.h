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

#ifndef ZEROCOMICO_E3D_TOKENIZER_H
#define ZEROCOMICO_E3D_TOKENIZER_H

#include "common/scummsys.h"

namespace Common {
class SeekableReadStream;
class WriteStream;
}

namespace ZeroComico {
namespace E3d {

class PathTools;
class Tokenizer;
class TokenizerMacros;

enum TokenizerFlags {
	kTokenizerOpen = 0x1,
	kTokenizerComments = 0x2,
	kTokenizerEscapes = 0x4,
	kTokenizerMacros = 0x8,
	kTokenizerQuoted = 0x10,
	kTokenizerKindFile = 0x20,
	kTokenizerKindMapped = 0x40,
	kTokenizerKindMemory = 0x60,
	kTokenizerKindMask = 0xE0,
	kTokenizerModeText = 0x100,
	kTokenizerModeBinary = 0x200,
	kTokenizerModeMask = 0x300
};

struct TokenizerStream {
	void *mapping = nullptr;
	Common::SeekableReadStream *file = nullptr;
	Common::WriteStream *outFile = nullptr;
	char *begin = nullptr;
	char *cursor = nullptr;
	uint32 size = 0;
};

typedef bool (*TokenizerReadFn)(Tokenizer *tokenizer, void *data, uint32 count);
typedef bool (*TokenizerWriteFn)(Tokenizer *tokenizer, void *data, uint32 count);
typedef int (*TokenizerSkipFn)(Tokenizer *tokenizer, int offset);
typedef int (*TokenizerSeekFn)(Tokenizer *tokenizer, int position);
typedef int (*TokenizerTellFn)(Tokenizer *tokenizer);
typedef bool (*TokenizerEofFn)(Tokenizer *tokenizer);

class Tokenizer {
public:
	enum {
		kTokenBufferSize = 1026
	};

	uint32 _flags;
	int32 _bufferSize;
	TokenizerStream *_stream;
	char *_buffer;
	TokenizerStream _streamData;
	TokenizerReadFn _readFn = nullptr;
	TokenizerWriteFn _writeFn = nullptr;
	TokenizerSkipFn _skipFn = nullptr;
	TokenizerSeekFn _seekFn = nullptr;
	TokenizerTellFn _tellFn = nullptr;
	TokenizerEofFn _eofFn = nullptr;
	uint8 _atLineEnd;
	TokenizerMacros *_macros;
	PathTools *_paths;

	Tokenizer();

	int init();
	bool openWrite(const char *path);
	bool openResource(const char *path);
	bool openStream(Common::SeekableReadStream *file, int size);
	bool openText(const char *text, int size);
	bool openBinaryBuffer(const char *data, int size);
	uint32 close();
	int bindAccessors();

	static bool memEof(Tokenizer *tokenizer);
	static bool memRead(Tokenizer *tokenizer, void *data, uint32 count);
	static bool memWrite(Tokenizer *tokenizer, void *data, uint32 count);
	static int memSkip(Tokenizer *tokenizer, int offset);
	static int memSeek(Tokenizer *tokenizer, int position);
	static int memTell(Tokenizer *tokenizer);
	static bool fileEof(Tokenizer *tokenizer);
	static bool fileRead(Tokenizer *tokenizer, void *data, uint32 count);
	static bool fileWrite(Tokenizer *tokenizer, void *data, uint32 count);
	static int fileSkip(Tokenizer *tokenizer, int offset);
	static int fileSeek(Tokenizer *tokenizer, int position);
	static int fileTell(Tokenizer *tokenizer);

	bool readTypedValues(char ***values, int flag);
	int32 getSize();
	void *getMemoryPointer();
	void *loadRemaining(int flag);
	int freeBuffer();
	bool readCompressed(char *destination, uint32 size, int flag);
	int writeCompressed(char *source, int size);
	bool skipUntil(uint8 stopAtNewline, const char *pattern);
	bool readUntil(uint8 *destination, uint8 delimiter);
	bool readLine(char *destination);
	int getToken(int mode, char *buffer);
	int readRawToken(int mode, char *buffer);
	bool readInt(int *value, int flag);
	bool readUnsigned(uint32 *value, int flag);
	bool readFloat(float *value, int flag);
	bool readFloatScaled(float *value, float scale, int flag);
	bool stringOperator();
};

struct NameListNode {
	char name[32] = {};
	void *data = nullptr;
	NameListNode *prev = nullptr;
	NameListNode *next = nullptr;
};

struct TokenizerMacro : public NameListNode {
	int32 paramCount = 0;
	char params[16][32] = {};
	int32 bodyCapacity = 0;
	int32 bodyLength = 0;
	char *body = nullptr;
};

struct TokenizerFrame {
	TokenizerMacro *macro = nullptr;
	Tokenizer *owner = nullptr;
	Tokenizer tokenizer;
	TokenizerStream *savedStream = nullptr;
	char params[16][64] = {};
};

class NameList {
public:
	int32 _count = 0;
	NameListNode *_head = nullptr;
	NameListNode *_tail = nullptr;
	void **_indexTable = nullptr;

	int append(NameListNode *node, const char *name);
};

class TokenizerMacros {
public:
	enum {
		kMaxFrames = 128
	};

	NameList _macros;
	TokenizerFrame *_macroFrames;
	int32 _macroDepth;
	int32 _macroMaxParams;
	int32 _macroMaxDepth;
	int _macrosEnabled;
	int _macroDebug;
	int _macroChar;
	int _paramChar;
	int _stringChar;

	TokenizerMacros();
	~TokenizerMacros();

	int initMacroTable();
	int initMacroFrames();
	void *constructMacroFrames();
	void destroyMacroFrames();
	void resetMacros();
	int setMacroOption(int option, int value);
	bool handleDirective(Tokenizer *tokenizer, char *line);
	int leaveMacro(int level);
	bool substituteParam(Tokenizer *tokenizer, char *token);
};

class FileMapping {
public:
	static const void **open(const char *path, PathTools *paths = nullptr);
	static int close(void *mapping);
};

bool containsChar(const char *text, int character);
char *findChar(char character, char *text);
char *getFirstToken(const char *text, char *buffer);
char *findSubstringIgnoreCase(char *text, const char *pattern);
bool isCharInSet(char character, const char *set);
bool compareWildcard(char *pattern, char *text);
bool compareWildcardIgnoreCase(char *pattern, char *text);
bool compareWildcardList(const char *patternList, char *text);
bool compareWildcardListIgnoreCase(const char *patternList, char *text);
char *duplicateFormatted(const char *format, ...);
bool writeFormatted(Tokenizer *tokenizer, const char *format, ...);
int readKeywordIndex(Tokenizer *tokenizer, char *buffer, const char *firstKeyword, ...);
int readKeywordIndexAt(Tokenizer *tokenizer, int mode, char *buffer, const char *firstKeyword, ...);

} // End of namespace E3d
} // End of namespace ZeroComico

#endif
