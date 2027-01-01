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

#include "video/quicktime/component/modern_manager.h"

namespace QuickTimeModern {

using namespace QuickTime;

ComponentManager::ComponentManager(Version version) : ComponentManagerBase(version) {
}

ComponentManager::~ComponentManager() {
	shutdown();
}

ComponentResult ComponentManager::delegate(ComponentInstance *instance, ComponentInstance *target, int16 selector, void *params) {
	if (!entryOf(instance))
		return kBadComponentInstance;

	return call(target, selector, params);
}

void ComponentManager::beforeRemove(ComponentEntry *entry) {
	if ((entry->registerFlags & kRegisterWantsUnregister) != 0 && entry->opened)
		callOnComponent(entry->id, kComponentUnregisterSelect, nullptr);
}

} // End of namespace QuickTimeModern
