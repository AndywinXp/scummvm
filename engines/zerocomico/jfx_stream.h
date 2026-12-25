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

#ifndef ZEROCOMICO_JFX_STREAM_H
#define ZEROCOMICO_JFX_STREAM_H

#include "common/array.h"
#include "common/path.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

namespace ZeroComico {

class JfxStream {
public:
	enum {
		kBufferSize = 4096,
		kLookAhead = 60,
		kThreshold = 2,
		kCharCount = 314,
		kTableSize = 627,
		kRoot = 626,
		kMaxFrequency = 0x8000,
		kNil = 4096
	};

	JfxStream();

	// Opens a game file through SearchMan; a JFX1 file is returned decoded, any other file as it is.
	static Common::SeekableReadStream *loadFile(const Common::Path &path);
	static bool fileExists(const Common::Path &path);

	// Game paths start with '/' when they are built from the game folder: the folder is the root of the file search.
	static Common::Path withoutVirtualRoot(const Common::Path &path);

	// Returns the destination (allocated with new[] when null), or null when size is 0.
	byte *decode(const byte *source, uint32 sourceSize, byte *destination, uint32 size);
	bool encode(const byte *source, uint32 size, Common::Array<byte> &output);

	// Compresses size bytes and writes the JFX1 container; headerSize goes to the size field.
	uint32 writeFile(const byte *data, uint32 size, uint32 headerSize, Common::WriteStream *stream);

private:
	void putByte(byte value);
	void initTree();
	void insertNode(int32 node);
	void deleteNode(int32 node);
	bool getBit();
	uint32 getByte();
	void putCode(int32 length, uint32 code);
	void startHuff();
	void reconstructTree();
	void updateTree(int32 symbol);
	void encodeChar(int32 symbol);
	void encodePosition(uint32 position);
	void encodeEnd();
	int32 decodeChar();
	int32 decodePosition();
	uint32 readInputByte();

	const byte *_inputPointer;
	uint32 _inputSize;
	uint32 _inputPosition;
	bool _inputOverrun;
	uint32 _getBuffer;
	uint8 _getLength;
	uint32 _putBuffer;
	uint8 _putLength;
	int32 _matchPosition;
	int32 _matchLength;
	Common::Array<byte> *_output;

	uint32 _frequency[kTableSize + 1];
	int32 _son[kTableSize];
	int32 _parent[kTableSize + kCharCount];
	int32 _leftSon[kBufferSize + 1];
	int32 _rightSon[kBufferSize + 257];
	int32 _dad[kBufferSize + 1];
	byte _textBuffer[kBufferSize + kLookAhead - 1];
};

} // End of namespace ZeroComico

#endif
