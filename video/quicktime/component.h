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
 * Matching rule of the original: a zero field in the criteria is a wildcard, and the flags
 * match under the mask: (mask & entry.flags) == (mask & criteria.flags).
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

typedef uint32 ComponentID; // 0: none; never reused after the component is unregistered
class ComponentInstance;    // owned by the manager; implementations only receive it back

/**
 * ComponentDescription::flags: the component wants the Register message when it
 * is registered (cmpWantsRegisterMessage).
 */
static const uint32 kComponentWantsRegisterMessage = 0x80000000u;

enum RegisterFlags {
	kRegisterGlobal = 1 << 0,          // visible to every client of the runtime (always the case for the legacy flavour)
	kRegisterNoDefault = 1 << 1,       // behind every component of its type, so it is not the default (registerComponentAfterExisting)
	kRegisterWantsUnregister = 1 << 2, // modern flavour: the component is told when it is unregistered (componentWantsUnregister)
	kRegisterOwned = 1 << 3            // the manager deletes the component object when the registration ends (one registration per object)
};

/**
 * The fields of its description that a new default component stands for any
 * value of (SetDefaultComponent).
 */
enum DefaultComponentFlags {
	kDefaultComponentIdentical = 0,
	kDefaultComponentAnyFlags = 1,
	kDefaultComponentAnyManufacturer = 2,
	kDefaultComponentAnySubType = 4
};

/** The standard selectors of every component. */
enum StandardSelector {
	kComponentOpenSelect = -1,
	kComponentCloseSelect = -2,
	kComponentCanDoSelect = -3,       // params: const int16 *, the selector that is asked about
	kComponentVersionSelect = -4,
	kComponentRegisterSelect = -5,
	kComponentTargetSelect = -6,      // params: the ComponentInstance that is the top of the call chain
	kComponentUnregisterSelect = -7   // modern flavour only
};

/** Answers of the Component Manager (Errors.h of the SDK). */
enum {
	kInvalidComponentID = -3000,
	kValidInstancesExist = -3001,
	kComponentNotCaptured = -3002,
	kComponentDontRegister = -3003,
	kCantOpenHandler = -2004
};

/**
 * What a component is. Built-in components and the ones that a game registers derive from it,
 * usually through one of the typed bases (DecompressorComponent, DataHandlerComponent, ...) which
 * decode the selector. A component never sees the registry: the instance is its only handle on the
 * manager.
 */
class Component {
public:
	virtual ~Component() {}

	/**
	 * Called once per OpenComponent. Return an error to refuse the instance;
	 * the manager then closes it.
	 */
	virtual ComponentResult open(ComponentInstance *instance) { return kNoErr; }
	virtual void close(ComponentInstance *instance) {}

	/**
	 * The Register selector: a component that wants the message (flag) may
	 * refuse to stay registered by returning an error.
	 */
	virtual ComponentResult onRegister(ComponentID id) { return kNoErr; }

	/**
	 * The Unregister selector (modern flavour): only for components registered
	 * with kRegisterWantsUnregister that were opened.
	 */
	virtual ComponentResult onUnregister(ComponentID id) { return kNoErr; }

	/**
	 * The Target selector: `target` is the top of the call chain;
	 * Component::target() answers it too.
	 */
	virtual ComponentResult onTarget(ComponentInstance *instance, ComponentInstance *target) { return kNoErr; }

	/** CanDo: whether the selector is implemented. */
	virtual bool canDo(int16 selector) const = 0;

	/**
	 * Selector protocol; negative selectors never arrive here
	 * (Open/Close/CanDo/Version/Register/Target are the methods above).
	 */
	virtual ComponentResult dispatch(ComponentInstance *instance, int16 selector, void *params) = 0;

	/** Per instance storage, as SetComponentInstanceStorage did. */
	static void *storage(const ComponentInstance *instance);
	static void setStorage(ComponentInstance *instance, void *storage);

	static ComponentID componentOf(const ComponentInstance *instance);

	/**
	 * The top of the call chain (modern flavour); the instance itself until a
	 * target is set.
	 */
	static ComponentInstance *target(const ComponentInstance *instance);

	/**
	 * The error of the instance, as SetComponentInstanceError /
	 * GetComponentInstanceError did. Reading it clears it.
	 */
	static void setError(ComponentInstance *instance, ComponentResult error);
	static ComponentResult takeError(ComponentInstance *instance);
};

/**
 * One interface, two flavours behind it: the legacy manager follows QuickTime 1
 * and 2, the modern one adds target, capture and delegate. The registry
 * (descriptor list, ordering, counting) is shared.
 */
class ComponentManager {
public:
	virtual ~ComponentManager() {}

	/**
	 * The implementation stays owned by the caller (unless kRegisterOwned). Returns 0 when the
	 * component refuses to stay registered, or when it is a lost duplicate of a display component.
	 */
	virtual ComponentID registerComponent(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 flags = 0) = 0;

	/**
	 * kInvalidComponentID for an unknown component, kValidInstancesExist while
	 * it has open instances.
	 */
	virtual ComponentResult unregisterComponent(ComponentID id) = 0;

	/** Closes the instances of the component first, then unregisters it. */
	virtual ComponentResult closeAndUnregister(ComponentID id) = 0;

	/**
	 * The component after `previous` in registry order that matches, or the
	 * first one for 0 or an unknown `previous`.
	 */
	virtual ComponentID findNext(ComponentID previous, const ComponentDescription &criteria) const = 0;
	virtual uint32 count(const ComponentDescription &criteria) const = 0;

	/**
	 * Like GetComponentInfo: the flags mask of the description answers the
	 * component id.
	 */
	virtual bool describe(ComponentID id, ComponentDescription &description, ComponentInfo &info) const = 0;

	/**
	 * Moves the component in front of the components that its description
	 * (minus the ignored fields) stands for.
	 */
	virtual ComponentResult setDefault(ComponentID id, uint16 flags) = 0;

	/**
	 * Hides a component from findNext/count. Answers the captured id, 0 when it
	 * was captured already, or an error.
	 */
	virtual ComponentResult capture(ComponentID captured, ComponentID capturing) = 0;
	virtual ComponentResult uncapture(ComponentID id) = 0;

	/**
	 * Changes every time the list of components changes
	 * (GetComponentListModSeed).
	 */
	virtual uint32 listModSeed() const = 0;

	/** Open instances of a component (CountComponentInstances). */
	virtual uint32 countInstances(ComponentID id) const = 0;

	/**
	 * Opens an instance and sends it the Open message; 0 when the component is
	 * unknown or refuses to open.
	 */
	virtual ComponentInstance *open(ComponentID id) = 0;

	/**
	 * OpenAComponent: answers why there is no instance. kInvalidComponentID for an unknown
	 * component, otherwise the answer of the component to the Open message (the instance is closed
	 * again). The default only knows open() and answers kCantOpenHandler.
	 */
	virtual ComponentResult openComponent(ComponentID id, ComponentInstance *&instance) {
		instance = open(id);
		return instance ? (ComponentResult)kNoErr : (ComponentResult)kCantOpenHandler;
	}

	/**
	 * Sends the Close message and releases the instance; kInvalidComponentID
	 * for an instance that is not open.
	 */
	virtual ComponentResult close(ComponentInstance *instance) = 0;

	/**
	 * Calls through the selector protocol; typed callers use the typed bases instead. Answers
	 * kBadComponentInstance for an instance that is not open and kBadComponentSelector for a
	 * selector that the component type does not have.
	 */
	virtual ComponentResult call(ComponentInstance *instance, int16 selector, void *params) = 0;

	/**
	 * Forwards a call that `instance` does not handle to its base component `target`
	 * (DelegateComponentCall). Modern flavour only: the legacy flavour has no such protocol and
	 * answers 0 as the original did.
	 */
	virtual ComponentResult delegate(ComponentInstance *instance, ComponentInstance *target, int16 selector, void *params) = 0;

	/**
	 * GetComponentInstanceError (reading clears it) and
	 * SetComponentInstanceError; kInvalidComponentID for an instance that is
	 * not open.
	 */
	virtual ComponentResult instanceError(ComponentInstance *instance) = 0;
	virtual void setInstanceError(ComponentInstance *instance, ComponentResult error) = 0;

	/**
	 * Whether a component matches the criteria: the cheap check for engines
	 * that probe for a codec.
	 */
	bool exists(const ComponentDescription &criteria) const { return count(criteria) != 0; }

	/** ComponentFunctionImplemented. */
	ComponentResult canDo(ComponentInstance *instance, int16 selector) {
		return call(instance, kComponentCanDoSelect, &selector);
	}

	/** GetComponentVersion. */
	ComponentResult version(ComponentInstance *instance) {
		return call(instance, kComponentVersionSelect, nullptr);
	}

	/** ComponentSetTarget. */
	ComponentResult setTarget(ComponentInstance *instance, ComponentInstance *target) {
		return call(instance, kComponentTargetSelect, target);
	}

	/** Opens the first component of the type (any subtype for 0) that opens. */
	ComponentInstance *openDefault(OSType type, OSType subType) {
		ComponentDescription criteria(type, subType, 0);
		for (ComponentID id = findNext(0, criteria); id != 0; id = findNext(id, criteria)) {
			ComponentInstance *instance = open(id);
			if (instance)
				return instance;
		}
		return nullptr;
	}
};

} // End of namespace QuickTime

#endif
