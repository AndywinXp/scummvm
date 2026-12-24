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

#ifndef GK3_GRAPHICS_IMAGE_IO_H
#define GK3_GRAPHICS_IMAGE_IO_H

#include "common/array.h"
#include "common/scummsys.h"

namespace Image {
class PNGDecoder;
}

namespace Gk3 {

class GSurface;
class SaveFileStream;

class ImageReader {
public:
	ImageReader();
	virtual ~ImageReader();

	virtual const byte *readRow(byte *buffer) = 0;

	int32 getWidth() const { return _width; }
	int32 getHeight() const { return _height; }
	int getBitsPerPixel() const { return _bitsPerPixel; }
	int getFormatId() const { return _formatId; }

protected:
	int32 _width;
	int32 _height;
	int _bitsPerPixel;
	int _formatId;
};

class Bmp24Reader : public ImageReader {
public:
	Bmp24Reader(const byte *data, uint32 size, const char *name);

	static bool matches(const byte *data, uint32 size);

	const byte *readRow(byte *buffer) override;

private:
	const byte *_row;
	int32 _stride;
};

class Bmp8Reader : public ImageReader {
public:
	Bmp8Reader(const byte *data, uint32 size, const char *name);

	static bool matches(const byte *data, uint32 size);

	const byte *readRow(byte *buffer) override;
	const byte *readRowRaw(byte *buffer);
	void getPalette(uint32 *colors) const;

	int32 getPaletteCount() const { return _paletteCount; }

private:
	uint32 _palette[256];
	int32 _paletteCount;
	const byte *_row;
	int32 _stride;
};

class ImageReaderProxy : public ImageReader {
public:
	ImageReaderProxy(const byte *data, uint32 size, const char *name);
	~ImageReaderProxy() override;

	const byte *readRow(byte *buffer) override;

private:
	ImageReader *_reader;
};

class ImageWriter {
public:
	ImageWriter(int32 width, int32 height);
	virtual ~ImageWriter();

	virtual int32 getMaxFileSize() = 0;
	virtual bool open(SaveFileStream *stream) = 0;
	virtual bool writeRow(SaveFileStream *stream, const void *row) = 0;
	virtual bool close(SaveFileStream *stream) = 0;

protected:
	int32 _width;
	int32 _height;
};

class Bmp24Writer : public ImageWriter {
public:
	Bmp24Writer(int32 width, int32 height);

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

	uint32 getRowStride() const;

private:
	int32 _endPosition;
};

class ImageWriterProxy : public ImageWriter {
public:
	ImageWriterProxy(int32 width, int32 height, int format, bool writeMagic);
	~ImageWriterProxy() override;

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

private:
	ImageWriter *_writer;
};

class Mn16Reader : public ImageReader {
public:
	explicit Mn16Reader(const byte *data);

	const byte *readRow(byte *buffer) override;

private:
	const byte *_row;
	int32 _stride;
};

class Mn16Writer : public ImageWriter {
public:
	Mn16Writer(int32 width, int32 height, bool writeMagic);
	~Mn16Writer() override;

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

private:
	bool _writeMagic;
	uint16 *_rowBuffer;
};

class Mn24Reader : public ImageReader {
public:
	explicit Mn24Reader(const byte *data);

	const byte *readRow(byte *buffer) override;

private:
	const byte *_row;
	int32 _stride;
};

class Mn24Writer : public ImageWriter {
public:
	Mn24Writer(int32 width, int32 height, bool writeMagic);

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

private:
	bool _writeMagic;
};

class MulReader {
public:
	MulReader() : _imageCount(0) {}
	virtual ~MulReader() {}

	virtual void readImage(GSurface *surface, const char *name, int format, int flags) = 0;

	int32 getImageCount() const { return _imageCount; }

protected:
	int32 _imageCount;
};

class MulReaderV1 : public MulReader {
public:
	MulReaderV1(const byte *data, uint32 size);

	void readImage(GSurface *surface, const char *name, int format, int flags) override;

private:
	const byte *_cursor;
	const byte *_end;
};

class MulReaderV2 : public MulReader {
public:
	MulReaderV2(const byte *data, uint32 size);

	void readImage(GSurface *surface, const char *name, int format, int flags) override;

private:
	const byte *_fileBase;
	const byte *_tableCursor;
	const byte *_tableLast;
	uint32 _fileSize;
};

class PngReader : public ImageReader {
public:
	PngReader(const byte *data, uint32 size, const char *name);
	~PngReader() override;

	static bool isPng(const byte *data, uint32 size);

	const byte *readRow(byte *buffer) override;

private:
	Image::PNGDecoder *_decoder;
	int32 _nextRow;
};

class PngWriter : public ImageWriter {
public:
	PngWriter(int32 width, int32 height, int bitsPerPixel);

	int32 getMaxFileSize() override;
	bool open(SaveFileStream *stream) override;
	bool writeRow(SaveFileStream *stream, const void *row) override;
	bool close(SaveFileStream *stream) override;

private:
	int _bitsPerPixel;
	int32 _rowsWritten;
	Common::Array<byte> _pixels;
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_IMAGE_IO_H
