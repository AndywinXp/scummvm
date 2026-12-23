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

#include "gk3/gk3.h"
#include "gk3/persist/persist.h"
#include "gk3/persist/persist_load_db.h"
#include "gk3/persist/persist_progress.h"

namespace Gk3 {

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
						result = false;
					} else if (!found->second.object) {
						warning("PersistLoadDb::readObjects(): instance #%u of class '%s' has no object", serialId, info->getName());
						persist->reportLoadError(9, "Instance #%d of class '%s' not found in RTTI database", serialId, info->getName());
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

} // End of namespace Gk3
