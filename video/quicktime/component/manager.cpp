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

#include "video/quicktime/component/manager.h"

#include "common/textconsole.h"

#include "video/quicktime/component/instance.h"

namespace QuickTime {

ComponentManagerBase::ComponentManagerBase(Version version) : _version(version), _registry(RegistryPolicy(version)), _listModSeed(0) {
}

ComponentManagerBase::~ComponentManagerBase() {
	shutdown();

	for (uint i = 0; i < _instances.size(); ++i)
		delete _instances[i];
}

void ComponentManagerBase::shutdown() {
	while (_registry.size() != 0) {
		uint before = _registry.size();
		closeAndUnregister(_registry.at(0)->id);
		if (_registry.size() == before)
			break;
	}
}

ComponentID ComponentManagerBase::afterInsert(ComponentEntry *entry, ComponentEntry *exact) {
	return entry->id;
}

void ComponentManagerBase::beforeRemove(ComponentEntry *entry) {
}

ComponentID ComponentManagerBase::registerComponent(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 flags) {
	if (!component) {
		warning("QuickTime: a component needs an implementation to be registered");
		return 0;
	}

	ComponentEntry *exact = nullptr;
	ComponentEntry *entry = _registry.add(description, info, component, flags, &exact);
	++_listModSeed;

	ComponentID id = afterInsert(entry, exact);
	if (id == 0)
		return 0;

	if ((description.flags & kComponentWantsRegisterMessage) != 0 && callOnComponent(id, kComponentRegisterSelect, nullptr) != kNoErr) {
		unregisterComponent(id);
		return 0;
	}

	return id;
}

ComponentResult ComponentManagerBase::unregisterComponent(ComponentID id) {
	ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return kInvalidComponentID;

	if (entry->instanceCount != 0)
		return kValidInstancesExist;

	beforeRemove(entry);

	Component *owned = (entry->registerFlags & kRegisterOwned) != 0 ? entry->component : nullptr;
	_registry.remove(entry);
	++_listModSeed;
	delete owned;
	return kNoErr;
}

ComponentResult ComponentManagerBase::closeAndUnregister(ComponentID id) {
	ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return kInvalidComponentID;

	while (entry->instanceCount != 0) {
		ComponentInstance *instance = firstInstanceOf(entry);
		if (!instance) {
			entry->instanceCount = 0;
			break;
		}

		close(instance);
	}

	return unregisterComponent(id);
}

ComponentID ComponentManagerBase::findNext(ComponentID previous, const ComponentDescription &criteria) const {
	const ComponentEntry *entry = _registry.findNext(previous, criteria);
	return entry ? entry->id : 0;
}

uint32 ComponentManagerBase::count(const ComponentDescription &criteria) const {
	return _registry.count(criteria);
}

bool ComponentManagerBase::describe(ComponentID id, ComponentDescription &description, ComponentInfo &info) const {
	const ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return false;

	description = entry->description;
	description.flagsMask = id;
	info = entry->info;
	return true;
}

ComponentResult ComponentManagerBase::setDefault(ComponentID id, uint16 flags) {
	ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return kInvalidComponentID;

	_registry.moveToDefault(entry, flags);
	return kNoErr;
}

ComponentResult ComponentManagerBase::capture(ComponentID captured, ComponentID capturing) {
	ComponentEntry *entry = _registry.find(captured);
	if (!entry || !_registry.find(capturing))
		return kInvalidComponentID;

	if (entry->captured)
		return 0;

	entry->captured = true;
	++_listModSeed;
	return (ComponentResult)captured;
}

ComponentResult ComponentManagerBase::uncapture(ComponentID id) {
	ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return kInvalidComponentID;

	if (!entry->captured)
		return kComponentNotCaptured;

	entry->captured = false;
	++_listModSeed;
	return kNoErr;
}

uint32 ComponentManagerBase::countInstances(ComponentID id) const {
	const ComponentEntry *entry = _registry.find(id);
	return entry ? entry->instanceCount : 0;
}

ComponentInstance *ComponentManagerBase::open(ComponentID id) {
	ComponentInstance *instance;
	openComponent(id, instance);
	return instance;
}

ComponentResult ComponentManagerBase::openComponent(ComponentID id, ComponentInstance *&instance) {
	instance = nullptr;

	ComponentEntry *entry = _registry.find(id);
	if (!entry)
		return kInvalidComponentID;

	ComponentInstance *opened = allocateInstance(entry);
	++entry->instanceCount;
	entry->opened = true;

	// a refused open is closed like any other instance, so the component sees the Close message too
	ComponentResult result = entry->component->open(opened);
	if (result != kNoErr) {
		close(opened);
		return result;
	}

	instance = opened;
	return kNoErr;
}

ComponentResult ComponentManagerBase::close(ComponentInstance *instance) {
	ComponentEntry *entry = entryOf(instance);
	if (!entry)
		return kInvalidComponentID;

	entry->component->close(instance);
	--entry->instanceCount;
	releaseInstance(instance);
	return kNoErr;
}

ComponentResult ComponentManagerBase::call(ComponentInstance *instance, int16 selector, void *params) {
	ComponentEntry *entry = entryOf(instance);
	if (!entry)
		return kBadComponentInstance;

	Component *component = entry->component;
	if (selector >= 0)
		return component->dispatch(instance, selector, params);

	if (selector < lowestStandardSelector())
		return kBadComponentSelector;

	switch (selector) {
	case kComponentOpenSelect:
		return component->open(instance);
	case kComponentCloseSelect:
		component->close(instance);
		return kNoErr;
	case kComponentCanDoSelect:
		if (!params)
			return kBadComponentSelector;

		return component->canDo(*static_cast<const int16 *>(params)) ? 1 : 0;
	case kComponentVersionSelect:
		return (ComponentResult)entry->info.version;
	case kComponentRegisterSelect:
		return component->onRegister(entry->id);
	case kComponentTargetSelect: {
		ComponentInstance *target = static_cast<ComponentInstance *>(params);
		if (keepsTarget())
			instance->_target = target;

		return component->onTarget(instance, target);
	}
	case kComponentUnregisterSelect:
		return component->onUnregister(entry->id);
	default:
		break;
	}

	return kBadComponentSelector;
}

ComponentResult ComponentManagerBase::instanceError(ComponentInstance *instance) {
	if (!entryOf(instance))
		return kInvalidComponentID;

	return Component::takeError(instance);
}

void ComponentManagerBase::setInstanceError(ComponentInstance *instance, ComponentResult error) {
	if (entryOf(instance))
		Component::setError(instance, error);
}

ComponentResult ComponentManagerBase::callOnComponent(ComponentID id, int16 selector, void *params) {
	ComponentInstance *instance = open(id);
	if (!instance)
		return kBadComponentInstance;

	ComponentResult result = call(instance, selector, params);
	close(instance);
	return result;
}

ComponentEntry *ComponentManagerBase::entryOf(const ComponentInstance *instance) const {
	if (!instance)
		return nullptr;

	for (uint i = 0; i < _instances.size(); ++i) {
		if (_instances[i] == instance)
			return instance->_entry;
	}

	return nullptr;
}

ComponentInstance *ComponentManagerBase::firstInstanceOf(const ComponentEntry *entry) const {
	for (uint i = 0; i < _instances.size(); ++i) {
		if (_instances[i]->_entry == entry)
			return _instances[i];
	}

	return nullptr;
}

ComponentInstance *ComponentManagerBase::allocateInstance(ComponentEntry *entry) {
	ComponentInstance *instance;

	if (_freeInstances.size() > kReuseAfterReleases) {
		instance = _freeInstances[0];
		_freeInstances.remove_at(0);
	} else {
		instance = new ComponentInstance;
		_instances.push_back(instance);
	}

	instance->_entry = entry;
	return instance;
}

void ComponentManagerBase::releaseInstance(ComponentInstance *instance) {
	instance->_entry = nullptr;
	instance->_storage = nullptr;
	instance->_error = kNoErr;
	instance->_target = nullptr;
	_freeInstances.push_back(instance);
}

} // End of namespace QuickTime
