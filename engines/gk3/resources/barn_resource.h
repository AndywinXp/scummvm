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

#ifndef GK3_RESOURCES_BARN_RESOURCE_H
#define GK3_RESOURCES_BARN_RESOURCE_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/ref_counted.h"
#include "gk3/ref_ptr.h"
#include "gk3/resources/data_source.h"
#include "gk3/resources/file_view.h"

namespace Gk3 {

class BarnResource;

class Decoder {
public:
	virtual ~Decoder() {}

	virtual int decodeUpTo(int target) = 0;
};

class RawDecoder : public Decoder {
public:
	RawDecoder(FileView *destination, FileView *source);

	int decodeUpTo(int target) override;

private:
	FileView *_destination;
	FileView *_source;
	int _decodedBytes;
};

class ZlibDecoder : public Decoder {
public:
	ZlibDecoder(FileView *outputView, FileView *inputView);

	int decodeUpTo(int target) override;

private:
	FileView *_outputView;
	FileView *_inputView;
	int _bytesProduced;
	int _bytesConsumed;
};

class BarnResourceView {
public:
	BarnResourceView(BarnResource *resource, int offset, int size);
	~BarnResourceView();

	void detach();
	void close();

	uint16 getViewId() const { return _viewId; }
	BarnResource *getResource() const { return _resource; }
	FileView *getFileView() { return &_fileView; }

private:
	BarnResourceView(const BarnResourceView &other);
	BarnResourceView &operator=(const BarnResourceView &other);

	static uint16 _nextViewId;

	uint16 _viewId;
	BarnResource *_resource;
	FileView _fileView;
};

class BarnResource : public RefCounted, public Releasable {
public:
	BarnResource(const RefPtr<DataSource> &source, const Common::String &name, const Common::String &path, int offset, int size);
	~BarnResource() override;

	bool releaseAll() override;

	RefPtr<DataSource> getSourceRef() const;
	bool startDecoding(int encoding, bool decodeNow, bool usePagefile = false);
	int read(void *dst, int size);
	byte *getReadPointer();
	static int write(int, int);
	int readLine(char *dst, int maxCount);
	int seek(int offset, int whence);
	RefPtr<BarnResourceView> createView(int offset, int size);
	void removeView(BarnResourceView *view);
	bool hasNoViews() const;
	bool ensureDecoded(int offset, int count);

	uint16 getResourceId() const { return _resourceId; }
	int getEncoding() const { return _encoding; }
	int getSize() const { return _fileView.getSize(); }
	int getSourceOffset() const { return _sourceOffset; }
	int getReadPosition() const { return _readPos; }
	int getRefCount() const { return _refCount; }
	const Common::String &getName() const { return _name; }
	const Common::String &getPath() const { return _path; }
	const Common::Array<RefPtr<BarnResourceView> > &getViews() const { return _views; }

private:
	BarnResource(const BarnResource &other);
	BarnResource &operator=(const BarnResource &other);

	static int lzoDecompress(void *dst, int dstCapacity, const void *src, int srcLen);
	static int lzo1xDecompress(const byte *in, uint32 inLen, byte *out, uint32 *outLen);
	static bool lzoReadCount(const byte *in, uint32 inLen, uint32 *ip, uint32 *count);
	static bool lzoCopyLiteral(const byte *in, uint32 inLen, uint32 *ip, byte *out, uint32 capacity, uint32 *op, uint32 count);
	static bool lzoCopyMatch(byte *out, uint32 capacity, uint32 *op, uint32 distance, uint32 count);

	static uint16 _nextResourceId;

	uint16 _resourceId;
	int _encoding;
	RefPtr<DataSource> _sourceRef;
	Common::Array<RefPtr<BarnResourceView> > _views;
	FileView _fileView;
	Common::String _name;
	Common::String _path;
	int _sourceOffset;
	int _readPos;
	RefPtr<DataSource> _encodedSourceRef;
	FileView _encodedView;
	int _decodedBytes;
	Decoder *_decoder;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_BARN_RESOURCE_H
