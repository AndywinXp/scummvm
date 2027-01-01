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

#include "video/quicktime/modern/controller.h"

#include "common/util.h"

#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

// A held button repeats after the time of a double click, and faster every time, down to a floor
const uint32 kDoubleClickTicks = 32;
const uint32 kRepeatSpeedUp = 7;
const uint32 kRepeatFloor = 2;
const uint32 kFastRepeatTicks = 2;

// How far from the bar the pointer may go while the thumb is dragged before the movie returns to
// where it was
const int kScrubReach = 24;

// How far from the slider that pops up the pointer may be before the slider lets go of the volume
const int kVolumeReach = 15;

// The keys that Common::KeyState has, as the character codes that the controller works with
int controllerKeyOf(const Common::KeyState &key) {
	switch (key.keycode) {
	case Common::KEYCODE_RETURN:
		return kKeyReturn;
	case Common::KEYCODE_KP_ENTER:
		return kKeyEnter;
	case Common::KEYCODE_SPACE:
		return kKeySpace;
	case Common::KEYCODE_ESCAPE:
		return kKeyEscape;
	case Common::KEYCODE_LEFT:
		return kKeyLeft;
	case Common::KEYCODE_RIGHT:
		return kKeyRight;
	case Common::KEYCODE_UP:
		return kKeyUp;
	case Common::KEYCODE_DOWN:
		return kKeyDown;
	case Common::KEYCODE_PERIOD:
		return kKeyPeriod;
	default:
		return key.ascii;
	}
}

} // End of anonymous namespace

uint16 StandardController::modifierBits(uint32 flags) {
	uint16 bits = 0;
	if (flags & Common::KBD_SHIFT)
		bits |= kModifierShift;

	if (flags & Common::KBD_ALT)
		bits |= kModifierOption;

	if (flags & Common::KBD_CTRL)
		bits |= kModifierCommand;

	if (flags & Common::KBD_META)
		bits |= kModifierControl;

	return bits;
}

bool StandardController::handleEvent(const Common::Event &event) {
	if (!_movie)
		return false;

	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
		return mouseDown(event.mouse, modifierBits(event.kbd.flags));
	case Common::EVENT_MOUSEMOVE:
		return mouseMove(event.mouse);
	case Common::EVENT_LBUTTONUP:
		return mouseUp(event.mouse);
	case Common::EVENT_KEYDOWN: {
		ControllerEvent keyEvent;
		keyEvent.key = controllerKeyOf(event.kbd);
		keyEvent.modifiers = modifierBits(event.kbd.flags);
		return doAction(kActionKey, &keyEvent) != 0;
	}
	default:
		return false;
	}
}

bool StandardController::mouseDown(const Common::Point &where, uint16 modifiers) {
	if (!_visible || !_movie || _tracking != kTrackNone || !_layout.bar().contains(where))
		return false;

	_lastPoint = where;
	_trackModifiers = modifiers;

	const int element = _layout.hitTest(where);
	switch (element) {
	case kElementSpeaker:
		if (hasSoundTrack())
			startVolume(where, modifiers);

		break;
	case kElementPlay:
	case kElementStepBack:
	case kElementStepForward:
		startButtonTracking(element, modifiers, where);
		break;
	case kElementThumb:
	case kElementTrack:
		startScrub(where, modifiers);
		break;
	case kElementCustom:
		doAction(kActionCustomButtonClick, (intptr)0);
		break;
	default:
		break;
	}

	// A press anywhere on the bar belongs to the controller
	return true;
}

bool StandardController::mouseMove(const Common::Point &where) {
	if (_tracking == kTrackNone)
		return false;

	_lastPoint = where;
	switch (_tracking) {
	case kTrackButton:
		trackButton(where, false);
		break;
	case kTrackScrub:
		trackScrub(where);
		break;
	case kTrackVolume:
		trackVolume(where);
		break;
	default:
		break;
	}

	return true;
}

bool StandardController::mouseUp(const Common::Point &where) {
	if (_tracking == kTrackNone)
		return false;

	_lastPoint = where;

	// The last position is seen by the tracking as well
	mouseMove(where);
	finishTracking();
	return true;
}

void StandardController::startButtonTracking(int element, uint16 modifiers, const Common::Point &where) {
	ModernMovie &movie = *_movie;
	const Fixed preferred = movie.preferredRate();

	_tracking = kTrackButton;
	_pressed = element;
	_inside = false;
	_repeatAction = false;
	_slowRepeat = false;
	_repeatDelay = kDoubleClickTicks;
	_nextRepeatTick = 0;
	_primaryValue = _alternateValue = 0;
	_alternateAction = 0;

	if (element == kElementPlay) {
		// A press starts the movie while the button is down, and a movie that plays stops; leaving
		// the button does the other
		_primaryAction = kActionPrerollAndPlay;
		_primaryValue = preferred;
		_alternateAction = kActionPlay;
		_alternateValue = 0;

		if (_playRate != 0) {
			_alternateAction = kActionPrerollAndPlay;
			_alternateValue = preferred;
			_primaryAction = kActionPlay;
			_primaryValue = 0;
		}
	} else {
		const int direction = element == kElementStepBack ? -1 : 1;

		// A step button stops a movie that plays
		doAction(kActionPlay, (intptr)0);

		if (modifiers & kModifierCommand) {
			// With the command key a held step button plays that way
			_primaryAction = kActionPrerollAndPlay;
			_primaryValue = direction * 0x10000;
			_alternateAction = kActionPlay;
			_alternateValue = 0;
		} else if ((modifiers & kModifierOption) && !(modifiers & kModifierShift)) {
			// With the option key it goes to the start or the end of the movie, and back when the
			// pointer leaves
			_primaryAction = kActionGoToTime;
			_primaryTime = ControllerTime(direction > 0 ? movie.duration() : 0, movie.timeScale());
			_alternateAction = kActionGoToTime;
			_alternateTime = ControllerTime(movie.getCurrentTime(), movie.timeScale());
		} else {
			_primaryAction = kActionStep;
			_primaryValue = direction;
			_repeatAction = true;
			_slowRepeat = true;
		}
	}

	_lastPoint = where;
	trackButton(where, false);
}

void StandardController::trackButton(const Common::Point &where, bool idleTick) {
	const Common::Rect &part = _layout.element(_pressed);
	const bool inside = part.contains(where);
	const bool wasInside = _inside;
	const uint32 now = ticks();

	_inside = inside;

	if (inside != wasInside)
		_redrawn.add(_pressed, inside ? ControllerRedrawList::kLookHeld : ControllerRedrawList::kLookNormal);

	if (inside) {
		if ((_repeatAction && now > _nextRepeatTick) || !wasInside) {
			// The first press acts at once; a held button acts again after a wait that gets shorter
			if (_primaryAction == kActionGoToTime)
				doAction(_primaryAction, &_primaryTime);
			else
				doAction(_primaryAction, _primaryValue);

			_repeatDelay = _repeatDelay > kRepeatSpeedUp ? _repeatDelay - kRepeatSpeedUp : 0;
			if (_repeatDelay < kRepeatFloor)
				_repeatDelay = kRepeatFloor;

			_nextRepeatTick = now + (_slowRepeat ? _repeatDelay : kFastRepeatTicks);
		}
	} else if (wasInside) {
		if (_alternateAction == kActionGoToTime)
			doAction(_alternateAction, &_alternateTime);
		else if (_alternateAction)
			doAction(_alternateAction, _alternateValue);
	}

	if (!idleTick)
		refreshDisplay();
}

void StandardController::startScrub(const Common::Point &where, uint16 modifiers) {
	ModernMovie &movie = *_movie;
	if (!_layout.hasTrack())
		return;

	// The movie is shown whole while the thumb is dragged, and a movie that plays stops and starts
	// again where it ends up
	_tracking = kTrackScrub;
	_pressed = kElementThumb;
	_inScrub = true;
	_thumbPressed = true;
	_scrubStartTime = movie.getCurrentTime();
	_trackModifiers = modifiers;

	movie.setActiveSegment(-1, -1);
	if (_playRate != 0)
		movie.setPlayHints(kHintScrubMode, kHintScrubMode);

	_scrubHintPending = _playRate == 0;

	// The track is drawn with the thumb held, before anything moves
	_redrawn.add(kElementTrack);

	_scrubRate = _playRate;
	_scrubPlayEveryFrame = _playEveryFrame;
	doAction(kActionPrerollAndPlay, (intptr)0);
	_playEveryFrame = false;

	_scrubStartedOutside = !_bar->thumbRect(_layout, _thumbTime, movie.duration()).contains(where);
	_scrubFirst = true;
	_nextUpdateTick = 0;
	trackScrub(where);
}

void StandardController::trackScrub(const Common::Point &where) {
	ModernMovie &movie = *_movie;
	const Common::Rect thumb = _bar->thumbRect(_layout, _thumbTime, movie.duration());

	// The pointer is followed while it stays near the bar; far away the movie goes back to where it
	// was
	Common::Rect reach = _layout.bar();
	reach.grow(kScrubReach);
	const bool closeToBar = reach.contains(where);

	TimeValue target;
	if (closeToBar) {
		// The thumb is dragged by the distance that the pointer moved beyond its inner part; a dead
		// zone keeps small moves quiet
		int offset = where.x - thumb.left - 2;
		if (offset >= 0) {
			offset = where.x - thumb.right + 2;
			if (offset <= 0)
				offset = 0;
		}

		const int dead = _version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10);
		if (offset < -dead)
			offset -= dead / 2;
		else if (offset > dead)
			offset += dead / 2;

		target = _bar->positionToTime(_layout, thumb.left + offset, movie.duration());
	} else {
		target = _scrubStartTime;
	}

	// The movie moves when the pointer moved, and for a press outside the thumb at once
	if (_scrubFirst ? _scrubStartedOutside : where != _scrubPoint) {
		ControllerTime when(target, movie.timeScale());
		doAction(kActionGoToTime, &when);
	}

	_scrubFirst = false;
	_scrubStartedOutside = false;
	_scrubPoint = where;

	refreshDisplay();
}

void StandardController::startVolume(const Common::Point &where, uint16 modifiers) {
	ModernMovie &movie = *_movie;

	if (modifiers & kModifierOption) {
		// With the option key the speaker is a switch that mutes while it is held: a negative
		// volume is a silent one
		_tracking = kTrackButton;
		_pressed = kElementSpeaker;
		_inside = false;
		_repeatAction = false;
		_slowRepeat = false;
		_repeatDelay = kDoubleClickTicks;
		const int volume = movie.volume();
		_primaryAction = kActionSetVolume;
		_primaryValue = -volume;
		_alternateAction = kActionSetVolume;
		_alternateValue = volume;
		trackButton(where, false);
		return;
	}

	// The slider that pops up is put where its thumb is under the pointer for the volume that the
	// movie has now
	_tracking = kTrackVolume;
	_pressed = kElementSpeaker;
	_inside = true;
	_volumeMax = (modifiers & kModifierShift) ? 768 : 256;
	_volumeAtDown = movie.volume() < 0 ? 0 : movie.volume();
	if (_volumeAtDown > _volumeMax)
		_volumeAtDown = _volumeMax - 1;

	_volumeApplied = _volumeAtDown;
	_volumeFirst = true;
	_volumeSeenInside = false;
	_volumePressY = where.y;

	const ControllerPopup popup = ControllerPopup::forVersion(_version);
	_volumeLocalY = popup.thumbHeight + popup.span - popup.span * _volumeAtDown / _volumeMax;

	_redrawn.add(kElementSpeaker, ControllerRedrawList::kLookHeld);
	trackVolume(where);
}

void StandardController::trackVolume(const Common::Point &where) {
	// The volume follows the pointer over the slider; away from the slider it is the volume that
	// the movie had. The slider is at the left edge of the picture, as wide as its picture, and the
	// reach grows to the right once the pointer was over it
	const ControllerPopup popup = ControllerPopup::forVersion(_version);
	const int localY = _volumeLocalY + where.y - _volumePressY;
	const int right = popup.width + (_volumeSeenInside ? kVolumeReach : 0);
	int volume = _volumeAtDown;
	if (where.x >= -kVolumeReach && where.x < right && localY >= -kVolumeReach && localY < popup.height + kVolumeReach) {
		_volumeSeenInside = true;
		volume = _volumeMax + _volumeMax * (popup.thumbHeight - localY) / popup.span;
		volume = CLIP<int>(volume, 0, _volumeMax);
	}

	// The first look at the pointer only draws the slider; the volume of the movie changes when it
	// differs from the last one that was seen
	if (volume != _volumeApplied || _volumeFirst) {
		if (!_volumeFirst)
			doAction(kActionSetVolume, (intptr)volume);

		_volumeApplied = volume;
		_volumeFirst = false;
	}
}

void StandardController::finishTracking() {
	ModernMovie &movie = *_movie;

	// What the slider covered comes back
	if (_tracking == kTrackVolume && _popupInSurface)
		redrawArea(movie, volumePopupArea());

	if (_tracking == kTrackScrub) {
		// The movie plays again where the thumb was left, at the rate that it had
		_scrubHintPending = false;
		movie.setPlayHints(0, kHintScrubMode);
		_playEveryFrame = _scrubPlayEveryFrame;
		_inScrub = false;
		doAction(kActionPrerollAndPlay, (intptr)_scrubRate);
		_thumbPressed = false;
		_nextUpdateTick = 0;

		// and again with the thumb let go
		_redrawn.add(kElementTrack);
	}

	// A button that is let go inside is drawn as it was before
	if ((_tracking == kTrackButton && _inside) || _tracking == kTrackVolume)
		_redrawn.add(_pressed);

	_tracking = kTrackNone;
	_pressed = kElementNone;
	_inside = false;
	refreshDisplay();
}

} // End of namespace QuickTimeModern
