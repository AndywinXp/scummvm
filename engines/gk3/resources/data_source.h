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

#ifndef GK3_RESOURCES_DATA_SOURCE_H
#define GK3_RESOURCES_DATA_SOURCE_H

#include "common/array.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/ref_counted.h"

namespace Gk3 {

class ReportScope;

class DataSource : public RefCounted {
public:
	DataSource();
	~DataSource() override;

	void onLastRelease() override;

	virtual bool isPinned();
	virtual bool isConnected();
	virtual int32 getSize();
	virtual int getMapMode(int32 offset, int32 size);
	virtual bool readMappedWindow(int32 start, int32 length, byte *dst);
	virtual byte *getDirectPointer();
	virtual bool connect(int32 *size) = 0;
	virtual bool disconnect() = 0;
	virtual void registerView(Releasable *view);
	virtual int unregisterView(Releasable *view);

	int getRefCount() const { return _refCount; }

	bool ensureConnected();
	bool disconnectIfConnected();
	void releaseViewsAndMapping();
	void unpin();

protected:
	virtual void closeMapping();

	int _pinCount;
	int32 _size;
	bool _connected;
	Common::Array<Releasable *> _views;
};

class FileDataSource : public DataSource {
public:
	explicit FileDataSource(const Common::FSNode &node);
	~FileDataSource() override;

	bool connect(int32 *size) override;
	bool disconnect() override;
	bool readMappedWindow(int32 start, int32 length, byte *dst) override;

	Common::String getFullPath() const;
	const Common::String &getDirectory() const { return _directory; }
	const Common::String &getFileName() const { return _fileName; }

protected:
	bool _pathResolved;
	Common::String _directory;
	Common::String _fileName;
	Common::FSNode _node;
	Common::File _file;
};

class PagefileDataSource : public DataSource {
public:
	explicit PagefileDataSource(int32 pagefileSize);
	~PagefileDataSource() override;

	int getMapMode(int32 offset, int32 size) override;
	byte *getDirectPointer() override;
	bool connect(int32 *size) override;
	bool disconnect() override;

protected:
	void closeMapping() override;

	int32 _pagefileSize;
	byte *_buffer;
};

class HeapDataSource : public DataSource {
public:
	explicit HeapDataSource(int32 heapSize);
	~HeapDataSource() override;

	bool isConnected() override;
	int getMapMode(int32 offset, int32 size) override;
	byte *getDirectPointer() override;
	bool connect(int32 *size) override;
	bool disconnect() override;

protected:
	int32 _heapSize;
	byte *_heapBuffer;
};

class FileView : public Releasable {
public:
	FileView();
	~FileView() override;

	bool releaseAll() override;

	void setWritable();
	void connect(DataSource *dataSource, int32 offset, int32 size);
	void connectRangeOrWhole(DataSource *dataSource, int32 offset, int32 size);
	void connectWhole(DataSource *dataSource);
	void attachSource(DataSource *dataSource);
	void connectCopy(const FileView *other);
	void disconnect();
	bool map();
	bool unmap();
	bool isMappedOrEmpty() const;
	void touchPages(int32 offset, int32 count);
	byte *getPointer();
	const byte *getPointer() const;
	void dump(const ReportScope *parent);

	int getUseCount() const { return _useCount; }
	int addUseCount() { return ++_useCount; }
	int releaseUseCount() { return --_useCount; }
	int32 getSize() const { return _size; }
	int32 getOffsetInWindow() const { return _offsetInWindow; }
	int32 getAlignedStart() const { return _alignedStart; }
	DataSource *getDataSource() const { return _dataSource; }

private:
	FileView(const FileView &other);
	FileView &operator=(const FileView &other);

	int _useCount;
	int32 _offsetInWindow;
	int32 _alignedStart;
	int32 _size;
	DataSource *_dataSource;
	byte *_view;
	byte *_directPointer;
	bool _writable;
};

class FileViewHolder {
public:
	FileViewHolder() : _viewHandle(0) {}

	int release();
	FileViewHolder createView(int fileHandle, int32 offset, int32 length);
	int releaseUnchecked();

	int getViewHandle() const { return _viewHandle; }

private:
	int _viewHandle;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_DATA_SOURCE_H
