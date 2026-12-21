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

#ifndef GK3_RESOURCES_FILE_MGR_H
#define GK3_RESOURCES_FILE_MGR_H

#include "common/array.h"
#include "common/scummsys.h"

#include "gk3/resources/g_file_mgr.h"

namespace Gk3 {

class FileMgr : public GFileMgr {
public:
	FileMgr();
	~FileMgr() override;

	int *open(int *handle, const char *name, int mode) override;
	int closeView(int viewHandle) override;
	int close(int handle) override;
	int read(int handle, void *buffer, int size, int count) override;
	int write(int handle, const void *buffer, int size, int count) override;
	int readLine(int handle, char *buffer, int maxCount) override;
	int seek(int handle, int offset, int whence) override;
	int tell(int handle) override;
	int getViewSize(int viewHandle) override;
	int getFileSize(int handle) override;
	int *createView(int *viewHandle, int fileHandle, int offset, int size) override;
	void *getViewPointer(int viewHandle, int *size) override;
	int touchViewPages(int viewHandle, int offset, int size) override;
	int addViewRef(int viewHandle) override;
	int releaseViewRef(int viewHandle) override;
	int getViewRefCount(int viewHandle) override;
	bool findResourcePath(const char *name, char *buffer, int size) override;
	bool fileExists(const char *name) override;
	bool resourceExists(const char *name) override;

	void insertManager(int index, GFileMgr *manager);
	void appendManager(GFileMgr *manager);

private:
	struct Slot {
		int managerIndex;
		int managerHandle;
	};

	bool isFileHandleValid(uint handle) const;
	bool isViewHandleValid(uint handle) const;

	Common::Array<GFileMgr *> _managers;
	Common::Array<Slot> _fileSlots;
	Common::Array<Slot> _viewSlots;
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_FILE_MGR_H
