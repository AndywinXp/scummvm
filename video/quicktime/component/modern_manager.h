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

#ifndef VIDEO_QUICKTIME_COMPONENT_MODERN_MANAGER_H
#define VIDEO_QUICKTIME_COMPONENT_MODERN_MANAGER_H

#include "video/quicktime/component/manager.h"

namespace QuickTimeModern {

/**
 * The component manager of the releases 3.0, 4.1.2 and 5.02. It adds to the legacy one the
 * Unregister selector, the target of an instance (the top of the call chain) and the delegate call
 * that the standard movie controller and the VR controllers rely on.
 */
class ComponentManager : public QuickTime::ComponentManagerBase {
public:
	explicit ComponentManager(QuickTime::Version version);
	~ComponentManager() override;

	QuickTime::ComponentResult delegate(QuickTime::ComponentInstance *instance, QuickTime::ComponentInstance *target, int16 selector, void *params) override;

protected:
	int16 lowestStandardSelector() const override { return QuickTime::kComponentUnregisterSelect; }
	bool keepsTarget() const override { return true; }

	/**
	 * The Unregister message goes to the components that asked for it and were
	 * opened before.
	 */
	void beforeRemove(QuickTime::ComponentEntry *entry) override;
};

} // End of namespace QuickTimeModern

#endif
