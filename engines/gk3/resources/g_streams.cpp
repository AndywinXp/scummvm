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

#include "common/compression/deflate.h"
#include "common/memstream.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/resources/bit_stream.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_deflate_stream.h"
#include "gk3/resources/g_inflate_stream.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"
#include "gk3/resources/g_writer.h"
#include "gk3/resources/memory_span.h"
#include "gk3/resources/memory_stream.h"
#include "gk3/resources/save_game_stream.h"

namespace Gk3 {

GStream::~GStream() {
}

int GStream::rewind() {
	return seek(0, 0);
}

int32 GStream::getRemaining() {
	int32 position = getPosition();
	return getSize() - position;
}

GMemoryStream::GMemoryStream(const char *data, int32 size) : _data(data), _size(size), _position(0) {
}

GMemoryStream::~GMemoryStream() {
}

int32 GMemoryStream::getSize() {
	return _size;
}

int32 GMemoryStream::getPosition() {
	return _position;
}

int GMemoryStream::rewind() {
	_position = 0;
	return 0;
}

int32 GMemoryStream::read(void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0 || _position + length > _size)
		return -1;

	memcpy(buffer, &_data[_position], length);
	_position += length;
	return count;
}

int32 GMemoryStream::readLine(char *buffer, int32 maxCount) {
	MemorySpan span(&_data[_position], _size - _position);
	int32 length = span.readLine(buffer, maxCount);
	_position += length;
	return length;
}

int GMemoryStream::seek(int32 offset, int whence) {
	int32 target;

	if (whence == 0) {
		target = offset;
	} else if (whence == 1) {
		target = _position + offset;
	} else if (whence == 2) {
		target = _size - offset;
	} else {
		return -1;
	}

	if (target >= 0 && target <= _size) {
		_position = target;
		return 0;
	}

	return -1;
}

GFileStream::GFileStream(int fileHandle) : _fileHandle(fileHandle) {
}

int32 GFileStream::read(void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->read(_fileHandle, buffer, size, count);
}

int32 GFileStream::readLine(char *buffer, int32 maxCount) {
	return g_engine->getFileMgr()->readLine(_fileHandle, buffer, maxCount);
}

int GFileStream::seek(int32 offset, int whence) {
	return g_engine->getFileMgr()->seek(_fileHandle, offset, whence);
}

int32 GFileStream::getSize() {
	return g_engine->getFileMgr()->getFileSize(_fileHandle);
}

int32 GFileStream::getPosition() {
	return g_engine->getFileMgr()->tell(_fileHandle);
}

class GInflateChunkReader : public Common::SeekableReadStream {
public:
	explicit GInflateChunkReader(GStream *source) : _source(source), _length(0), _position(0) {
	}

	bool eos() const override {
		return _position >= _length && _source->getRemaining() <= 0;
	}

	uint32 read(void *dataPtr, uint32 dataSize) override {
		if (_position >= _length) {
			int32 count = _source->getRemaining();
			if (count > kChunkSize)
				count = kChunkSize;

			if (count <= 0)
				return 0;

			if (_source->read(_chunk, count, 1) != 1) {
				_length = 0;
				_position = 0;
				return 0;
			}

			_length = count;
			_position = 0;
		}

		uint32 available = (uint32)(_length - _position);
		uint32 length = dataSize < available ? dataSize : available;

		memcpy(dataPtr, _chunk + _position, length);
		_position += (int32)length;
		return length;
	}

	int64 pos() const override {
		return _position;
	}

	int64 size() const override {
		return 0x7FFFFFFF;
	}

	bool seek(int64 offset, int whence = SEEK_SET) override {
		if (whence == SEEK_CUR)
			offset += _position;
		else if (whence != SEEK_SET)
			return false;

		if (offset < 0 || offset > _length)
			return false;

		_position = (int32)offset;
		return true;
	}

private:
	enum {
		kChunkSize = 1024
	};

	GStream *_source;
	byte _chunk[kChunkSize];
	int32 _length;
	int32 _position;
};

GInflateStream::GInflateStream(GStream *source) : _source(source), _decompressing(false), _inflateFailed(false), _inflater(nullptr) {
}

GInflateStream::~GInflateStream() {
	endDecompression();
}

int32 GInflateStream::read(void *buffer, int32 size, int32 count) {
	if (!_decompressing)
		return _source->read(buffer, size, count);

	int32 length = size * count;
	if (length < 0)
		return 0;

	if (length == 0)
		return count;

	if (!_inflater && !_inflateFailed) {
		GInflateChunkReader *input = new GInflateChunkReader(_source);
		byte header[2];

		bool wrapped = false;

		if (input->read(header, 2) == 2 && input->seek(0)) {
			uint16 value = (uint16)((header[0] << 8) | header[1]);
			if ((value & 0x0F00) == 0x0800 && value % 31 == 0) {
				wrapped = true;
				_inflater = Common::wrapCompressedReadStream(input, DisposeAfterUse::YES);
			}
		}

		if (_inflater == input)
			_inflater = nullptr;

		if (!_inflater) {
			if (!wrapped)
				delete input;

			_inflateFailed = true;
		}
	}

	if (!_inflater)
		return 0;

	if (_inflater->read(buffer, length) != (uint32)length)
		return 0;

	return count;
}

int32 GInflateStream::readLine(char *buffer, int32 maxCount) {
	return _source->readLine(buffer, maxCount);
}

int GInflateStream::seek(int32 offset, int whence) {
	return _source->seek(offset, whence);
}

int32 GInflateStream::getSize() {
	return _source->getPosition();
}

int32 GInflateStream::getPosition() {
	return _source->getPosition();
}

bool GInflateStream::beginDecompression() {
	if (_decompressing)
		return true;

	_decompressing = true;
	_inflateFailed = false;
	return true;
}

bool GInflateStream::endDecompression() {
	if (_decompressing) {
		_decompressing = false;
		_inflateFailed = false;
		delete _inflater;
		_inflater = nullptr;
	}

	return true;
}

GOutputStream::~GOutputStream() {
}

int GOutputStream::rewind() {
	return seek(0, 0);
}

SaveMemoryStream::SaveMemoryStream(byte *buffer, int32 size) : _buffer(buffer), _size(size), _position(0) {
}

int32 SaveMemoryStream::getPosition() {
	return _position;
}

int SaveMemoryStream::rewind() {
	_position = 0;
	return 0;
}

int32 SaveMemoryStream::write(const void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0 || _position + length > _size)
		return -1;

	memcpy(&_buffer[_position], buffer, length);
	_position += length;
	return count;
}

int SaveMemoryStream::seek(int32 offset, int whence) {
	int32 target;

	if (whence == 0) {
		target = offset;
	} else if (whence == 1) {
		target = _position + offset;
	} else if (whence == 2) {
		target = _size - offset;
	} else {
		return -1;
	}

	if (target >= 0 && target <= _size) {
		_position = target;
		return 0;
	}

	return -1;
}

SaveFileStream::SaveFileStream(int fileHandle) : _fileHandle(fileHandle) {
}

SaveFileStream::~SaveFileStream() {
}

int32 SaveFileStream::write(const void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->write(_fileHandle, buffer, size, count);
}

int SaveFileStream::seek(int32 offset, int whence) {
	return g_engine->getFileMgr()->seek(_fileHandle, offset, whence);
}

int32 SaveFileStream::getPosition() {
	return g_engine->getFileMgr()->tell(_fileHandle);
}

GDeflateStream::GDeflateStream(GOutputStream *target) : _target(target), _compressing(false), _adler(1), _deflated(nullptr), _compressor(nullptr) {
}

GDeflateStream::~GDeflateStream() {
	delete _compressor;
}

void GDeflateStream::updateAdler(const byte *data, int32 length) {
	uint32 sumA = _adler & 0xFFFF;
	uint32 sumB = _adler >> 16;

	for (int32 i = 0; i < length; i++) {
		sumA = (sumA + data[i]) % 65521;
		sumB = (sumB + sumA) % 65521;
	}

	_adler = (sumB << 16) | sumA;
}

int32 GDeflateStream::write(const void *buffer, int32 size, int32 count) {
	if (!_compressing)
		return _target->write(buffer, size, count);

	int32 length = size * count;

	if (length < 0)
		return 0;

	if (length == 0)
		return count;

	updateAdler((const byte *)buffer, length);

	if (_compressor->write(buffer, length) != (uint32)length || _compressor->err())
		return 0;

	return count;
}

int GDeflateStream::seek(int32 offset, int whence) {
	return _target->seek(offset, whence);
}

int32 GDeflateStream::getPosition() {
	return _target->getPosition();
}

bool GDeflateStream::beginCompression() {
	if (_compressing)
		return true;

	_deflated = new Common::MemoryWriteStreamDynamic(DisposeAfterUse::YES);
	_compressor = Common::wrapCompressedWriteStream(_deflated);

	if (!_compressor || _compressor == _deflated) {
		delete _deflated;
		_deflated = nullptr;
		_compressor = nullptr;
		return false;
	}

	_compressing = true;
	_adler = 1;

	return true;
}

bool GDeflateStream::endCompression() {
	if (!_compressing)
		return true;

	_compressing = false;
	_compressor->finalize();

	bool result = !_compressor->err();
	const byte *gzip = _deflated->getData();
	uint32 gzipSize = _deflated->size();

	// ScummVM can only write gzip, while the original game reads zlib streams:
	// swap the 10 byte gzip header and the 8 byte CRC32 and length trailer
	// for the zlib header and the Adler-32 of the data...
	//
	// Loading is transparent enough though: wrapCompressedReadStream() recognises
	// both zlib and gzip streams, so savestates will load without doing changes on the run.
	if (result && gzipSize >= 18 && gzip[0] == 0x1F && gzip[1] == 0x8B && gzip[2] == 8 && gzip[3] == 0) {
		const byte header[2] = { 0x78, 0x9C };
		byte trailer[4];

		WRITE_BE_UINT32(trailer, _adler);
		result = _target->write(header, 2, 1) == 1 && _target->write(gzip + 10, gzipSize - 18, 1) == 1 && _target->write(trailer, 4, 1) == 1;
	} else {
		result = false;
	}

	delete _compressor;
	_compressor = nullptr;
	_deflated = nullptr;

	return result;
}

GWriter::~GWriter() {
}

GStringWriter::GStringWriter(Common::String *target) : _target(target) {
}

int32 GStringWriter::write(const void *buffer, int32 size, int32 count) {
	int32 length = count * size;
	if (length < 0) {
		warning("GStringWriter::write(): invalid size");
		return count;
	}

	if (length == 0)
		return count;

	*_target += Common::String((const char *)buffer, length);
	return count;
}

GFileWriter::GFileWriter(int fileHandle) : _fileHandle(fileHandle) {
}

int32 GFileWriter::write(const void *buffer, int32 size, int32 count) {
	return g_engine->getFileMgr()->write(_fileHandle, buffer, size, count);
}

SaveGameStream::SaveGameStream() : _buffer(DisposeAfterUse::YES) {
}

SaveGameStream::~SaveGameStream() {
}

int32 SaveGameStream::write(const void *buffer, int32 size, int32 count) {
	int32 length = size * count;

	if (length < 0)
		return -1;

	if (length > 0 && _buffer.write(buffer, length) != (uint32)length)
		return -1;

	return count;
}

int SaveGameStream::seek(int32 offset, int whence) {
	int64 target;

	if (whence == 0) {
		target = offset;
	} else if (whence == 1) {
		target = _buffer.pos() + offset;
	} else if (whence == 2) {
		target = _buffer.size() + offset;
	} else {
		return -1;
	}

	if (target < 0 || target > _buffer.size())
		return -1;

	_buffer.seek(target, SEEK_SET);

	return 0;
}

int32 SaveGameStream::getPosition() {
	return _buffer.pos();
}

bool SaveGameStream::commit(const Common::String &fileName) {
	Common::OutSaveFile *file = g_system->getSavefileManager()->openForSaving(fileName, false);

	if (!file)
		return false;

	uint32 size = _buffer.size();
	bool result = size == 0 || file->write(_buffer.getData(), size) == size;

	file->finalize();
	result = result && !file->err();
	delete file;

	return result;
}

int BitStream::setMode(int mode) {
	_mode = mode;
	return 1;
}

void BitStream::close() {
	if (_mode) {
		flushBits();
		_mode = 0;
	}
}

void BitStream::flushBits() {
	if (_bitCount && (_mode == 2 || _mode == 3))
		static_cast<MemoryStream *>(this)->writeBits(0, 32 - _bitCount);

	_bitBuffer = 0;
	_bitCount = 0;
}

MemoryStream::MemoryStream() : _data(nullptr), _size(0), _position(0), _ownsData(0) {
}

MemoryStream::~MemoryStream() {
	MemoryStream::close();
}

int MemoryStream::openMemory(void *data, int32 size, int ownsData, int mode) {
	if (_data)
		close();

	_size = size;
	_ownsData = ownsData;
	_data = (byte *)data;
	_position = 0;

	if (!data) {
		_data = new byte[size];
		_ownsData = 1;
	}

	_mode = mode;
	return 1;
}

int MemoryStream::openFromFile(int fileHandle, int32 size) {
	if (_data)
		close();

	_size = size;
	_ownsData = 1;
	_data = new byte[size];
	_position = 0;

	if (g_engine->getFileMgr()->read(fileHandle, _data, size, 1) != 1)
		return 0;

	_mode = 1;
	return 1;
}

int MemoryStream::openFromStream(BitStream *stream, int32 size) {
	if (_data)
		close();

	_size = size;
	_ownsData = 1;
	_data = new byte[size];
	_position = 0;

	if (stream->read(_data, size) != (uint32)size)
		return 0;

	_mode = 1;
	return 1;
}

void MemoryStream::close() {
	if (_ownsData)
		delete[] _data;

	int mode = _mode;

	_data = nullptr;

	if (mode) {
		if (_bitCount && (mode == 2 || mode == 3))
			writeBits(0, 32 - _bitCount);

		_bitBuffer = 0;
		_bitCount = 0;
		_mode = 0;
	}
}

uint32 MemoryStream::read(void *buffer, uint32 size) {
	if (!_data)
		return 0;

	uint32 result = size;

	if (_position + size > _size)
		result = _size - _position;

	memcpy(buffer, _data + _position, result);
	_position += result;
	return result;
}

uint32 MemoryStream::write(const void *buffer, uint32 size) {
	if (!_data)
		return 0;

	uint32 result = size;

	if (_position + size > _size)
		result = _size - _position;

	memcpy(_data + _position, buffer, result);
	_position += result;
	return result;
}

uint32 MemoryStream::tell() {
	if (_data)
		return _position;

	return 0;
}

int MemoryStream::seek(uint32 position) {
	if (!_data)
		return 0;

	if (position >= _size)
		return 0;

	_position = position;
	return 1;
}

int MemoryStream::writeBits(uint32 value, uint32 count) {
	int room = 32 - _bitCount;

	if (count < (uint32)room) {
		_bitBuffer = (_bitBuffer >> (count & 31)) | (value << ((32 - count) & 31));
		_bitCount = _bitCount + count;
		return 1;
	}

	if (count == (uint32)room) {
		_bitBuffer = (_bitBuffer >> (count & 31)) | (value << ((32 - count) & 31));

		if (!write(&_bitBuffer, 4))
			return 0;

		_bitBuffer = 0;
		_bitCount = 0;
		return 1;
	}

	int rest = count - room;
	uint32 high = value >> (rest & 31);

	_bitBuffer = (_bitBuffer >> (room & 31)) | (high << ((32 - room) & 31));

	if (!write(&_bitBuffer, 4))
		return 0;

	_bitCount = rest;
	_bitBuffer = (value - (high << (rest & 31))) << ((32 - rest) & 31);
	return 1;
}

} // End of namespace Gk3
