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

#include "video/quicktime/component/instance.h"

#include "video/quicktime/component/registry.h"

namespace QuickTime {

void *Component::storage(const ComponentInstance *instance) {
	return instance ? instance->_storage : nullptr;
}

void Component::setStorage(ComponentInstance *instance, void *storage) {
	if (instance)
		instance->_storage = storage;
}

ComponentID Component::componentOf(const ComponentInstance *instance) {
	return instance && instance->_entry ? instance->_entry->id : 0;
}

ComponentInstance *Component::target(const ComponentInstance *instance) {
	if (!instance)
		return nullptr;

	return instance->_target ? instance->_target : const_cast<ComponentInstance *>(instance);
}

void Component::setError(ComponentInstance *instance, ComponentResult error) {
	if (instance)
		instance->_error = error;
}

ComponentResult Component::takeError(ComponentInstance *instance) {
	if (!instance)
		return kNoErr;

	ComponentResult error = instance->_error;
	instance->_error = kNoErr;
	return error;
}

} // End of namespace QuickTime
