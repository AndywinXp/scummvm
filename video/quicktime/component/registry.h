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

#ifndef VIDEO_QUICKTIME_COMPONENT_REGISTRY_H
#define VIDEO_QUICKTIME_COMPONENT_REGISTRY_H

#include "common/array.h"
#include "common/noncopyable.h"

#include "video/quicktime/component.h"

namespace QuickTime {

/**
 * One registered component: everything the registry knows about it. It does not
 * know what a component does.
 */
struct ComponentEntry {
	ComponentID id;
	ComponentDescription description; // the flags mask is a search field and stays 0
	ComponentInfo info;
	Component *component;
	uint32 registerFlags;
	bool captured;
	bool opened; // an instance was opened at least once
	uint32 instanceCount;

	ComponentEntry() : id(0), component(nullptr), registerFlags(0), captured(false), opened(false), instanceCount(0) {}
};

/**
 * The two ordering policies: the legacy keys are signed numbers, the modern
 * ones unsigned, and only some releases report an equal key.
 */
struct RegistryPolicy {
	bool signedKeys;
	bool exactMatch;

	RegistryPolicy() : signedKeys(true), exactMatch(false) {}
	explicit RegistryPolicy(Version version) : signedKeys(isLegacy(version)), exactMatch(version >= kVersion2_01 && isLegacy(version)) {}
};

/**
 * The list of components, sorted by (type, subtype, manufacturer). FindNext walks it in that order,
 * not in registration order.
 */
class ComponentRegistry : private Common::NonCopyable {
public:
	explicit ComponentRegistry(const RegistryPolicy &policy);
	~ComponentRegistry();

	/**
	 * Adds a component behind the last entry that sorts before it. For an equal key the policy
	 * decides: the new entry goes behind the first equal one and `exact` answers that one
	 * (exactMatch), or it goes in front of the equal ones and `exact` is 0. The new entry has a
	 * fresh id.
	 */
	ComponentEntry *add(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 registerFlags, ComponentEntry **exact);

	/** Unlinks the entry and deletes it. */
	void remove(ComponentEntry *entry);

	/**
	 * Moves the entry to the position that the key (its description minus the
	 * fields that `flags` ignores) sorts to.
	 */
	void moveToDefault(ComponentEntry *entry, uint16 flags);

	ComponentEntry *find(ComponentID id) const;
	uint size() const { return _entries.size(); }
	ComponentEntry *at(uint index) const { return _entries[index]; }

	/**
	 * The first entry that matches after `previous`; from the start for 0 or
	 * for an id that names no component.
	 */
	ComponentEntry *findNext(ComponentID previous, const ComponentDescription &criteria) const;
	uint32 count(const ComponentDescription &criteria) const;

	/**
	 * Whether the entry answers the criteria: zero fields are wildcards, the
	 * flags match under the mask and a captured entry never does.
	 */
	static bool matches(const ComponentEntry &entry, const ComponentDescription &criteria);

	/**
	 * The order of the registry: negative when the entry sorts before the key.
	 */
	int compare(const ComponentEntry &entry, OSType type, OSType subType, OSType manufacturer) const;

private:
	uint insertionIndex(OSType type, OSType subType, OSType manufacturer, bool &exactFound) const;
	int indexOf(const ComponentEntry *entry) const;
	static int compareKey(uint32 a, uint32 b, bool signedKeys);

	RegistryPolicy _policy;
	Common::Array<ComponentEntry *> _entries;
	ComponentID _nextId;
};

} // End of namespace QuickTime

#endif
