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
#include "common/endian.h"
#include "common/memstream.h"
#include "common/textconsole.h"

#include "zerocomico/jfx_stream.h"

namespace ZeroComico {

static const byte lzhufPLen[64] = {
	3, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8
};

static const byte lzhufPCode[64] = {
	0, 32, 48, 64, 80, 88, 96, 104, 112, 120, 128, 136, 144, 148, 152, 156,
	160, 164, 168, 172, 176, 180, 184, 188, 192, 194, 196, 198, 200, 202, 204, 206,
	208, 210, 212, 214, 216, 218, 220, 222, 224, 226, 228, 230, 232, 234, 236, 238,
	240, 241, 242, 243, 244, 245, 246, 247, 248, 249, 250, 251, 252, 253, 254, 255
};

static const byte lzhufDCode[256] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2, 2,
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	4, 4, 4, 4, 4, 4, 4, 4, 5, 5, 5, 5, 5, 5, 5, 5,
	6, 6, 6, 6, 6, 6, 6, 6, 7, 7, 7, 7, 7, 7, 7, 7,
	8, 8, 8, 8, 8, 8, 8, 8, 9, 9, 9, 9, 9, 9, 9, 9,
	10, 10, 10, 10, 10, 10, 10, 10, 11, 11, 11, 11, 11, 11, 11, 11,
	12, 12, 12, 12, 13, 13, 13, 13, 14, 14, 14, 14, 15, 15, 15, 15,
	16, 16, 16, 16, 17, 17, 17, 17, 18, 18, 18, 18, 19, 19, 19, 19,
	20, 20, 20, 20, 21, 21, 21, 21, 22, 22, 22, 22, 23, 23, 23, 23,
	24, 24, 25, 25, 26, 26, 27, 27, 28, 28, 29, 29, 30, 30, 31, 31,
	32, 32, 33, 33, 34, 34, 35, 35, 36, 36, 37, 37, 38, 38, 39, 39,
	40, 40, 41, 41, 42, 42, 43, 43, 44, 44, 45, 45, 46, 46, 47, 47,
	48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63
};

static const byte lzhufDLen[256] = {
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5, 5,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6, 6,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7, 7,
	8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8, 8
};

JfxStream::JfxStream() {
	_inputPointer = nullptr;
	_inputSize = 0;
	_inputPosition = 0;
	_inputOverrun = false;
	_getBuffer = 0;
	_getLength = 0;
	_putBuffer = 0;
	_putLength = 0;
	_matchPosition = 0;
	_matchLength = 0;
	_output = nullptr;

	memset(_frequency, 0, sizeof(_frequency));
	memset(_son, 0, sizeof(_son));
	memset(_parent, 0, sizeof(_parent));
	memset(_leftSon, 0, sizeof(_leftSon));
	memset(_rightSon, 0, sizeof(_rightSon));
	memset(_dad, 0, sizeof(_dad));
	memset(_textBuffer, 0, sizeof(_textBuffer));
}

Common::Path JfxStream::withoutVirtualRoot(const Common::Path &path) {
	Common::String text(path.toString('/'));
	uint start = 0;

	while (start < text.size() && text[start] == '/') {
		start++;
	}

	return Common::Path(Common::String(text.c_str() + start), '/').normalize();
}

Common::SeekableReadStream *JfxStream::loadFile(const Common::Path &requested) {
	Common::Path path = withoutVirtualRoot(requested);
	Common::SeekableReadStream *stream = SearchMan.createReadStreamForMember(path);

	if (!stream) {
		return nullptr;
	}

	uint32 fileSize = (uint32)stream->size();
	byte magic[4];
	if (fileSize < 4 || stream->read(magic, 4) != 4 || memcmp(magic, "JFX1", 4) != 0) {
		stream->seek(0);
		return stream;
	}

	if (fileSize < 12) {
		warning("JfxStream::loadFile(): truncated JFX1 header in '%s'", path.toString().c_str());
		delete stream;
		return nullptr;
	}

	byte *fileData = new byte[fileSize];
	stream->seek(0);
	uint32 bytesRead = stream->read(fileData, fileSize);
	delete stream;

	if (bytesRead != fileSize) {
		warning("JfxStream::loadFile(): short read on '%s'", path.toString().c_str());
		delete[] fileData;
		return nullptr;
	}

	uint32 decodedSize = READ_LE_UINT32(fileData + 4);
	if (decodedSize == 0) {
		delete[] fileData;
		return new Common::MemoryReadStream(nullptr, 0, DisposeAfterUse::YES);
	}

	byte *decoded = (byte *)malloc(decodedSize);
	if (!decoded) {
		warning("JfxStream::loadFile(): cannot allocate %u bytes for '%s'", decodedSize, path.toString().c_str());
		delete[] fileData;
		return nullptr;
	}

	JfxStream *decoder = new JfxStream();
	decoder->decode(fileData + 12, fileSize - 12, decoded, decodedSize);
	delete decoder;
	delete[] fileData;
	return new Common::MemoryReadStream(decoded, decodedSize, DisposeAfterUse::YES);
}

bool JfxStream::fileExists(const Common::Path &path) {
	return SearchMan.hasFile(withoutVirtualRoot(path));
}

uint32 JfxStream::readInputByte() {
	uint32 value = 0;

	if (_inputPosition < _inputSize) {
		value = _inputPointer[_inputPosition];
	} else if (_inputPosition > _inputSize && !_inputOverrun) {
		warning("JfxStream::getBit(): reading more than one byte past the end of the data");
		_inputOverrun = true;
	}

	_inputPosition++;
	return value;
}

void JfxStream::putByte(byte value) {
	_output->push_back(value);
}

void JfxStream::initTree() {
	for (int32 i = 0; i < 256; i++) {
		_rightSon[kBufferSize + 1 + i] = kNil;
	}

	for (int32 i = 0; i < kBufferSize; i++) {
		_dad[i] = kNil;
	}
}

void JfxStream::insertNode(int32 node) {
	int32 comparison = 1;
	int32 current = _textBuffer[node] + kBufferSize + 1;
	int32 bestLength = 0;

	_leftSon[node] = kNil;
	_rightSon[node] = kNil;
	_matchLength = 0;

	for (;;) {
		int32 next;

		if (comparison < 0) {
			next = _leftSon[current];
			if (next == kNil) {
				_leftSon[current] = node;
				_dad[node] = current;
				return;
			}
		} else {
			next = _rightSon[current];
			if (next == kNil) {
				_rightSon[current] = node;
				_dad[node] = current;
				return;
			}
		}

		current = next;

		int32 length = 1;
		while (length < kLookAhead) {
			comparison = _textBuffer[node + length] - _textBuffer[current + length];
			if (comparison != 0) {
				break;
			}

			length++;
		}

		if (length <= kThreshold) {
			continue;
		}

		if (length > bestLength) {
			_matchPosition = ((node - current) & (kBufferSize - 1)) - 1;
			bestLength = length;
			_matchLength = length;

			if (length >= kLookAhead) {
				break;
			}
		} else if (length == bestLength) {
			int32 position = ((node - current) & (kBufferSize - 1)) - 1;
			if (position < _matchPosition) {
				_matchPosition = position;
			}
		}
	}

	_dad[node] = _dad[current];
	_leftSon[node] = _leftSon[current];
	_rightSon[node] = _rightSon[current];
	_dad[_leftSon[current]] = node;
	_dad[_rightSon[current]] = node;

	int32 parent = _dad[current];
	if (_rightSon[parent] == current) {
		_rightSon[parent] = node;
	} else {
		_leftSon[parent] = node;
	}

	_dad[current] = kNil;
}

void JfxStream::deleteNode(int32 node) {
	if (_dad[node] == kNil) {
		return;
	}

	int32 replacement = _rightSon[node];
	if (replacement == kNil) {
		replacement = _leftSon[node];
	} else {
		int32 left = _leftSon[node];
		if (left != kNil) {
			replacement = left;

			int32 right = _rightSon[left];
			if (right != kNil) {
				do {
					replacement = right;
					right = _rightSon[right];
				} while (right != kNil);

				int32 parent = _dad[replacement];
				int32 child = _leftSon[replacement];
				_dad[child] = parent;
				_rightSon[parent] = child;
				_leftSon[replacement] = left;
				_dad[_leftSon[node]] = replacement;
			}

			_rightSon[replacement] = _rightSon[node];
			_dad[_rightSon[node]] = replacement;
		}
	}

	_dad[replacement] = _dad[node];

	int32 parent = _dad[node];
	if (_rightSon[parent] == node) {
		_dad[node] = kNil;
		_rightSon[parent] = replacement;
	} else {
		_leftSon[parent] = replacement;
		_dad[node] = kNil;
	}
}

bool JfxStream::getBit() {
	while (_getLength <= 8) {
		uint32 value = readInputByte();
		_getBuffer |= value << (8 - _getLength);
		_getLength += 8;
	}

	_getLength--;

	bool bit = (_getBuffer & 0x8000) != 0;
	_getBuffer *= 2;
	return bit;
}

uint32 JfxStream::getByte() {
	while (_getLength <= 8) {
		uint32 value = readInputByte();
		_getBuffer |= value << (8 - _getLength);
		_getLength += 8;
	}

	uint32 result = _getBuffer & 0xFFFF;
	_getBuffer <<= 8;
	_getLength -= 8;
	return result >> 8;
}

void JfxStream::putCode(int32 length, uint32 code) {
	uint32 shifted = code >> _putLength;

	_putLength += length;

	uint32 combined = shifted | _putBuffer;
	_putBuffer |= shifted;

	if (_putLength >= 8) {
		putByte((byte)((combined >> 8) & 0xFF));
		_putLength -= 8;
		if (_putLength < 8) {
			_putBuffer <<= 8;
		} else {
			putByte((byte)(_putBuffer & 0xFF));
			_putLength -= 8;
			_putBuffer = code << (length - _putLength);
		}
	}
}

void JfxStream::startHuff() {
	for (int32 i = 0; i < kCharCount; i++) {
		_frequency[i] = 1;
	}

	for (int32 i = 0; i < kCharCount; i++) {
		_son[i] = i + kTableSize;
		_parent[i + kTableSize] = i;
	}

	int32 child = 0;
	int32 node = kCharCount;

	for (int32 i = 0; i < kTableSize - kCharCount; i++) {
		uint32 sum = _frequency[child] + _frequency[child + 1];
		_parent[child + 1] = node;
		_son[i + kCharCount] = child;
		_parent[child] = node;
		_frequency[i + kCharCount] = sum;
		child += 2;
		node++;
	}

	_frequency[kTableSize] = 0xFFFFFFFF;
	_parent[kRoot] = 0;
}

void JfxStream::reconstructTree() {
	int32 leaves = 0;

	for (int32 i = 0; i < kTableSize; i++) {
		int32 child = _son[i];
		if (child >= kTableSize) {
			_frequency[leaves] = (_frequency[i] + 1) >> 1;
			_son[leaves] = child;
			leaves++;
		}
	}

	int32 pair = 0;

	for (int32 node = kCharCount; node < kTableSize; node++) {
		uint32 sum = _frequency[pair] + _frequency[pair + 1];
		_frequency[node] = sum;

		int32 slot = node - 1;
		while (sum < _frequency[slot]) {
			slot--;
		}

		slot++;

		uint32 moved = (uint32)(node - slot);
		memmove(&_frequency[slot + 1], &_frequency[slot], moved * sizeof(uint32));
		_frequency[slot] = sum;
		memmove(&_son[slot + 1], &_son[slot], moved * sizeof(int32));
		_son[slot] = pair;
		pair += 2;
	}

	for (int32 i = 0; i < kTableSize; i++) {
		int32 child = _son[i];
		if (child < kTableSize) {
			_parent[child + 1] = i;
		}

		_parent[child] = i;
	}
}

void JfxStream::updateTree(int32 symbol) {
	if (_frequency[kRoot] == kMaxFrequency) {
		reconstructTree();
	}

	int32 node = _parent[symbol + kTableSize];
	do {
		_frequency[node]++;

		uint32 frequency = _frequency[node];
		if (frequency > _frequency[node + 1]) {
			int32 target = node + 2;
			if (frequency > _frequency[target]) {
				do {
					target++;
				} while (frequency > _frequency[target]);
			}

			target--;
			_frequency[node] = _frequency[target];
			_frequency[target] = frequency;

			int32 child = _son[node];
			_parent[child] = target;

			if (child < kTableSize) {
				_parent[child + 1] = target;
			}

			int32 other = _son[target];
			_son[target] = child;
			_parent[other] = node;

			if (other < kTableSize) {
				_parent[other + 1] = node;
			}

			_son[node] = other;
			node = target;
		}

		node = _parent[node];
	} while (node != 0);
}

void JfxStream::encodeChar(int32 symbol) {
	int32 node = _parent[symbol + kTableSize];
	uint32 code = 0;
	int32 length = 0;

	do {
		code >>= 1;

		if ((node & 1) != 0) {
			code += 0x8000;
		}

		node = _parent[node];
		length++;
	} while (node != kRoot);

	putCode(length, code);
	updateTree(symbol);
}

void JfxStream::encodePosition(uint32 position) {
	putCode(lzhufPLen[position >> 6], (uint32)lzhufPCode[position >> 6] << 8);
	putCode(6, (position & 0x3F) << 10);
}

void JfxStream::encodeEnd() {
	if (_putLength != 0) {
		putByte((byte)((_putBuffer >> 8) & 0xFF));
	}
}

int32 JfxStream::decodeChar() {
	int32 node = _son[kRoot];

	while (node < kTableSize) {
		node = _son[node + (getBit() ? 1 : 0)];
	}

	int32 symbol = node - kTableSize;
	updateTree(symbol);
	return symbol;
}

int32 JfxStream::decodePosition() {
	uint32 value = getByte();
	int32 high = (int32)lzhufDCode[value] << 6;
	int32 count = lzhufDLen[value] - kThreshold;

	while (count > 0) {
		value = (value << 1) + (getBit() ? 1 : 0);
		count--;
	}

	return high | (int32)(value & 0x3F);
}

bool JfxStream::encode(const byte *source, uint32 size, Common::Array<byte> &output) {
	if (size == 0) {
		return false;
	}

	_getLength = 0;
	_getBuffer = 0;
	_putLength = 0;
	_putBuffer = 0;
	output.clear();
	_output = &output;

	startHuff();
	initTree();
	memset(_textBuffer, 0x20, kBufferSize - kLookAhead);

	int32 ringStart = 0;
	int32 ringEnd = kBufferSize - kLookAhead;
	int32 lookAhead = 0;
	uint32 remaining = size;
	uint32 sourceIndex = 0;

	while (remaining != 0 && lookAhead < kLookAhead) {
		remaining--;
		_textBuffer[ringEnd + lookAhead] = source[sourceIndex];
		lookAhead++;
		sourceIndex++;
	}

	int32 length = lookAhead;

	for (int32 i = ringEnd - 1; i >= ringEnd - kLookAhead; i--) {
		insertNode(i);
	}

	insertNode(ringEnd);

	for (;;) {
		if (_matchLength > length) {
			_matchLength = length;
		}

		if (_matchLength > kThreshold) {
			encodeChar(_matchLength + 255 - kThreshold);
			encodePosition(_matchPosition);
		} else {
			_matchLength = 1;
			encodeChar(_textBuffer[ringEnd]);
		}

		int32 lastMatchLength = _matchLength;
		int32 done = 0;
		while (done < lastMatchLength) {
			if (remaining == 0) {
				break;
			}

			deleteNode(ringStart);
			_textBuffer[ringStart] = source[sourceIndex];

			if (ringStart < kLookAhead - 1) {
				_textBuffer[ringStart + kBufferSize] = source[sourceIndex];
			}

			ringStart = (ringStart + 1) & (kBufferSize - 1);
			ringEnd = (ringEnd + 1) & (kBufferSize - 1);
			insertNode(ringEnd);
			done++;
			sourceIndex++;
			remaining--;
		}

		while (done < lastMatchLength) {
			deleteNode(ringStart);
			ringStart = (ringStart + 1) & (kBufferSize - 1);
			ringEnd = (ringEnd + 1) & (kBufferSize - 1);
			lookAhead--;
			if (lookAhead != 0) {
				insertNode(ringEnd);
			}

			done++;
		}

		if (lookAhead <= 0) {
			break;
		}

		length = lookAhead;
	}

	encodeEnd();
	_output = nullptr;
	return true;
}

byte *JfxStream::decode(const byte *source, uint32 sourceSize, byte *destination, uint32 size) {
	if (size == 0) {
		return nullptr;
	}

	_getLength = 0;
	_getBuffer = 0;
	_putLength = 0;
	_putBuffer = 0;
	_inputPointer = source;
	_inputSize = sourceSize;
	_inputPosition = 0;
	_inputOverrun = false;

	if (!destination) {
		destination = new byte[size];
	}

	byte *current = destination;
	byte *end = destination + size;

	startHuff();
	memset(_textBuffer, 0x20, kBufferSize - kLookAhead);

	int32 ringEnd = kBufferSize - kLookAhead;
	uint32 produced = 0;

	for (;;) {
		int32 symbol = decodeChar();
		if (symbol < 256) {
			*current++ = (byte)symbol;

			if (current >= end) {
				return destination;
			}

			_textBuffer[ringEnd] = (byte)symbol;
			ringEnd = (ringEnd + 1) & (kBufferSize - 1);
			produced++;
		} else {
			int32 length = symbol - 255 + kThreshold;
			int32 start = (ringEnd - decodePosition() - 1) & (kBufferSize - 1);
			int32 index = 0;
			while (index < length) {
				byte value = _textBuffer[(index + start) & (kBufferSize - 1)];
				*current++ = value;

				if (current >= end) {
					return destination;
				}

				_textBuffer[ringEnd] = value;
				ringEnd = (ringEnd + 1) & (kBufferSize - 1);
				index++;
				produced++;
			}
		}

		if (produced >= size) {
			return destination;
		}
	}
}

uint32 JfxStream::writeFile(const byte *data, uint32 size, uint32 headerSize, Common::WriteStream *stream) {
	if (size == 0) {
		return 0;
	}

	Common::Array<byte> encoded;

	if (!encode(data, size, encoded)) {
		return 0;
	}

	uint32 encodedSize = encoded.size();
	stream->write("JFX1", 4);
	stream->writeUint32LE(headerSize);
	stream->writeUint32LE(encodedSize);
	stream->write(encoded.data(), encodedSize);
	return encodedSize;
}

} // End of namespace ZeroComico
