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

#include "common/endian.h"

#include "video/quicktime/component/legacy_manager.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

static const OSType kVideoHardwareType = MKTAG('v', 'h', 'd', 'w');

ComponentManager::ComponentManager(Version version) : ComponentManagerBase(version) {
}

ComponentManager::~ComponentManager() {
	shutdown();
}

ComponentResult ComponentManager::delegate(ComponentInstance *instance, ComponentInstance *target, int16 selector, void *params) {
	return kNoErr;
}

ComponentID ComponentManager::afterInsert(ComponentEntry *entry, ComponentEntry *exact) {
	if (!exact || entry->description.type != kVideoHardwareType)
		return entry->id;

	ComponentID newId = entry->id;
	ComponentID registeredId = exact->id;
	ComponentInstance *newInstance = open(newId);
	ComponentInstance *registeredInstance = open(registeredId);
	int32 newVersion = version(newInstance);
	int32 registeredVersion = version(registeredInstance);
	close(newInstance);
	close(registeredInstance);

	if (registeredVersion > newVersion) {
		unregisterComponent(newId);
		return 0;
	}

	unregisterComponent(registeredId);
	return newId;
}

} // End of namespace QuickTimeLegacy
