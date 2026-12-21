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

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/gk3.h"
#include "gk3/persist/class_info.h"

namespace Gk3 {

Common::String InstanceRecord::toString() const {
	if (kind == kInstanceKindTransient)
		return Common::String();

	return Gk3Engine::toString(classInfo->getSerial()) + ":" + Gk3Engine::toString(instanceSerial);
}

ClassInfo::ClassInfo(const char *name, int32 version, int32 instanceSize, int32 saveOrder, CreateInstanceFunction createInstance, PersistCallbackFunction persistCallback, PersistStaticsFunction persistStatics, int32 parentCount, ClassInfo **parents) {
	_name = name;
	_version = version;
	_instanceSize = instanceSize;
	_nativeSize = instanceSize;
	_saveOrder = saveOrder;
	_hierarchyCount = -1;
	_createInstance = createInstance;
	_persistCallback = persistCallback;
	_persistStatics = persistStatics;
	_serial = g_engine->_nextClassInfoSerial++;
	_next = nullptr;
	_nextInstanceSerial = 1;
	_instanceMap = new InstanceMap();
	_containedRecords = nullptr;
	_containedRecordCount = 0;

	if (parentCount > 3) {
		warning("ClassInfo::ClassInfo(): class '%s' has %d parents, only 3 are kept", name, parentCount);
		parentCount = 3;
	}

	if (parentCount > 0 && parents == nullptr) {
		warning("ClassInfo::ClassInfo(): class '%s' has no parent array", name);
		parentCount = 0;
	}

	int32 count = 0;
	while (count < parentCount) {
		_parents[count] = parents[count];
		count++;
	}

	while (count < 3) {
		_parents[count] = nullptr;
		count++;
	}

	if (g_engine->_firstClassInfo) {
		g_engine->_lastClassInfo->_next = this;
		g_engine->_lastClassInfo = this;
	} else {
		g_engine->_lastClassInfo = this;
		g_engine->_firstClassInfo = this;
	}

	g_engine->_classInfoCount++;
}

ClassInfo::~ClassInfo() {
	destroyInstanceMap();
}

void ClassInfo::destroyInstanceMap() {
	delete _instanceMap;
	_instanceMap = nullptr;
}

void ClassInfo::destroyAllInstanceMaps() {
	for (ClassInfo *info = g_engine->_firstClassInfo; info; info = info->_next)
		info->destroyInstanceMap();
}

void ClassInfo::destroyAll() {
	ClassInfo *info = g_engine->_firstClassInfo;

	while (info) {
		ClassInfo *next = info->_next;

		delete info;
		info = next;
	}

	g_engine->_firstClassInfo = nullptr;
	g_engine->_lastClassInfo = nullptr;
	g_engine->_classInfoCount = 0;
	g_engine->_nextClassInfoSerial = 1;
}

ClassInfo *ClassInfo::findByName(const char *name) {
	ClassInfo *info = g_engine->_firstClassInfo;

	while (info) {
		if (scumm_stricmp(info->_name, name) == 0)
			break;

		info = info->_next;
	}

	return info;
}

ClassInfo *ClassInfo::getFirst() {
	return g_engine->_firstClassInfo;
}

int32 ClassInfo::getClassCount() {
	return g_engine->_classInfoCount;
}

bool ClassInfo::isDerivedFrom(ClassInfo *other) {
	if (other == this)
		return true;

	for (int32 i = 0; i < 3 && _parents[i]; i++) {
		if (_parents[i]->isDerivedFrom(other))
			return true;
	}

	return false;
}

int32 ClassInfo::getHierarchyCount() {
	if (_hierarchyCount != -1)
		return _hierarchyCount;

	_hierarchyCount = 1;

	for (int32 i = 0; i < 3 && _parents[i]; i++)
		_hierarchyCount += _parents[i]->getHierarchyCount();

	return _hierarchyCount;
}

InstanceRecord *ClassInfo::registerInstance(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::registerInstance(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	InstanceRecord value;
	value.classInfo = nullptr;
	value.instanceSerial = 0;
	value.kind = kInstanceKindDefault;

	Common::Pair<InstanceMap::iterator, bool> result = _instanceMap->insert(InstanceMap::value_type(instance, value));
	InstanceRecord *record = &result.first->second;
	if (!record->classInfo) {
		record->classInfo = this;
		record->instanceSerial = _nextInstanceSerial++;
	}

	return record;
}

InstanceRecord *ClassInfo::registerHeapInstance(void *instance, int32 kind) {
	InstanceRecord *record = registerInstance(instance);
	if (!record)
		return nullptr;

	record->kind = kind;
	return record;
}

void ClassInfo::unregisterInstance(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::unregisterInstance(): the instance map of class '%s' was already destroyed", _name);
		return;
	}

	InstanceMap::iterator it = _instanceMap->find(instance);
	if (it != _instanceMap->end())
		_instanceMap->erase(it);
}

InstanceRecord *ClassInfo::findInstanceRecord(void *instance) {
	if (!_instanceMap) {
		warning("ClassInfo::findInstanceRecord(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	InstanceMap::iterator it = _instanceMap->find(instance);
	if (it == _instanceMap->end())
		return nullptr;

	return &it->second;
}

void *ClassInfo::findInstanceBySerial(int32 serial) {
	if (!_instanceMap) {
		warning("ClassInfo::findInstanceBySerial(): the instance map of class '%s' was already destroyed", _name);
		return nullptr;
	}

	for (InstanceMap::iterator it = _instanceMap->begin(); it != _instanceMap->end(); ++it) {
		if (it->second.instanceSerial == serial)
			return it->first;
	}

	return nullptr;
}

void ClassInfo::setContainedRecords(const ContainedRecord *records, int32 count) {
	_containedRecords = records;
	_containedRecordCount = count;
}

} // End of namespace Gk3
