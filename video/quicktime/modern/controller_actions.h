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

#ifndef VIDEO_QUICKTIME_MODERN_CONTROLLER_ACTIONS_H
#define VIDEO_QUICKTIME_MODERN_CONTROLLER_ACTIONS_H

#include "common/rect.h"
#include "common/scummsys.h"
#include "common/str.h"

#include "video/quicktime/types.h"

namespace QuickTime {
class AtomContainer;
class Movie;
}

namespace QuickTimeModern {

class ModernTrack;
struct WiredNumberRules;

/** A time as the actions take it: a value in a time scale. */
struct ControllerTime {
	int64 value;
	QuickTime::TimeScale scale;

	ControllerTime() : value(0), scale(0) {}
	ControllerTime(int64 v, QuickTime::TimeScale s) : value(v), scale(s) {}
};

/**
 * The parameter of the action that asks whether a track is used for the time
 * table.
 */
struct ControllerTrackUse {
	int32 trackID;
	byte useIt;

	ControllerTrackUse() : trackID(0), useIt(0) {}
};

/** The parameter of the action that looks a chapter up by its name. */
struct ControllerChapterTime {
	const byte *chapterName;    // A Pascal string.
	ControllerTime start;       // Where the chapter starts; -1 when the movie has no such chapter.

	ControllerChapterTime() : chapterName(nullptr) {}
};

/** The parameter of the action that asks for a chapter by its number. */
struct ControllerChapter {
	int32 number;               // The number of the chapter, from 1.
	QuickTime::TimeValue start; // Where it starts, in the time scale of the movie; -1 when there is none.
	byte name[256];             // Its name, a Pascal string.

	ControllerChapter() : number(0), start(0) { name[0] = 0; }
};

/**
 * The parameter of the action that follows a link with the place of the press that chose it: the
 * text that a movie or a track holds in its 'href' user data, and where the pointer was in the
 * coordinates of the holder (the text may be a map of links that the place chooses from).
 */
struct ControllerLinkExtended {
	Common::String text;
	bool hasClick;
	Common::Point click;

	ControllerLinkExtended() : hasClick(false) {}
};

/** The parameter of the action that restarts the movie. */
struct ControllerRestart {
	QuickTime::TimeValue startTime;  // Where to start, in the time scale of the movie; -1 for where the movie is.
	QuickTime::Fixed rate;           // The rate to start with; 0 for the rate that the movie had.

	ControllerRestart() : startTime(0), rate(0) {}
};

/**
 * The parameter of the actions that run the wired actions of an event: all the actions of the event
 * (one that has them as children) or one action. The track and the object are the ones that the
 * actions are for when they name none.
 */
struct ControllerActionEvent {
	const QuickTime::AtomContainer *container;
	uint32 atom;
	ModernTrack *track;
	int32 objectId;

	ControllerActionEvent() : container(nullptr), atom(0), track(nullptr), objectId(0) {}
};

/** The parameter of the action that runs the actions that are the children of an atom. */
struct ControllerPerformActionList {
	const QuickTime::AtomContainer *container;
	uint32 actionList;

	ControllerPerformActionList() : container(nullptr), actionList(0) {}
};

/** The parameter of the action that works an expression out. */
struct ControllerEvaluateExpression {
	const QuickTime::AtomContainer *container;
	uint32 expression;
	float *outValue;

	ControllerEvaluateExpression() : container(nullptr), expression(0), outValue(nullptr) {}
};

/**
 * The parameter of the action that works an expression out and asks for the result as a type: a number,
 * or a text (the types 7 and 16 of the original).
 */
struct ControllerEvaluateTyped {
	const QuickTime::AtomContainer *container;
	uint32 expression;
	float *outValue;            // The number, when the result is one.
	int32 resultType;
	Common::String *outText;    // The text, when the result is one and the host wants it.

	ControllerEvaluateTyped() : container(nullptr), expression(0), outValue(nullptr), resultType(8), outText(nullptr) {}
};

/**
 * The parameter of the action that reads a parameter of an action atom as a type of value: the
 * types are the numbers 1 (a byte), 2 (a 16 bit number), 3 (a 32 bit number), 7 (a Pascal string of
 * 256 bytes), 8 (a float), 12 (a 16.16 number) and 13 (an 8.8 number).
 */
struct ControllerFetchParameter {
	const QuickTime::AtomContainer *container;
	uint32 parentAtom;
	int32 parameterId;
	int32 valueType;
	const WiredNumberRules *rules;   // The flags that are allowed and the values that go with them; 0 for none.
	void *outValue;

	ControllerFetchParameter() : container(nullptr), parentAtom(0), parameterId(0), valueType(0), rules(nullptr), outValue(nullptr) {}
};

/** The parameters of the call by selector that does an action. */
struct ControllerCallAction {
	int16 action;
	void *parameter;

	ControllerCallAction() : action(0), parameter(nullptr) {}
	ControllerCallAction(int16 a, void *p) : action(a), parameter(p) {}
};

/** The parameter of the calls by selector that give a controller a movie or ask for it. */
struct ControllerCallMovie {
	QuickTime::Movie *movie;

	ControllerCallMovie() : movie(nullptr) {}
};

/** The parameter of the call by selector that presses a key: the character code of the original and its modifiers. */
struct ControllerCallKey {
	int32 key;
	uint16 modifiers;

	ControllerCallKey() : key(0), modifiers(0) {}
};

/** The parameter of the call by selector that presses the mouse on the movie or on the bar; the time is in sixtieths of a second. */
struct ControllerCallClick {
	Common::Point where;
	uint32 when;
	uint16 modifiers;

	ControllerCallClick() : when(0), modifiers(0) {}
};

/** The parameter of the call by selector that asks for the time of the movie; the scale is stored when it is not null. */
struct ControllerCallTime {
	QuickTime::TimeScale *scale;

	ControllerCallTime() : scale(nullptr) {}
};

/**
 * What a key press or a mouse press looks like to the controller. The keys are
 * the character codes of the original (return 13, space 32, the arrows 28 to
 * 31), the modifiers its bits.
 */
struct ControllerEvent {
	int32 key;                  // The character code, for a key.
	uint16 modifiers;           // ControllerModifier bits.
	Common::Point where;        // The position of the pointer, for a mouse press.
	uint32 when;                // The time of a mouse press, in sixtieths of a second.

	ControllerEvent() : key(0), modifiers(0), when(0) {}
};

/** The modifier bits of an event (the modifiers of an EventRecord). */
enum ControllerModifier {
	kModifierCommand = 0x0100,  // The control key of Windows.
	kModifierShift = 0x0200,
	kModifierOption = 0x0800,   // The alt key.
	kModifierControl = 0x1000
};

/** The character codes that the keyboard handling of the controller knows. */
enum ControllerKey {
	kKeyEnter = 0x03,
	kKeyTab = 0x09,
	kKeyReturn = 0x0D,
	kKeyEscape = 0x1B,
	kKeyLeft = 0x1C,
	kKeyRight = 0x1D,
	kKeyUp = 0x1E,
	kKeyDown = 0x1F,
	kKeySpace = 0x20,
	kKeyPeriod = 0x2E,
	kKeyNumericEnter = 0xCA
};

/** The bits that GetControllerInfo answers (the mcInfo flags). */
enum ControllerInfo {
	kInfoUndoAvailable = 1 << 0,
	kInfoCutAvailable = 1 << 1,
	kInfoCopyAvailable = 1 << 2,
	kInfoPasteAvailable = 1 << 3,
	kInfoClearAvailable = 1 << 4,
	kInfoHasSound = 1 << 5,
	kInfoIsPlaying = 1 << 6,
	kInfoIsLooping = 1 << 7,
	kInfoIsInPalindrome = 1 << 8,
	kInfoEditingEnabled = 1 << 9,
	kInfoMovieIsInteractive = 1 << 10
};

} // End of namespace QuickTimeModern

#endif
