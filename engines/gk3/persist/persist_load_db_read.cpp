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

#include "common/algorithm.h"
#include "common/textconsole.h"

#include "gk3/gk3.h"
#include "gk3/config/string_less_no_case.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_load_db.h"
#include "gk3/persist/persist_progress.h"
#include "gk3/persist/persist_save_db.h"

namespace Gk3 {

const float PersistLoadDb::kLoadMapsProgressSteps[3] = {
	0.0f, 0.05f, 1.0f
};

const float PersistLoadDb::kLoadObjectsProgressSteps[2] = {
	0.0f, 1.0f
};

bool LoadedInstanceKeyLess::operator()(const LoadedInstanceKey &first, const LoadedInstanceKey &second) const {
	if (first.classSerial != second.classSerial)
		return first.classSerial < second.classSerial;

	return first.instanceSerial < second.instanceSerial;
}

PersistLoadDb::PersistLoadDb() {
}

PersistLoadDb::~PersistLoadDb() {
}

void PersistLoadDb::collectLiveContained(ClassInfo *container, void *address, Common::Array<InstanceRef> *contained) {
	const ContainedRecord *records = container->getContainedRecords();
	int32 count = container->getContainedRecordCount();
	uintptr start = (uintptr)address;
	uintptr limit = start + container->getNativeSize();
	Common::Array<ClassInfo *> scanned;

	for (int32 i = 0; i < count; i++) {
		ClassInfo *info = ClassInfo::findByName(records[i].className);

		if (!info)
			continue;

		bool alreadyScanned = false;

		for (uint32 j = 0; j < scanned.size(); j++) {
			if (scanned[j] == info)
				alreadyScanned = true;
		}

		if (alreadyScanned)
			continue;

		scanned.push_back(info);

		InstanceMap *instanceMap = info->getInstanceMap();

		if (!instanceMap)
			continue;

		for (InstanceMap::iterator it = instanceMap->lower_bound((void *)start); it != instanceMap->end() && (uintptr)it->first < limit; ++it) {
			if (it->first == address && info == container)
				continue;

			InstanceRef reference;

			reference.address = it->first;
			reference.record = &it->second;
			contained->push_back(reference);
		}
	}

	Common::sort(contained->begin(), contained->end(), LiveObjectOrderLess());
}

bool PersistLoadDb::readMaps(Persist *persist) {
	const int32 defaultInt = 0;
	const uint32 defaultUnsigned = 0;
	const bool defaultFalse = false;
	bool textFormat = persist->isTextFormat();
	bool result = true;
	bool unresolved = false;

	_classSerialMap.clear();
	_classVector.clear();
	_loadInstanceMap.clear();

	PersistLoadProgress progress(persist, 4, kLoadMapsProgressSteps);

	progress.beginStage(1);

	typedef Common::StableMap<Common::String, ClassInfo *, StringLessNoCase> ClassNameMap;

	ClassNameMap classNames;

	for (ClassInfo *info = ClassInfo::getFirst(); info; info = info->getNext())
		classNames[info->getName()] = info;

	Common::String className;

	persist->enterState1("Class Map");

	int32 count = 0;

	Persist::persistInt(persist, "count", &count, &defaultInt);

	if (persist->getStreamError() != -1)
		return false;

	if (count < 0) {
		warning("PersistLoadDb::readMaps(): negative class count %d", count);
		persist->setStreamError(kPersistCorruption);
		return false;
	}

	_classVector.resize(count);

	for (int32 i = 0; i < count; i++) {
		uint32 savedSerial = 0;

		persist->beginObject(Gk3Engine::toString(i).c_str());
		Persist::persistString(persist, "name", &className);
		Persist::persistValue(persist, "serial id", &savedSerial, &defaultUnsigned);
		persist->endObject();

		if (persist->getStreamError() != -1)
			return false;

		ClassNameMap::iterator found = classNames.find(className);

		if (found == classNames.end()) {
			persist->reportLoadError(1, "Cannot find saved class '%s' in RTTI database", className.c_str());
			_classVector[i].classInfo = nullptr;
			_classVector[i].savedSerial = 0;
			result = false;
			unresolved = true;
		} else {
			_classSerialMap[savedSerial] = found->second;
			_classVector[i].classInfo = found->second;
			_classVector[i].savedSerial = savedSerial;
		}
	}

	persist->leaveState1();
	persist->enterState1("Instance Map");
	count = 0;
	Persist::persistInt(persist, "count", &count, &defaultInt);

	if (persist->getStreamError() != -1)
		return false;

	if (count < 0) {
		warning("PersistLoadDb::readMaps(): negative instance count %d", count);
		persist->setStreamError(kPersistCorruption);
		return false;
	}

	progress.beginStage(count);

	for (int32 i = 0; i < count; i++) {
		uint32 classId = 0;
		uint32 instanceId = 0;
		bool isCore = false;

		persist->beginObject(Gk3Engine::toString(i).c_str());
		Persist::persistValue(persist, "class id", &classId, &defaultUnsigned);
		Persist::persistValue(persist, "instance id", &instanceId, &defaultUnsigned);
		Persist::persistBool(persist, "isCore", &isCore, &defaultFalse);

		if (persist->getStreamError() != -1)
			return false;

		ClassSerialMap::iterator classIterator = _classSerialMap.find(classId);

		if (classIterator == _classSerialMap.end()) {
			persist->reportLoadError(1, "Cannot resolve saved class by ID #%u in save-to-RTTI database", classId);
			result = false;
			unresolved = true;
			persist->endObject();
			continue;
		}

		ClassInfo *info = classIterator->second;
		void *object = nullptr;

		if (isCore) {
			object = info->findInstanceBySerial(instanceId);
		} else if (info->getCreateInstance()) {
			object = info->getCreateInstance()();
		} else {
			persist->reportLoadError(3, "Saved instance of type '%s' is abstract in RTTI - cannot instantiate", info->getName());
			result = false;
			unresolved = true;
			persist->endObject();
			continue;
		}

		LoadedInstanceKey key;
		LoadedInstance loaded;

		key.classSerial = classId;
		key.instanceSerial = instanceId;
		loaded.object = object;
		loaded.classInfo = info;
		loaded.references = 0;
		_loadInstanceMap[key] = loaded;

		uint32 containedCount = 0;

		if (textFormat) {
			int32 textCount = 0;

			persist->persistIntText("contained count", &textCount, &defaultInt);
			containedCount = textCount;
		} else {
			persist->persistBinaryUInt("contained count", &containedCount, &defaultUnsigned);
		}

		Common::Array<InstanceRef> liveContained;

		if (object && containedCount > 0)
			collectLiveContained(info, object, &liveContained);

		Common::Array<bool> liveUsed(liveContained.size(), false);

		for (uint32 j = 0; j < containedCount; j++) {
			Common::String prefix = Gk3Engine::toString((int32)j);
			uint32 containedClass = 0;
			uint32 containedInstance = 0;
			uint32 containedOffset = 0;
			Common::String name = prefix + 'c';

			if (textFormat)
				persist->persistTextValue(name.c_str(), &containedClass, &defaultUnsigned);
			else
				persist->persistBinaryDword(name.c_str(), &containedClass, &defaultUnsigned);

			name = prefix + 'i';

			if (textFormat)
				persist->persistTextValue(name.c_str(), &containedInstance, &defaultUnsigned);
			else
				persist->persistBinaryDword(name.c_str(), &containedInstance, &defaultUnsigned);

			name = prefix + 'o';

			if (textFormat)
				persist->persistTextValue(name.c_str(), &containedOffset, &defaultUnsigned);
			else
				persist->persistBinaryDword(name.c_str(), &containedOffset, &defaultUnsigned);

			if (persist->getStreamError() != -1)
				return false;

			ClassSerialMap::iterator containedIterator = _classSerialMap.find(containedClass);

			if (containedIterator == _classSerialMap.end()) {
				persist->reportLoadError(1, "Cannot resolve contained saved class by ID #%u in save-to-RTTI database", containedClass);
				result = false;
				unresolved = true;
			} else {
				ClassInfo *containedInfo = containedIterator->second;

				// The saved offset is a 32 bit one and means nothing for our objects:
				// the n-th saved contained instance of a class is bound to the n-th
				// live contained instance of the same class inside this container.
				int32 liveIndex = -1;

				for (uint32 k = 0; k < liveContained.size() && liveIndex < 0; k++) {
					if (!liveUsed[k] && liveContained[k].record->classInfo == containedInfo)
						liveIndex = k;
				}

				if (liveIndex >= 0) {
					LoadedInstanceKey containedKey;
					LoadedInstance containedLoaded;

					liveUsed[liveIndex] = true;
					containedKey.classSerial = containedClass;
					containedKey.instanceSerial = containedInstance;
					containedLoaded.object = liveContained[liveIndex].address;
					containedLoaded.classInfo = containedInfo;
					containedLoaded.references = 0;
					_loadInstanceMap[containedKey] = containedLoaded;
				} else {
					persist->reportLoadError(4, "Contained class instance offset mismatch for '%s' - class structure for leaf (container) class '%s' may have changed", containedInfo->getName(), info->getName());
					result = false;
				}
			}
		}

		persist->endObject();
		persist->reportLoadProgress(progress.getStage(), (double)i * progress.getScale() + progress.getBase());
	}

	persist->leaveState1();

	if (unresolved)
		persist->setStreamError(kPersistCorruption);

	return result;
}

bool PersistLoadDb::readObjects(Persist *persist) {
	const int32 defaultInt = 0;
	const uint32 defaultUnsigned = 0;
	bool textFormat = persist->isTextFormat();
	bool result = true;
	bool resourcesRead = false;

	persist->enterState1("GEngine Persistence");

	int32 resourceCount = 0;

	if (textFormat)
		persist->persistTextValue("count", &resourceCount, &defaultInt);
	else
		persist->persistBinaryInt("count", &resourceCount, &defaultInt);

	persist->leaveState1();

	PersistLoadProgress progress(persist, 5, kLoadObjectsProgressSteps);
	int32 totalSteps = resourceCount + _classVector.size();

	progress.beginStage(totalSteps);

	int32 progressIndex = 0;

	for (uint32 i = 0; i < _classVector.size(); i++) {
		ClassInfo *info = _classVector[i].classInfo;
		if (!info) {
			warning("PersistLoadDb::readObjects(): class entry %u of the saved class map has no class in the RTTI database", i);
			persist->setStreamError(kPersistCorruption);
			return false;
		}

		if (info->getPersistStatics() || info->getPersistCallback()) {
			if (!resourcesRead && (uint32)info->getSaveOrder() > 50) {
				progress.setOffset(progressIndex);
				progress.setCounter(0);
				resourcesRead = true;
				g_engine->serializeResources(persist, &progress);
				progressIndex += resourceCount;
			}

			persist->enterState2(info->getName());

			uint32 savedVersion = 0;
			uint32 savedSize = 0;
			uint32 savedCount = 0;

			if (textFormat)
				persist->persistTextValue("@ Version", &savedVersion, &defaultUnsigned);
			else
				persist->persistBinaryDword("@ Version", &savedVersion, &defaultUnsigned);

			if (textFormat)
				persist->persistTextValue("@ Object Size", &savedSize, &defaultUnsigned);
			else
				persist->persistBinaryDword("@ Object Size", &savedSize, &defaultUnsigned);

			if (textFormat)
				persist->persistTextValue("@ Instance Count", &savedCount, &defaultUnsigned);
			else
				persist->persistBinaryDword("@ Instance Count", &savedCount, &defaultUnsigned);

			if (savedVersion != (uint32)info->getVersion())
				persist->reportLoadError(5, "Class '%s' version mismatch - save is %d, RTTI is %d", info->getName(), savedVersion, info->getVersion());

			if (savedSize != (uint32)info->getInstanceSize())
				persist->reportLoadError(6, "Class '%s' size mismatch - save is %d, RTTI is %d", info->getName(), savedSize, info->getInstanceSize());

			if (info->getPersistStatics())
				info->getPersistStatics()(persist);

			if (info->getPersistCallback()) {
				for (uint32 j = 0; j < savedCount; j++) {
					persist->enterState3(j);

					uint32 serialId = 0;

					if (textFormat)
						persist->persistTextValue("@ Serial ID", &serialId, &defaultUnsigned);
					else
						persist->persistBinaryDword("@ Serial ID", &serialId, &defaultUnsigned);

					LoadedInstanceKey key;

					key.classSerial = _classVector[i].savedSerial;
					key.instanceSerial = serialId;

					LoadedInstanceMap::iterator found = _loadInstanceMap.find(key);
					if (found == _loadInstanceMap.end()) {
						persist->reportLoadError(9, "Instance #%d of class '%s' not found in RTTI database", serialId, info->getName());
						persist->setStreamError(kPersistCorruption);
						result = false;
					} else if (!found->second.object) {
						warning("PersistLoadDb::readObjects(): instance #%u of class '%s' has no object", serialId, info->getName());
						persist->reportLoadError(9, "Instance #%d of class '%s' not found in RTTI database", serialId, info->getName());
						persist->setStreamError(kPersistCorruption);
						result = false;
					} else {
						info->getPersistCallback()(found->second.object, persist, savedVersion);
					}

					persist->leaveState3();

					if (persist->getStreamError() != -1)
						return false;
				}
			}

			persist->leaveState2();
			persist->reportLoadProgress(progress.getStage(), (double)progressIndex * progress.getScale() + progress.getBase());

			if (persist->getStreamError() != -1)
				return false;
		}

		progressIndex++;
	}

	if (!resourcesRead)
		g_engine->serializeResources(persist, &progress);

	g_engine->broadcastToResources(persist);
	return result;
}

ClassInfo *PersistLoadDb::findClass(uint32 classSerial, Persist *persist) {
	ClassSerialMap::iterator it = _classSerialMap.find(classSerial);

	if (it == _classSerialMap.end()) {
		persist->reportLoadError(9, "RTTI database lookup of dynamic instance failed on class ID %u", classSerial);
		return nullptr;
	}

	return it->second;
}

void *PersistLoadDb::findInstance(uint32 classSerial, uint32 instanceSerial, Persist *persist) {
	LoadedInstanceKey key;

	key.classSerial = classSerial;
	key.instanceSerial = instanceSerial;

	LoadedInstanceMap::iterator it = _loadInstanceMap.find(key);

	if (it == _loadInstanceMap.end()) {
		persist->reportLoadError(9, "RTTI database lookup of dynamic instance failed on class ID %u instance ID %u", classSerial, instanceSerial);
		return nullptr;
	}

	it->second.references++;
	return it->second.object;
}

} // End of namespace Gk3
