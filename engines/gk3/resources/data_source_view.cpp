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

#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_scope.h"
#include "gk3/resources/data_source.h"
#include "gk3/resources/file_mgr.h"
#include "gk3/resources/file_view.h"
#include "gk3/resources/file_view_holder.h"
#include "gk3/resources/memory_span.h"

namespace Gk3 {

DataSource::DataSource() {
	_refCount = 0;
	_connected = false;
	_pinCount = 0;
	_size = 0;
}

DataSource::~DataSource() {
}

void DataSource::onLastRelease() {
	disconnectIfConnected();
}

bool DataSource::isPinned() {
	return _pinCount != 0;
}

bool DataSource::isConnected() {
	return _connected;
}

int32 DataSource::getSize() {
	ensureConnected();
	return _size;
}

bool DataSource::readMappedWindow(int32 /*start*/, int32 /*length*/, byte * /*dst*/) {
	ensureConnected();
	return false;
}

byte *DataSource::getDirectPointer() {
	return nullptr;
}

bool DataSource::ensureConnected() {
	bool result = true;

	if (!isConnected()) {
		if (isPinned()) {
			result = false;
			releaseViewsAndMapping();
			return result;
		}

		result = connect(&_size);
		if (!result)
			releaseViewsAndMapping();
	}

	return result;
}

bool DataSource::disconnectIfConnected() {
	bool result = true;

	if (isConnected()) {
		releaseViewsAndMapping();
		return disconnect();
	}

	return result;
}

int DataSource::getMapMode(int32 offset, int32 size) {
	int result = 0;

	if (ensureConnected()) {
		if (size) {
			if (offset >= 0) {
				int32 dataSize = _size;
				if (offset <= dataSize && size + offset >= 0 && size + offset <= dataSize)
					return 1;
			}
		}
	}

	return result;
}

void DataSource::registerView(Releasable *view) {
	addRef();
	_views.push_back(view);
}

int DataSource::unregisterView(Releasable *view) {
	uint index = 0;
	while (index < _views.size() && _views[index] != view)
		index++;

	if (index < _views.size())
		_views.remove_at(index);
	else
		warning("DataSource::unregisterView(): view is not registered");

	return release();
}

void DataSource::releaseViewsAndMapping() {
	for (uint i = 0; i < _views.size(); i++)
		_views[i]->releaseAll();

	_size = 0;

	if (_connected)
		closeMapping();
}

void DataSource::closeMapping() {
	_connected = false;
}

void DataSource::unpin() {
	--_pinCount;
}

FileDataSource::FileDataSource(const Common::FSNode &node) : _node(node) {
	_directory = node.getParent().getPath().toString();
	_fileName = node.getName();
	_pathResolved = false;
}

FileDataSource::~FileDataSource() {
}

bool FileDataSource::disconnect() {
	if (_file.isOpen())
		_file.close();
	return true;
}

bool FileDataSource::connect(int32 *size) {
	if (!_pathResolved) {
		_pathResolved = true;
		_directory.toUppercase();
		_fileName.toUppercase();
	}

	if (!_node.exists())
		return false;

	if (!_file.open(_node)) {
		warning("FileDataSource::connect(): error connecting to file '%s'", getFullPath().c_str());
		return false;
	}

	*size = (int32)_file.size();
	_connected = true;
	return true;
}

bool FileDataSource::readMappedWindow(int32 start, int32 length, byte *dst) {
	if (!ensureConnected() || !_file.isOpen())
		return false;

	if (start < 0 || length < 0 || start > _size || length > _size - start) {
		warning("FileDataSource::readMappedWindow(): window out of range");
		return false;
	}

	if (!_file.seek(start))
		return false;

	return _file.read(dst, length) == (uint32)length;
}

Common::String FileDataSource::getFullPath() const {
	return _directory + "/" + _fileName;
}

PagefileDataSource::PagefileDataSource(int32 pagefileSize) : _pagefileSize(pagefileSize), _buffer(nullptr) {
}

PagefileDataSource::~PagefileDataSource() {
	delete[] _buffer;
	_buffer = nullptr;
}

bool PagefileDataSource::disconnect() {
	return true;
}

bool PagefileDataSource::connect(int32 *size) {
	*size = _pagefileSize;
	_buffer = new byte[_pagefileSize]();
	_connected = true;
	return true;
}

int PagefileDataSource::getMapMode(int32 offset, int32 size) {
	return DataSource::getMapMode(offset, size) ? 2 : 0;
}

byte *PagefileDataSource::getDirectPointer() {
	ensureConnected();
	return _buffer;
}

void PagefileDataSource::closeMapping() {
	delete[] _buffer;
	_buffer = nullptr;
	_connected = false;
}

HeapDataSource::HeapDataSource(int32 heapSize) : _heapSize(heapSize), _heapBuffer(nullptr) {
}

HeapDataSource::~HeapDataSource() {
	delete[] _heapBuffer;
	_heapBuffer = nullptr;
}

bool HeapDataSource::isConnected() {
	return _heapBuffer != nullptr;
}

byte *HeapDataSource::getDirectPointer() {
	ensureConnected();
	return _heapBuffer;
}

int HeapDataSource::getMapMode(int32 offset, int32 size) {
	return DataSource::getMapMode(offset, size) ? 2 : 0;
}

bool HeapDataSource::connect(int32 *size) {
	_heapBuffer = new byte[_heapSize];
	*size = _heapSize;
	return true;
}

bool HeapDataSource::disconnect() {
	delete[] _heapBuffer;
	_heapBuffer = nullptr;
	return true;
}

FileView::FileView() {
	_view = nullptr;
	_offsetInWindow = -1;
	_alignedStart = -1;
	_useCount = 0;
	_size = 0;
	_dataSource = nullptr;
	_directPointer = nullptr;
	_writable = false;
}

FileView::~FileView() {
	disconnect();
	delete[] _view;
	_view = nullptr;
}

void FileView::setWritable() {
	_writable = true;
}

void FileView::connect(DataSource *dataSource, int32 offset, int32 size) {
	disconnect();

	if (!dataSource) {
		warning("FileView::connect(): no data source");
		return;
	}

	// The window is not aligned to a mapping granularity: owned buffers need none
	_alignedStart = offset;
	_offsetInWindow = 0;
	int32 viewSize = size;

	if (size == -1 || size == 0)
		viewSize = dataSource->getSize() - offset;

	_size = viewSize;
	_dataSource = dataSource;
	dataSource->registerView(this);
	++_useCount;
}

void FileView::connectRangeOrWhole(DataSource *dataSource, int32 offset, int32 size) {
	if (size <= 0)
		connectWhole(dataSource);
	else
		connect(dataSource, offset, size);
}

void FileView::connectWhole(DataSource *dataSource) {
	disconnect();

	if (!dataSource) {
		warning("FileView::connectWhole(): no data source");
		return;
	}

	_alignedStart = 0;
	_offsetInWindow = 0;
	_size = 0;
	_dataSource = dataSource;
	dataSource->registerView(this);
	++_useCount;
}

void FileView::attachSource(DataSource *dataSource) {
	disconnect();

	if (!dataSource) {
		warning("FileView::attachSource(): no data source");
		return;
	}

	_dataSource = dataSource;
	dataSource->registerView(this);
	++_useCount;
}

void FileView::connectCopy(const FileView *other) {
	disconnect();

	if (!other || !other->_dataSource) {
		warning("FileView::connectCopy(): no data source");
		return;
	}

	_alignedStart = other->_alignedStart;
	_offsetInWindow = other->_offsetInWindow;
	_size = other->_size;
	_dataSource = other->_dataSource;
	_dataSource->registerView(this);
	++_useCount;
}

void FileView::disconnect() {
	if (_useCount > 0)
		_useCount = 0;

	unmap();

	if (_dataSource) {
		_dataSource->unregisterView(this);
		_dataSource = nullptr;
	}
}

bool FileView::map() {
	if (!_size || _view || _directPointer)
		return true;

	if (!_dataSource) {
		warning("FileView::map(): no data source");
		return false;
	}

	bool mapped = false;
	int mode = _dataSource->getMapMode(_alignedStart, _size);
	if (mode != 1) {
		if (mode == 2) {
			byte *pointer = _dataSource->getDirectPointer();
			_directPointer = pointer;

			if (pointer) {
				mapped = true;
				_directPointer = pointer + _alignedStart;
			}
		}

		return mapped;
	}

	int32 length = _offsetInWindow + _size;
	byte *buffer = new byte[length];
	if (_dataSource->readMappedWindow(_alignedStart, length, buffer)) {
		_view = buffer;
		return true;
	}

	delete[] buffer;
	warning("FileView::map(): failed to map view (offset 0x%08X, size %d) of data source", _alignedStart, length);
	return false;
}

bool FileView::unmap() {
	if (isMappedOrEmpty()) {
		delete[] _view;
		_view = nullptr;
		_directPointer = nullptr;
	}

	return true;
}

bool FileView::isMappedOrEmpty() const {
	if (!_size || _view || _directPointer)
		return true;

	return false;
}

bool FileView::releaseAll() {
	if (_useCount > 0)
		_useCount = 0;

	return unmap();
}

void FileView::touchPages(int32 /*offset*/, int32 /*count*/) {
	// Resident buffers need no page touching, only the mapping
	getPointer();
}

byte *FileView::getPointer() {
	if (map() && _size) {
		byte *pointer = _directPointer;
		if (!pointer)
			pointer = _view;

		return pointer + _offsetInWindow;
	}

	return nullptr;
}

const byte *FileView::getPointer() const {
	return const_cast<FileView *>(this)->getPointer();
}

void FileView::dump(const ReportScope *parent) {
	if (!Gk3Engine::isDeveloperMode())
		return;

	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (isMappedOrEmpty())
		scope.print("Data: 0x%08X, Size: %d\n", (uint32)(uintptr)getPointer(), _size);
	else
		scope.print("Data: <!connect>, Size: %d\n", _size);
}

int FileViewHolder::release() {
	int result = 0;

	if (_viewHandle) {
		result = g_engine->getFileMgr()->closeView(_viewHandle);
		_viewHandle = 0;
	}

	return result;
}

FileViewHolder FileViewHolder::createView(int fileHandle, int32 offset, int32 length) {
	int viewHandle = 0;
	g_engine->getFileMgr()->createView(&viewHandle, fileHandle, offset, length);
	_viewHandle = viewHandle;

	FileViewHolder result;
	result._viewHandle = viewHandle;
	return result;
}

int FileViewHolder::releaseUnchecked() {
	int result = g_engine->getFileMgr()->closeView(_viewHandle);
	_viewHandle = 0;
	return result;
}

int32 MemorySpan::readLine(char *dst, int32 maxCount) {
	int32 count = maxCount;
	int32 limit = _remaining + 1;
	_remaining = limit;

	if (count > limit)
		count = limit;

	if (count <= 0)
		return 0;

	if (!_data) {
		warning("MemorySpan::readLine(): no data");
		dst[0] = 0;
		return 0;
	}

	int32 length = count - 1;
	for (int i = 0; i < length; i++) {
		dst[i] = _data[i];
		if (dst[i] == 10) {
			length = i + 1;
			break;
		}
	}

	dst[length] = 0;
	return length;
}

} // End of namespace Gk3
