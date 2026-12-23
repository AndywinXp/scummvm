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

#include "gk3/gk3.h"
#include "gk3/resources/file_mgr.h"

namespace Gk3 {

FileMgr::FileMgr() {
	Slot dummy;
	dummy.managerIndex = -1;
	dummy.managerHandle = 0;
	_fileSlots.push_back(dummy);
	_viewSlots.push_back(dummy);
}

FileMgr::~FileMgr() {
}

int *FileMgr::open(int *handle, const char *name, int mode) {
	uint managerIndex = 0;
	int managerHandle = 0;

	while (true) {
		if (managerIndex == _managers.size()) {
			*handle = 0;
			return handle;
		}

		_managers[managerIndex]->open(&managerHandle, name, mode);
		if (managerHandle)
			break;

		managerIndex++;
	}

	uint slot = 1;
	while (slot < _fileSlots.size() && _fileSlots[slot].managerIndex != -1)
		slot++;

	if (slot == _fileSlots.size()) {
		Slot unused;
		unused.managerIndex = -1;
		unused.managerHandle = 0;
		_fileSlots.push_back(unused);
	}

	_fileSlots[slot].managerHandle = managerHandle;
	_fileSlots[slot].managerIndex = (int)managerIndex;
	*handle = (int)slot;
	return handle;
}

int FileMgr::close(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	Slot &slot = _fileSlots[handle];
	int result = _managers[slot.managerIndex]->close(slot.managerHandle);
	slot.managerIndex = -1;
	return result;
}

bool FileMgr::isFileHandleValid(uint handle) const {
	return handle < _fileSlots.size() && _fileSlots[handle].managerIndex != -1;
}

int32 FileMgr::read(int handle, void *buffer, int32 size, int32 count) {
	if (isFileHandleValid(handle)) {
		const Slot &slot = _fileSlots[handle];
		return _managers[slot.managerIndex]->read(slot.managerHandle, buffer, size, count);
	}

	return 0;
}

int32 FileMgr::write(int handle, const void *buffer, int32 size, int32 count) {
	if (isFileHandleValid(handle)) {
		const Slot &slot = _fileSlots[handle];
		return _managers[slot.managerIndex]->write(slot.managerHandle, buffer, size, count);
	}

	return 0;
}

int32 FileMgr::readLine(int handle, char *buffer, int32 maxCount) {
	if (isFileHandleValid(handle)) {
		const Slot &slot = _fileSlots[handle];
		return _managers[slot.managerIndex]->readLine(slot.managerHandle, buffer, maxCount);
	}

	return 0;
}

int FileMgr::seek(int handle, int32 offset, int whence) {
	if (!isFileHandleValid(handle))
		return -1;

	const Slot &slot = _fileSlots[handle];
	return _managers[slot.managerIndex]->seek(slot.managerHandle, offset, whence);
}

int32 FileMgr::tell(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	const Slot &slot = _fileSlots[handle];
	return _managers[slot.managerIndex]->tell(slot.managerHandle);
}

int32 FileMgr::getFileSize(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	const Slot &slot = _fileSlots[handle];
	return _managers[slot.managerIndex]->getFileSize(slot.managerHandle);
}

int *FileMgr::createView(int *viewHandle, int fileHandle, int32 offset, int32 size) {
	if (isFileHandleValid(fileHandle)) {
		int managerIndex = _fileSlots[fileHandle].managerIndex;
		int managerHandle = _fileSlots[fileHandle].managerHandle;
		int managerView = 0;
		_managers[managerIndex]->createView(&managerView, managerHandle, offset, size);
		if (managerView) {
			uint slot = 1;
			while (slot < _viewSlots.size() && _viewSlots[slot].managerIndex != -1)
				slot++;

			if (slot == _viewSlots.size()) {
				Slot unused;
				unused.managerIndex = -1;
				unused.managerHandle = 0;
				_viewSlots.push_back(unused);
			}

			_viewSlots[slot].managerIndex = managerIndex;
			_viewSlots[slot].managerHandle = managerView;
			*viewHandle = (int)slot;
			return viewHandle;
		}
	}

	*viewHandle = 0;
	return viewHandle;
}

int FileMgr::closeView(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	Slot &slot = _viewSlots[viewHandle];
	int result = _managers[slot.managerIndex]->closeView(slot.managerHandle);
	slot.managerIndex = -1;
	return result;
}

bool FileMgr::isViewHandleValid(uint handle) const {
	return handle < _viewSlots.size() && _viewSlots[handle].managerIndex != -1;
}

int32 FileMgr::getViewSize(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	const Slot &slot = _viewSlots[viewHandle];
	return _managers[slot.managerIndex]->getViewSize(slot.managerHandle);
}

void *FileMgr::getViewPointer(int viewHandle, int32 *size) {
	if (isViewHandleValid(viewHandle)) {
		const Slot &slot = _viewSlots[viewHandle];
		return _managers[slot.managerIndex]->getViewPointer(slot.managerHandle, size);
	}

	return nullptr;
}

int FileMgr::touchViewPages(int viewHandle, int32 offset, int32 size) {
	if (isViewHandleValid(viewHandle)) {
		const Slot &slot = _viewSlots[viewHandle];
		return _managers[slot.managerIndex]->touchViewPages(slot.managerHandle, offset, size);
	}

	return 0;
}

int FileMgr::addViewRef(int viewHandle) {
	if (isViewHandleValid(viewHandle)) {
		const Slot &slot = _viewSlots[viewHandle];
		return _managers[slot.managerIndex]->addViewRef(slot.managerHandle);
	}

	return 0;
}

int FileMgr::releaseViewRef(int viewHandle) {
	if (isViewHandleValid(viewHandle)) {
		const Slot &slot = _viewSlots[viewHandle];
		return _managers[slot.managerIndex]->releaseViewRef(slot.managerHandle);
	}

	return 0;
}

int FileMgr::getViewRefCount(int viewHandle) {
	if (isViewHandleValid(viewHandle)) {
		const Slot &slot = _viewSlots[viewHandle];
		return _managers[slot.managerIndex]->getViewRefCount(slot.managerHandle);
	}

	return 0;
}

bool FileMgr::findResourcePath(const char *name, char *buffer, int32 size) {
	for (uint i = 0; i < _managers.size(); i++) {
		if (_managers[i]->findResourcePath(name, buffer, size))
			return true;
	}

	return false;
}

bool FileMgr::fileExists(const char *name) {
	for (uint i = 0; i < _managers.size(); i++) {
		if (_managers[i]->fileExists(name))
			return true;
	}

	return false;
}

bool FileMgr::resourceExists(const char *name) {
	for (uint i = 0; i < _managers.size(); i++) {
		if (_managers[i]->resourceExists(name))
			return true;
	}

	return false;
}

void FileMgr::insertManager(int index, GFileMgr *manager) {
	if (index == (int)_managers.size()) {
		_managers.push_back(manager);
		return;
	}

	_managers.insert_at(index, manager);

	for (uint i = 0; i < _fileSlots.size(); i++) {
		if (_fileSlots[i].managerIndex >= index)
			_fileSlots[i].managerIndex++;
	}

	for (uint i = 0; i < _viewSlots.size(); i++) {
		if (_viewSlots[i].managerIndex >= index)
			_viewSlots[i].managerIndex++;
	}
}

void FileMgr::appendManager(GFileMgr *manager) {
	insertManager((int)_managers.size(), manager);
}

void FileMgr::dump() {
	if (!Gk3Engine::isDeveloperMode())
		return;

	for (uint i = 0; i < _managers.size(); i++) {
		g_engine->logMessage("--- FileMgr: Dumping GFileMgr #%d (%s) ---\n\n", (int)i, _managers[i]->getClassName());
		_managers[i]->dump();
	}
}

const char *FileMgr::getClassName() const {
	return "FileMgr";
}

} // End of namespace Gk3
