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

#include "common/debug.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/graphics/g_resource.h"
#include "gk3/persist/persist.h"

namespace Gk3 {

static const uint32 kEngineFlagResources = 0x40000;
static const uint32 kEngineFlagTrackLocks = 0x4000000;

GResource::GResource(const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	init(name);
}

GResource::GResource(GResource *source, const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	if (!name)
		name = source->_name;

	init(name);
	source->lock();
	_loaded = 1;
	source->unlock();
}

GResource::GResource(void *unused, const char *name) : _loaded(0), _lockCount(0), _lastUseFrame(0) {
	uint16 &nextSerial = g_engine->getResourceSerialCounter();

	_serial = nextSerial++;

	if (!nextSerial)
		nextSerial = 1;

	init(name);
}

GResource::~GResource() {
	_serial = 0;
}

void *GResource::operator new(size_t size) {
	return Gk3Engine::allocateCounted(size);
}

void GResource::operator delete(void *block) {
	Gk3Engine::freeCounted(block);
}

char *GResource::init(const char *name) {
	_lockCount = 0;
	_loaded = 0;
	_lastUseFrame = g_engine->getFrameCounter();
	copyResourceName(_name, &_nameLength, name);
	return _name;
}

void GResource::copyResourceName(char *destination, uint8 *length, const char *name) {
	int32 nameLength = strlen(name);

	if (nameLength >= 31) {
		warning("GResource::copyResourceName(): Name %s is too long (%d chars) - must be %d chars or less", name, nameLength, 30);
		nameLength = 30;
	}

	*length = (uint8)nameLength;

	for (int32 i = 0; i < nameLength; i++) {
		char letter = name[i];

		if (letter >= 'a' && letter <= 'z')
			letter -= 'a' - 'A';

		destination[i] = letter;
	}

	destination[nameLength] = 0;
	destination[30] = 0;
}

void GResource::touch() {
	if (!_loaded)
		load();

	_lastUseFrame = g_engine->getFrameCounter();
}

int GResource::load() {
	_loaded = 1;
	_lastUseFrame = g_engine->getFrameCounter();

	if ((g_engine->getEngineFlags() & kEngineFlagResources) != 0)
		debug("GEngine: Loading %s '%s'", getTypeName(), _name);

	return 0;
}

int GResource::unload() {
	if (!_lockCount && _loaded) {
		_loaded = 0;

		if ((g_engine->getEngineFlags() & kEngineFlagResources) != 0)
			debug("GEngine: Unloading %s '%s'", getTypeName(), _name);
	}

	return _lockCount;
}

int GResource::lock() {
	if (!_loaded)
		load();

	_lastUseFrame = g_engine->getFrameCounter();

	if ((g_engine->getEngineFlags() & kEngineFlagTrackLocks) != 0)
		debug("GEngine: Locking %s '%s' (now %d)", getTypeName(), _name, _lockCount + 1);

	_lockCount++;
	return _lockCount;
}

int GResource::unlock() {
	if ((g_engine->getEngineFlags() & kEngineFlagTrackLocks) != 0)
		debug("GEngine: Unlocking %s '%s' (now %d)", getTypeName(), _name, _lockCount - 1);

	if (_lockCount <= 0)
		return 0;

	_lockCount--;
	return _lockCount;
}

int GResource::unlockAll() {
	while (_lockCount > 0)
		unlock();

	return _lockCount;
}

bool GResource::isLocked() {
	return _lockCount > 0;
}

void GResource::serializeFields(Persist *persist) {
	const int32 defaultZeroInt = 0;
	const uint32 defaultZeroUnsigned = 0;

	if (persist->isSaving()) {
		Persist::persistValue(persist, "m_LockCount", &_lockCount, &defaultZeroInt);
	} else {
		int32 lockCount;

		Persist::persistValue(persist, "m_LockCount", &lockCount, &defaultZeroInt);

		if (lockCount > 0)
			load();

		_lockCount = lockCount;
	}

	Persist::persistValue(persist, "m_LastUseFrame", &_lastUseFrame, &defaultZeroUnsigned);
}

void GResource::postLoad(Persist *persist) {
}

Common::String GResource::describe() {
	return Common::String::format("%-20s: %s", getTypeName(), _name);
}

void GResource::transferLocks(GResource *from, GResource *to) {
	if (from == to)
		return;

	int count = _lockCount;

	if (from && count) {
		for (int i = 0; i < count; i++)
			from->unlock();
	}

	if (to && count) {
		for (int i = 0; i < count; i++)
			to->lock();
	}
}

ResourceArray::ResourceArray(int32 growStep) : PtrArray(growStep) {
}

ResourceArray::~ResourceArray() {
	if (getOwnsItems())
		deleteAll();
}

void ResourceArray::deleteItem(void *item) {
	if (item)
		delete (GResource *)item;
}

GResourceTable::GResourceTable(int32 growStep) : ResourceArray(growStep) {
}

GResource *GResourceTable::findByName(const char *name, int32 *index) {
	if (index)
		*index = -1;

	if (!name)
		return nullptr;

	char buffer[31];
	uint8 length;

	GResource::copyResourceName(buffer, &length, name);

	int32 count = getCount();

	for (int32 i = 0; i < count; i++) {
		GResource *resource = (GResource *)*elementAt(i);

		if (!resource) {
			if (index && *index == -1)
				*index = i;

			continue;
		}

		if (resource->getNameLength() == length && !memcmp(resource->getName(), buffer, length)) {
			if (index)
				*index = i;

			return resource;
		}
	}

	return nullptr;
}

void GResourceTable::destroy(GResource *resource) {
	int32 index = indexOf(resource);

	if (index < 0) {
		warning("GResourceTable::destroy(): the resource is not in the table");
		return;
	}

	GResource *stored = (GResource *)*elementAt(index);

	if (stored)
		delete stored;

	setAtGrow(index, nullptr);
}

} // End of namespace Gk3
