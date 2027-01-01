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

#ifndef VIDEO_QUICKTIME_LEGACY_CONTROLLER_COMPONENT_H
#define VIDEO_QUICKTIME_LEGACY_CONTROLLER_COMPONENT_H

#include "video/quicktime/component/typed_components.h"
#include "video/quicktime/runtime.h"

namespace QuickTimeLegacy {

class LegacyRuntime;

/** The parameter of the calls by selector that give a controller a movie or ask for it. */
struct ControllerCallMovie {
	QuickTime::Movie *movie;

	ControllerCallMovie() : movie(nullptr) {}
};

/**
 * The movie controller of QuickTime 1.1, 2.01 and 2.12 as a component that a host opens through the
 * manager: {'play', 'std ', 'appl'}. An instance of it controls the movie that it was given
 * (kControllerSetMovie) through the standard controller that the movie has, so that a host that works
 * with components and one that works with the movie see the same controller. The other selectors are
 * those that the standard controller decodes.
 *
 * The standard function that answers whether a selector is implemented is empty in all three
 * releases: CanDo answers no for every selector.
 */
class ControllerProxy : public QuickTime::ControllerComponent {
public:
	explicit ControllerProxy(LegacyRuntime &runtime);

	QuickTime::ComponentResult open(QuickTime::ComponentInstance *instance) override;
	bool canDo(int16 selector) const override { return false; }
	QuickTime::ComponentResult dispatch(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

protected:
	QuickTime::ComponentResult controllerCall(QuickTime::ComponentInstance *instance, int16 selector, void *params) override;

private:
	LegacyRuntime &_runtime;
};

} // End of namespace QuickTimeLegacy

#endif
