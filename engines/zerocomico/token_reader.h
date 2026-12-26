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

#ifndef ZEROCOMICO_TOKEN_READER_H
#define ZEROCOMICO_TOKEN_READER_H

#include "common/array.h"
#include "common/scummsys.h"
#include "zerocomico/text_stream.h"

namespace ZeroComico {

struct TokenInclude {
	char *data = nullptr;
	const char *start = nullptr;
	int32 size = 0;
	int32 cursor = 0;
};

struct TokenMacro {
	char name[32] = {};
	TokenMacro *prev = nullptr;
	TokenMacro *next = nullptr;
	int32 paramCount = 0;
	char params[16][64] = {};
	int32 bodyCapacity = 0;
	int32 bodyLength = 0;
	char *body = nullptr;
};

enum TokenSourceKind {
	kTokenSourceStream,
	kTokenSourceMemory
};

struct TokenIncludeFrame {
	TokenMacro *macro = nullptr;
	TokenSourceKind sourceKind = kTokenSourceStream;
	const char *memoryBase = nullptr;
	int32 memoryPosition = 0;
	int32 memoryLength = 0;
	TokenInclude *currentStream = nullptr;
	bool isInclude = false;
	TokenInclude *include = nullptr;
	int32 paramCount = 0;
	char params[16][64] = {};
};

class TokenReader {
public:
	enum {
		kTokenBufferSize = 1026,
		kMaxIncludeDepth = 64
	};

	TokenReader(TextFileSource *fileSource);
	~TokenReader();

	int32 readChar();
	int32 skipDefault();
	void setCurrentStream(TokenInclude *stream);
	TokenInclude *getCurrentStream() const;
	TokenInclude *openInclude(const char *path);
	void closeInclude(TokenInclude *stream);
	int32 tell();
	int32 seek(int32 position);
	int32 skip(int32 offset);
	bool readBytes(void *dest, int32 count);
	bool atEnd();
	char *readFirstToken(const char *text);
	int32 setMemorySource(const char *text, int32 length);
	void unget();
	int32 setLimit(int32 which, int32 value);
	int32 setMode(int32 mode, void *value);

	int32 readRawToken(int32 mode, char *dest);
	bool skipUntilString(int32 mode, const char *pattern);
	bool readUntilChar(char *dest, char stop);

	bool readInt(int32 *value, int32 mode);
	bool readIntClamped(int32 *value, int32 minimum, int32 maximum, int32 mode);
	bool readIntVector(int32 *values, int32 count, int32 mode);
	bool readIntVectorClamped(int32 *values, int32 count, int32 minimum, int32 maximum, int32 mode);
	bool readFloatClamped(float *value, float minimum, float maximum, int32 mode);
	bool readFloat(float *value, int32 mode);
	bool readFloatVectorClamped(float *values, int32 count, float minimum, float maximum, int32 mode);
	bool readFloatVector(float *values, int32 count, int32 mode);
	int32 findTokenIndexMode(int32 mode, char *token, const char *first, ...);
	int32 findTokenIndex(char *token, const char *first, ...);
	bool readUnsigned(uint32 *value, int32 mode);
	bool readUnsignedClamped(uint32 *value, uint32 minimum, uint32 maximum, int32 mode);
	bool readUnsignedVector(uint32 *values, int32 count, int32 mode);
	bool readUnsignedVectorClamped(uint32 *values, int32 count, uint32 minimum, uint32 maximum, int32 mode);

	static bool matchWildcardLower(const char *pattern, char *subject);
	static bool matchWildcardLowerAlt(const char *pattern, char *subject);
	static bool charInSet(char character, const char *set);
	bool anyLineMatchesAlt(const char *text, char *subject);
	bool anyLineMatches(const char *text, char *subject);

	int32 getToken(int32 mode, char *dest);
	int32 getBoundedToken(int32 mode, char *dest);

private:
	TokenReader(const TokenReader &other) = delete;
	TokenReader &operator=(const TokenReader &other) = delete;

	bool processMacroCommand(char *token);
	void popInclude(int32 index);
	bool substituteMacroParam(char *token);

	TextFileSource *_fileSource;
	TokenInclude *_currentStream;
	Common::Array<TokenInclude *> _includeStack;
	TokenSourceKind _sourceKind;
	const char *_memoryBase;
	int32 _memoryPosition;
	int32 _memoryLength;
	int32 _lineEndFlag;
	int32 _commentsDisabled;
	int32 _tokenLimit;
	int32 _valueReadEnabled;
	int32 _escapesEnabled;
	int32 _macrosEnabled;
	bool _showDebug;
	TokenMacro *_macroHead;
	TokenMacro *_macroTail;
	int32 _macroCount;
	TokenIncludeFrame _frames[kMaxIncludeDepth];
	int32 _includeDepth;
	char _firstTokenBuffer[512];
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_TOKEN_READER_H
