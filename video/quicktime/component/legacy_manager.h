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

#ifndef VIDEO_QUICKTIME_COMPONENT_LEGACY_MANAGER_H
#define VIDEO_QUICKTIME_COMPONENT_LEGACY_MANAGER_H

#include "video/quicktime/component/manager.h"

namespace QuickTimeLegacy {

/**
 * The component manager of the releases 1.1, 2.01 and 2.12: the standard
 * selectors are Open, Close, CanDo, Version, Register and Target, a component
 * has no target chain and nothing is delegated.
 */
class ComponentManager : public QuickTime::ComponentManagerBase {
public:
	explicit ComponentManager(QuickTime::Version version);
	~ComponentManager() override;

	/**
	 * DelegateComponentCall is an entry of the original that does nothing and
	 * answers 0.
	 */
	QuickTime::ComponentResult delegate(QuickTime::ComponentInstance *instance, QuickTime::ComponentInstance *target, int16 selector, void *params) override;

protected:
	int16 lowestStandardSelector() const override { return QuickTime::kComponentTargetSelect; }
	bool keepsTarget() const override { return false; }

	/**
	 * A duplicate display component ('vhdw') registered behind an equal
	 * descriptor: the higher component version stays.
	 */
	QuickTime::ComponentID afterInsert(QuickTime::ComponentEntry *entry, QuickTime::ComponentEntry *exact) override;
};

} // End of namespace QuickTimeLegacy

#endif
