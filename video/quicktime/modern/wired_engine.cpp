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

#include "video/quicktime/modern/wired_internal.h"

#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/media.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"
#include "video/quicktime/modern/wired_system.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kActionAtom = MKTAG('a', 'c', 't', 'n');
const OSType kWhichAtom = MKTAG('w', 'h', 'i', 'c');
const OSType kCustomAtom = MKTAG('c', 'u', 's', 't');

// The code that an old release gave to opening a URL, which every release takes for the code that it has now
const int32 kOldGoToUrl = 3077;
const int32 kGoToUrl = 6146;

// The codes of the actions that the first group of the original's handlers is made of
const int32 kFirstTimeStackAction = 6149;
const int32 kLastTimeStackAction = 6152;

/**
 * The handler of the original that a range of codes belongs to. The original tests the code against
 * the end of each range in turn, and the ends are not the same in the three releases.
 */
enum Route {
	kRouteMovie,
	kRouteTrack,
	kRouteSprite,
	kRouteVr,
	kRouteMusic,
	kRouteSystem,
	kRouteSpriteTrack,
	kRouteNothing,       // up to 0x2000: nothing to do
	kRouteMedia,         // 3.0: what is above is handed to the media handler of the track
	kRouteOther          // QuickTime Draw 3D, Flash, movies in tracks, text and lists
};

Route routeOf(Version version, int32 command) {
	if (version >= kVersion4_12) {
		if (command <= 1038 || (command >= kFirstTimeStackAction && command <= kLastTimeStackAction))
			return kRouteMovie;

		if (command <= (version >= kVersion5_02 ? 2057 : 2055))
			return kRouteTrack;

		if (command <= 3083)
			return kRouteSprite;

		if (command <= (version >= kVersion5_02 ? 4103 : 4100))
			return kRouteVr;

		if (command <= 5121)
			return kRouteMusic;

		if (command <= (version >= kVersion5_02 ? 6163 : 6158))
			return kRouteSystem;

		if (command <= 7174)
			return kRouteSpriteTrack;

		if (command <= 0x2000)
			return kRouteNothing;

		return command <= (version >= kVersion5_02 ? 13319 : 11265) ? kRouteOther : kRouteNothing;
	}

	if (command <= 1037)
		return kRouteMovie;

	if (command <= 2053)
		return kRouteTrack;

	if (command <= 3083)
		return kRouteSprite;

	if (command <= 4100)
		return kRouteVr;

	if (command <= 5121)
		return kRouteMusic;

	if (command <= 6152)
		return kRouteSystem;

	if (command <= 7168)
		return kRouteSpriteTrack;

	return command <= 0x2000 ? kRouteNothing : kRouteMedia;
}

/**
 * Whether the handler that is registered for a code is the one that the release sends the code to.
 * The handlers are made for the codes of 5.02, which has all of them; a code that an older release
 * does not have goes to a different handler there, which does not know it.
 */
bool routeHasHandler(Version version, int32 command) {
	const Route route = routeOf(version, command);
	if (route == routeOf(kVersion5_02, command))
		return true;

	// 3.0 keeps the time stack with the system actions; the movie actions make it here
	return version < kVersion4_12 && command >= kFirstTimeStackAction && command <= kLastTimeStackAction;
}

/** What the handler of a route answers for a code that it does not have. */
ComponentResult answerForUnknownCode(Version version, Route route) {
	switch (route) {
	case kRouteMovie:
	case kRouteTrack:
	case kRouteSprite:
	case kRouteVr:
		return kParamErr;
	case kRouteSpriteTrack:
		return version >= kVersion4_12 ? (ComponentResult)kParamErr : (ComponentResult)kNoErr;
	case kRouteMedia:
	case kRouteOther:
		return kWiredUnimplemented;
	default:
		return kNoErr;
	}
}

} // End of anonymous namespace

WiredEngine::WiredEngine(ModernMovie &movie, WiredHost *host) : _movie(movie), _host(host) {
	registerWiredPackages(*this);
}

WiredEngine::~WiredEngine() {
}

ComponentResult WiredEngine::runActions(const WiredActionList &actions, const WiredTarget &target, const WiredEvent *event) {
	WiredContext context(*this, event, target);
	if (!actions.container)
		return kNoErr;

	// Every action of the event is run, whatever the ones before it answered
	const uint count = actions.container->countChildren(actions.parent, kActionAtom);
	for (uint index = 1; index <= count; index++) {
		const WiredAtom action = actions.container->findChild(actions.parent, kActionAtom, index);
		runAction(context, actions, action);
	}

	return kNoErr;
}

ComponentResult WiredEngine::runAction(WiredContext &context, const WiredActionList &actions, WiredAtom action) {
	if (!actions.container || !action)
		return kParamErr;

	const AtomContainer &container = *actions.container;
	const WiredAtom whichAtom = container.findChild(action, kWhichAtom, 1);
	if (!whichAtom)
		return kNoErr;

	int32 command = 0;
	const ComponentResult error = wiredReadLong(container, whichAtom, command);
	if (error != kNoErr)
		return error;

	const Version version = _movie.runtime().version();

	// An action that a component of the movie carries out has nothing to run here
	if (version >= kVersion4_12 && container.findChild(action, kCustomAtom, 1))
		return kWiredUnimplemented;

	if (command == kOldGoToUrl)
		command = kGoToUrl;

	const Route route = routeOf(version, command);
	if (route == kRouteNothing)
		return kNoErr;

	if (!routeHasHandler(version, command))
		return answerForUnknownCode(version, route);

	// A code of the group that no handler has is not an action of the release
	WiredActionHandler *handler = findActionHandler(command);
	if (!handler)
		return answerForUnknownCode(version, route);

	return handler->execute(context, command, actions, action);
}

ComponentResult WiredEngine::deliver(ModernTrack &track, int32 objectId, const WiredEvent &event) {
	MediaHandler *handler = track.handler();
	if (!handler)
		return kInvalidMedia;

	const Version version = _movie.runtime().version();

	WiredActionList list;
	bool notHandled = false;
	ComponentResult result = handler->actionsForEvent(event, objectId, list, notHandled);

	WiredTarget target;
	target.track = &track;
	target.objectId = objectId;

	if (version >= kVersion5_02) {
		// A handler that took the event for itself (a key that a text track used) says that it is not to be passed on
		bool dontPass = false;
		if (result == kWiredEventDontPass) {
			dontPass = true;
			result = kNoErr;
		}

		if (result == kNoErr && list.container) {
			WiredSystemActions *system = wiredSystemActions(*this);
			if (system)
				system->setDontPassKeyEvent(false);

			runActions(list, target, &event);
			dontPass = dontPass || (system && system->dontPassKeyEvent());
		}

		return result != kNoErr || !dontPass ? result : kWiredEventDontPass;
	}

	if (version >= kVersion4_12) {
		// A track that does not take the event is told apart from one that has no actions for it
		if (result != kNoErr)
			return result;

		if (list.container)
			runActions(list, target, &event);

		return notHandled ? kWiredEventNotHandled : kNoErr;
	}

	if (result == kNoErr && list.container)
		runActions(list, target, &event);

	return result;
}

} // End of namespace QuickTimeModern
