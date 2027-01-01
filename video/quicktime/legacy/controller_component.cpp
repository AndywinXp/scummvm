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

#include "video/quicktime/legacy/controller_component.h"

#include "video/quicktime/legacy/controller.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

ControllerProxy::ControllerProxy(LegacyRuntime &runtime) : ControllerComponent(runtime.version() == kVersion1_1 ? 22 : 24), _runtime(runtime) {
}

ComponentResult ControllerProxy::open(ComponentInstance *instance) {
	setStorage(instance, nullptr);
	return kNoErr;
}

ComponentResult ControllerProxy::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	if (selector < 0 || (uint)selector >= selectorCount())
		return kBadComponentSelector;

	return controllerCall(instance, selector, params);
}

ComponentResult ControllerProxy::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kControllerSetMovie:
	case kControllerNewMovieController: {
		// The movie that the runtime holds gets its standard controller, which stays hidden until it is shown
		LegacyMovie *movie = _runtime.findMovie(static_cast<ControllerCallMovie *>(params)->movie);
		if (!movie)
			return kBadComponentInstance;

		if (!movie->controller())
			movie->setControllerVisible(false);

		setStorage(instance, movie->controller());
		return kNoErr;
	}
	case kControllerRemoveMovie:
		setStorage(instance, nullptr);
		return kNoErr;
	default:
		break;
	}

	// The other selectors are the controller's
	StandardController *controller = static_cast<StandardController *>(storage(instance));
	if (selector == kControllerGetMovie) {
		static_cast<ControllerCallMovie *>(params)->movie = controller ? controller->movie() : nullptr;
		return kNoErr;
	}

	if (!controller)
		return kBadComponentInstance;

	return controller->dispatch(instance, selector, params);
}

} // End of namespace QuickTimeLegacy
