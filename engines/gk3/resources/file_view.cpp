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
#include "gk3/resources/file_view.h"

namespace Gk3 {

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

} // End of namespace Gk3
