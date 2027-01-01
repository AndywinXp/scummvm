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

#include "video/quicktime/legacy/controller.h"

#include "common/util.h"

#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

namespace {

// The answer of an action that is given a time that is not in the movie
const ComponentResult kTimeNotInMovie = 0x8002;

// The play hint that tells the handlers that the controller is not the front one
const uint32 kHintInactive = 0x800;

// The hint that makes a movie wrap without a preroll
const uint32 kHintLoop = 2;

// Two presses of the mouse button within this time are a double click
const uint32 kDoubleClickMillis = 500;

// Where the 64 bit division of the original puts the rate: the value divided by the rate, both as
// 16.16
int32 scaleByRate(int32 value, int32 rate) {
	return (int32)(((int64)value << 16) / rate);
}

// The actions that read or write a record that the caller gives; the original takes the address as
// it is
bool needsRecord(int16 action) {
	switch (action) {
	case kActionMouseDown:
	case kActionKey:
	case kActionGoToTime:
	case kActionGetVolume:
	case kActionGetLooping:
	case kActionGetLoopIsPalindrome:
	case kActionSetGrowBoxBounds:
	case kActionSetSelectionBegin:
	case kActionSetSelectionDuration:
	case kActionGetKeysEnabled:
	case kActionGetPlaySelection:
	case kActionGetUseBadge:
	case kActionGetFlags:
	case kActionGetPlayEveryFrame:
	case kActionGetPlayRate:
	case kActionGetTimeSliderRect:
		return true;
	default:
		return false;
	}
}

// A time of a record that counts in the time scale of the movie
int32 toMilliseconds(uint32 value, TimeScale scale) {
	return scale > 0 ? (int32)(((uint64)value * 1000) / (uint64)scale) : 0;
}

} // End of anonymous namespace

bool StandardController::shiftDown() const {
	return (_modifiers & Common::KBD_SHIFT) != 0;
}

bool StandardController::controlDown() const {
	return (_modifiers & Common::KBD_CTRL) != 0;
}

void StandardController::answerFlag(void *parameter, bool value) const {
	// 2.12 answers with a 32 bit value, the older releases with a 16 bit one
	if (_version >= kVersion2_12)
		*static_cast<uint32 *>(parameter) = value ? 1 : 0;
	else
		*static_cast<int16 *>(parameter) = value ? 1 : 0;
}

ComponentResult StandardController::doAction(int16 action, void *parameter) {
	return doActionNow(action, parameter, false);
}

ComponentResult StandardController::doActionNow(int16 action, void *parameter, bool internal) {
	ComponentResult result = 0;

	// The filter of the application sees every action first, also those that the controller makes
	// by itself
	if (_filter && _filter(*this, action, parameter, _filterRefCon))
		return 0;

	// Without the record that it needs an action does nothing
	if (!parameter && needsRecord(action))
		return 0;

	switch (action) {
	case kActionIdle:
		idleBody();
		return result;
	case kActionDraw:
		updateMovieDisplay(false);
		return result;
	case kActionActivate:
	case kActionDeactivate:
		if (_version >= kVersion2_01)
			_movie.setPlayHints(action == kActionActivate ? 0 : kHintInactive, kHintInactive);

		// A controller whose volume slider is up keeps its state
		if (!_faderShown)
			_active = action == kActionActivate;

		if (!_faderShown)
			updateMovieDisplay(false);

		return result;
	case kActionMouseDown:
		if (_version >= kVersion2_01)
			return actionMouseDown(*static_cast<const ControllerMouseDown *>(parameter));

		return result;
	case kActionKey:
		actionKey(*static_cast<const ControllerKey *>(parameter));
		return result;
	case kActionPlay:
		actionPlay((int32)reinterpret_cast<intptr>(parameter), internal);
		return result;
	case kActionGoToTime:
		actionGoToTime(*static_cast<const ControllerTime *>(parameter), result);
		return result;
	case kActionSetVolume:
		_movie.setVolume((int16)reinterpret_cast<intptr>(parameter));
		return result;
	case kActionGetVolume:
		*static_cast<int16 *>(parameter) = movieVolume();
		return result;
	case kActionStep:
		actionStep((int32)reinterpret_cast<intptr>(parameter), internal);
		return result;
	case kActionSetLooping:
		_looping = reinterpret_cast<intptr>(parameter) != 0;
		if (_version >= kVersion2_12)
			_movie.setPlayHints(_looping ? kHintLoop : 0, kHintLoop);

		return result;
	case kActionGetLooping:
		answerFlag(parameter, _looping);
		return result;
	case kActionSetLoopIsPalindrome:
		_palindrome = reinterpret_cast<intptr>(parameter) != 0;
		return result;
	case kActionGetLoopIsPalindrome:
		answerFlag(parameter, _palindrome);
		return result;
	case kActionSetGrowBoxBounds:
		_growBoxBounds = *static_cast<const Common::Rect *>(parameter);
		layoutChanged();
		return result;
	case kActionSetSelectionBegin:
		setSelectionBegin(*static_cast<const ControllerTime *>(parameter), result);
		return result;
	case kActionSetSelectionDuration:
		setSelectionDuration(*static_cast<const ControllerTime *>(parameter), result);
		return result;
	case kActionSetKeysEnabled:
		_keysEnabled = reinterpret_cast<intptr>(parameter) != 0;
		return result;
	case kActionGetKeysEnabled:
		answerFlag(parameter, _keysEnabled);
		return result;
	case kActionSetPlaySelection:
		actionSetPlaySelection((int32)reinterpret_cast<intptr>(parameter));
		return result;
	case kActionGetPlaySelection:
		answerFlag(parameter, _playSelection);
		return result;
	case kActionSetUseBadge:
		_useBadge = reinterpret_cast<intptr>(parameter) != 0;
		updateMovieDisplay(false);
		return result;
	case kActionGetUseBadge:
		answerFlag(parameter, _useBadge);
		return result;
	case kActionSetFlags:
		_controllerFlags = (uint32)reinterpret_cast<intptr>(parameter);
		updateMovieDisplay(false);
		layoutChanged();
		return result;
	case kActionGetFlags:
		*static_cast<uint32 *>(parameter) = _controllerFlags;
		return result;
	case kActionSetPlayEveryFrame:
		setPlayEveryFrame(reinterpret_cast<intptr>(parameter) != 0, result);
		return result;
	case kActionGetPlayEveryFrame:
		answerFlag(parameter, _playEveryFrame);
		return result;
	case kActionGetPlayRate:
		*static_cast<int32 *>(parameter) = _playEveryFrame ? _playRate : _movie.rate();
		return result;
	case kActionGetTimeSliderRect:
		if (_version >= kVersion2_01) {
			// The rectangle of the thumb is in the slider; the answer is in the coordinates of the
			// movie
			Common::Rect rect = _timeSliderRect;
			const Common::Rect slider = _layout.client(kPartSlider);
			const Common::Rect bar = barInMovie();
			rect.translate(bar.left + slider.left, bar.top + slider.top);
			*static_cast<Common::Rect *>(parameter) = rect;
		}

		return result;
	default:
		return result;
	}
}

void StandardController::idle() {
	stepTimers();
	_taskDone = false;
	doActionNow(kActionIdle, nullptr, true);
}

void StandardController::idleAfterTask() {
	stepTimers();
	_taskDone = true;
	doActionNow(kActionIdle, nullptr, true);
	_taskDone = false;
}

void StandardController::idleBody() {
	if (!_playing) {
		runMovieTask();
	} else if (_playEveryFrame) {
		idlePlayingEveryFrame();
	} else {
		runMovieTask();
		if (_movie.isDone())
			idleWhenDone();
	}

	if (_version >= kVersion2_01) {
		// The thumb follows the movie whether or not it plays; it is drawn again when the time
		// changed
		const uint32 time = (uint32)movieTime();
		if (_selectionGrows && shiftDown())
			setSelectionLimits(time);
		else
			_selectionGrows = false;

		if (_movieTime == 0 || (uint32)_movieTime != time) {
			updateSliderThumb((TimeValue)time);
			_movieTime = (int32)time;
		}
	} else if (_playing) {
		const uint32 time = (uint32)movieTime();
		if (_selectionGrows && shiftDown())
			setSelectionLimits(time);
		else
			_selectionGrows = false;

		updateSliderThumb(movieTime());
	}
}

void StandardController::idleWhenDone() {
	int32 rate = _movie.rate();

	if (!_looping) {
		doActionNow(kActionPlay, nullptr, true);
	} else if (_palindrome) {
		rate = -rate;
		if (rate >= 0)
			_movie.preroll(movieTime(), rate);

		_movie.setRate(rate);
	} else if (rate < 0) {
		goToEndOfSelection(true);
	} else {
		goToBeginningOfSelection(true);
		if (_version < kVersion2_12)
			_movie.preroll(movieTime(), rate);
	}
}

void StandardController::idlePlayingEveryFrame() {
	// The controller moves the movie itself, from one frame to the next, when the clock says that
	// the last frame was seen long enough
	const uint32 now = clockMillis();

	if (_nextUpdateTime <= now) {
		_movie.invalidate();
		runMovieTask();
		TimeValue next = nextFrameTime(_currentTime, _playRate >= 0 ? 1 : -1);

		uint32 begin, end;
		if (_playSelection && !_selectionGrows && _selectionBegin != -1 && _selectionDuration != 0) {
			begin = (uint32)_selectionBegin;
			end = begin + (uint32)_selectionDuration;
		} else {
			begin = 0;
			end = (uint32)movieDuration();
		}

		if ((uint32)movieDuration() != end)
			end--;

		const bool reached = _playRate >= 0 ? !((uint32)_currentTime < end) : (uint32)_currentTime <= begin;
		if (reached) {
			if (!_looping) {
				doActionNow(kActionPlay, nullptr, true);
			} else if (_palindrome) {
				_playRate = -_playRate;
				next = nextFrameTime(_currentTime, _playRate >= 0 ? 1 : -1);
			} else {
				if (_playRate < 0)
					begin = end;

				_currentTime = (int32)begin;
				next = (TimeValue)begin;
			}
		}

		_movie.setCurrentTime(next);

		// The next frame is due as long after this one as the time that they are apart takes at the
		// rate
		const uint32 later = MAX((uint32)next, (uint32)_currentTime);
		const uint32 earlier = MIN((uint32)next, (uint32)_currentTime);
		int32 delta = (int32)(later - earlier);
		if (_playRate != 0) {
			const int32 magnitude = _playRate < 0 ? -_playRate : _playRate;
			delta = scaleByRate((int32)((uint32)delta << 16), magnitude) >> 16;
		}

		_currentTime = next;
		_nextUpdateTime = now + (uint32)toMilliseconds((uint32)delta, _movie.timeScale());
	}

	_movie.scheduleUpdate(_nextUpdateTime);
}

void StandardController::actionPlay(int32 rate, bool internal) {
	if (rate == 0) {
		_playing = false;

		if (_playEveryFrame)
			_playRate = 0;
		else
			_movie.setRate(0);

		if (_playSelection)
			_movie.setActiveSegment(-1, 0);

		if (_useBadge)
			updateMovieDisplay(false);

		return;
	}

	uint32 time = (uint32)movieTime();
	uint32 begin, end;

	if (_playSelection && _selectionBegin != -1 && _selectionDuration != 0) {
		begin = (uint32)_selectionBegin;
		end = begin + (uint32)_selectionDuration;
	} else {
		begin = 0;
		end = (uint32)movieDuration();
	}

	if ((uint32)movieDuration() != end)
		end--;

	// A movie that stands at the end of what it plays starts again from the other end of it
	if (end <= time || begin >= time) {
		const uint32 target = rate < 0 ? end : begin;
		if (target != time) {
			ControllerTime to(target, _movie.timeScale());
			doActionNow(kActionGoToTime, &to, true);
		}

		time = target;
	}

	if (internal) {
		if (shiftDown()) {
			ControllerTime from(_playSelection ? 0xFFFFFFFFu : time, _movie.timeScale());
			doActionNow(kActionSetSelectionBegin, &from, true);
			ControllerTime length(0, _movie.timeScale());
			doActionNow(kActionSetSelectionDuration, &length, true);
			_selectionGrows = true;
		}

		_movie.preroll((TimeValue)time, rate);
	}

	_playing = true;
	if ((_playSelection && !_selectionGrows) || _selectionBegin == -1)
		_movie.setActiveSegment(_selectionBegin, _selectionDuration);

	if (_playEveryFrame)
		_playRate = rate;
	else
		_movie.setRate(rate);
}

void StandardController::actionStep(int32 count, bool internal) {
	const int direction = count >= 0 ? 1 : -1;

	if (_playing)
		doActionNow(kActionPlay, nullptr, true);

	if (count == 0)
		count = 1;
	else if (count < 0)
		count = -count;

	// 1.1 steps by frames when the movie has a picture and by a quarter of a second when it has
	// none
	const bool frames = _version >= kVersion2_01 || _videoTrackError == 0;

	while (count-- != 0) {
		const TimeValue time = movieTime();
		TimeValue next;

		if (frames) {
			next = nextFrameTime(time, direction);
		} else {
			const TimeValue quarter = _movie.timeScale() >> 2;
			if (direction > 0)
				next = time + quarter < movieDuration() ? time + quarter : movieDuration();
			else
				next = time - quarter > 0 ? time - quarter : 0;
		}

		if (time == next)
			break;

		if (internal && shiftDown())
			setSelectionLimits((uint32)next);

		ControllerTime to((uint32)next, _movie.timeScale());
		doActionNow(kActionGoToTime, &to, true);
	}

	if (_version >= kVersion2_01 && _useBadge)
		updateMovieDisplay(false);
}

void StandardController::actionGoToTime(const ControllerTime &time, ComponentResult &result) {
	if ((uint32)movieDuration() < time.value) {
		result = kTimeNotInMovie;
		return;
	}

	_movie.setCurrentTime((TimeValue)time.value);
	_currentTime = (int32)time.value;
	runMovieTask();
	updateSliderThumb((TimeValue)time.value);
}

void StandardController::applySelectionToMovie() {
	if (_version >= kVersion2_01)
		_movie.setSelection(_selectionBegin, _selectionDuration);

	if (!_playSelection || _selectionGrows)
		return;

	if (_playing || _selectionBegin == -1)
		_movie.setActiveSegment(_selectionBegin, _selectionDuration);
}

void StandardController::setSelectionBegin(const ControllerTime &time, ComponentResult &result) {
	if (time.value != 0xFFFFFFFFu && (uint32)movieDuration() < time.value) {
		result = kTimeNotInMovie;
		return;
	}

	_selectionBegin = (int32)time.value;
	applySelectionToMovie();
}

void StandardController::setSelectionDuration(const ControllerTime &time, ComponentResult &result) {
	const uint32 begin = _selectionBegin == -1 ? 0u : (uint32)_selectionBegin;
	if (begin + time.value > (uint32)movieDuration()) {
		result = kTimeNotInMovie;
		return;
	}

	_selectionDuration = (int32)time.value;
	applySelectionToMovie();
}

void StandardController::setSelectionLimits(uint32 time) {
	ControllerTime record(0, _movie.timeScale());
	const uint32 begin = _selectionBegin == -1 ? 0u : (uint32)_selectionBegin;
	const uint32 anchor = _selectionAnchor == -1 ? 0u : (uint32)_selectionAnchor;

	// The selection runs between the anchor, which stays, and the time
	if (anchor == begin && anchor <= time) {
		record.value = time - begin;
	} else if (anchor > time) {
		record.value = time;
		doActionNow(kActionSetSelectionBegin, &record, true);
		record.value = anchor - time;
	} else {
		record.value = anchor;
		doActionNow(kActionSetSelectionBegin, &record, true);
		record.value = time - anchor;
	}

	doActionNow(kActionSetSelectionDuration, &record, true);
}

void StandardController::actionSetPlaySelection(int32 enable) {
	if (enable == 0) {
		_playSelection = false;
		_movie.setActiveSegment(-1, 0);
		return;
	}

	_playSelection = true;
	if (_selectionBegin == -1 || _selectionDuration == 0) {
		_movie.setActiveSegment(-1, 0);
		return;
	}

	if (!_playing)
		return;

	_movie.setActiveSegment(_selectionBegin, _selectionDuration);

	// A movie that plays outside the selection goes to the end of it that the rate comes from
	const int32 rate = _playEveryFrame ? _playRate : _movie.rate();
	const uint32 time = (uint32)movieTime();
	const uint32 begin = (uint32)_selectionBegin;
	const uint32 end = begin + (uint32)_selectionDuration;

	if (end <= time || begin >= time) {
		const uint32 target = rate >= 0 ? begin : end;
		if (time != target) {
			ControllerTime to(target, _movie.timeScale());
			doActionNow(kActionGoToTime, &to, true);
		}
	}
}

void StandardController::setPlayEveryFrame(bool enable, ComponentResult &result) {
	// 1.1 refuses without a picture; the releases after it never do
	if (_version < kVersion2_01 && _videoTrackError != 0) {
		result = kNoVideoTrackInMovie;
		return;
	}

	if (enable && !_playEveryFrame) {
		_playEveryFrame = true;
		_nextUpdateTime = 0;
		_currentTime = movieTime();
		_playRate = _movie.rate();
		_movie.setRate(0);
	} else if (!enable && _playEveryFrame) {
		_playEveryFrame = false;
		_movie.setRate(_playRate);
	}
}

void StandardController::goToEndOfSelection(bool useSelection) {
	uint32 target;
	if (useSelection && _playSelection && _selectionBegin != -1 && _selectionDuration != 0)
		target = (uint32)(_selectionBegin + _selectionDuration);
	else
		target = (uint32)movieDuration();

	ControllerTime to(target, _movie.timeScale());
	doActionNow(kActionGoToTime, &to, true);
}

void StandardController::goToBeginningOfSelection(bool useSelection) {
	uint32 target;
	if (useSelection && _playSelection && _selectionBegin != -1 && _selectionDuration != 0)
		target = (uint32)_selectionBegin;
	else
		target = 0;

	ControllerTime to(target, _movie.timeScale());
	doActionNow(kActionGoToTime, &to, true);
}

void StandardController::jumpToInterestingPoint(bool forward) {
	// The points are the start, the two ends of the selection and the end of the movie; without a
	// selection the selection ends are one end of the movie
	uint32 points[4];
	points[0] = 0;
	points[1] = (uint32)_selectionBegin;
	points[2] = (uint32)(_selectionBegin + _selectionDuration);
	points[3] = (uint32)movieDuration();

	if (_selectionBegin == -1) {
		points[1] = forward ? points[3] : 0;
		points[2] = points[1];
	}

	const uint32 time = (uint32)movieTime();
	uint32 target;

	if (forward) {
		target = 0;
		for (int i = 1; i <= 3; i++) {
			if (points[i] > time) {
				target = points[i];
				break;
			}
		}
	} else {
		target = points[3];
		for (int i = 2; i >= 0; i--) {
			if (points[i] < time) {
				target = points[i];
				break;
			}
		}
	}

	if (shiftDown()) {
		if (_selectionBegin == -1 && _selectionDuration == 0)
			_selectionAnchor = movieTime();

		setSelectionLimits(target);
	}

	ControllerTime to(target, _movie.timeScale());
	doActionNow(kActionGoToTime, &to, true);
}

ComponentResult StandardController::actionMouseDown(const ControllerMouseDown &event) {
	const Common::Point click = event.where;

	if (!_active)
		return 0;

	// The place where the badge was drawn takes the press: the host may refuse it, and the bar is shown
	if (!_badgeRegion.isEmpty() && _badgeRegion.contains(click)) {
		// 2.01 keeps the answer in a 16 bit word, 2.12 in a 32 bit one
		bool accepted;
		if (_version >= kVersion2_12) {
			int32 flag = 1;
			doActionNow(kActionBadgeClick, &flag, true);
			accepted = flag != 0;
		} else {
			int16 flag = 1;
			doActionNow(kActionBadgeClick, &flag, true);
			accepted = flag != 0;
		}

		if (!accepted)
			return 0;

		_movie.setControllerVisible(true);
		return 1;
	}

	if (!movieBox().contains(click))
		return 0;

	// The movie may take the click itself
	ControllerMouseDown press = event;
	if (doActionNow(kActionMovieClick, &press, true) != 0 || event.what != 1)
		return 1;

	if ((uint32)_lastClickTime + kDoubleClickMillis > event.when) {
		// The second press of a double click plays the movie, backwards with the shift key
		int32 rate = _movie.timeBase().preferredRate();
		const int dh = (int16)(_lastClick.x - click.x);
		const int dv = (int16)(_lastClick.y - click.y);

		if (dh * dh + dv * dv < 25) {
			_lastClickTime = 0;
			if (event.modifiers & 0x200)
				rate = -rate;

			doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(rate)), true);
		}
	} else {
		// The first press stops the movie; the time of a press on a standing movie is kept for the
		// double click
		const int32 rate = _playEveryFrame ? _playRate : _movie.rate();
		_lastClickTime = rate != 0 ? 0 : (int32)event.when;
		doActionNow(kActionPlay, nullptr, true);
	}

	_lastClick = click;
	return 1;
}

void StandardController::actionKey(const ControllerKey &key) {
	// A key that is let go does nothing, except the shift key
	if ((key.flags & 0x8000) != 0 && key.code != kVkShift)
		return;

	switch (key.code) {
	case kVkReturn:
	case kVkSpace:
		if (_playing)
			doActionNow(kActionPlay, nullptr, true);
		else
			doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(_movie.timeBase().preferredRate())), true);

		break;
	case kVkShift: {
		const uint32 state = (uint32)key.flags >> 16;
		ControllerTime record(0, _movie.timeScale());

		if (state & 0x8000) {
			// Letting go of shift drops a selection that has no length, and stops a movie that
			// played the selection as it grew
			if (_selectionDuration == 0) {
				record.value = 0xFFFFFFFFu;
				doActionNow(kActionSetSelectionBegin, &record, true);
				record.value = 0;
				doActionNow(kActionSetSelectionDuration, &record, true);
			}

			if (_selectionGrows)
				doActionNow(kActionPlay, nullptr, true);

			_selectionGrows = false;
		} else if ((state & 0x4000) == 0) {
			// The first press of shift starts a selection where the movie is, or takes the end of
			// the selection that is away from the time
			if (_selectionBegin == -1 || _selectionDuration == 0) {
				record.value = (uint32)movieTime();
				doActionNow(kActionSetSelectionBegin, &record, true);
				record.value = 0;
				doActionNow(kActionSetSelectionDuration, &record, true);
				_selectionAnchor = _selectionBegin;
			} else if ((uint32)movieTime() > (uint32)_selectionBegin) {
				_selectionAnchor = _selectionBegin;
			} else {
				_selectionAnchor = _selectionBegin + _selectionDuration;
			}
		}

		break;
	}
	case kVkControl:
		break;
	case kVkEnd:
		if (!controlDown()) {
			if (shiftDown()) {
				_selectionAnchor = _selectionBegin;
				if (_selectionAnchor == -1 && _selectionDuration == 0)
					_selectionAnchor = movieTime();

				setSelectionLimits((uint32)movieDuration());
			}

			goToEndOfSelection(false);
		} else {
			jumpToInterestingPoint(true);
		}

		break;
	case kVkHome:
		if (!controlDown()) {
			if (shiftDown()) {
				if (_selectionBegin != -1 || _selectionDuration != 0)
					_selectionAnchor = _selectionDuration + _selectionBegin;
				else
					_selectionAnchor = movieTime();

				setSelectionLimits(0);
			}

			goToBeginningOfSelection(false);
		} else {
			jumpToInterestingPoint(false);
		}

		break;
	case kVkLeft:
		if (controlDown())
			doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(-_movie.timeBase().preferredRate())), true);
		else
			doActionNow(kActionStep, reinterpret_cast<void *>(static_cast<intptr>(-1)), true);

		break;
	case kVkRight:
		if (controlDown())
			doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(_movie.timeBase().preferredRate())), true);
		else
			doActionNow(kActionStep, reinterpret_cast<void *>(static_cast<intptr>(1)), true);

		break;
	case kVkUp: {
		int16 volume = movieVolume();
		if (volume >= 0)
			volume = (int16)MIN(volume + 64, 256);
		else
			volume = 0;

		doActionNow(kActionSetVolume, reinterpret_cast<void *>(static_cast<intptr>(volume)), true);
		break;
	}
	case kVkDown:
		if (!shiftDown()) {
			int16 volume = movieVolume();
			if (volume >= 0)
				volume = (int16)MAX(volume - 64, 0);
			else
				volume = 0;

			doActionNow(kActionSetVolume, reinterpret_cast<void *>(static_cast<intptr>(volume)), true);
		} else {
			// Shift and down clear the selection; the movie keeps playing
			const bool wasPlaying = _playing;
			_playing = false;

			ControllerTime record(0xFFFFFFFFu, _movie.timeScale());
			doActionNow(kActionSetSelectionBegin, &record, true);
			record.value = 0;
			doActionNow(kActionSetSelectionDuration, &record, true);

			_playing = wasPlaying;
		}

		break;
	default:
		break;
	}
}

} // End of namespace QuickTimeLegacy
