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

#ifndef GK3_RESOURCES_G_SIMPLE_FILE_MGR_H
#define GK3_RESOURCES_G_SIMPLE_FILE_MGR_H

#include "common/array.h"
#include "common/ptr.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/resources/g_file_mgr.h"

namespace Gk3 {

class Persist;

class GSimpleFileMgr : public GFileMgr {
public:
	GSimpleFileMgr();
	explicit GSimpleFileMgr(int dynamicCtor);
	~GSimpleFileMgr() override;

	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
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

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_SIMPLE_FILE_MGR_H
