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

#ifndef VIDEO_QUICKTIME_COMPONENT_MANAGER_H
#define VIDEO_QUICKTIME_COMPONENT_MANAGER_H

#include "common/array.h"
#include "common/noncopyable.h"

#include "video/quicktime/component.h"
#include "video/quicktime/component/registry.h"

namespace QuickTime {

/**
 * What the two managers share: the registry, the instances and the call
 * protocol. The legacy flavour and the modern flavour (target, delegate, the
 * Unregister message) only differ in the hooks and in `delegate`.
 */
class ComponentManagerBase : public ComponentManager, private Common::NonCopyable {
public:
	explicit ComponentManagerBase(Version version);
	~ComponentManagerBase() override;

	ComponentID registerComponent(const ComponentDescription &description, const ComponentInfo &info, Component *component, uint32 flags = 0) override;
	ComponentResult unregisterComponent(ComponentID id) override;
	ComponentResult closeAndUnregister(ComponentID id) override;
	ComponentID findNext(ComponentID previous, const ComponentDescription &criteria) const override;
	uint32 count(const ComponentDescription &criteria) const override;
	bool describe(ComponentID id, ComponentDescription &description, ComponentInfo &info) const override;
	ComponentResult setDefault(ComponentID id, uint16 flags) override;
	ComponentResult capture(ComponentID captured, ComponentID capturing) override;
	ComponentResult uncapture(ComponentID id) override;
	uint32 listModSeed() const override { return _listModSeed; }
	uint32 countInstances(ComponentID id) const override;
	ComponentInstance *open(ComponentID id) override;
	ComponentResult openComponent(ComponentID id, ComponentInstance *&instance) override;
	ComponentResult close(ComponentInstance *instance) override;
	ComponentResult call(ComponentInstance *instance, int16 selector, void *params) override;
	ComponentResult instanceError(ComponentInstance *instance) override;
	void setInstanceError(ComponentInstance *instance, ComponentResult error) override;

protected:
	/**
	 * The lowest standard selector that the flavour answers; a lower one is a
	 * bad selector.
	 */
	virtual int16 lowestStandardSelector() const = 0;

	/**
	 * Called with the entry that registerComponent just inserted and the equal entry that it went
	 * behind (0 when there is none). Answers the id to hand out, or 0 when the registration did not
	 * survive.
	 */
	virtual ComponentID afterInsert(ComponentEntry *entry, ComponentEntry *exact);

	/**
	 * Called when the component is about to be unregistered, after the check
	 * for open instances.
	 */
	virtual void beforeRemove(ComponentEntry *entry);

	/**
	 * Whether the Target selector is recorded on the instance
	 * (Component::target) before the component is told.
	 */
	virtual bool keepsTarget() const = 0;

	/**
	 * Closes every instance and unregisters every component; a flavour calls it
	 * from its destructor, before its own state goes away.
	 */
	void shutdown();

	/**
	 * CallComponent on a component: opens an instance, sends the selector and
	 * closes the instance again.
	 */
	ComponentResult callOnComponent(ComponentID id, int16 selector, void *params);

	/** The entry of an instance that is open, or 0. */
	ComponentEntry *entryOf(const ComponentInstance *instance) const;

	const Version _version;
	ComponentRegistry _registry;

private:
	enum {
		kReuseAfterReleases = 16 // a released record is not handed out again before this many others were released
	};

	ComponentInstance *allocateInstance(ComponentEntry *entry);
	void releaseInstance(ComponentInstance *instance);
	ComponentInstance *firstInstanceOf(const ComponentEntry *entry) const;

	Common::Array<ComponentInstance *> _instances;     // every record ever allocated
	Common::Array<ComponentInstance *> _freeInstances; // the released ones, oldest first
	uint32 _listModSeed;
};

} // End of namespace QuickTime

#endif
