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

#ifndef GK3_INTERFACE_CURSOR_MGR_H
#define GK3_INTERFACE_CURSOR_MGR_H

#include "gk3/base/ptr_array.h"

namespace Gk3 {

class ClassInfo;
class CursorSpec;
class Persist;

class CursorSpecArray : public PtrArray {
public:
	CursorSpecArray();
	~CursorSpecArray() override;

	void deleteItem(void *item) override;
};

class CursorMgr {
public:
	static const char *const sPointSpecName;
	static const char *const sWaitSpecName;

	CursorMgr();
	explicit CursorMgr(int dynamicCtor);
	virtual ~CursorMgr();

	void setAutoDeleteSpecs();
	CursorSpec *getSpec(const char *name, int addRef);

	void serializeFields(Persist *persist, int version);
	static void serializeFieldsCallback(CursorMgr *object, Persist *persist, int version);
	static CursorMgr *createInstance();
	static void *operator new(size_t size);
	static ClassInfo *initClassInfo();

private:
	CursorSpecArray _cursorSpecs;
};

} // End of namespace Gk3

#endif // GK3_INTERFACE_CURSOR_MGR_H
