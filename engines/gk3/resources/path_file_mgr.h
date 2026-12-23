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

#ifndef GK3_RESOURCES_PATH_FILE_MGR_H
#define GK3_RESOURCES_PATH_FILE_MGR_H

#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/list.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/resources/g_simple_file_mgr.h"

namespace Gk3 {

class ReportScope;

class PathFileMgr : public GSimpleFileMgr {
public:
	struct DirEntry {
		Common::String path;
		int recurse;
		int kind;

		DirEntry() : recurse(0), kind(0) {}
	};

	typedef Common::HashMap<Common::String, Common::String> FoldedNames;
	typedef Common::HashMap<Common::String, FoldedNames> DirectoryListings;

	PathFileMgr();
	~PathFileMgr() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);

	int *open(int *handle, const char *name, int mode) override;
	int close(int handle) override;
	int32 read(int handle, void *buffer, int32 size, int32 count) override;
	int32 write(int handle, const void *buffer, int32 size, int32 count) override;
	int32 readLine(int handle, char *buffer, int32 maxCount) override;
	int *createView(int *viewHandle, int fileHandle, int32 offset, int32 size) override;
	int closeView(int viewHandle) override;
	void *getViewPointer(int viewHandle, int32 *size) override;
	bool findResourcePath(const char *name, char *buffer, int32 size) override;
	const char *getClassName() const override;

	Common::String addDefaultPaths(const Common::String &paths);
	Common::String addCustomPaths(const Common::String &paths);
	Common::String prependCustomPaths(const Common::String &paths);
	Common::String addPaths(Common::List<DirEntry> *directories, const Common::String &paths, bool prepend);
	bool addDirectory(Common::List<DirEntry> *directories, const Common::String &path, int recurse, int kind, bool prepend);
	void reset();
	void clear();
	void indexAll();
	bool findFile(const char *name, int mode, int *handle, char *path, int32 pathSize);
	bool tryPath(const Common::String &path, int *handle, char *outPath, int32 outPathSize);
	void indexNextDirectory();
	Common::String getFrontPath();
	void dumpIndex(const ReportScope *parent);
	void dumpPaths(const ReportScope *parent);
	void dumpIndexNonEmpty(const ReportScope *parent);

	static Common::String resolveCase(const Common::String &path, DirectoryListings *listings);
	static bool pooledStringEquals(const Common::String &pooledString, const Common::String &text);
	static const char *getPathKindName(int kind);

private:
	typedef Common::StableMap<Common::String, bool> PathSet;

	static bool isFilePresent(const Common::String &path);
	static bool isNodePresent(const Common::String &path);
	static void listDirectory(const Common::String &directory, FoldedNames *names);
	static void reportPathSet(const PathSet &paths, ReportScope *scope);

	Common::List<DirEntry> _defaultDirectories;
	Common::List<DirEntry> _customDirectories;
	Common::List<DirEntry> _pendingDirectories;
	PathSet _overridePaths;
	PathSet _directPaths;
	PathSet _indexedPaths;
	Common::StableMap<Common::String, Common::String> _fileIndex;
	DirectoryListings _directoryListings;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_PATH_FILE_MGR_H
