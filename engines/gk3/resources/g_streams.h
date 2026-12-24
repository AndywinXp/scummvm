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

#ifndef GK3_RESOURCES_G_STREAMS_H
#define GK3_RESOURCES_G_STREAMS_H

#include "common/array.h"
#include "common/memstream.h"
#include "common/scummsys.h"
#include "common/str.h"
#include "common/stream.h"

namespace Gk3 {

class BitStream {
public:
	BitStream() : _bitBuffer(0), _bitCount(0), _mode(0) {}
	virtual ~BitStream() {}

	virtual int setMode(int mode);
	virtual void close();
	virtual uint32 tell() = 0;
	virtual int seek(uint32 position) = 0;
	virtual uint32 read(void *buffer, uint32 size) = 0;
	virtual uint32 write(const void *buffer, uint32 size) = 0;

	void flushBits();

protected:
	uint32 _bitBuffer;
	int _bitCount;
	int _mode;
};

class GOutputStream {
public:
	virtual ~GOutputStream();

	virtual int32 write(const void *buffer, int32 size, int32 count) = 0;
	virtual int seek(int32 offset, int whence) = 0;
	virtual int32 getPosition() = 0;
	virtual int rewind();
};

class SaveMemoryStream : public GOutputStream {
public:
	SaveMemoryStream(byte *buffer, int32 size);

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;
	int rewind() override;

private:
	byte *_buffer;
	int32 _size;
	int32 _position;
};

class SaveFileStream : public GOutputStream {
public:
	explicit SaveFileStream(int fileHandle);
	~SaveFileStream() override;

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;

private:
	int _fileHandle;
};

class GDeflateStream : public GOutputStream {
public:
	explicit GDeflateStream(GOutputStream *target);
	~GDeflateStream() override;

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;

	bool beginCompression();
	bool endCompression();

private:
	void updateAdler(const byte *data, int32 length);

	GOutputStream *_target;
	bool _compressing;
	uint32 _adler;
	Common::MemoryWriteStreamDynamic *_deflated;
	Common::WriteStream *_compressor;
};

class GStream {
public:
	virtual ~GStream();

	virtual int32 read(void *buffer, int32 size, int32 count) = 0;
	virtual int32 readLine(char *buffer, int32 maxCount) = 0;
	virtual int seek(int32 offset, int whence) = 0;
	virtual int32 getSize() = 0;
	virtual int32 getPosition() = 0;
	virtual int rewind();
	virtual int32 getRemaining();
};

class GMemoryStream : public GStream {
public:
	GMemoryStream(const char *data, int32 size);
	~GMemoryStream() override;

	int32 read(void *buffer, int32 size, int32 count) override;
	int32 readLine(char *buffer, int32 maxCount) override;
	int seek(int32 offset, int whence) override;
	int32 getSize() override;
	int32 getPosition() override;
	int rewind() override;

private:
	const char *_data;
	int32 _size;
	int32 _position;
};

class GFileStream : public GStream {
public:
	explicit GFileStream(int fileHandle);

	int32 read(void *buffer, int32 size, int32 count) override;
	int32 readLine(char *buffer, int32 maxCount) override;
	int seek(int32 offset, int whence) override;
	int32 getSize() override;
	int32 getPosition() override;

private:
	int _fileHandle;
};

class GInflateStream : public GStream {
public:
	explicit GInflateStream(GStream *source);
	~GInflateStream() override;

	int32 read(void *buffer, int32 size, int32 count) override;
	int32 readLine(char *buffer, int32 maxCount) override;
	int seek(int32 offset, int whence) override;
	int32 getSize() override;
	int32 getPosition() override;

	bool beginDecompression();
	bool endDecompression();

private:
	GStream *_source;
	bool _decompressing;
	bool _inflateFailed;
	Common::SeekableReadStream *_inflater;
};

class GWriter {
public:
	virtual ~GWriter();

	virtual int32 write(const void *buffer, int32 size, int32 count) = 0;
};

class GStringWriter : public GWriter {
public:
	explicit GStringWriter(Common::String *target);

	int32 write(const void *buffer, int32 size, int32 count) override;

private:
	Common::String *_target;
};

class GFileWriter : public GWriter {
public:
	explicit GFileWriter(int fileHandle);

	int32 write(const void *buffer, int32 size, int32 count) override;

private:
	int _fileHandle;
};

class MemorySpan {
public:
	MemorySpan(const char *data, int32 remaining) : _data(data), _remaining(remaining) {}

	int32 readLine(char *dst, int32 maxCount);

private:
	const char *_data;
	int32 _remaining;
};

class MemoryStream : public BitStream {
public:
	MemoryStream();
	~MemoryStream() override;

	void close() override;
	uint32 tell() override;
	int seek(uint32 position) override;
	uint32 read(void *buffer, uint32 size) override;
	uint32 write(const void *buffer, uint32 size) override;

	virtual int openFromStream(BitStream *stream, int32 size);
	virtual int openFromFile(int fileHandle, int32 size);
	virtual int openMemory(void *data, int32 size, int ownsData, int mode);

	int writeBits(uint32 value, uint32 count);

private:
	byte *_data;
	uint32 _size;
	uint32 _position;
	int _ownsData;
};

class SaveGameStream : public GOutputStream {
public:
	SaveGameStream();
	~SaveGameStream() override;

	int32 write(const void *buffer, int32 size, int32 count) override;
	int seek(int32 offset, int whence) override;
	int32 getPosition() override;

	bool commit(const Common::String &fileName);

private:
	Common::MemoryWriteStreamDynamic _buffer;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_STREAMS_H
