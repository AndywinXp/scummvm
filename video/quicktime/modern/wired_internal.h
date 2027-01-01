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

#ifndef VIDEO_QUICKTIME_MODERN_WIRED_INTERNAL_H
#define VIDEO_QUICKTIME_MODERN_WIRED_INTERNAL_H

#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_numbers.h"

namespace QuickTimeModern {

// What the engine, the target resolution and the movie and system actions share. The handlers of the
// other groups of actions do not need it, except for the two constants and the event record.

/** unimpErr of the original headers: what an action that this library does not carry out answers. */
static const QuickTime::ComponentResult kWiredUnimplemented = -4;

/**
 * What deliver() answers, from 4.1.2 on, when the track does not take the event at all, which is not
 * the same as taking it and having no actions.
 */
static const QuickTime::ComponentResult kWiredEventNotHandled = -12345;

/**
 * What a handler answers in 5.02 when it took the event for itself and the event is not to be passed on
 * (a key that a text track used), and what deliver() answers then.
 */
static const QuickTime::ComponentResult kWiredEventDontPass = -2129;

/** The result of resolving the movie that an action or an operand is for. */
struct WiredMovieTarget {
	ModernMovie *movie;          // 0 when no movie is meant: the action answers invalidMovie
	WiredAtom targetAtom;        // The innermost `targ` atom that was looked at, 0 for none
	bool external;               // The target names a movie by name or ID, which another controller owns

	WiredMovieTarget() : movie(nullptr), targetAtom(0), external(false) {}
};

/**
 * The movie that a `targ` atom names (or the movie of the event when there is none). A target atom
 * is given, or else the one that the action atom holds. The movie of the engine, a movie that a track of
 * movies plays (named by the track, or by the name or the ID that the movie gives itself) and the
 * movie that plays the movie of the engine, or the one above it, can be named; a movie that another
 * controller owns is not there.
 *
 * @param searchMovie  The movie that the names are looked for in; 0 for the movie of the engine.
 */
WiredMovieTarget resolveWiredMovieTarget(WiredContext &context, const WiredActionList &actions, WiredAtom atom, WiredAtom targetAtom, ModernMovie *searchMovie = nullptr);

/** Read the four bytes of an atom as a big endian number. */
QuickTime::ComponentResult wiredReadLong(const QuickTime::AtomContainer &container, WiredAtom atom, int32 &value);

/**
 * Whether two Pascal strings name the same thing: 5.02 compares them without regard to case, the
 * earlier releases do too but need the same length.
 */
bool wiredNamesMatch(QuickTime::Version version, const byte *first, const byte *second);

/**
 * The name of a track (the first `name` item of its user data) as a Pascal string; the empty
 * string when it has none.
 */
void wiredTrackName(ModernMovie &movie, const ModernTrack &track, byte name[256]);

} // End of namespace QuickTimeModern

#endif
