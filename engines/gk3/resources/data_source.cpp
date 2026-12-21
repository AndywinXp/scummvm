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

#include "gk3/resources/data_source.h"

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

} // End of namespace Gk3
