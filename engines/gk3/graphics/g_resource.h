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

#ifndef GK3_GRAPHICS_G_RESOURCE_H
#define GK3_GRAPHICS_G_RESOURCE_H

#include "common/scummsys.h"
#include "common/str.h"

#include "gk3/base/ptr_array.h"

namespace Gk3 {

class Persist;

class GResource {
public:
	explicit GResource(const char *name);
	GResource(GResource *source, const char *name);
	GResource(void *unused, const char *name);
	virtual ~GResource();

	static void *operator new(size_t size);
	static void operator delete(void *block);

	virtual int load();
	virtual int unload();
	virtual int lock();
	virtual int unlock();
	virtual int unlockAll();
	virtual bool isLocked();
	virtual void serializeFields(Persist *persist);
	virtual void postLoad(Persist *persist);
	virtual const char *getTypeName() = 0;
	virtual Common::String describe();

	char *init(const char *name);
	void touch();
	void transferLocks(GResource *from, GResource *to);

	static void copyResourceName(char *destination, uint8 *length, const char *name);

	uint16 getSerial() const { return _serial; }
	bool isLoaded() const { return _loaded != 0; }
	const char *getName() const { return _name; }
	uint8 getNameLength() const { return _nameLength; }
	int getLockCount() const { return _lockCount; }
	uint32 getLastUseFrame() const { return _lastUseFrame; }

protected:
	uint16 _serial;
	uint16 _loaded;
	char _name[31];
	uint8 _nameLength;
	int _lockCount;
	uint32 _lastUseFrame;

private:
	static uint16 _nextSerial;
};

class ResourceArray : public PtrArray {
public:
	explicit ResourceArray(int32 growStep);
	~ResourceArray() override;

	void deleteItem(void *item) override;
};

class GResourceTable : public ResourceArray {
public:
	explicit GResourceTable(int32 growStep);

	GResource *findByName(const char *name, int32 *index);
	void destroy(GResource *resource);
};

} // End of namespace Gk3

#endif // GK3_GRAPHICS_G_RESOURCE_H
