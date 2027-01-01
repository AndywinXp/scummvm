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

#ifndef VIDEO_QUICKTIME_LEGACY_CONTROLLER_ACTIONS_H
#define VIDEO_QUICKTIME_LEGACY_CONTROLLER_ACTIONS_H

#include "common/rect.h"
#include "common/scummsys.h"

#include "video/quicktime/types.h"

namespace QuickTimeLegacy {

/**
 * The actions of MCDoAction that the standard movie controller of QuickTime 1.1,
 * 2.01 and 2.12 answers; every other number does nothing and answers 0. The
 * parameter of an action is a value (a rate, a volume, a flag), a pointer to
 * something that the action fills in (the Get actions) or a pointer to a record.
 */
enum ControllerAction : uint32 {
	kActionIdle = 1,
	kActionDraw = 2,
	kActionActivate = 3,
	kActionDeactivate = 4,
	kActionMouseDown = 5,                 // A ControllerMouseDown; 2.01 and later.
	kActionKey = 6,                       // A ControllerKey.
	kActionPlay = 8,                      // The rate, 16.16; 0 stops.
	kActionGoToTime = 12,                 // A ControllerTime.
	kActionSetVolume = 14,                // The volume, 8.8, as a value.
	kActionGetVolume = 15,                // An int16 that is filled in.
	kActionStep = 18,                     // The number of steps, signed, as a value; 0 is one forward.
	kActionSetLooping = 21,
	kActionGetLooping = 22,               // An int16, or a uint32 in 2.12, that is filled in.
	kActionSetLoopIsPalindrome = 23,
	kActionGetLoopIsPalindrome = 24,      // As the looping.
	kActionSetGrowBoxBounds = 25,         // A Common::Rect.
	kActionControllerSizeChanged = 26,
	kActionSetSelectionBegin = 29,        // A ControllerTime; the value 0xFFFFFFFF is no selection.
	kActionSetSelectionDuration = 30,     // A ControllerTime.
	kActionSetKeysEnabled = 32,
	kActionGetKeysEnabled = 33,           // An int16, or a uint32 in 2.12, that is filled in.
	kActionSetPlaySelection = 34,
	kActionGetPlaySelection = 35,         // As the keys.
	kActionSetUseBadge = 36,
	kActionGetUseBadge = 37,              // As the keys.
	kActionSetFlags = 38,                 // ControllerFlag bits.
	kActionGetFlags = 39,                 // A uint32 that is filled in.
	kActionSetPlayEveryFrame = 40,
	kActionGetPlayEveryFrame = 41,        // As the keys.
	kActionGetPlayRate = 42,              // A 16.16 rate that is filled in.
	kActionBadgeClick = 44,
	kActionMovieClick = 45,
	kActionGetTimeSliderRect = 49         // A Common::Rect that is filled in; 2.01 and later.
};

/** The flags that SetFlags takes. */
enum ControllerFlag {
	kFlagNoStepButtons = 2,
	kFlagNoVolume = 4,
	kFlagOwnPalette = 8
};

/** What GetControllerInfo answers. */
enum ControllerInfo {
	kInfoHasSound = 0x20,
	kInfoIsPlaying = 0x40,
	kInfoIsLooping = 0x80,
	kInfoIsInPalindrome = 0x100
};

/** A time as the actions take it: the value in a time scale. */
struct ControllerTime {
	uint32 value;
	QuickTime::TimeScale scale;

	ControllerTime() : value(0), scale(0) {}
	ControllerTime(uint32 v, QuickTime::TimeScale s) : value(v), scale(s) {}
};

/**
 * What a key looks like to the controller: the virtual key code of Windows and
 * the second word of the message.
 */
struct ControllerKey {
	uint16 code;

	/**
	 * Bit 15 marks a key that is let go in a call of key(). The message of a key
	 * has bit 31 for a key that is let go and bit 30 for one that was down.
	 */
	int32 flags;

	ControllerKey() : code(0), flags(0) {}
	ControllerKey(uint16 c, int32 f) : code(c), flags(f) {}
};

/** The parameter of the action that carries a mouse press on the movie. */
struct ControllerMouseDown {
	uint16 what;                // 1 for a press.
	uint32 when;                // The time of the press, in milliseconds.
	Common::Point where;        // In the coordinates of the movie.
	uint16 modifiers;           // 0x200 for the shift key.

	ControllerMouseDown() : what(1), when(0), modifiers(0) {}
};

/** The parameters of the call by selector that does an action. */
struct ControllerCallAction {
	int16 action;
	void *parameter;

	ControllerCallAction() : action(0), parameter(nullptr) {}
	ControllerCallAction(int16 a, void *p) : action(a), parameter(p) {}
};

/**
 * The parameters of the call by selector that asks for the time; the scale is
 * stored when it is not null.
 */
struct ControllerCallTime {
	QuickTime::TimeScale *scale;

	ControllerCallTime() : scale(nullptr) {}
};

struct ControllerCallMessage {
	uint32 message;
	uint32 wParam;
	uint32 lParam;

	ControllerCallMessage() : message(0), wParam(0), lParam(0) {}
};

struct ControllerCallKey {
	uint16 code;
	int32 flags;

	ControllerCallKey() : code(0), flags(0) {}
};

struct ControllerCallClick {
	Common::Point where;
	uint32 when;
	uint16 modifiers;

	ControllerCallClick() : when(0), modifiers(0) {}
};

enum ControllerVirtualKey {
	kVkReturn = 0x0D,
	kVkShift = 0x10,
	kVkControl = 0x11,
	kVkSpace = 0x20,
	kVkEnd = 0x23,
	kVkHome = 0x24,
	kVkLeft = 0x25,
	kVkUp = 0x26,
	kVkRight = 0x27,
	kVkDown = 0x28
};

} // End of namespace QuickTimeLegacy

#endif
