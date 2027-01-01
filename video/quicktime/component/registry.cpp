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

#include "video/quicktime/component/registry.h"

namespace QuickTime {

ComponentRegistry::ComponentRegistry(const RegistryPolicy &policy) : _policy(policy), _nextId(1) {
}

ComponentRegistry::~ComponentRegistry() {
	for (uint i = 0; i < _entries.size(); ++i)
		delete _entries[i];
}

int ComponentRegistry::compareKey(uint32 a, uint32 b, bool signedKeys) {
	if (a == b)
		return 0;

	if (signedKeys)
		return (int32)a < (int32)b ? -1 : 1;

	return a < b ? -1 : 1;
}

int ComponentRegistry::compare(const ComponentEntry &entry, OSType type, OSType subType, OSType manufacturer) const {
	int order = compareKey(entry.description.type, type, _policy.signedKeys);
	if (order != 0)
		return order;

	order = compareKey(entry.description.subType, subType, _policy.signedKeys);
	if (order != 0)
		return order;

	return compareKey(entry.description.manufacturer, manufacturer, _policy.signedKeys);
}

uint ComponentRegistry::insertionIndex(OSType type, OSType subType, OSType manufacturer, bool &exactFound) const {
	exactFound = false;

	for (uint i = 0; i < _entries.size(); ++i) {
		int order = compare(*_entries[i], type, subType, manufacturer);
		if (order > 0)
			return i;

		if (order == 0) {
			if (!_policy.exactMatch)
				return i;

			exactFound = true;
			return i + 1;
		}
	}

	return _entries.size();
}

int ComponentRegistry::indexOf(const ComponentEntry *entry) const {
	for (uint i = 0; i < _entries.size(); ++i) {
		if (_entries[i] == entry)
			return i;
	}

	return -1;
}

ComponentEntry *ComponentRegistry::add(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 registerFlags, ComponentEntry **exact) {
	ComponentEntry *entry = new ComponentEntry;
	entry->id = _nextId++;
	if (_nextId >= 0x80000000u)
		_nextId = 1;

	entry->description = description;
	entry->description.flagsMask = 0;
	entry->info = info;
	entry->component = component;
	entry->registerFlags = registerFlags;

	// "behind every component of its type" is a key that sorts after them
	OSType keyType = description.type + ((registerFlags & kRegisterNoDefault) != 0 ? 1 : 0);
	bool exactFound;
	uint index = insertionIndex(keyType, description.subType, description.manufacturer, exactFound);
	if (exact)
		*exact = exactFound ? _entries[index - 1] : nullptr;

	_entries.insert_at(index, entry);
	return entry;
}

void ComponentRegistry::remove(ComponentEntry *entry) {
	int index = indexOf(entry);
	if (index < 0)
		return;

	_entries.remove_at(index);
	delete entry;
}

void ComponentRegistry::moveToDefault(ComponentEntry *entry, uint16 flags) {
	int index = indexOf(entry);
	if (index < 0)
		return;

	_entries.remove_at(index);

	OSType subType = (flags & kDefaultComponentAnySubType) != 0 ? 0 : entry->description.subType;
	OSType manufacturer = (flags & kDefaultComponentAnyManufacturer) != 0 ? 0 : entry->description.manufacturer;
	bool exactFound;
	_entries.insert_at(insertionIndex(entry->description.type, subType, manufacturer, exactFound), entry);
}

ComponentEntry *ComponentRegistry::find(ComponentID id) const {
	if (id == 0)
		return nullptr;

	for (uint i = 0; i < _entries.size(); ++i) {
		if (_entries[i]->id == id)
			return _entries[i];
	}

	return nullptr;
}

bool ComponentRegistry::matches(const ComponentEntry &entry, const ComponentDescription &criteria) {
	if (entry.captured)
		return false;

	if (criteria.type != 0 && entry.description.type != criteria.type)
		return false;

	if (criteria.subType != 0 && entry.description.subType != criteria.subType)
		return false;

	if (criteria.manufacturer != 0 && entry.description.manufacturer != criteria.manufacturer)
		return false;

	return (criteria.flagsMask & entry.description.flags) == (criteria.flagsMask & criteria.flags);
}

ComponentEntry *ComponentRegistry::findNext(ComponentID previous, const ComponentDescription &criteria) const {
	uint start = 0;
	if (previous != 0) {
		ComponentEntry *entry = find(previous);
		if (entry)
			start = indexOf(entry) + 1;
	}

	for (uint i = start; i < _entries.size(); ++i) {
		if (matches(*_entries[i], criteria))
			return _entries[i];
	}

	return nullptr;
}

uint32 ComponentRegistry::count(const ComponentDescription &criteria) const {
	uint32 total = 0;
	for (uint i = 0; i < _entries.size(); ++i) {
		if (matches(*_entries[i], criteria))
			++total;
	}

	return total;
}

} // End of namespace QuickTime
