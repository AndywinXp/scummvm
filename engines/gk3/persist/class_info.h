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

#ifndef GK3_PERSIST_CLASS_INFO_H
#define GK3_PERSIST_CLASS_INFO_H

#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

namespace Gk3 {

class ClassInfo;
class Persist;

typedef void *(*CreateInstanceFunction)();
typedef void (*PersistCallbackFunction)(void *object, Persist *persist, int version);
typedef void (*PersistStaticsFunction)(Persist *persist);

enum InstanceKind {
	kInstanceKindDefault = 0,
	kInstanceKindHeap = 1,
	kInstanceKindCore = 3,
	kInstanceKindTransient = 4
};

struct InstanceRecord {
	ClassInfo *classInfo = nullptr;
	int32 instanceSerial = 0;
	int32 kind = 0;

	Common::String toString() const;
};

struct ContainedRecord {
	const char *className;
	int32 offset;
};

typedef Common::StableMap<void *, InstanceRecord> InstanceMap;

class ClassInfo {
public:
	ClassInfo(const char *name, int32 version, int32 instanceSize, int32 saveOrder, CreateInstanceFunction createInstance, PersistCallbackFunction persistCallback, PersistStaticsFunction persistStatics, int32 parentCount, const char *const *parentNames);
	~ClassInfo();

	void destroyInstanceMap();
	static void destroyAllInstanceMaps();
	static void destroyAll();
	static ClassInfo *findByName(const char *name);
	static void registerObject(const char *className, void *instance);
	static void registerDevObject(const char *className, void *instance);
	static void unregisterObject(const char *className, void *instance);
	static void *allocateObject(size_t size, const char *className, int32 kind);
	static void *allocateDevObject(size_t size, const char *className, int32 kind);
	static void freeObject(void *instance);
	bool isDerivedFrom(ClassInfo *other);
	int32 getHierarchyCount();
	InstanceRecord *registerInstance(void *instance);
	InstanceRecord *registerHeapInstance(void *instance, int32 kind);
	void unregisterInstance(void *instance);
	InstanceRecord *findInstanceRecord(void *instance);
	void *findInstanceBySerial(int32 serial);

	void setNativeSize(int32 nativeSize) { _nativeSize = nativeSize; }
	int32 getNativeSize() const { return _nativeSize; }
	void setContainedRecords(const ContainedRecord *records, int32 count);
	void setInstanceSize(int32 instanceSize) { _instanceSize = instanceSize; }
	void setVersion(int32 version) { _version = version; }
	static void registerNativeSizes();
	static void registerProductionSizes();
	static void registerChineseEdition();
	static void registerContainedRecords(bool developerMode);
	static void unregisterRange(void *start, size_t size);
	const ContainedRecord *getContainedRecords() const { return _containedRecords; }
	int32 getContainedRecordCount() const { return _containedRecordCount; }

	const char *getName() const { return _name; }
	int32 getVersion() const { return _version; }
	int32 getInstanceSize() const { return _instanceSize; }
	int32 getSaveOrder() const { return _saveOrder; }
	int32 getSerial() const { return _serial; }
	ClassInfo *getNext() const { return _next; }
	ClassInfo *getParent(int32 index);
	InstanceMap *getInstanceMap() const { return _instanceMap; }
	CreateInstanceFunction getCreateInstance() const { return _createInstance; }
	PersistCallbackFunction getPersistCallback() const { return _persistCallback; }
	PersistStaticsFunction getPersistStatics() const { return _persistStatics; }

	static ClassInfo *getFirst();
	static int32 getClassCount();

private:
	void resolveParents();

	const char *_name;
	int32 _version;
	const char *_parentNames[3];
	ClassInfo *_parents[3];
	bool _parentsResolved;
	int32 _hierarchyCount;
	int32 _instanceSize;
	int32 _nativeSize;
	int32 _saveOrder;
	CreateInstanceFunction _createInstance;
	PersistCallbackFunction _persistCallback;
	PersistStaticsFunction _persistStatics;
	int32 _serial;
	ClassInfo *_next;
	int32 _nextInstanceSerial;
	InstanceMap *_instanceMap;
	const ContainedRecord *_containedRecords;
	int32 _containedRecordCount;
};

} // End of namespace Gk3

#endif // GK3_PERSIST_CLASS_INFO_H
