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

#include "common/file.h"
#include "common/fs.h"
#include "common/path.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/resources/g_simple_file_mgr.h"
#include "gk3/resources/memory_span.h"

namespace Gk3 {

GSimpleFileMgr::GSimpleFileMgr() {
}

GSimpleFileMgr::~GSimpleFileMgr() {
	for (uint i = 0; i < _files.size(); i++) {
		if (_files[i].serial)
			close((int)(((uint32)_files[i].serial << 16) | i));
	}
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

} // End of namespace Gk3
