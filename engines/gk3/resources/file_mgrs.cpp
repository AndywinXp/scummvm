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

#include "common/algorithm.h"
#include "common/debug.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"
#include "common/tokenizer.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_system.h"
#include "gk3/persist/class_info.h"
#include "gk3/resources/file_mgrs.h"
#include "gk3/resources/streams.h"

namespace Gk3 {

GFileMgr::GFileMgr() {
	ClassInfo::registerObject("GFileMgr", this);
}

GFileMgr::~GFileMgr() {
	ClassInfo::unregisterObject("GFileMgr", this);
}

ClassInfo *GFileMgr::initClassInfo() {
	return new ClassInfo("GFileMgr", 1, 4, 10, nullptr, nullptr, nullptr, 0, nullptr);
}

int GFileMgr::rewind(int handle) {
	return seek(handle, 0, 0);
}

bool GFileMgr::fileExists(const char *name) {
	char buffer;
	return findResourcePath(name, &buffer, 1);
}

bool GFileMgr::resourceExists(const char *name) {
	return fileExists(name);
}

const char *GFileMgr::getClassName() const {
	return "GFileMgr";
}

int32 GFileMgr::getFileSize(int handle) {
	int32 position = tell(handle);
	seek(handle, 0, 2);
	int32 size = tell(handle);
	seek(handle, position, 0);
	return size;
}

FileMgr::FileMgr() {
	ClassInfo::registerObject("FileMgr", this);

	Slot dummy;
	dummy.managerIndex = -1;
	dummy.managerHandle = 0;
	_fileSlots.push_back(dummy);
	_viewSlots.push_back(dummy);
}

FileMgr::~FileMgr() {
	ClassInfo::unregisterObject("FileMgr", this);
}

ClassInfo *FileMgr::initClassInfo() {
	static const char *const parents[] = {"GFileMgr"};

	return new ClassInfo("FileMgr", 1, 56, 500, nullptr, nullptr, nullptr, 1, parents);
}

void *FileMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "FileMgr", kInstanceKindCore);
}

void FileMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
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

GSimpleFileMgr::GSimpleFileMgr() : _copyToMemory(true) {
	ClassInfo::registerObject("GSimpleFileMgr", this);
}

GSimpleFileMgr::GSimpleFileMgr(int dynamicCtor) : _copyToMemory(true) {
	ClassInfo::registerObject("GSimpleFileMgr", this);
}

GSimpleFileMgr::~GSimpleFileMgr() {
	ClassInfo::unregisterObject("GSimpleFileMgr", this);

	for (uint i = 0; i < _files.size(); i++) {
		if (_files[i].serial)
			close((int)(((uint32)_files[i].serial << 16) | i));
	}
}

ClassInfo *GSimpleFileMgr::initClassInfo() {
	static const char *const parents[] = {"GFileMgr"};

	return new ClassInfo("GSimpleFileMgr", 1, 56, 10, reinterpret_cast<CreateInstanceFunction>(&GSimpleFileMgr::createInstance), reinterpret_cast<PersistCallbackFunction>(&GSimpleFileMgr::serializeFieldsCallback), nullptr, 1, parents);
}

void *GSimpleFileMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "GSimpleFileMgr", kInstanceKindHeap);
}

void GSimpleFileMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

GSimpleFileMgr *GSimpleFileMgr::createInstance() {
	return new GSimpleFileMgr(0);
}

void GSimpleFileMgr::serializeFieldsCallback(GSimpleFileMgr *object, Persist *persist, int version) {
	object->serializeFields(persist, version);
}

void GSimpleFileMgr::serializeFields(Persist *persist, int version) {
}

bool GSimpleFileMgr::isFileHandleValid(int handle) const {
	uint index = (uint16)handle;
	return index < _files.size() && _files[index].serial != 0 && _files[index].serial == (uint16)((uint32)handle >> 16);
}

bool GSimpleFileMgr::isViewHandleValid(int handle) const {
	uint index = (uint16)handle;
	return index < _views.size() && _views[index].serial != 0 && _views[index].serial == (uint16)((uint32)handle >> 16);
}

bool GSimpleFileMgr::loadFile(const char *name, Common::Array<byte> *data) const {
	const Common::Path path((Common::String(name)));
	Common::FSNode node(path);
	if (node.exists() && !node.isDirectory()) {
		Common::File file;
		if (file.open(node)) {
			int64 length = file.size();
			if (length < 0 || length > 0x7FFFFFFF)
				return false;

			data->resize((uint32)length);
			if (length > 0 && file.read(&(*data)[0], (uint32)length) != (uint32)length)
				return false;

			return true;
		}
	}

	if (name[0] == '/' || (name[0] != '\0' && name[1] == ':'))
		return false;

	Common::InSaveFile *saveFile = g_system->getSavefileManager()->openForLoading(name);
	if (!saveFile)
		return false;

	int64 length = saveFile->size();
	bool result = true;

	if (length > 0) {
		data->resize((uint32)length);
		result = saveFile->read(&(*data)[0], (uint32)length) == (uint32)length;
	}

	delete saveFile;
	return result;
}

bool GSimpleFileMgr::flushFile(const FileRecord &record) const {
	if (record.name.contains('/') || record.name.contains('\\') || record.name.contains(':')) {
		const Common::Path path((Common::String(record.name)));
		Common::FSNode node(path);
		Common::SeekableWriteStream *stream = node.createWriteStream(false);
		if (!stream) {
			warning("GSimpleFileMgr::close(): cannot create file '%s'", record.name.c_str());
			return false;
		}

		uint32 size = record.data->size();
		if (size > 0)
			stream->write(&(*record.data)[0], size);

		stream->finalize();
		bool written = !stream->err();
		delete stream;
		return written;
	}

	Common::OutSaveFile *saveFile = g_system->getSavefileManager()->openForSaving(record.name, false);
	if (!saveFile) {
		warning("GSimpleFileMgr::close(): cannot create file '%s'", record.name.c_str());
		return false;
	}

	uint32 length = record.data->size();
	if (length > 0)
		saveFile->write(&(*record.data)[0], length);

	saveFile->finalize();
	bool result = !saveFile->err();
	delete saveFile;
	return result;
}

void GSimpleFileMgr::growFileTable() {
	for (int i = 0; i < 10; i++)
		_files.push_back(FileRecord());
}

void GSimpleFileMgr::growViewTable() {
	for (int i = 0; i < 10; i++)
		_views.push_back(ViewRecord());
}

int *GSimpleFileMgr::open(int *handle, const char *name, int mode) {
	uint index = 0;
	while (index < _files.size() && _files[index].serial)
		index++;

	if (index == _files.size())
		growFileTable();

	FileRecord record;
	record.name = name;
	bool opened = false;

	if (mode == 1) {
		FileData data(new Common::Array<byte>());
		if (loadFile(name, data.get())) {
			opened = true;
			record.data = data;
			record.size = (int32)data->size();
			record.readable = true;
			record.inMemory = record.size > 0;
		}
	} else if (mode == 2) {
		opened = true;
		record.data = FileData(new Common::Array<byte>());
		record.writable = true;
	} else if (mode == 3) {
		FileData data(new Common::Array<byte>());
		loadFile(name, data.get());
		opened = true;
		record.data = data;
		record.size = (int32)data->size();
		record.readable = true;
		record.writable = true;
	}

	if (!opened) {
		*handle = 0;
		return handle;
	}

	uint16 &nextHandleSerial = g_engine->getFileHandleSerialCounter();

	nextHandleSerial++;
	if (!nextHandleSerial)
		nextHandleSerial = 1;

	record.serial = nextHandleSerial;
	_files[index] = record;
	*handle = (int)(((uint32)record.serial << 16) | index);
	return handle;
}

int GSimpleFileMgr::close(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	FileRecord &record = _files[(uint16)handle];
	bool result = true;

	if (record.writable && (record.dirty || !record.readable))
		result = flushFile(record);

	record.serial = 0;
	record.data.reset();
	return result ? 0 : -1;
}

int32 GSimpleFileMgr::read(int handle, void *buffer, int32 size, int32 count) {
	if (!isFileHandleValid(handle))
		return 0;

	FileRecord &record = _files[(uint16)handle];
	if (!record.readable)
		return 0;

	if (size == 0) {
		warning("GSimpleFileMgr::read(): item size is zero");
		return 0;
	}

	int32 total = count * size;
	int32 available = (int32)record.data->size() - record.position;

	if (record.inMemory)
		available = record.size - record.position;

	if (total > available)
		total = available;

	if (total <= 0)
		return 0;

	memcpy(buffer, &(*record.data)[record.position], total);
	record.position += total;
	return total / size;
}

int32 GSimpleFileMgr::write(int handle, const void *buffer, int32 size, int32 count) {
	if (!isFileHandleValid(handle))
		return 0;

	FileRecord &record = _files[(uint16)handle];
	if (record.inMemory)
		return 0;

	if (size == 0)
		return count;

	if (!record.writable)
		return 0;

	int32 total = count * size;
	if (total < 0) {
		warning("GSimpleFileMgr::write(): invalid size");
		return 0;
	}

	if (total > 0) {
		uint32 end = (uint32)record.position + (uint32)total;
		if (end > record.data->size())
			record.data->resize(end);
		memcpy(&(*record.data)[record.position], buffer, total);
		record.position += total;
		record.dirty = true;
	}

	return total / size;
}

int32 GSimpleFileMgr::readLine(int handle, char *buffer, int32 maxCount) {
	if (!isFileHandleValid(handle))
		return 0;

	FileRecord &record = _files[(uint16)handle];
	if (!record.readable)
		return 0;

	const char emptyData = 0;
	const char *data = &emptyData;
	int32 remaining = (int32)record.data->size() - record.position;

	if (record.inMemory)
		remaining = record.size - record.position;

	if (remaining > 0)
		data = (const char *)&(*record.data)[record.position];
	else
		remaining = 0;

	MemorySpan span(data, remaining);
	int32 length = span.readLine(buffer, maxCount);
	record.position += length;
	return length;
}

int GSimpleFileMgr::seek(int handle, int32 offset, int whence) {
	if (!isFileHandleValid(handle))
		return -1;

	FileRecord &record = _files[(uint16)handle];
	if (record.inMemory) {
		int32 target;

		if (whence == 0) {
			target = offset;
		} else if (whence == 1) {
			target = record.position + offset;
		} else if (whence == 2) {
			target = record.size - offset;
		} else {
			return -1;
		}

		if (target >= 0 && target <= record.size) {
			record.position = target;
			return 0;
		}

		return -1;
	}

	int64 base;

	if (whence == 0) {
		base = 0;
	} else if (whence == 1) {
		base = record.position;
	} else if (whence == 2) {
		base = record.data->size();
	} else {
		return -1;
	}

	int64 target = base + offset;
	if (target < 0 || target > 0x7FFFFFFF)
		return -1;

	record.position = (int32)target;
	return 0;
}

int32 GSimpleFileMgr::tell(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	return _files[(uint16)handle].position;
}

int32 GSimpleFileMgr::getFileSize(int handle) {
	if (!isFileHandleValid(handle))
		return -1;

	return _files[(uint16)handle].size;
}

int *GSimpleFileMgr::createView(int *viewHandle, int fileHandle, int32 offset, int32 size) {
	if (!isFileHandleValid(fileHandle)) {
		*viewHandle = 0;
		return viewHandle;
	}

	uint index = 0;
	while (index < _views.size() && _views[index].serial)
		index++;

	if (index == _views.size())
		growViewTable();

	const FileRecord &record = _files[(uint16)fileHandle];
	if (!record.inMemory || offset < 0 || offset > record.size || size < -1) {
		*viewHandle = 0;
		return viewHandle;
	}

	int32 viewSize = size;

	if (size == -1 || size == 0) {
		viewSize = record.size - offset;

		if (record.size == offset) {
			*viewHandle = 0;
			return viewHandle;
		}
	}
	if (offset + viewSize > record.size) {
		*viewHandle = 0;
		return viewHandle;
	}

	ViewRecord &view = _views[index];
	view.data = &(*record.data)[offset];
	view.size = viewSize;
	view.refCount = 0;
	view.fileHandle = fileHandle;
	view.keepAlive = record.data;
	uint16 &nextHandleSerial = g_engine->getFileHandleSerialCounter();

	nextHandleSerial++;
	if (!nextHandleSerial)
		nextHandleSerial = 1;

	view.serial = nextHandleSerial;
	*viewHandle = (int)(((uint32)view.serial << 16) | index);
	return viewHandle;
}

int GSimpleFileMgr::closeView(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	ViewRecord &view = _views[(uint16)viewHandle];
	view.serial = 0;
	view.keepAlive.reset();
	return 0;
}

int32 GSimpleFileMgr::getViewSize(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	return _views[(uint16)viewHandle].size;
}

void *GSimpleFileMgr::getViewPointer(int viewHandle, int32 *size) {
	if (!isViewHandleValid(viewHandle))
		return nullptr;

	const ViewRecord &view = _views[(uint16)viewHandle];

	if (size)
		*size = view.size;

	return const_cast<byte *>(view.data);
}

int GSimpleFileMgr::touchViewPages(int viewHandle, int32 /*offset*/, int32 /*size*/) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	return 0;
}

int GSimpleFileMgr::addViewRef(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	return ++_views[(uint16)viewHandle].refCount;
}

int GSimpleFileMgr::releaseViewRef(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	return --_views[(uint16)viewHandle].refCount;
}

int GSimpleFileMgr::getViewRefCount(int viewHandle) {
	if (!isViewHandleValid(viewHandle))
		return -1;

	return _views[(uint16)viewHandle].refCount;
}

bool GSimpleFileMgr::findResourcePath(const char *name, char *buffer, int32 size) {
	const Common::Path path((Common::String(name)));
	Common::FSNode node(path);
	if (!node.exists())
		return false;

	if (size > 0)
		Gk3Engine::copyStringToBuffer(buffer, node.getPath().toString(), size);

	return true;
}

void GSimpleFileMgr::dump() {
	if (!Gk3Engine::isDeveloperMode())
		return;

	for (uint i = 0; i < _files.size(); i++) {
		const FileRecord &file = _files[i];
		if (file.serial) {
			uint32 mapping = 0;
			uint32 memory = 0;

			if (file.inMemory) {
				mapping = (uint32)(uintptr)file.data.get();
				memory = (uint32)(uintptr)&(*file.data)[0];
			}

			g_engine->logMessage("File: 0x%08X, Map: 0x%08X, View: 0x%08X, Size: %d", ((uint32)file.serial << 16) | i, mapping, memory, file.size);
			g_engine->logMessage("\n");

			for (uint j = 0; j < _views.size(); j++) {
				const ViewRecord &view = _views[j];
				if (view.serial && (uint16)view.fileHandle == i)
					g_engine->logMessage("  Mem: 0x%08X, Size: %d, Locks: %d\n", (uint32)(uintptr)view.data, view.size, view.refCount);
			}
		}
	}

	bool firstLeak = true;

	for (uint i = 0; i < _views.size(); i++) {
		const ViewRecord &view = _views[i];
		if (view.serial) {
			uint fileIndex = (uint16)view.fileHandle;
			if (fileIndex >= _files.size() || !_files[fileIndex].serial) {
				if (firstLeak) {
					firstLeak = false;
					g_engine->logMessage("\nLeaks detected!\n");
				}

				g_engine->logMessage("  Mem: 0x%08X, Size: %d, Locks: %d\n", (uint32)(uintptr)view.data, view.size, view.refCount);
			}
		}
	}
}

const char *GSimpleFileMgr::getClassName() const {
	return "GSimpleFileMgr";
}

PathFileMgr::PathFileMgr() {
	ClassInfo::registerObject("PathFileMgr", this);
}

PathFileMgr::~PathFileMgr() {
	ClassInfo::unregisterObject("PathFileMgr", this);

	clear();
}

ClassInfo *PathFileMgr::initClassInfo() {
	static const char *const parents[] = {"GSimpleFileMgr"};

	return new ClassInfo("PathFileMgr", 1, 184, 500, nullptr, nullptr, nullptr, 1, parents);
}

void *PathFileMgr::operator new(size_t size) {
	return ClassInfo::allocateObject(size, "PathFileMgr", kInstanceKindCore);
}

void PathFileMgr::operator delete(void *block) {
	ClassInfo::freeObject(block);
}

bool PathFileMgr::pooledStringEquals(const Common::String &pooledString, const Common::String &text) {
	return pooledString == text;
}

const char *PathFileMgr::getPathKindName(int kind) {
	static const char *const kPathKindNames[3] = { "indexed", "unindexed", "override" };

	if (kind < 0 || kind > 2) {
		warning("PathFileMgr::getPathKindName(): path kind %d is out of range", kind);
		return "";
	}

	return kPathKindNames[kind];
}

bool PathFileMgr::isFilePresent(const Common::String &path) {
	const Common::Path nodePath(path);
	Common::FSNode node(nodePath);
	return node.exists() && !node.isDirectory();
}

bool PathFileMgr::isNodePresent(const Common::String &path) {
	const Common::Path nodePath(path);
	Common::FSNode node(nodePath);
	return node.exists();
}

void PathFileMgr::listDirectory(const Common::String &directory, FoldedNames *names) {
	Common::String nodeName = directory.empty() ? Common::String(".") : directory;

	if (nodeName.lastChar() == ':')
		nodeName += "/";

	const Common::Path directoryPath(nodeName);
	Common::FSNode node(directoryPath);
	Common::FSList children;

	if (!node.getChildren(children, Common::FSNode::kListAll, true))
		return;

	for (uint i = 0; i < children.size(); i++) {
		Common::String realName = children[i].getName();
		Common::String foldedName(realName);

		foldedName.toLowercase();

		FoldedNames::iterator found = names->find(foldedName);

		if (found == names->end()) {
			(*names)[foldedName] = realName;
			continue;
		}

		if (Gk3Engine::isDeveloperMode())
			warning("PathFileMgr::listDirectory(): directory '%s' has two names that differ only in case: '%s' and '%s'", directory.c_str(), found->_value.c_str(), realName.c_str());

		if (realName < found->_value)
			found->_value = realName;
	}
}

Common::String PathFileMgr::resolveCase(const Common::String &path, DirectoryListings *listings) {
	if (path.empty() || isNodePresent(path))
		return path;

	Common::String normalized(path);

	for (uint i = 0; i < normalized.size(); i++) {
		if (normalized[i] == '\\')
			normalized.setChar('/', i);
	}

	Common::String directory;
	Common::String leaf(normalized);
	uint split = normalized.findLastOf('/');

	if (split != Common::String::npos) {
		directory = split == 0 ? Common::String("/") : Common::String(normalized.c_str(), split);
		leaf = Common::String(normalized.c_str() + split + 1);
	}

	if (leaf.empty())
		return path;

	if (!directory.empty() && directory.lastChar() != ':' && directory != "/" && !isNodePresent(directory)) {
		Common::String resolvedDirectory = resolveCase(directory, listings);

		if (!isNodePresent(resolvedDirectory))
			return path;

		directory = resolvedDirectory;
	}

	FoldedNames localNames;
	const FoldedNames *names = &localNames;

	if (listings) {
		DirectoryListings::iterator listing = listings->find(directory);

		if (listing == listings->end()) {
			FoldedNames built;

			listDirectory(directory, &built);
			(*listings)[directory] = built;
			listing = listings->find(directory);
		}

		names = &listing->_value;
	} else {
		listDirectory(directory, &localNames);
	}

	Common::String foldedLeaf(leaf);

	foldedLeaf.toLowercase();

	FoldedNames::const_iterator found = names->find(foldedLeaf);

	if (found == names->end())
		return path;

	if (directory.empty())
		return found->_value;

	if (directory.lastChar() == '/')
		return directory + found->_value;

	return directory + "/" + found->_value;
}

int *PathFileMgr::open(int *handle, const char *name, int mode) {
	int opened = 0;

	if (findFile(name, mode, &opened, nullptr, -1))
		g_engine->pulseBlinkyLight(1, 1);
	else
		opened = 0;

	*handle = opened;
	return handle;
}

int PathFileMgr::close(int handle) {
	g_engine->pulseBlinkyLight(1, 1);
	return GSimpleFileMgr::close(handle);
}

int32 PathFileMgr::read(int handle, void *buffer, int32 size, int32 count) {
	g_engine->pulseBlinkyLight(0, count * size);
	return GSimpleFileMgr::read(handle, buffer, size, count);
}

int32 PathFileMgr::write(int handle, const void *buffer, int32 size, int32 count) {
	g_engine->pulseBlinkyLight(0, count * size);
	return GSimpleFileMgr::write(handle, buffer, size, count);
}

int32 PathFileMgr::readLine(int handle, char *buffer, int32 maxCount) {
	int32 result = GSimpleFileMgr::readLine(handle, buffer, maxCount);
	if (result > 0)
		g_engine->pulseBlinkyLight(0, result);

	return result;
}

int *PathFileMgr::createView(int *viewHandle, int fileHandle, int32 offset, int32 size) {
	int created = 0;

	g_engine->pulseBlinkyLight(2, 1);
	GSimpleFileMgr::createView(&created, fileHandle, offset, size);
	*viewHandle = created;
	return viewHandle;
}

int PathFileMgr::closeView(int viewHandle) {
	g_engine->pulseBlinkyLight(2, 1);
	return GSimpleFileMgr::closeView(viewHandle);
}

void *PathFileMgr::getViewPointer(int viewHandle, int32 *size) {
	g_engine->pulseBlinkyLight(2, 1);
	return GSimpleFileMgr::getViewPointer(viewHandle, size);
}

const char *PathFileMgr::getClassName() const {
	return "PathFileMgr";
}

bool PathFileMgr::findResourcePath(const char *name, char *buffer, int32 size) {
	return findFile(name, 0, nullptr, buffer, size);
}

Common::String PathFileMgr::addDefaultPaths(const Common::String &paths) {
	return addPaths(&_defaultDirectories, paths, false);
}

Common::String PathFileMgr::addCustomPaths(const Common::String &paths) {
	return addPaths(&_customDirectories, paths, false);
}

Common::String PathFileMgr::prependCustomPaths(const Common::String &paths) {
	return addPaths(&_customDirectories, paths, true);
}

Common::String PathFileMgr::addPaths(Common::List<DirEntry> *directories, const Common::String &paths, bool prepend) {
	Common::String invalidPaths;
	bool firstInvalid = true;
	Common::StringTokenizer tokenizer(paths, ";");
	while (!tokenizer.empty()) {
		Common::String token = tokenizer.nextToken();
		token.trim();
		int32 length = token.size();
		if (!length)
			continue;

		int recurse = 0;

		if (length > 2) {
			Common::String suffix(token.c_str() + length - 2);
			if (suffix == "\\*") {
				recurse = 2;
				length -= 2;
				token.erase(length);
			} else if (suffix == "\\+") {
				recurse = 1;
				length -= 2;
				token.erase(length);
			}
		}

		if (!recurse) {
			if (token[length - 1] == '\\') {
				length--;
				token.erase(length);
			}
		}

		int kind = 0;

		if (length > 1) {
			if (token[0] == '#') {
				kind = 1;
				token.erase(0, 1);
			} else if (token[0] == '!') {
				kind = 2;
				token.erase(0, 1);
			}
		}

		if (!token.empty()) {
			if (!addDirectory(directories, token, recurse, kind, prepend)) {
				if (firstInvalid)
					firstInvalid = false;
				else
					invalidPaths += ";";

				invalidPaths += token;
			}
		}
	}

	return invalidPaths;
}

bool PathFileMgr::addDirectory(Common::List<DirEntry> *directories, const Common::String &path, int recurse, int kind, bool prepend) {
	const Common::Path nodePath(path);
	Common::FSNode node(nodePath);
	if (!node.exists() || !node.isDirectory())
		return false;

	Common::String lowerPath(path);
	lowerPath.toLowercase();

	DirEntry *found = nullptr;

	for (Common::List<DirEntry>::iterator it = _customDirectories.begin(); it != _customDirectories.end(); ++it) {
		Common::String entryPath(it->path);
		entryPath.toLowercase();
		if (pooledStringEquals(entryPath, lowerPath)) {
			found = &*it;
			break;
		}
	}

	if (!found) {
		for (Common::List<DirEntry>::iterator it = _defaultDirectories.begin(); it != _defaultDirectories.end(); ++it) {
			Common::String entryPath(it->path);
			entryPath.toLowercase();
			if (pooledStringEquals(entryPath, lowerPath)) {
				found = &*it;
				break;
			}
		}
	}

	if (found) {
		if (recurse > found->recurse)
			found->recurse = recurse;

		if (kind > found->kind)
			found->kind = kind;

		return true;
	}

	DirEntry entry;
	entry.path = path;
	entry.recurse = recurse;
	entry.kind = kind;

	if (prepend) {
		directories->push_front(entry);
		_pendingDirectories.push_front(entry);
	} else {
		directories->push_back(entry);
	}

	return true;
}

void PathFileMgr::reset() {
	_pendingDirectories.clear();

	for (Common::List<DirEntry>::iterator it = _customDirectories.begin(); it != _customDirectories.end(); ++it)
		_pendingDirectories.push_back(*it);

	for (Common::List<DirEntry>::iterator it = _defaultDirectories.begin(); it != _defaultDirectories.end(); ++it)
		_pendingDirectories.push_back(*it);

	_indexedPaths.clear();
	_overridePaths.clear();
	_directPaths.clear();
	_fileIndex.clear();
	_directoryListings.clear();
}

void PathFileMgr::clear() {
	_defaultDirectories.clear();
	_customDirectories.clear();
	_pendingDirectories.clear();
	_fileIndex.clear();
	_indexedPaths.clear();
	_overridePaths.clear();
	_directPaths.clear();
	_directoryListings.clear();
}

void PathFileMgr::indexAll() {
	while (!_pendingDirectories.empty())
		indexNextDirectory();
}

bool PathFileMgr::findFile(const char *name, int mode, int *handle, char *path, int32 pathSize) {
	bool hasSeparator = false;

	for (const char *p = name; *p; p++) {
		if (*p == '/' || *p == ':' || *p == '\\') {
			hasSeparator = true;
			break;
		}
	}

	if (handle && mode >= 2 && mode <= 3) {
		GSimpleFileMgr::open(handle, name, mode);
		return *handle != 0;
	}

	if (hasSeparator)
		return tryPath(Common::String(name), handle, path, pathSize);

	bool skipIndex = false;

	if (*name == '#') {
		name++;
		skipIndex = true;
	}

	Common::String lowerName(name);
	lowerName.toLowercase();

	for (PathSet::iterator it = _overridePaths.begin(); it != _overridePaths.end(); ++it) {
		if (tryPath(it->first + "/" + lowerName, handle, path, pathSize))
			return true;
	}

	Common::StableMap<Common::String, Common::String>::iterator indexed = _fileIndex.end();

	if (!skipIndex)
		indexed = _fileIndex.find(lowerName);

	if (indexed == _fileIndex.end()) {
		for (PathSet::iterator it = _directPaths.begin(); it != _directPaths.end(); ++it) {
			if (tryPath(it->first + "/" + lowerName, handle, path, pathSize)) {
				_fileIndex[lowerName] = it->first;
				return true;
			}
		}

		while (!_pendingDirectories.empty()) {
			Common::String front = _pendingDirectories.front().path;
			if (tryPath(front + "/" + lowerName, handle, path, pathSize)) {
				Common::String frontPath = getFrontPath();
				_fileIndex[lowerName] = frontPath;
				return true;
			}

			indexNextDirectory();
		}

		return false;
	}

	bool found = tryPath(indexed->second + "/" + lowerName, handle, path, pathSize);
	if (!found && !isFilePresent(lowerName))
		_fileIndex.erase(indexed);

	return found;
}

bool PathFileMgr::tryPath(const Common::String &requestedPath, int *handle, char *outPath, int32 outPathSize) {
	Common::String path = resolveCase(requestedPath, &_directoryListings);

	if (handle) {
		GSimpleFileMgr::open(handle, path.c_str(), 1);
		return *handle != 0;
	}

	bool present = isFilePresent(path);

	if (!outPath) {
		warning("PathFileMgr::tryPath(): no output buffer");
		return present;
	}

	if (present)
		Gk3Engine::copyStringToBuffer(outPath, path, outPathSize);
	else
		*outPath = 0;

	return present;
}

void PathFileMgr::indexNextDirectory() {
	if (_pendingDirectories.empty()) {
		warning("PathFileMgr::indexNextDirectory(): no directory is pending");
		return;
	}

	DirEntry entry = _pendingDirectories.front();
	Common::String path = getFrontPath();
	_pendingDirectories.pop_front();
	Common::List<DirEntry>::iterator where = _pendingDirectories.begin();

	if (entry.kind != 0) {
		if (!entry.recurse)
			return;
	} else {
		debug(1, "indexing directory '%s'", path.c_str());
	}

	int childRecurse = entry.recurse;
	if (childRecurse == 1)
		childRecurse = 0;

	const Common::Path directoryPath(path);
	Common::FSNode directory(directoryPath);
	Common::FSList children;
	if (!directory.getChildren(children, Common::FSNode::kListAll, true))
		return;

	Common::sort(children.begin(), children.end());

	for (uint i = 0; i < children.size(); i++) {
		Common::String childName = children[i].getName();
		Common::String lowerName(childName);
		lowerName.toLowercase();

		if (children[i].isDirectory()) {
			if (entry.recurse) {
				DirEntry subdirectory;
				subdirectory.path = path + "/" + childName;
				subdirectory.recurse = childRecurse;
				subdirectory.kind = entry.kind;
				_pendingDirectories.insert(where, subdirectory);
				debug(1, "add subdirectory '%s' (%s)", subdirectory.path.c_str(), getPathKindName(subdirectory.kind));
			}
		} else if (entry.kind == 0) {
			if (_fileIndex.find(lowerName) == _fileIndex.end())
				_fileIndex[lowerName] = path;
		}
	}
}

Common::String PathFileMgr::getFrontPath() {
	if (_pendingDirectories.empty()) {
		warning("PathFileMgr::getFrontPath(): no directory is pending");
		return Common::String();
	}

	const DirEntry &front = _pendingDirectories.front();
	PathSet *paths = nullptr;

	if (front.kind == 0)
		paths = &_indexedPaths;
	else if (front.kind == 1)
		paths = &_directPaths;
	else if (front.kind == 2)
		paths = &_overridePaths;

	if (paths)
		(*paths)[front.path] = true;
	else
		warning("PathFileMgr::getFrontPath(): unknown path kind %d", front.kind);

	return front.path;
}

void PathFileMgr::dumpIndex(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (Common::StableMap<Common::String, Common::String>::iterator it = _fileIndex.begin(); it != _fileIndex.end(); ++it)
		scope.print("%s\\%s (%d\\%d)\n", it->second.c_str(), it->first.c_str(), (int)it->second.size(), (int)it->first.size());
}

void PathFileMgr::dumpPaths(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	scope.print("Override paths:\n");
	scope.indent();
	reportPathSet(_overridePaths, &scope);
	scope.unindent();
	scope.print("Direct paths:\n");
	scope.indent();
	reportPathSet(_directPaths, &scope);
	scope.unindent();
	scope.print("Indexed paths:\n");
	scope.indent();
	reportPathSet(_indexedPaths, &scope);
	scope.unindent();
}

void PathFileMgr::dumpIndexNonEmpty(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	for (Common::StableMap<Common::String, Common::String>::iterator it = _fileIndex.begin(); it != _fileIndex.end(); ++it) {
		if (it->first.size() > 0)
			scope.print("%s\\%s (%d\\%d)\n", it->second.c_str(), it->first.c_str(), (int)it->second.size(), (int)it->first.size());
	}
}

void PathFileMgr::reportPathSet(const PathSet &paths, ReportScope *scope) {
	for (PathSet::const_iterator it = paths.begin(); it != paths.end(); ++it) {
		if (it->first.size() > 0)
			scope->print("%s (%d)\n", it->first.c_str(), (int)it->first.size());
	}
}

} // End of namespace Gk3
