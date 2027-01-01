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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_COMPONENT_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_COMPONENT_H

#include "video/quicktime/component.h"
#include "video/quicktime/component/typed_components.h"

namespace QuickTimeModern {

class ModernRuntime;

/**
 * The standard movie controller as a component that a host opens through the manager: {'play',
 * '\0std', 'appl'}. An instance of it controls the movie that it was given (the selector that sets
 * the movie) through the standard controller that the movie has, shown or hidden, so that a host that
 * works with components and one that works with the movie see the same controller. The selectors
 * that it answers are those that make sense without windows: the ones of the standard controller of a
 * movie (StandardController::canDo) and the ones that give it the movie or take it away.
 */
class ControllerProxy : public QuickTime::ControllerComponent {
public:
	explicit ControllerProxy(ModernRuntime &runtime);

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	bool canDo(int16 selector) const override;
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

protected:
	QuickTime::ComponentResult controllerCall(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

private:
	ModernRuntime &_runtime;
};

/** Register the standard controller of the release in the manager of the runtime. */
void registerStandardController(QuickTime::ComponentManager &manager, ModernRuntime &runtime);

} // End of namespace QuickTimeModern

#endif
