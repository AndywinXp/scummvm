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
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/g_deflate_stream.h"
#include "gk3/resources/g_inflate_stream.h"
#include "gk3/resources/g_output_stream.h"
#include "gk3/resources/g_stream.h"
#include "gk3/resources/g_writer.h"
#include "gk3/resources/memory_span.h"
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

GInflateStream::GInflateStream(GStream *source) : _source(source), _decompressing(false), _inflater(nullptr) {
}

GInflateStream::~GInflateStream() {
	endDecompression();
}

int32 GInflateStream::read(void *buffer, int32 size, int32 count) {
	if (!_decompressing)
		return _source->read(buffer, size, count);

	int32 length = size * count;

	if (length < 0 || !_inflater)
		return 0;

	if (length == 0)
		return count;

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

	int32 remaining = _source->getRemaining();

	if (remaining <= 0)
		return true;

	_compressed.resize(remaining);

	if (_source->read(_compressed.data(), remaining, 1) != 1) {
		_compressed.clear();
		return true;
	}

	Common::MemoryReadStream *memory = new Common::MemoryReadStream(_compressed.data(), _compressed.size(), DisposeAfterUse::NO);

	_inflater = Common::wrapCompressedReadStream(memory, DisposeAfterUse::YES);

	if (_inflater == memory) {
		delete memory;
		_inflater = nullptr;
	}

	return true;
}

bool GInflateStream::endDecompression() {
	if (_decompressing) {
		_decompressing = false;
		delete _inflater;
		_inflater = nullptr;
		_compressed.clear();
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

} // End of namespace Gk3
