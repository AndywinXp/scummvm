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

#ifndef VIDEO_QUICKTIME_COMPONENT_H
#define VIDEO_QUICKTIME_COMPONENT_H

#include "common/str.h"

#include "video/quicktime/types.h"

namespace QuickTime {

/**
 * Matching rule of the original: a zero field in the criteria is a wildcard.
 */
struct ComponentDescription {
	OSType type;
	OSType subType;
	OSType manufacturer;
	uint32 flags;
	uint32 flagsMask;

	ComponentDescription() : type(0), subType(0), manufacturer(0), flags(0), flagsMask(0) {}
	ComponentDescription(OSType t, OSType s, OSType m, uint32 f = 0, uint32 fm = 0)
		: type(t), subType(s), manufacturer(m), flags(f), flagsMask(fm) {}
};

struct ComponentInfo {
	Common::String name;
	Common::String info;
	uint32 version; // what GetComponentVersion answers
	ComponentInfo() : version(0) {}
};

typedef uint32 ComponentID; // 0: none
class ComponentInstance;    // owned by the manager; implementations only receive it back

enum RegisterFlags {
	kRegisterGlobal = 1 << 0, // visible to every client of the runtime (always the case for the legacy flavour)
	kRegisterNoDefault = 1 << 1
};

/**
 * What a component is. Built-in components and the ones that a game registers derive from it, usually
 * through one of the typed bases (DecompressorComponent, MediaHandlerComponent, ...) which decode the selector.
 * A component never sees the registry: the instance is its only handle on the manager.
 */
class Component {
public:
	virtual ~Component() {}

	/** Called once per OpenComponent. Return an error to refuse the instance. */
	virtual ComponentResult open(ComponentInstance *instance) { return kNoErr; }
	virtual void close(ComponentInstance *instance) {}

	/** The Register selector: a component that wants the message (flag) may refuse to stay registered by returning an error. */
	virtual ComponentResult onRegister(ComponentID id) { return kNoErr; }

	/** CanDo: whether the selector is implemented. */
	virtual bool canDo(int16 selector) const = 0;

	/** Selector protocol; negative selectors never arrive here (Open/Close/CanDo/Version are the methods above). */
	virtual ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) = 0;

	/** Per instance storage, as SetComponentInstanceStorage did. */
	static void *storage(const ComponentInstance *instance);
	static void setStorage(ComponentInstance *instance, void *storage);
};

/**
 * One interface, two flavours behind it: the legacy manager follows QuickTime 1
 * and 2, the modern one adds target, capture and delegate. The registry
 * (descriptor list, ordering, counting) is shared.
 */
class ComponentManager {
public:
	virtual ~ComponentManager() {}

	/** The implementation stays owned by the caller. */
	virtual ComponentID registerComponent(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 flags = 0) = 0;
	virtual void unregisterComponent(ComponentID id) = 0;

	virtual ComponentID findNext(ComponentID previous, const ComponentDescription &criteria) const = 0;
	virtual uint32 count(const ComponentDescription &criteria) const = 0;
	virtual bool describe(ComponentID id, ComponentDescription &description, ComponentInfo &info) const = 0;

	virtual ComponentInstance *open(ComponentID id) = 0;
	virtual void close(ComponentInstance *instance) = 0;

	/** Calls through the selector protocol; typed callers use the typed bases instead. */
	virtual ComponentResult call(ComponentInstance *instance, int16 selector, void *params) = 0;

	/** Modern flavour only: the legacy flavour answers kBadComponentSelector. */
	virtual ComponentResult delegate(ComponentInstance *instance, ComponentInstance *target, int16 selector, void *params) = 0;

	/** Bumps a counter when a component with the description exists (cheap check for engines that probe for a codec). */
	bool exists(const ComponentDescription &criteria) const { return count(criteria) != 0; }
};

} // End of namespace QuickTime

#endif
