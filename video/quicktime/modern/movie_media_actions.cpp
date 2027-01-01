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

#include "video/quicktime/modern/movie_media.h"

#include "common/endian.h"

#include "video/quicktime/modern/controller.h"
#include "video/quicktime/modern/errors.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/track.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const OSType kTagAction = MKTAG('a', 'c', 't', 'n');
const OSType kTagWhich = MKTAG('w', 'h', 'i', 'c');
const OSType kTagParameter = MKTAG('p', 'a', 'r', 'm');

// The numbers of the actions that the handler sends to its movie: a status line, a restart at a time, a new rate, a link to an
// address and the message that the movie changed
const uint32 kSendStatusString = 0x1809;
const uint32 kSendRestartAtTime = 0x040E;
const uint32 kSendSetRate = 0x0401;
const uint32 kSendGoToUrl = 0x1802;
const uint32 kSendMovieChanged = 0x040D;

// The atom of an action: the number of the action, as the atoms of actions hold it
AtomContainer::Atom makeAction(AtomContainer &container, uint32 which) {
	container.create();

	AtomContainer::Atom action = 0;
	if (container.insertChild(0, kTagAction, 1, 0, nullptr, 0, &action) != kNoErr)
		return 0;

	byte number[4];
	WRITE_BE_UINT32(number, which);
	if (container.insertChild(action, kTagWhich, 1, 0, number, 4) != kNoErr)
		return 0;

	return action;
}

} // End of anonymous namespace

// An action that the handler gives to the movie that has the track: the list of actions is run as an event's
void MovieMediaHandler::runActionList(const AtomContainer &container) {
	ModernMovie *movie = host().ownerMovie();
	WiredActionList list;
	list.container = &container;
	list.parent = 0;

	WiredTarget target;
	target.track = host().ownerTrack();

	// The engine that the movie has runs them; a movie that has none makes one for the list
	if (movie->wired()) {
		movie->wired()->runActions(list, target, nullptr);
		return;
	}

	WiredEngine engine(*movie, movie->runtime().wiredHost());
	engine.runActions(list, target, nullptr);
}

void MovieMediaHandler::sendMovieChanged() {
	AtomContainer container;
	if (makeAction(container, kSendMovieChanged))
		runActionList(container);
}

void MovieMediaHandler::sendStatusString(const Common::String &text, uint32 flags) {
	AtomContainer container;
	const AtomContainer::Atom action = makeAction(container, kSendStatusString);
	if (!action)
		return;

	if (container.insertChild(action, kTagParameter, 0, 1, text.c_str(), text.size() + 1) != kNoErr)
		return;

	byte value[4];
	WRITE_BE_UINT32(value, flags);
	if (container.insertChild(action, kTagParameter, 0, 2, value, 4) != kNoErr)
		return;

	runActionList(container);
}

void MovieMediaHandler::sendRestartAtTime(TimeValue time, Fixed rate) {
	AtomContainer container;
	const AtomContainer::Atom action = makeAction(container, kSendRestartAtTime);
	if (!action)
		return;

	byte value[4];
	WRITE_BE_UINT32(value, (uint32)time);
	if (container.insertChild(action, kTagParameter, 0, 1, value, 4) != kNoErr)
		return;

	WRITE_BE_UINT32(value, (uint32)rate);
	if (container.insertChild(action, kTagParameter, 0, 2, value, 4) != kNoErr)
		return;

	runActionList(container);
}

void MovieMediaHandler::sendSetRate(Fixed rate) {
	AtomContainer container;
	const AtomContainer::Atom action = makeAction(container, kSendSetRate);
	if (!action)
		return;

	byte value[4];
	WRITE_BE_UINT32(value, (uint32)rate);
	if (container.insertChild(action, kTagParameter, 0, 1, value, 4) != kNoErr)
		return;

	runActionList(container);
}

void MovieMediaHandler::sendGoToUrl(const Common::String &url) {
	AtomContainer container;
	const AtomContainer::Atom action = makeAction(container, kSendGoToUrl);
	if (!action)
		return;

	if (container.insertChild(action, kTagParameter, 0, 1, url.c_str(), url.size() + 1) != kNoErr)
		return;

	runActionList(container);
}

// The controller of a movie that plays in the track reports to the track what it is told to do: a movie that follows the
// time of the track does not play by itself, the track is asked to
bool MovieMediaHandler::childControllerFilter(StandardController &controller, int16 &action, void *parameter, void *refCon) {
	MovieChild *child = static_cast<MovieChild *>(refCon);
	return child->owner->childAction(*child, action, parameter);
}

bool MovieMediaHandler::childAction(MovieChild &child, int16 &action, void *parameter) {
	switch (action) {
	case kActionPlay:
		if ((&child == _child.get() || &child == _nextChild.get()) && child.followsParentTime) {
			_childPlaysItself = true;
			sendSetRate((Fixed)(intptr)parameter);
			return true;
		}

		break;
	case kActionControllerSizeChanged:
	case kActionMovieEdited: {
		// The movie changed: what it is natural size is, and where the movies of the track go, is looked at again
		const Common::Rect natural = child.movie->naturalBounds();
		if (natural != child.naturalBounds) {
			child.naturalBounds = natural;
			if (_child) {
				applySpatialAdjustment(*_child, true);
				updateChildBox(*_child);
				setChildDisplayClip(*_child);
			}
		}

		refreshTimingAndElements(true);
		sendMovieChanged();
		return false;
	}
	case kActionLinkToURL:
		if (&child == _child.get() && parameter) {
			sendGoToUrl(*static_cast<Common::String *>(parameter));
			return true;
		}

		break;
	case kActionRestartAtTime:
		if (&child == _child.get() && child.followsParentTime && parameter) {
			const ControllerRestart *restart = static_cast<const ControllerRestart *>(parameter);
			_childPlaysItself = true;
			sendRestartAtTime(childToParentTime(child, restart->startTime), restart->rate);
			return true;
		}

		break;
	default:
		break;
	}

	return false;
}

} // End of namespace QuickTimeModern
