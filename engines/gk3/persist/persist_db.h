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

#ifndef GK3_PERSIST_PERSIST_DB_H
#define GK3_PERSIST_PERSIST_DB_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"
#include "common/str.h"

#include "gk3/persist/class_info.h"

namespace Gk3 {

class Persist;
struct InstanceRef;

struct LoadedClassRef {
	LoadedClassRef() : classInfo(nullptr), savedSerial(0) {}

	ClassInfo *classInfo;
	uint32 savedSerial;
};

struct LoadedInstanceKey {
	uint32 classSerial = 0;
	uint32 instanceSerial = 0;
};

struct LoadedInstanceKeyLess {
	bool operator()(const LoadedInstanceKey &first, const LoadedInstanceKey &second) const;
};

struct LoadedInstance {
	LoadedInstance() : object(nullptr), classInfo(nullptr), references(0) {}

	void *object;
	ClassInfo *classInfo;
	uint32 references;
};

class PersistLoadDb {
public:
	PersistLoadDb();
	virtual ~PersistLoadDb();

	bool readMaps(Persist *persist);
	bool readObjects(Persist *persist);
	ClassInfo *findClass(uint32 classSerial, Persist *persist);
	void *findInstance(uint32 classSerial, uint32 instanceSerial, Persist *persist);

private:
	typedef Common::StableMap<uint32, ClassInfo *> ClassSerialMap;
	typedef Common::StableMap<LoadedInstanceKey, LoadedInstance, LoadedInstanceKeyLess> LoadedInstanceMap;

	static const float kLoadMapsProgressSteps[3];
	static const float kLoadObjectsProgressSteps[2];

	static void collectLiveContained(ClassInfo *container, void *address, Common::Array<InstanceRef> *contained);

	ClassSerialMap _classSerialMap;
	Common::Array<LoadedClassRef> _classVector;
	LoadedInstanceMap _loadInstanceMap;
};

struct InstanceRef {
	void *address = nullptr;
	InstanceRecord *record = nullptr;
};

struct InstanceEntry {
	void *instance = nullptr;
	InstanceRecord *record = nullptr;
	uint32 sessionSerial = 0;
	uint32 references = 0;
};

struct ClassSaveOrderLess {
	bool operator()(ClassInfo *first, ClassInfo *second) const;
};

struct LiveObjectOrderLess {
	bool operator()(const InstanceRef &first, const InstanceRef &second) const;
};

struct InstanceSaveOrderLess {
	bool operator()(const InstanceRef &first, const InstanceRef &second) const;
};

typedef Common::StableMap<uint32, InstanceEntry> InstanceEntryMap;

struct ClassSaveEntry {
	ClassSaveEntry() : sessionSerial(0), classReferences(0) {}

	InstanceEntryMap instances;
	uint32 sessionSerial;
	uint32 classReferences;
};

class PersistSaveDb {
public:
	PersistSaveDb();
	virtual ~PersistSaveDb();

	void build(Persist *persist);
	void write(Persist *persist);
	void noteClassReference(uint32 classSerial);
	void noteInstanceReference(uint32 classSerial, uint32 instanceSerial);

private:
	typedef Common::StableMap<ClassInfo *, ClassSaveEntry, ClassSaveOrderLess> ClassSaveMap;
	typedef Common::StableMap<InstanceRef, Common::Array<InstanceRef>, InstanceSaveOrderLess> InstanceSaveMap;
	typedef Common::StableMap<uint32, ClassInfo *> ClassSerialMap;
	typedef Common::StableMap<InstanceRef, bool, LiveObjectOrderLess> LiveObjectSet;

	static const float kBuildProgressPhase1End;
	static const float kBuildProgressPhase2End;
	static const float kWriteProgressSteps[4];

	static uint32 getOriginalOffset(ClassInfo *container, const InstanceRef &outer, const InstanceRef &contained, Common::Array<bool> *used);

	ClassSaveMap _classSaveMap;
	InstanceSaveMap _instanceSaveMap;
	ClassSerialMap _classSerialMap;
};

enum PersistScopeKind {
	kScopeNone = 0,
	kScopeMember = 1,
	kScopeObject = 2,
	kScopePrefix = 3
};

class PersistScope {
public:
	PersistScope(Persist *persist, const char *name, int32 kind);
	~PersistScope();

	const Common::String &getName() const { return _name; }

private:
	Common::String _name;
	Persist *_persist;
	int32 _kind;
};

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_DB_H
