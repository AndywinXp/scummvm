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

#ifndef GK3_RESOURCES_G_FILE_MGR_H
#define GK3_RESOURCES_G_FILE_MGR_H

#include "common/scummsys.h"

namespace Gk3 {

class ClassInfo;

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

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_FILE_MGR_H
