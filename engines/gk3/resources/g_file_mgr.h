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

class GFileMgr {
public:
	virtual ~GFileMgr();

	virtual int *open(int *handle, const char *name, int mode) = 0;
	virtual int closeView(int viewHandle) = 0;
	virtual int close(int handle) = 0;
	virtual int read(int handle, void *buffer, int size, int count) = 0;
	virtual int write(int handle, const void *buffer, int size, int count) = 0;
	virtual int readLine(int handle, char *buffer, int maxCount) = 0;
	virtual int seek(int handle, int offset, int whence) = 0;
	virtual int tell(int handle) = 0;
	virtual int getViewSize(int viewHandle) = 0;
	virtual int getFileSize(int handle);
	virtual int rewind(int handle);
	virtual int *createView(int *viewHandle, int fileHandle, int offset, int size) = 0;
	virtual void *getViewPointer(int viewHandle, int *size) = 0;
	virtual int touchViewPages(int viewHandle, int offset, int size) = 0;
	virtual int addViewRef(int viewHandle) = 0;
	virtual int releaseViewRef(int viewHandle) = 0;
	virtual int getViewRefCount(int viewHandle) = 0;
	virtual bool findResourcePath(const char *name, char *buffer, int size) = 0;
	virtual bool fileExists(const char *name);
	virtual bool resourceExists(const char *name);
};

} // End of namespace Gk3

#endif // GK3_RESOURCES_G_FILE_MGR_H
