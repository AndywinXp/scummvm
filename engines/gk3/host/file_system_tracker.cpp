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

#include "common/array.h"

#include "gk3/gk3.h"
#include "gk3/dev/report_system.h"
#include "gk3/host/file_system_tracker.h"

namespace Gk3 {

static void *const kPageFileHandle = (void *)-1;

void FileSystemTracker::clearInstance() {
	g_engine->setFileSystemTracker(nullptr);
}

FileSystemTracker::FileSystemTracker() {
	_dumped = false;
}

FileSystemTracker::~FileSystemTracker() {
	if (!_dumped)
		dump(nullptr);
}

FileSystemTracker *FileSystemTracker::getInstance() {
	if (!g_engine->getFileSystemTracker())
		g_engine->setFileSystemTracker(new FileSystemTracker());

	return g_engine->getFileSystemTracker();
}

void FileSystemTracker::releaseIfIdle() {
	FileSystemTracker *tracker = g_engine->getFileSystemTracker();

	if (tracker && tracker->_files.empty()) {
		tracker->_dumped = true;
		delete tracker;
		g_engine->setFileSystemTracker(nullptr);
	}
}

void FileSystemTracker::trackCreateFile(void *handle, const char *name, int access, int share, int security, int disposition, int flags, int templateFile) {
	if (handle != kPageFileHandle) {
		if (!name)
			name = "";

		_files[handle].name = name;
	}
}

void FileSystemTracker::trackCloseFile(void *handle) {
	TrackedFile *file;
	if (!findFile(handle, &file))
		return;

	Common::Array<void *> mappings;

	for (Common::StableMap<void *, TrackedMapping>::iterator it = file->mappings.begin(); it != file->mappings.end(); ++it)
		mappings.push_back(it->first);

	for (uint32 i = 0; i < mappings.size(); i++)
		trackCloseMapping(mappings[i]);

	_files.erase(handle);
}

void FileSystemTracker::trackCreateFileMapping(void *mapping, void *file, int security, int protect, uint32 sizeHigh, uint32 sizeLow, const char *name) {
	if (!mapping)
		return;

	if (file == kPageFileHandle)
		_files[file];

	TrackedFile *tracked;
	if (findFile(file, &tracked))
		tracked->mappings[mapping].maxSize = sizeLow;

	_mappingToFile[mapping] = file;
}

void FileSystemTracker::trackCloseMapping(void *mapping) {
	void *fileHandle;
	if (!findMapping(mapping, &fileHandle))
		return;

	TrackedFile *file;
	if (findFile(fileHandle, &file)) {
		TrackedMapping *tracked = findMappingInFile(file, mapping);
		if (tracked) {
			Common::Array<void *> views;

			for (Common::StableMap<void *, TrackedView>::iterator it = tracked->views.begin(); it != tracked->views.end(); ++it)
				views.push_back(it->first);

			for (uint32 i = 0; i < views.size(); i++)
				trackUnmapViewOfFile(views[i]);

			file->mappings.erase(mapping);
			if (fileHandle == kPageFileHandle && file->mappings.empty())
				_files.erase(fileHandle);
		}
	}

	_mappingToFile.erase(mapping);
}

void FileSystemTracker::trackMapViewOfFile(void *address, void *mapping, int access, uint32 offsetHigh, uint32 offsetLow, uint32 bytes) {
	if (!address)
		return;

	void *fileHandle;
	TrackedFile *file;
	if (findMapping(mapping, &fileHandle) && findFile(fileHandle, &file)) {
		TrackedMapping *tracked = findMappingInFile(file, mapping);
		if (tracked) {
			TrackedView *view = findViewInMapping(tracked, address);
			if (view) {
				if (view->size < bytes)
					view->size = bytes;

				view->refCount++;
			} else {
				TrackedView &created = tracked->views[address];
				created.offset = offsetLow;
				created.size = bytes;
				created.refCount = 1;
			}
		}
	}

	_viewToMapping[address] = mapping;
}

void FileSystemTracker::trackUnmapViewOfFile(void *address) {
	void *mapping;
	if (!findView(address, &mapping))
		return;

	void *fileHandle;
	TrackedFile *file;
	TrackedMapping *tracked = nullptr;
	TrackedView *view = nullptr;

	if (findMapping(mapping, &fileHandle) && findFile(fileHandle, &file)) {
		tracked = findMappingInFile(file, mapping);
		if (tracked)
			view = findViewInMapping(tracked, address);
	}

	if (view) {
		view->refCount--;
		if (view->refCount != 0)
			return;

		tracked->views.erase(address);
	}

	_viewToMapping.erase(address);
}

void FileSystemTracker::dump(const ReportScope *parent) {
	ReportScope scope(__FILE__, __LINE__, 7, parent);

	if (_files.empty()) {
		scope.print("File system tracker: no files being tracked!\n");
		return;
	}

	scope.print("--- Dumping file system tracker --- \n\n");

	for (Common::StableMap<void *, TrackedFile>::iterator fileIt = _files.begin(); fileIt != _files.end(); ++fileIt) {
		const char *name = "<pagefile>";

		if (fileIt->first != kPageFileHandle)
			name = fileIt->second.name.c_str();

		scope.print("### File still open: H = 0x%08X '%s' (%d open maps)\n", (uint32)(uintptr)fileIt->first, name, (int)fileIt->second.mappings.size());

		for (Common::StableMap<void *, TrackedMapping>::iterator mappingIt = fileIt->second.mappings.begin(); mappingIt != fileIt->second.mappings.end(); ++mappingIt) {
			scope.print("  - Map still open: H = 0x%08X, MaxSize = %d (%d open views)\n", (uint32)(uintptr)mappingIt->first, (int32)mappingIt->second.maxSize, (int)mappingIt->second.views.size());

			for (Common::StableMap<void *, TrackedView>::iterator viewIt = mappingIt->second.views.begin(); viewIt != mappingIt->second.views.end(); ++viewIt)
				scope.print("    - View still open: Addr = 0x%08X, Offset = 0x%08X, Size = %d, RefCount = %d\n", (uint32)(uintptr)viewIt->first, viewIt->second.offset, (int32)viewIt->second.size, viewIt->second.refCount);
		}
	}

	scope.print("\n--- Done --- \n");
}

bool FileSystemTracker::findFile(void *handle, TrackedFile **found) {
	Common::StableMap<void *, TrackedFile>::iterator it = _files.find(handle);
	if (it == _files.end())
		return false;

	*found = &it->second;
	return true;
}

bool FileSystemTracker::findMapping(void *mapping, void **file) {
	Common::StableMap<void *, void *>::iterator it = _mappingToFile.find(mapping);
	if (it == _mappingToFile.end())
		return false;

	*file = it->second;
	return true;
}

bool FileSystemTracker::findView(void *address, void **mapping) {
	Common::StableMap<void *, void *>::iterator it = _viewToMapping.find(address);
	if (it == _viewToMapping.end())
		return false;

	*mapping = it->second;
	return true;
}

TrackedMapping *FileSystemTracker::findMappingInFile(TrackedFile *file, void *mapping) {
	Common::StableMap<void *, TrackedMapping>::iterator it = file->mappings.find(mapping);
	if (it == file->mappings.end())
		return nullptr;

	return &it->second;
}

TrackedView *FileSystemTracker::findViewInMapping(TrackedMapping *mapping, void *address) {
	Common::StableMap<void *, TrackedView>::iterator it = mapping->views.find(address);
	if (it == mapping->views.end())
		return nullptr;

	return &it->second;
}

} // End of namespace Gk3
