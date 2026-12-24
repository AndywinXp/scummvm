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

#ifndef GK3_SIDNEY_SIDNEY_FILE_H
#define GK3_SIDNEY_SIDNEY_FILE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/game/std_deque.h"

namespace Gk3 {

class ClassInfo;
class Persist;

class SidneyFile {
public:
	SidneyFile();
	explicit SidneyFile(int type);
	explicit SidneyFile(void *dynamicCtor);
	virtual ~SidneyFile();

	SidneyFile *findFileByName(const char *name);
	SidneyFile *findFileById(int id);
	void addChild(SidneyFile *child);
	void setFileName(const Common::String &name);
	void setFileType(int type);

	int getFileType() const { return _fileType; }
	Common::String getFileName() const { return _fileName; }
	uint32 getChildCount() const { return _childList.size(); }
	SidneyFile *getChild(uint32 index) const { return _childList[index]; }

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(SidneyFile *object, Persist *persist, int version);
	static SidneyFile *createInstance();
	static ClassInfo *initClassInfo();
	static void *operator new(size_t size);
	static void operator delete(void *block);

protected:
	int _fileType;
	Common::String _fileName;
	StdDeque<SidneyFile *> _childList;
};

} // End of namespace Gk3

#endif // GK3_SIDNEY_SIDNEY_FILE_H
