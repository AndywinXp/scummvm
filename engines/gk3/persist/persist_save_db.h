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

#ifndef GK3_PERSIST_PERSIST_SAVE_DB_H
#define GK3_PERSIST_PERSIST_SAVE_DB_H

#include "common/array.h"
#include "common/scummsys.h"
#include "common/stablemap.h"

#include "gk3/persist/class_info.h"

namespace Gk3 {

class Persist;

struct InstanceRef {
	void *address;
	InstanceRecord *record;
};

struct InstanceEntry {
	void *instance;
	InstanceRecord *record;
	uint32 sessionSerial;
	uint32 references;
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

} // End of namespace Gk3

#endif // GK3_PERSIST_PERSIST_SAVE_DB_H
