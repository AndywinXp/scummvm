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

	/**
	 * The track that comes after a track in the order the tracks are composed in that can have the focus of
	 * the keyboard (an enabled track whose handler has the characteristic of taking keys), or the first one
	 * when the track is 0. 0 when there is none.
	 */
	ModernTrack *nextKeyFocusTrack(const ModernTrack *track) const;

	/** The same, going the other way: the one before the track, the last one when the track is 0. */
	ModernTrack *previousKeyFocusTrack(const ModernTrack *track) const;

	/**
	 * Step to the next object that can have the focus: the next one in the track, else the first of
	 * the next track that has one. The track and the object are those that have the focus, or 0 for none;
	 * the track ends as 0 when there is no more.
	 */
	void advanceKeyFocus(ModernTrack *&track, int32 &objectId, bool backwards) const;

	/**
	 * Move the focus of the keyboard to an object: the object that had it is told that it has not any more,
	 * and the new one is asked to take it.
	 *
	 * @return whether the object has the focus now
	 */
	bool setKeyFocusTarget(ModernTrack *track, int32 objectId);

	/** Whether an object of a track takes the focus of the keyboard. */
	bool acceptsKeyFocus(ModernTrack *track, int32 objectId) const;

	/**
	 * The key that moves the focus to the next object, or to the previous one with the shift key.
	 *
	 * @return whether the focus moved
	 */
	bool moveKeyFocus(bool backwards);

	/** The controller lets go of its focus (the movie is not in front any more, or the controller is taken away). */
	void dropKeyFocus();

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
};

/**
 * The system actions of an engine, where the state of the keys is, or 0 when the engine has none
 * (an engine made by hand with no factory run).
 */
WiredSystemActions *wiredSystemActions(WiredEngine &engine);

} // End of namespace QuickTimeModern

#endif
