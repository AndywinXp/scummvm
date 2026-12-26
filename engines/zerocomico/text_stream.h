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

#ifndef ZEROCOMICO_TEXT_STREAM_H
#define ZEROCOMICO_TEXT_STREAM_H

#include "common/scummsys.h"
#include "common/stream.h"

namespace ZeroComico {

class TextStream;
class TextStreamContext;

class TextFileSource {
public:
	virtual ~TextFileSource() {}

	// Null when the file does not exist.
	virtual Common::SeekableReadStream *openTextFile(const char *name) = 0;
};

enum TextStreamFlags {
	kTextOpen = 0x1,
	kTextComments = 0x2,
	kTextEscapes = 0x4,
	kTextMacros = 0x8,
	kTextQuoted = 0x10,
	kTextKindFile = 0x20,
	kTextKindLoaded = 0x40,
	kTextKindMemory = 0x60,
	kTextKindMask = 0xE0,
	kTextModeText = 0x100,
	kTextModeBinary = 0x200,
	kTextModeMask = 0x300
};

struct TextStreamSource {
	char *ownedData = nullptr;
	const char *start = nullptr;
	int32 cursor = 0;
	int32 size = 0;
};

struct TextMacro {
	char name[32] = {};
	TextMacro *prev = nullptr;
	TextMacro *next = nullptr;
	int32 paramCount = 0;
	char params[16][32] = {};
	int32 bodyCapacity = 0;
	int32 bodyLength = 0;
	char *body = nullptr;
};

class TextStream {
public:
	enum {
		kTokenBufferSize = 1026
	};

	typedef bool (*ReadSlot)(TextStream *stream, void *dest, uint32 size);
	typedef int32 (*SkipSlot)(TextStream *stream, int32 count);
	typedef int32 (*SeekSlot)(TextStream *stream, int32 offset);
	typedef int32 (*TellSlot)(TextStream *stream);
	typedef bool (*AtEndSlot)(TextStream *stream);

	TextStream(TextStreamContext *context);
	~TextStream();

	int32 init();
	bool openFile(const char *path);
	int32 open(const char *path);
	bool openMemory(const char *text, int32 length);
	bool openMemoryBinary(const char *text, int32 length);
	uint32 close();
	int32 setupSlots();

	static bool memoryAtEnd(TextStream *stream);
	static bool memoryRead(TextStream *stream, void *dest, uint32 size);
	static int32 memorySkip(TextStream *stream, int32 count);
	static int32 memorySeek(TextStream *stream, int32 offset);
	static int32 memoryTell(TextStream *stream);

	int32 getSize();
	const char *getMemoryPointer();
	const char *ensureBuffer(int32 size);
	int32 freeBuffer();

	static char *firstToken(TextStreamContext *context, const char *text);
	bool skipUntil(uint8 mode, const char *pattern);
	static int32 findTokenIndexMode(TextStream *stream, int32 mode, char *token, const char *first, ...);
	static int32 findTokenIndex(TextStream *stream, char *token, const char *first, ...);
	bool readLine(char *dest, uint8 terminator);
	bool readTextLine(char *dest);

	int32 readToken(uint8 mode, char *dest);
	bool readInt(int32 *value, int32 mode);
	bool readUnsigned(uint32 *value, int32 mode);
	bool readFloat(float *value, int32 mode);
	bool readIntClamped(int32 *value, int32 minimum, int32 maximum, int32 mode);
	bool readIntVector(int32 *values, int32 count, int32 mode);
	bool readIntVectorClamped(int32 *values, int32 count, int32 minimum, int32 maximum, int32 mode);
	bool readUnsignedClamped(uint32 *value, uint32 minimum, uint32 maximum, int32 mode);
	bool readUnsignedVector(uint32 *values, int32 count, int32 mode);
	bool readUnsignedVectorClamped(uint32 *values, int32 count, uint32 minimum, uint32 maximum, int32 mode);
	bool readFloatClamped(float *value, float minimum, float maximum, int32 mode);
	bool readFloatVector(float *values, int32 count, int32 mode);
	bool readFloatVectorClamped(float *values, int32 count, float minimum, float maximum, int32 mode);
	bool readFloatDivided(float *value, float divisor, int32 mode);

	int32 getToken(int32 mode, char *dest);
	int32 getToken(char *dest);
	bool readHeaderToken(char *destination);
	bool readTokenLogged(char *buffer);
	bool readTokenLoggedRaw(char *buffer);
	bool readBoundedTokenLogged(char *destination, uint32 size, const char *what);
	int32 getBoundedToken(int32 mode, char *dest);

	int32 read(void *dest, int32 size);
	int32 isEof();
	int32 seek(int32 offset);
	int32 tell();
	int32 setTokenLimit(int32 limit);

	static const char *findSubstringNoCase(const char *source, const char *pattern);
	static bool matchWildcard(const char *pattern, const char *subject);
	static bool matchWildcardNoCase(const char *pattern, const char *subject);
	static bool charInSet(char character, const char *set);
	static bool matchesAnyPatternNoCase(TextStreamContext *context, const char *patterns, const char *subject);
	static bool matchesAnyPattern(TextStreamContext *context, const char *patterns, const char *subject);

	uint32 getFlags() const {
		return _flags;
	}

	void setFlags(uint32 flags) {
		_flags = flags;
	}

private:
	friend class TextStreamContext;

	TextStream(const TextStream &other) = delete;
	TextStream &operator=(const TextStream &other) = delete;

	TextStreamContext *_context;
	uint32 _flags;
	int32 _tokenLimit;
	TextStreamSource *_source;
	char *_buffer;
	TextStreamSource _sourceData;
	ReadSlot _readFn;
	SkipSlot _skipFn;
	SeekSlot _seekFn;
	TellSlot _tellFn;
	AtEndSlot _atEndFn;
	uint8 _pending;
};

struct TextIncludeFrame {
	TextIncludeFrame(TextStreamContext *context);
	~TextIncludeFrame();

	TextMacro *macro;
	TextStream *owner;
	TextStream stream;
	TextStreamSource *savedSource;
	int32 paramCount;
	char params[16][64];
};

class TextStreamContext {
public:
	enum {
		kMaxIncludeDepth = 128,
		kMaxMacroParams = 16
	};

	TextStreamContext(TextFileSource *fileSource);
	~TextStreamContext();

	void resetMacroState();
	int32 setMacroOption(int32 which, int32 value);

	TextFileSource *getFileSource() const {
		return _fileSource;
	}

private:
	friend class TextStream;

	bool processMacroCommand(TextStream *stream, char *token);
	void popInclude(int32 index);
	bool substituteMacroParam(TextStream *stream, char *token);

	TextFileSource *_fileSource;
	TextIncludeFrame *_frames[kMaxIncludeDepth];
	int32 _includeDepth;
	TextMacro *_macroHead;
	TextMacro *_macroTail;
	int32 _macroCount;
	bool _macroDebug;
	int32 _macrosEnabled;
	int32 _macroCharPercent;
	int32 _macroCharHash;
	int32 _macroCharDollar;
	int32 _maxMacroParams;
	int32 _macroSpareOption;
	char _firstTokenBuffer[2048];
};

} // End of namespace ZeroComico

#endif // ZEROCOMICO_TEXT_STREAM_H
