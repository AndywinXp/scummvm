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

#include "video/quicktime/modern/controller_component.h"

#include "common/endian.h"

#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// The selectors that give the controller a movie or take it away
const int16 kSelectorSetMovie = 2;
const int16 kSelectorRemoveAMovie = 3;
const int16 kSelectorRemoveAllMovies = 6;

// The version that the component answers: the release's own
uint32 versionOf(Version version) {
	if (version >= kVersion5_02)
		return 0x30015;

	return version >= kVersion4_12 ? 0x30011 : 0x30009;
}

} // End of anonymous namespace

ControllerProxy::ControllerProxy(ModernRuntime &runtime) : ControllerComponent(0), _runtime(runtime) {
}

ComponentResult ControllerProxy::open(ComponentInstance *instance) {
	setStorage(instance, nullptr);
	return kNoErr;
}

bool ControllerProxy::canDo(int16 selector) const {
	if (selector == kSelectorSetMovie || selector == kSelectorRemoveAMovie || selector == kSelectorRemoveAllMovies)
		return true;

	return StandardController::answers(selector);
}

ComponentResult ControllerProxy::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	if (!canDo(selector))
		return kBadComponentSelector;

	return controllerCall(instance, selector, params);
}

ComponentResult ControllerProxy::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kSelectorSetMovie: {
		// A movie of the runtime has a standard controller, hidden until it is shown
		const Movie *wanted = static_cast<ControllerCallMovie *>(params)->movie;
		for (uint i = 0; i < _runtime.movieCount(); i++) {
			if (_runtime.movieAt(i) == wanted) {
				setStorage(instance, _runtime.movieAt(i));
				return kNoErr;
			}
		}

		return kBadComponentInstance;
	}
	case kSelectorRemoveAMovie:
	case kSelectorRemoveAllMovies:
		setStorage(instance, nullptr);
		return kNoErr;
	default:
		break;
	}

	ModernMovie *movie = static_cast<ModernMovie *>(storage(instance));
	if (!movie)
		return kBadComponentInstance;

	return movie->wiredController()->dispatch(instance, selector, params);
}

void registerStandardController(QuickTime::ComponentManager &manager, ModernRuntime &runtime) {
	ComponentInfo info;
	info.name = "Movie Controller";
	info.info = "Assists applications playing and editing QuickTime movies";
	info.version = versionOf(runtime.version());

	ControllerProxy *proxy = new ControllerProxy(runtime);
	if (!manager.registerComponent(ComponentDescription(kControllerComponentType, MKTAG(0, 's', 't', 'd'), MKTAG('a', 'p', 'p', 'l')), info, proxy, kRegisterOwned))
		delete proxy;
}

} // End of namespace QuickTimeModern
