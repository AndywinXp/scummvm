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

#ifndef GK3_RESOURCES_FILE_MGRS_H
#define GK3_RESOURCES_FILE_MGRS_H

#include "common/array.h"
#include "common/hash-str.h"
#include "common/hashmap.h"
#include "common/list.h"
#include "common/ptr.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

namespace Gk3 {

class ClassInfo;
class Persist;
class ReportScope;

class GFileMgr {
public:
	GFileMgr();
	virtual ~GFileMgr();

	static ClassInfo *initClassInfo();

	virtual int *open(int *handle, const char *name, int mode) = 0;
	virtual int closeView(int viewHandle) = 0;
	virtual int close(int handle) = 0;
	virtual int32 read(int handle, void *buffer, int32 size, int32 count) = 0;
	virtual int32 write(int handle, const void *buffer, int32 size, int32 count) = 0;
	virtual int32 readLine(int handle, char *buffer, int32 maxCount) = 0;
	virtual int seek(int handle, int32 offset, int whence) = 0;
	virtual int32 tell(int handle) = 0;
	virtual int32 getViewSize(int viewHandle) = 0;
	virtual int32 getFileSize(int handle);
	virtual int rewind(int handle);
	virtual int *createView(int *viewHandle, int fileHandle, int32 offset, int32 size) = 0;
	virtual void *getViewPointer(int viewHandle, int32 *size) = 0;
	virtual int touchViewPages(int viewHandle, int32 offset, int32 size) = 0;
	virtual int addViewRef(int viewHandle) = 0;
	virtual int releaseViewRef(int viewHandle) = 0;
	virtual int getViewRefCount(int viewHandle) = 0;
	virtual bool findResourcePath(const char *name, char *buffer, int32 size) = 0;
	virtual bool fileExists(const char *name);
	virtual bool resourceExists(const char *name);
	virtual void dump() = 0;
	virtual const char *getClassName() const;
};

class FileMgr : public GFileMgr {
public:
	FileMgr();
	~FileMgr() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

	int *open(int *handle, const char *name, int mode) override;
	int closeView(int viewHandle) override;
	int close(int handle) override;
	int32 read(int handle, void *buffer, int32 size, int32 count) override;
	int32 write(int handle, const void *buffer, int32 size, int32 count) override;
	int32 readLine(int handle, char *buffer, int32 maxCount) override;
	int seek(int handle, int32 offset, int whence) override;
	int32 tell(int handle) override;
	int32 getViewSize(int viewHandle) override;
	int32 getFileSize(int handle) override;
	int *createView(int *viewHandle, int fileHandle, int32 offset, int32 size) override;
	void *getViewPointer(int viewHandle, int32 *size) override;
	int touchViewPages(int viewHandle, int32 offset, int32 size) override;
	int addViewRef(int viewHandle) override;
	int releaseViewRef(int viewHandle) override;
	int getViewRefCount(int viewHandle) override;
	bool findResourcePath(const char *name, char *buffer, int32 size) override;
	bool fileExists(const char *name) override;
	bool resourceExists(const char *name) override;
	void dump() override;
	const char *getClassName() const override;

	void insertManager(int index, GFileMgr *manager);
	void appendManager(GFileMgr *manager);

private:
	struct Slot {
		int managerIndex = 0;
		int managerHandle = 0;
	};

	bool isFileHandleValid(uint handle) const;
	bool isViewHandleValid(uint handle) const;

	Common::Array<GFileMgr *> _managers;
	Common::Array<Slot> _fileSlots;
	Common::Array<Slot> _viewSlots;
};

class GSimpleFileMgr : public GFileMgr {
public:
	GSimpleFileMgr();
	explicit GSimpleFileMgr(int dynamicCtor);
	~GSimpleFileMgr() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);
	static GSimpleFileMgr *createInstance();
	static void serializeFieldsCallback(GSimpleFileMgr *object, Persist *persist, int version);
	void serializeFields(Persist *persist, int version);

	int *open(int *handle, const char *name, int mode) override;
	int closeView(int viewHandle) override;
	int close(int handle) override;
	int32 read(int handle, void *buffer, int32 size, int32 count) override;
	int32 write(int handle, const void *buffer, int32 size, int32 count) override;
	int32 readLine(int handle, char *buffer, int32 maxCount) override;
	int seek(int handle, int32 offset, int whence) override;
	int32 tell(int handle) override;
	int32 getViewSize(int viewHandle) override;
	int32 getFileSize(int handle) override;
	int *createView(int *viewHandle, int fileHandle, int32 offset, int32 size) override;
	void *getViewPointer(int viewHandle, int32 *size) override;
	int touchViewPages(int viewHandle, int32 offset, int32 size) override;
	int addViewRef(int viewHandle) override;
	int releaseViewRef(int viewHandle) override;
	int getViewRefCount(int viewHandle) override;
	bool findResourcePath(const char *name, char *buffer, int32 size) override;
	void dump() override;
	const char *getClassName() const override;

	void setCopyToMemory(bool copyToMemory) { _copyToMemory = copyToMemory; }

private:
	typedef Common::SharedPtr<Common::Array<byte> > FileData;

	struct FileRecord {
		uint16 serial;
		bool readable;
		bool writable;
		bool inMemory;
		bool dirty;
		FileData data;
		Common::String name;
		int32 size;
		int32 position;

		FileRecord() : serial(0), readable(false), writable(false), inMemory(false), dirty(false), size(0), position(0) {}
	};

	struct ViewRecord {
		uint16 serial;
		const byte *data;
		int32 size;
		int refCount;
		int fileHandle;
		FileData keepAlive;

		ViewRecord() : serial(0), data(nullptr), size(0), refCount(0), fileHandle(0) {}
	};

	bool isFileHandleValid(int handle) const;
	bool isViewHandleValid(int handle) const;
	bool loadFile(const char *name, Common::Array<byte> *data) const;
	bool flushFile(const FileRecord &record) const;
	void growFileTable();
	void growViewTable();

	bool _copyToMemory;
	Common::Array<FileRecord> _files;
	Common::Array<ViewRecord> _views;
};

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
	static void operator delete(void *block);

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

#endif // GK3_RESOURCES_FILE_MGRS_H
