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
#include "video/quicktime/modern/wired.h"
#include "video/quicktime/modern/wired_system.h"

namespace QuickTimeModern {

using namespace QuickTime;

namespace {

const uint32 kHintInactiveMovie = 0x0800;

// The rate that the integer 1 stands for in a play action: the rate that the movie prefers
const intptr kPreferredRateMarker = 1;

TimeValue convertTime(const ControllerTime &time, TimeScale scale) {
	if (time.scale == 0 || time.scale == scale)
		return (TimeValue)time.value;

	return (TimeValue)convertTimeScale(time.value, time.scale, scale);
}

int32 intValue(void *parameter) {
	return (int32)reinterpret_cast<intptr>(parameter);
}

} // End of anonymous namespace

ComponentResult StandardController::doAction(int16 action, void *parameter) {
	// The filter sees the action first and may change it, or take it over
	if (_filter && _filter(*this, action, parameter, _filterRefCon))
		return 1;

	return dispatchAction(action, parameter);
}

void StandardController::setActionFilter(ActionFilter filter, void *refCon) {
	_filter = filter;
	_filterRefCon = refCon;
}

ComponentResult StandardController::dispatchAction(int16 action, void *parameter) {
	if (!_movie)
		return 0;

	ModernMovie &movie = *_movie;
	ComponentResult handled = 0;

	switch (action) {
	case kActionIdle:
		idle();
		break;
	case kActionDraw:
		break;
	case kActionActivate:
	case kActionDeactivate:
	case kActionSuspend:
	case kActionResume: {
		if (action == kActionActivate)
			_active = true;
		else if (action == kActionDeactivate)
			_active = false;
		else
			_suspended = action == kActionSuspend;

		// A movie that is not in front is told so, and does not react to the pointer
		movie.setPlayHints(_active && !_suspended ? 0 : kHintInactiveMovie, kHintInactiveMovie);
		break;
	}
	case kActionMouseDown: {
		const ControllerEvent *event = static_cast<const ControllerEvent *>(parameter);
		handled = mouseDown(event->where, event->modifiers, event->when) ? 1 : 0;
		break;
	}
	case kActionKey:
		handled = keyAction(*static_cast<const ControllerEvent *>(parameter)) ? 1 : 0;
		break;
	case kActionPlay:
	case kActionPrerollAndPlay: {
		Fixed rate = (Fixed)intValue(parameter);
		if (reinterpret_cast<intptr>(parameter) == kPreferredRateMarker)
			rate = movie.preferredRate();

		if (action == kActionPrerollAndPlay)
			_playEveryFrameOnce = true;

		const bool wasPlaying = movie.rate() != 0;
		play(rate);

		// A held play button that stops the movie is drawn again with the new state of the movie
		if (_visible && wasPlaying && movie.rate() == 0 && _tracking == kTrackButton && _pressed == kElementPlay)
			_redrawn.add(kElementPlay, playLook());

		// The rate that the movie ended up with is the rate of the controller, unless the
		// controller moves the frames itself
		_playRate = _playEveryFrame ? (Fixed)intValue(parameter) : movie.rate();
		break;
	}
	case kActionGoToTime:
		goToTime(*static_cast<const ControllerTime *>(parameter));
		break;
	case kActionSetVolume:
		setVolume((int16)intValue(parameter));
		break;
	case kActionGetVolume:
		*static_cast<int16 *>(parameter) = movie.volume();
		break;
	case kActionStep:
		step((int16)intValue(parameter));
		break;
	case kActionSetLooping:
		setLooping(intValue(parameter) != 0, _palindrome);
		break;
	case kActionGetLooping:
		*static_cast<byte *>(parameter) = _looping;
		break;
	case kActionSetLoopIsPalindrome:
		setLooping(_looping, (intValue(parameter) & 0xFF) != 0);
		break;
	case kActionGetLoopIsPalindrome:
		*static_cast<byte *>(parameter) = _palindrome;
		break;
	case kActionSetGrowBoxBounds:
		_growBox = *static_cast<const Common::Rect *>(parameter);
		refreshLayout();
		break;
	case kActionControllerSizeChanged:
		break;
	case kActionSetSelectionBegin:
	case kActionSetSelectionDuration:
		setSelection(*static_cast<const ControllerTime *>(parameter), action == kActionSetSelectionBegin);
		if (action == kActionSetSelectionDuration)
			_thumbValid = false;

		break;
	case kActionSetKeysEnabled:
		_keysEnabled = (intValue(parameter) & 0xFF) != 0;
		break;
	case kActionGetKeysEnabled:
		*static_cast<byte *>(parameter) = _keysEnabled;
		break;
	case kActionSetPlaySelection:
		_playSelection = (intValue(parameter) & 0xFF) != 0;
		applyActiveSegment();
		break;
	case kActionGetPlaySelection:
		*static_cast<byte *>(parameter) = _playSelection;
		break;
	case kActionSetUseBadge:
		_useBadge = (intValue(parameter) & 0xFF) != 0;
		updateBadge();
		break;
	case kActionGetUseBadge:
		*static_cast<byte *>(parameter) = _useBadge;
		break;
	case kActionSetFlags: {
		const uint32 changed = _flags ^ (uint32)intValue(parameter);
		_flags = (uint32)intValue(parameter);

		if (changed & (kFlagSuppressStepButtons | kFlagSuppressSpeakerButton | kFlagUseCustomButton))
			refreshLayout();

		break;
	}
	case kActionGetFlags:
		*static_cast<uint32 *>(parameter) = _flags;
		break;
	case kActionSetPlayEveryFrame:
		if (_playEveryFrame != ((intValue(parameter) & 0xFF) != 0)) {
			_playEveryFrame = (intValue(parameter) & 0xFF) != 0;
			doAction(kActionPrerollAndPlay, (intptr)_playRate);
		}

		break;
	case kActionGetPlayEveryFrame:
		*static_cast<byte *>(parameter) = _playEveryFrame;
		break;
	case kActionGetPlayRate:
		*static_cast<Fixed *>(parameter) = _playRate;
		break;
	case kActionSetControllerKeysEnabled:
		_controllerKeysEnabled = (intValue(parameter) & 0xFF) != 0;
		break;
	case kActionGetTimeSliderRect: {
		// The part of the track that the middle of the thumb can reach
		Common::Rect rect = _layout.element(kElementTrack);
		const int inset = (_version >= kVersion5_02 ? 13 : (_version >= kVersion4_12 ? 12 : 10)) / 2;
		rect.left += inset;
		rect.right -= inset;
		*static_cast<Common::Rect *>(parameter) = rect;
		handled = 1;
		break;
	}
	case kActionGetDragEnabled:
		*static_cast<byte *>(parameter) = _dragEnabled;
		handled = 1;
		break;
	case kActionSetDragEnabled:
		_dragEnabled = intValue(parameter) != 0;
		handled = 1;
		break;
	case kActionGetSelectionBegin:
	case kActionGetSelectionDuration: {
		ControllerTime *time = static_cast<ControllerTime *>(parameter);
		time->value = action == kActionGetSelectionBegin ? _selectionStart : _selectionDuration;
		time->scale = movie.timeScale();
		handled = 1;
		break;
	}
	case kActionSetControllerTimeLimits:
		_maxLoadedTime = static_cast<const TimeValue *>(parameter)[1];
		_thumbValid = false;
		applyActiveSegment();
		handled = 1;
		break;
	case kActionUseTrackForTimeTable: {
		ControllerTrackUse *use = static_cast<ControllerTrackUse *>(parameter);
		const ModernTrack *track = movie.trackById((uint32)use->trackID);
		use->useIt = track && track->enabled();
		handled = 1;
		break;
	}
	case kActionGetChapterTime:
		if (_version >= kVersion4_12) {
			// A movie that has no chapter by that name starts none of them
			ControllerChapterTime *request = static_cast<ControllerChapterTime *>(parameter);
			request->start = ControllerTime(-1, 0);
			const int chapter = findChapter(request->chapterName);
			if (chapter)
				request->start = chapterStartTime(chapter);

			handled = 1;
		}

		break;
	case kActionExecuteAllActionsForQTEvent:
	case kActionExecuteOneActionForQTEvent:
		runWiredEvent(action, static_cast<const ControllerActionEvent *>(parameter));
		break;
	case kActionPerformActionList:
	case kActionEvaluateExpression:
	case kActionFetchParameterAs:
		// A movie that has no engine of wired actions has nothing to run them with
		if (_version >= kVersion4_12) {
			runWiredRequest(action, parameter);
			handled = 1;
		}

		break;
	case kActionEvaluateExpressionWithType:
		// From 5.02 the result of an expression may be asked for as a text
		if (_version >= kVersion5_02) {
			runWiredRequest(action, parameter);
			handled = 1;
		}

		break;
	case kActionRestartAtTime:
		if (_version >= kVersion4_12) {
			const ControllerRestart *request = static_cast<const ControllerRestart *>(parameter);
			const Fixed previousRate = movie.rate();

			doAction(kActionPlay, (intptr)0);
			const TimeValue start = request->startTime == -1 ? movie.getCurrentTime() : request->startTime;
			ControllerTime restart(start, movie.timeScale());
			doAction(kActionGoToTime, &restart);
			doAction(kActionPrerollAndPlay, (intptr)(request->rate ? request->rate : previousRate));
		}

		break;
	case kActionGetIndChapter:
		if (_version >= kVersion4_12) {
			// A movie without chapters has none to give
			ControllerChapter *request = static_cast<ControllerChapter *>(parameter);
			request->start = -1;
			request->name[0] = 0;

			if (_chapterCount && !chapterName(request->number, request->name))
				request->start = (TimeValue)chapterStartTime(request->number).value;
		}

		break;
	case kActionSetVolumeStep:
		// The step of the keys that raise and lower the volume, from 5.02 (0 is the default step)
		if (_version >= kVersion5_02)
			_volumeStep = (int16)CLIP<int32>((int32)intValue(parameter), -256, 256);

		break;
	case kActionGetMovieActive:
		// The movie is active while the controller is in front and not suspended
		if (_version >= kVersion5_02)
			*static_cast<byte *>(parameter) = _active && !_suspended;

		break;
	case kActionLinkToURL:
		if (parameter)
			linkToURL(*static_cast<const Common::String *>(parameter));

		break;
	case kActionLinkToURLExtended:
		if (_version >= kVersion4_12 && parameter)
			linkToURLExtended(*static_cast<const ControllerLinkExtended *>(parameter));

		break;
	case kActionAdjustCursor:
		break;
	default:
		break;
	}

	// The actions that move the movie bring the picture of the bar up to date
	if (action == kActionStep)
		updatePlayState();

	// The badge is up while the movie stands
	if (action == kActionPlay || action == kActionPrerollAndPlay)
		updateBadge();

	return handled;
}

void StandardController::runWiredEvent(int16 action, const ControllerActionEvent *event) {
	WiredEngine *engine = _movie->wired();
	if (!engine || !event || !event->container)
		return;

	WiredActionList list;
	list.container = event->container;
	list.parent = event->atom;

	WiredTarget target;
	target.track = event->track;
	target.objectId = event->objectId;

	if (action == kActionExecuteAllActionsForQTEvent) {
		engine->runActions(list, target, nullptr);
		return;
	}

	WiredContext context(*engine, nullptr, target);
	engine->runAction(context, list, event->atom);
}

void StandardController::runWiredRequest(int16 action, void *parameter) {
	WiredEngine *engine = _movie->wired();
	if (!engine || !parameter)
		return;

	WiredContext context(*engine, nullptr, WiredTarget());
	WiredActionList list;

	if (action == kActionPerformActionList) {
		const ControllerPerformActionList *request = static_cast<const ControllerPerformActionList *>(parameter);
		list.container = request->container;
		list.parent = request->actionList;
		engine->runActions(list, WiredTarget(), nullptr);
	} else if (action == kActionEvaluateExpressionWithType) {
		const ControllerEvaluateTyped *request = static_cast<const ControllerEvaluateTyped *>(parameter);
		list.container = request->container;
		if (list.container) {
			WiredValue value;
			context.evaluate(list, request->expression, value);
			if (request->outValue)
				*request->outValue = value.number;

			if (request->outText && value.isText)
				*request->outText = value.text;
		}
	} else if (action == kActionEvaluateExpression) {
		const ControllerEvaluateExpression *request = static_cast<const ControllerEvaluateExpression *>(parameter);
		list.container = request->container;
		if (list.container && request->outValue)
			context.evaluate(list, request->expression, *request->outValue);
	} else {
		const ControllerFetchParameter *request = static_cast<const ControllerFetchParameter *>(parameter);
		list.container = request->container;
		list.parent = request->parentAtom;
		if (!list.container || !request->outValue)
			return;

		WiredParameters parameters(context, list, request->parentAtom);
		const uint index = (uint)request->parameterId;
		switch (request->valueType) {
		case 1:
			parameters.readByte(index, *static_cast<byte *>(request->outValue), request->rules);
			break;
		case 2:
			parameters.readShort(index, *static_cast<int16 *>(request->outValue), request->rules);
			break;
		case 3:
			parameters.readLong(index, *static_cast<int32 *>(request->outValue), request->rules);
			break;
		case 7:
			parameters.readPascalString(index, static_cast<byte *>(request->outValue));
			break;
		case 8:
			parameters.readFloat(index, *static_cast<float *>(request->outValue), request->rules);
			break;
		case 12:
			parameters.readFixed(index, *static_cast<Fixed *>(request->outValue), request->rules);
			break;
		case 13:
			parameters.readFixed88(index, *static_cast<int32 *>(request->outValue), request->rules);
			break;
		default:
			break;
		}
	}
}

void StandardController::getPlayableRange(TimeValue &start, TimeValue &end) const {
	if (_playSelection && _selectionDuration != 0) {
		start = _selectionStart;
		end = _selectionStart + _selectionDuration;
		return;
	}

	if (_previewStart >= 0) {
		start = _previewStart;
		end = _previewEnd;
		return;
	}

	start = 0;
	end = _movie ? _movie->duration() : 0;
}

void StandardController::applyActiveSegment() {
	if (!_movie)
		return;

	// A selection is played when it is asked for and the movie plays; otherwise the whole movie is
	// active, or the preview of a movie that previews
	if (!_playSelection || _playRate == 0) {
		if (_previewStart == -1)
			_movie->setActiveSegment(-1, -1);
		else
			_movie->setActiveSegment(_previewStart, _previewEnd);

		return;
	}

	if (_selectionStart != -1 && _selectionDuration != 0)
		_movie->setActiveSegment(_selectionStart, _selectionDuration);
	else
		_movie->setActiveSegment(-1, -1);
}

void StandardController::play(Fixed rate) {
	ModernMovie &movie = *_movie;
	TimeValue start, end;
	getPlayableRange(start, end);

	// A movie at the end of its range that starts forward goes to the beginning, one at the
	// beginning that starts backward goes to the end
	if (!_inScrub) {
		const TimeValue movieTime = movie.getCurrentTime();
		if (movieTime >= end && rate > 0) {
			// A movie that plays again from its end follows its 'next' link first
			if (_version >= kVersion5_02 || (_version >= kVersion4_12 && _hasNextLink))
				linkToNextMovieAtEnd();

			goToTime(ControllerTime(start, movie.timeScale()));
		} else if (rate < 0 && movieTime <= start) {
			goToTime(ControllerTime(end, movie.timeScale()));
		}
	}

	_playRate = rate;
	if (rate)
		applyActiveSegment();

	if (_playEveryFrameOnce && rate && !_playEveryFrame)
		movie.preroll(movie.getCurrentTime(), rate);

	_playEveryFrameOnce = false;

	// A movie whose frames the controller steps by itself keeps the rate 0 in the toolbox
	movie.setRate(_playEveryFrame || end == 0 ? 0 : rate);
	if (rate) {
		_nextUpdateTick = ticks() + 30;
	} else {
		applyActiveSegment();
		_nextUpdateTick = 0;
	}
}

void StandardController::goToTime(const ControllerTime &time) {
	ModernMovie &movie = *_movie;
	const TimeValue target = convertTime(time, movie.timeScale());

	// A movie that is only loaded as far as _maxLoadedTime can not go past it
	movie.setCurrentTime(target >= _maxLoadedTime ? _maxLoadedTime : target);
	_nextUpdateTick = 0;
}

void StandardController::setVolume(int16 volume) {
	if (_visible && _movie->volume() != volume)
		_redrawn.add(kElementSpeaker, _tracking == kTrackVolume ? ControllerRedrawList::kLookHeld : ControllerRedrawList::kLookNormal);

	_movie->setVolume(volume);
}

void StandardController::setLooping(bool looping, bool palindrome) {
	_looping = looping;
	_palindrome = palindrome;
	_movie->setLoop(!_looping ? kLoopNone : (_palindrome ? kLoopPalindrome : kLoopNormal));
}

void StandardController::setSelection(const ControllerTime &time, bool begin) {
	ModernMovie &movie = *_movie;
	int64 value = convertTime(time, movie.timeScale());

	if (begin) {
		_selectionStart = (TimeValue)value;
		return;
	}

	// A duration below zero is a selection that ends where it starts, reaching back
	if (value < 0) {
		_selectionStart += (TimeValue)value;
		value = -value;
	}

	_selectionDuration = (TimeValue)value;
	_playSelection = _selectionDuration != 0;

	// The selection is the movie's too: the header is what GetMovieSelection answers
	movie.setSelection(_selectionStart, _selectionDuration);
	applyActiveSegment();
}

TimeValue StandardController::nextStepTime(int direction) const {
	ModernMovie &movie = *_movie;
	const TimeValue movieTime = movie.getCurrentTime();
	const TimeValue duration = movie.duration();
	const TimeValue found = movie.nextInterestingTime(kNextTimeStep, movieTime, direction < 0 ? -0x10000 : 0x10000, nullptr);
	if (found != -1)
		return found;

	// A movie without pictures steps by quarters of a second
	bool visual = false;
	for (uint i = 0; i < movie.trackCount() && !visual; i++) {
		const ModernTrack *track = movie.trackAt(i);
		visual = track->enabled() && track->handler() && track->handler()->hasCharacteristic(kVisualCharacteristic);
	}

	if (!visual) {
		TimeValue quarter = movie.timeScale() / 4;
		if (quarter == 0)
			quarter = 1;

		const TimeValue stepped = direction < 0 ? movieTime - quarter : movieTime + quarter;
		if (stepped <= duration && stepped != movieTime && stepped >= 0)
			return stepped;
	}

	// At the end of the movie the step stays there, or wraps to the other end when the movie loops
	TimeValue target = duration;
	if (!_looping || _palindrome) {
		if (direction < 0)
			target = 0;
	} else if (direction >= 0 && movieTime == duration) {
		target = 0;
	}

	return target;
}

void StandardController::step(int16 steps) {
	// A step stops the movie first
	doAction(kActionPlay, (intptr)0);

	int remaining = steps < 0 ? -steps : steps;
	if (steps == 0)
		remaining = 1;

	const int direction = steps < 0 ? -1 : 1;
	while (remaining-- > 0)
		goToTime(ControllerTime(nextStepTime(direction), _movie->timeScale()));

	_nextUpdateTick = 0;

	// The first release brings the movie up to date at once after a step that a task asked for
	if (_movie->inTask() && _version < kVersion4_12)
		_movie->taskMovie(0);
}

bool StandardController::keyAction(const ControllerEvent &event) {
	if (!_keysEnabled || !_active || _suspended)
		return false;

	if (!_controllerKeysEnabled)
		return false;

	ModernMovie &movie = *_movie;
	const uint8 key = (uint8)event.key;
	const uint16 modifiers = event.modifiers;

	switch (key) {
	case kKeyTab: {
		// From 5.02 the tab key moves the focus of the keyboard to the next object that takes keys, and to the previous one with the
		// shift key
		if (_version < kVersion5_02)
			return false;

		WiredSystemActions *system = movie.wired() ? wiredSystemActions(*movie.wired()) : nullptr;
		return system && system->moveKeyFocus((modifiers & kModifierShift) != 0);
	}
	case kKeyReturn:
	case kKeySpace:
	case kKeyNumericEnter: {
		// A key starts a movie that stands and stops one that plays
		const Fixed rate = _playRate ? 0 : movie.preferredRate();
		doAction(kActionPrerollAndPlay, (intptr)rate);
		return true;
	}
	case kKeyEscape:
		return true;
	case kKeyLeft:
	case kKeyRight: {
		const int direction = key == kKeyLeft ? -1 : 1;
		if (modifiers & kModifierCommand) {
			// A movie that plays is stopped before it plays the other way
			if (_version >= kVersion4_12 && _playRate)
				movie.setRate(0);

			doAction(kActionPrerollAndPlay, (intptr)(direction * movie.preferredRate()));
			return true;
		}

		if ((modifiers & kModifierOption) && !(modifiers & kModifierShift)) {
			// The movie goes to the next boundary, and goes on playing from there when it played
			ControllerTime when(nextBoundary(direction), movie.timeScale());
			const Fixed rate = _playRate;
			if (_version >= kVersion4_12 && rate) {
				doAction(kActionPlay, (intptr)0);
				doAction(kActionGoToTime, &when);
				doAction(kActionPrerollAndPlay, (intptr)rate);
			} else {
				doAction(kActionGoToTime, &when);
			}

			return true;
		}

		step((int16)direction);
		idle();
		return true;
	}
	case kKeyUp:
	case kKeyDown: {
		// The step of the keys is fixed before 5.02, which lets a host set it
		int32 delta = key == kKeyUp ? 64 : -64;
		if (_version >= kVersion5_02 && _volumeStep)
			delta = key == kKeyUp ? _volumeStep : -_volumeStep;

		if (modifiers & kModifierOption)
			delta *= 64;

		const int32 limit = (modifiers & kModifierShift) ? 768 : 256;
		int32 volume = delta + movie.volume();
		volume = CLIP<int32>(volume, 0, limit);
		doAction(kActionSetVolume, (intptr)volume);
		return true;
	}
	case kKeyPeriod:
		doAction(kActionPlay, (intptr)0);
		return true;
	default:
		return false;
	}
}

} // End of namespace QuickTimeModern
