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

#ifndef GK3_HOST_FILE_SYSTEM_TRACKER_H
#define GK3_HOST_FILE_SYSTEM_TRACKER_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

namespace Gk3 {

class ReportScope;

struct TrackedView {
	uint32 offset;
	uint32 size;
	int32 refCount;
};

struct TrackedMapping {
	uint32 maxSize;
	Common::StableMap<void *, TrackedView> views;
};

struct TrackedFile {
	Common::String name;
	Common::StableMap<void *, TrackedMapping> mappings;
};

class FileSystemTracker {
public:
	static FileSystemTracker *getInstance();
	static void clearInstance();
	static void releaseIfIdle();

	FileSystemTracker();
	~FileSystemTracker();

	void trackCreateFile(void *handle, const char *name, int access, int share, int security, int disposition, int flags, int templateFile);
	void trackCloseFile(void *handle);
	void trackCreateFileMapping(void *mapping, void *file, int security, int protect, uint32 sizeHigh, uint32 sizeLow, const char *name);
	void trackCloseMapping(void *mapping);
	void trackMapViewOfFile(void *address, void *mapping, int access, uint32 offsetHigh, uint32 offsetLow, uint32 bytes);
	void trackUnmapViewOfFile(void *address);

	void dump(const ReportScope *parent);

	bool findFile(void *handle, TrackedFile **found);
	bool findMapping(void *mapping, void **file);
	bool findView(void *address, void **mapping);

private:
	static FileSystemTracker *_instance;

	TrackedMapping *findMappingInFile(TrackedFile *file, void *mapping);
	TrackedView *findViewInMapping(TrackedMapping *mapping, void *address);

	Common::StableMap<void *, TrackedFile> _files;
	Common::StableMap<void *, void *> _mappingToFile;
	Common::StableMap<void *, void *> _viewToMapping;
	bool _dumped;
};

} // End of namespace Gk3

#endif // GK3_HOST_FILE_SYSTEM_TRACKER_H
