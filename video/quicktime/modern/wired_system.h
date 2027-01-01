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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_SYSTEM_H
#define VIDEO_QUICKTIME_MODERN_WIRED_SYSTEM_H

#include "video/quicktime/modern/wired.h"

namespace QuickTimeModern {

/**
 * The actions that run lists of actions and talk to the host: Case and While, opening a URL, the
 * message and status lines, sending an event to a sprite or a track, running a compressed list, and
 * the focus of the keys (5.02).
 *
 * The state of the keys lives here because the actions that set it and the delivery of the events that
 * read it both belong to the engine: the key focus is the track and the object that get the keys (0 for
 * none) and the flag says that the event that is being run asked for its key not to be passed on.
 */
class WiredSystemActions : public WiredActionHandler {
public:
	explicit WiredSystemActions(ModernMovie &movie);

	QuickTime::ComponentResult execute(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action) override;

	ModernTrack *focusTrack() const { return _focusTrack; }
	int32 focusObject() const { return _focusObject; }
	void setFocus(ModernTrack *track, int32 objectId) {
		_focusTrack = track;
		_focusObject = objectId;
	}

	bool dontPassKeyEvent() const { return _dontPassKeyEvent; }
	void setDontPassKeyEvent(bool dontPass) { _dontPassKeyEvent = dontPass; }

private:
	QuickTime::ComponentResult runTests(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult runLoop(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult openUrl(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult sendEvent(WiredContext &context, int32 command, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult showDebugText(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult showStatusText(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult runCompressedActions(WiredContext &context, const WiredActionList &actions, WiredAtom action);
	QuickTime::ComponentResult setFocusTarget(WiredContext &context, const WiredActionList &actions, WiredAtom action);

	ModernMovie &_movie;
	ModernTrack *_focusTrack;
	int32 _focusObject;
	bool _dontPassKeyEvent;
	int _eventDepth;
};

/**
 * The system actions of an engine, where the state of the keys is, or 0 when the engine has none
 * (an engine made by hand with no factory run).
 */
WiredSystemActions *wiredSystemActions(WiredEngine &engine);

} // End of namespace QuickTimeModern

#endif
