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
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_progress.h"
#include "gk3/persist/persist_save_db.h"

namespace Gk3 {

const float PersistSaveDb::kBuildProgressPhase1End = 0.5f;
const float PersistSaveDb::kBuildProgressPhase2End = 1.0f;

const float PersistSaveDb::kWriteProgressSteps[4] = {
	0.0f, 0.05f, 0.1f, 1.0f
};

bool ClassSaveOrderLess::operator()(ClassInfo *first, ClassInfo *second) const {
	uint32 firstOrder = first->getSaveOrder();
	uint32 secondOrder = second->getSaveOrder();

	if (firstOrder == secondOrder)
		return scumm_stricmp(first->getName(), second->getName()) < 0;

	return firstOrder < secondOrder;
}

bool LiveObjectOrderLess::operator()(const InstanceRef &first, const InstanceRef &second) const {
	if (first.address != second.address)
		return (uintptr)first.address < (uintptr)second.address;

	ClassInfo *firstClass = first.record->classInfo;
	ClassInfo *secondClass = second.record->classInfo;
	int32 firstCount = firstClass->getHierarchyCount();
	int32 secondCount = secondClass->getHierarchyCount();

	if (firstCount == secondCount)
		return (uint32)firstClass->getSerial() < (uint32)secondClass->getSerial();

	return firstCount > secondCount;
}

bool InstanceSaveOrderLess::operator()(const InstanceRef &first, const InstanceRef &second) const {
	uint32 firstOrder = first.record->classInfo->getSaveOrder();
	uint32 secondOrder = second.record->classInfo->getSaveOrder();

	if (firstOrder == secondOrder)
		return (uintptr)first.address < (uintptr)second.address;

	return firstOrder < secondOrder;
}

PersistSaveDb::PersistSaveDb() {
}

PersistSaveDb::~PersistSaveDb() {
}

void PersistSaveDb::build(Persist *persist) {
	_classSaveMap.clear();
	_instanceSaveMap.clear();
	_classSerialMap.clear();

	LiveObjectSet liveObjects;
	PersistSaveProgress progress(persist, 1, &kBuildProgressPhase1End);

	persist->reportSaveProgress(1, 0.0f);

	int32 classCount = ClassInfo::getClassCount();

	if (classCount > 0)
		progress.setScale((0.5 - 0.0) / (double)classCount);

	int32 index = 0;
	ClassInfo *info = ClassInfo::getFirst();

	while (info) {
		InstanceMap *instanceMap = info->getInstanceMap();

		if ((instanceMap && !instanceMap->empty()) || info->getPersistStatics()) {
			_classSerialMap[info->getSerial()] = info;

			ClassSaveMap::iterator saveIterator = _classSaveMap.insert(ClassSaveMap::value_type(info, ClassSaveEntry())).first;
			ClassSaveEntry *saveEntry = &saveIterator->second;

			saveEntry->sessionSerial = 0;
			saveEntry->classReferences = 0;

			if (instanceMap) {
				for (InstanceMap::iterator it = instanceMap->begin(); it != instanceMap->end(); ++it) {
					InstanceEntry entry;

					entry.instance = it->first;
					entry.record = &it->second;
					entry.sessionSerial = 0;
					entry.references = 0;

					InstanceEntryMap::iterator entryIterator = saveEntry->instances.insert(InstanceEntryMap::value_type(it->second.instanceSerial, entry)).first;

					entryIterator->second = entry;

					InstanceRef reference;

					reference.address = it->first;
					reference.record = &it->second;
					liveObjects.insert(LiveObjectSet::value_type(reference, true));
				}
			}

			persist->reportSaveProgress(1, (double)index * progress.getScale() + progress.getBase());
		}

		info = info->getNext();
		index++;
	}

	persist->reportSaveProgress(1, 0.5f);

	int32 liveCount = liveObjects.size();

	progress.setSteps(&kBuildProgressPhase2End);
	progress.setBase(kBuildProgressPhase1End);
	progress.setOffset(0);
	progress.setCounter(0);

	if (liveCount > 0)
		progress.setScale((1.0 - 0.5) / (double)liveCount);

	index = 0;

	LiveObjectSet::iterator cursor = liveObjects.begin();

	while (cursor != liveObjects.end()) {
		InstanceRef container = cursor->first;
		int32 containerKind = container.record->kind;
		bool containerIsTransient = containerKind == kInstanceKindTransient;
		Common::Array<InstanceRef> *contained = nullptr;

		if (!containerIsTransient)
			contained = &_instanceSaveMap[container];

		uintptr start = (uintptr)container.address;
		uintptr limit = start + container.record->classInfo->getNativeSize();

		++cursor;
		index++;

		while (cursor != liveObjects.end()) {
			InstanceRef inner = cursor->first;
			uintptr innerAddress = (uintptr)inner.address;

			if (innerAddress < start || innerAddress >= limit)
				break;

			if (!containerIsTransient) {
				if (inner.record->kind != kInstanceKindDefault)
					persist->reportLoadError(7, "Outer class is '%s', inner class is '%s'", container.record->classInfo->getName(), inner.record->classInfo->getName());

				contained->push_back(inner);
			}

			if (containerIsTransient)
				inner.record->kind = containerKind;

			++cursor;
			index++;
		}

		persist->reportSaveProgress(1, (double)index * progress.getScale() + progress.getBase());
	}
}

void PersistSaveDb::noteClassReference(uint32 classSerial) {
	ClassSerialMap::iterator serialIterator = _classSerialMap.find(classSerial);

	if (serialIterator == _classSerialMap.end()) {
		warning("PersistSaveDb::noteClassReference(): class serial %u is not in the save database", classSerial);
		return;
	}

	ClassSaveMap::iterator saveIterator = _classSaveMap.find(serialIterator->second);

	if (saveIterator != _classSaveMap.end())
		saveIterator->second.classReferences++;
}

void PersistSaveDb::noteInstanceReference(uint32 classSerial, uint32 instanceSerial) {
	ClassSerialMap::iterator serialIterator = _classSerialMap.find(classSerial);

	if (serialIterator == _classSerialMap.end()) {
		warning("PersistSaveDb::noteInstanceReference(): class serial %u is not in the save database", classSerial);
		return;
	}

	ClassSaveMap::iterator saveIterator = _classSaveMap.find(serialIterator->second);

	if (saveIterator == _classSaveMap.end()) {
		warning("PersistSaveDb::noteInstanceReference(): class serial %u has no save entry", classSerial);
		return;
	}

	saveIterator->second.classReferences++;

	InstanceEntryMap::iterator entryIterator = saveIterator->second.instances.find(instanceSerial);

	if (entryIterator != saveIterator->second.instances.end())
		entryIterator->second.references++;
}

uint32 PersistSaveDb::getOriginalOffset(ClassInfo *container, const InstanceRef &outer, const InstanceRef &contained, Common::Array<bool> *used) {
	const ContainedRecord *records = container->getContainedRecords();
	int32 count = container->getContainedRecordCount();
	for (int32 i = 0; i < count; i++) {
		if (!(*used)[i] && scumm_stricmp(records[i].className, contained.record->classInfo->getName()) == 0) {
			(*used)[i] = true;
			return records[i].offset;
		}
	}

	warning("PersistSaveDb::getOriginalOffset(): class '%s' has no free contained record of class '%s'", container->getName(), contained.record->classInfo->getName());
	return (uintptr)contained.address - (uintptr)outer.address;
}

void PersistSaveDb::write(Persist *persist) {
	const int32 defaultInt = 0;
	const uint32 defaultUnsigned = 0;
	const bool defaultFalse = false;
	bool textFormat = persist->isTextFormat();
	PersistSaveProgress progress(persist, 3, kWriteProgressSteps);

	progress.beginStage(1);
	persist->enterState1("Class Map");

	int32 count = _classSaveMap.size();

	Persist::persistInt(persist, "count", &count, &defaultInt);

	int32 index = 0;

	for (ClassSaveMap::iterator it = _classSaveMap.begin(); it != _classSaveMap.end(); ++it) {
		Common::String name = it->first->getName();
		int32 serialId = it->first->getSerial();

		persist->beginObject(Gk3Engine::toString(index).c_str());
		Persist::persistString(persist, "name", &name);
		Persist::persistInt(persist, "serial id", &serialId, &defaultInt);
		persist->endObject();
		index++;
	}

	persist->leaveState1();

	count = _instanceSaveMap.size();
	persist->enterState1("Instance Map");
	Persist::persistInt(persist, "count", &count, &defaultInt);
	progress.beginStage(1);
	index = 0;

	for (InstanceSaveMap::iterator it = _instanceSaveMap.begin(); it != _instanceSaveMap.end(); ++it) {
		InstanceRef outer = it->first;
		Common::Array<InstanceRef> *contained = &it->second;
		bool isCore = outer.record->kind == kInstanceKindCore;
		int32 classId = outer.record->classInfo->getSerial();
		int32 instanceId = outer.record->instanceSerial;

		persist->beginObject(Gk3Engine::toString(index).c_str());
		Persist::persistInt(persist, "class id", &classId, &defaultInt);
		Persist::persistInt(persist, "instance id", &instanceId, &defaultInt);
		Persist::persistBool(persist, "isCore", &isCore, &defaultFalse);

		count = contained->size();
		Persist::persistInt(persist, "contained count", &count, &defaultInt);

		Common::Array<bool> used(outer.record->classInfo->getContainedRecordCount());

		for (int32 i = 0; i < (int32)contained->size(); i++) {
			InstanceRef inner = (*contained)[i];
			Common::String prefix = Gk3Engine::toString(i);
			uint32 innerClassSerial = inner.record->classInfo->getSerial();
			uint32 innerInstanceSerial = inner.record->instanceSerial;
			int32 offset = getOriginalOffset(outer.record->classInfo, outer, inner, &used);
			uint32 offsetBits = offset;
			Common::String key = prefix + 'c';

			if (textFormat)
				persist->persistTextValue(key.c_str(), &innerClassSerial, &defaultUnsigned);
			else
				persist->persistBinaryDword(key.c_str(), &innerClassSerial, &defaultUnsigned);

			key = prefix + 'i';

			if (textFormat)
				persist->persistTextValue(key.c_str(), &innerInstanceSerial, &defaultUnsigned);
			else
				persist->persistBinaryDword(key.c_str(), &innerInstanceSerial, &defaultUnsigned);

			key = prefix + 'o';

			if (textFormat)
				persist->persistIntText(key.c_str(), &offset, &defaultInt);
			else
				persist->persistBinaryUInt(key.c_str(), &offsetBits, &defaultUnsigned);
		}

		persist->endObject();
		index++;
	}

	persist->leaveState1();
	persist->enterState1("GEngine Persistence");

	bool resourcesWritten = false;
	int32 resourceCount = g_engine->countSceneResources(persist);

	if (textFormat)
		persist->persistTextValue("count", &resourceCount, &defaultInt);
	else
		persist->persistBinaryInt("count", &resourceCount, &defaultInt);

	persist->leaveState1();

	int32 totalSteps = _classSaveMap.size() + resourceCount;

	progress.beginStage(totalSteps);

	int32 progressIndex = 0;

	for (ClassSaveMap::iterator it = _classSaveMap.begin(); it != _classSaveMap.end(); ++it) {
		ClassInfo *info = it->first;
		ClassSaveEntry *entry = &it->second;

		if (info->getPersistStatics() || info->getPersistCallback()) {
			if (!resourcesWritten && (uint32)info->getSaveOrder() > 50) {
				progress.setOffset(progressIndex);
				progress.setCounter(0);
				resourcesWritten = true;
				g_engine->serializeResources(persist, &progress);
				progressIndex += resourceCount;
			}

			entry->sessionSerial = g_engine->getPersistSessionSerial();

			int32 instanceCount = 0;

			for (InstanceEntryMap::iterator instanceIterator = entry->instances.begin(); instanceIterator != entry->instances.end(); ++instanceIterator) {
				if (instanceIterator->second.record->kind != kInstanceKindTransient)
					instanceCount++;
			}

			persist->enterState2(info->getName());

			uint32 version = info->getVersion();
			uint32 objectSize = info->getInstanceSize();

			if (textFormat)
				persist->persistTextValue("@ Version", &version, &defaultUnsigned);
			else
				persist->persistBinaryDword("@ Version", &version, &defaultUnsigned);

			if (textFormat)
				persist->persistTextValue("@ Object Size", &objectSize, &defaultUnsigned);
			else
				persist->persistBinaryDword("@ Object Size", &objectSize, &defaultUnsigned);

			if (textFormat)
				persist->persistTextValue("@ Instance Count", &instanceCount, &defaultInt);
			else
				persist->persistBinaryInt("@ Instance Count", &instanceCount, &defaultInt);

			if (info->getPersistStatics())
				info->getPersistStatics()(persist);

			if (info->getPersistCallback()) {
				int32 instanceIndex = 0;

				for (InstanceEntryMap::iterator instanceIterator = entry->instances.begin(); instanceIterator != entry->instances.end(); ++instanceIterator) {
					if (instanceIterator->second.record->kind != kInstanceKindTransient) {
						instanceIterator->second.sessionSerial = g_engine->getPersistSessionSerial();
						persist->enterState3(instanceIndex);

						uint32 serialId = instanceIterator->second.record->instanceSerial;

						if (textFormat)
							persist->persistTextValue("@ Serial ID", &serialId, &defaultUnsigned);
						else
							persist->persistBinaryDword("@ Serial ID", &serialId, &defaultUnsigned);

						info->getPersistCallback()(instanceIterator->second.instance, persist, info->getVersion());
						persist->leaveState3();
						instanceIndex++;
					}
				}
			}

			persist->leaveState2();
			persist->reportSaveProgress(progress.getStage(), (double)progressIndex * progress.getScale() + progress.getBase());

			if (persist->getStreamError() != -1)
				return;
		}

		progressIndex++;
	}

	if (!resourcesWritten)
		g_engine->serializeResources(persist, &progress);

	g_engine->broadcastToResources(persist);

	if (textFormat) {
		persist->enterState1("<DEBUG> XferPtr Reference Counts");

		for (ClassSaveMap::iterator it = _classSaveMap.begin(); it != _classSaveMap.end(); ++it) {
			persist->beginObject(it->first->getName());
			persist->persistTextValue("Class Refs", &it->second.classReferences, &defaultUnsigned);

			for (InstanceEntryMap::iterator instanceIterator = it->second.instances.begin(); instanceIterator != it->second.instances.end(); ++instanceIterator) {
				Common::String key = Gk3Engine::toString(instanceIterator->first);
				Common::String value = Gk3Engine::toString(instanceIterator->second.references);

				persist->persistString(key.c_str(), &value, false);
			}

			persist->endObject();
		}

		persist->leaveState1();
	}
}

} // End of namespace Gk3
