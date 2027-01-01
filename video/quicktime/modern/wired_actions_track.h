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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_ACTIONS_TRACK_H
#define VIDEO_QUICKTIME_MODERN_WIRED_ACTIONS_TRACK_H

#include "common/ptr.h"
#include "graphics/cursor.h"

#include "video/quicktime/modern/wired.h"
#include "video/quicktime/vr/host_cursor.h"

namespace QuickTimeModern {

// What the track actions (2048 to 2057) and the track operands (2048 to 2059) share, and what the
// events of the pointer need to know about the cursor that an action put on the host.

/** What the sound handler of a track says about its tone controls; an error for a track that has no sound handler. */
QuickTime::ComponentResult wiredTrackBassAndTreble(ModernTrack &track, int16 &bass, int16 &treble);

/**
 * Set the tone controls of the track, in 8.8 steps of 1/32 dB: the limits of the action are -256
 * and 256. A track that has no sound handler answers an error.
 */
QuickTime::ComponentResult wiredSetTrackBassAndTreble(ModernTrack &track, int32 bass, int32 treble);

/** The number of ticks between two idle events of a track, as the handler of the track says; an error for a handler that has none. */
QuickTime::ComponentResult wiredTrackIdleFrequency(ModernTrack &track, int32 &frequency);

/**
 * Set the number of ticks between two idle events of the track; an error for a handler that has none.
 *
 * @param now  The ticks of the clock, 60 in a second.
 */
QuickTime::ComponentResult wiredSetTrackIdleFrequency(ModernTrack &track, int32 frequency, uint32 now);

/**
 * Where the cursor of an action goes. The host of the movies is the cursor manager, which is the default; a
 * program that shows cursors some other way, or a test, gives the cursor another place.
 */
class WiredCursorTarget {
public:
	virtual ~WiredCursorTarget() {}

	/** Show the picture of a cursor, which stays valid until the next call. */
	virtual void show(const Graphics::Cursor *cursor) = 0;

	/** Give the cursor back to the host. */
	virtual void restore() = 0;

	/** Whether a cursor is shown now. */
	virtual bool isShown() const = 0;
};

/**
 * The cursor that the action "set cursor" of a track puts on the host, and the two flags that the
 * original keeps about it: a cursor is on (it goes back to the arrow when the pointer moves to a place
 * that no action takes), and the action put it there during the move that is being handled (then it
 * stays).
 *
 * The pointer events of the controller drive the flags: at the start of the handling of a move it
 * clears the flag that an action set the cursor, and after the events of the move it gives the arrow
 * back when the cursor is on, no action set it and no track is under the pointer.
 */
class WiredActionCursor {
public:
	WiredActionCursor();

	/** Show a cursor, which the object keeps until another one comes or the arrow is asked; it owns it. */
	void show(Graphics::Cursor *cursor);

	/** Give the cursor back to the host, as "arrow". The flags stay as they are. */
	void setArrow();

	/** Whether a cursor of an action is on. */
	bool isActive() const { return _active; }
	void setActive(bool active) { _active = active; }

	/** Whether an action set the cursor since the flag was cleared. */
	bool wasSetByAction() const { return _setByAction; }
	void setSetByAction(bool setByAction) { _setByAction = setByAction; }

	/** Whether the cursors are put on the cursor manager, which is the default; a movie that the host handles itself says no. */
	void setManaged(bool managed) { _host.setManaged(managed); }

	/** Whether a cursor is on the host now. */
	bool isShown() const { return _target ? _target->isShown() : _host.shown(); }

	/** Put the cursors somewhere else than on the cursor manager; 0 goes back to it. The target is not owned. */
	void setTarget(WiredCursorTarget *target) { _target = target; }

private:
	QuickTimeVr::HostCursor _host;
	WiredCursorTarget *_target;
	Common::ScopedPtr<Graphics::Cursor> _cursor;
	bool _active;
	bool _setByAction;
};

/** The cursor of the track actions of an engine, 0 when the engine has none. */
WiredActionCursor *wiredActionCursor(WiredEngine &engine);

} // End of namespace QuickTimeModern

#endif
