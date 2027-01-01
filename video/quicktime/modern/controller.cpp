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

#include "common/textconsole.h"

#include "video/quicktime/common/fixmath.h"
#include "video/quicktime/modern/movie.h"
#include "video/quicktime/modern/runtime.h"
#include "video/quicktime/modern/wired_events.h"

namespace QuickTimeModern {

using namespace QuickTime;

void LoopPolicy::setMode(ModernMovie &movie, LoopMode mode) {
	_mode = mode;

	// The handlers prepare across the wrap when they hear of the loop; the time base is not told
	uint32 hints = 0;
	if (mode == kLoopNormal)
		hints = kHintLoop;
	else if (mode == kLoopPalindrome)
		hints = kHintLoop | kHintPalindrome;

	movie.setPlayHints(hints, kHintLoop | kHintPalindrome);

	if (mode == kLoopNone) {
		if (_callBack) {
			movie.timeBase().disposeCallBack(_callBack);
			_callBack = nullptr;
		}

		return;
	}

	if (_callBack)
		_callBack->cancel();
	else
		_callBack = movie.timeBase().newCallBack(kCallBackAtExtremes);

	if (_callBack)
		_callBack->callMeWhen(extremesCallBack, &movie, kTriggerAtStart | kTriggerAtStop, 0, 0);
}

bool LoopPolicy::handleEnd(ModernMovie &movie) {
	if (_mode == kLoopNone || movie.rate() == 0 || !movie.isDone())
		return false;

	return wrap(movie);
}

void LoopPolicy::release(ModernMovie &movie) {
	if (_callBack) {
		movie.timeBase().disposeCallBack(_callBack);
		_callBack = nullptr;
	}
}

void LoopPolicy::extremesCallBack(CallBack *callback, void *refCon) {
	ModernMovie *movie = static_cast<ModernMovie *>(refCon);
	LoopPolicy &policy = movie->loopPolicy();

	policy.wrap(*movie);

	// The callback is disarmed when it fires: it is armed again for the next end
	if (policy._mode != kLoopNone && !callback->isArmed())
		callback->callMeWhen(extremesCallBack, refCon, kTriggerAtStart | kTriggerAtStop, 0, 0);
}

bool LoopPolicy::wrap(ModernMovie &movie) {
	const Fixed rate = movie.rate();
	if (_mode == kLoopNone || rate == 0)
		return false;

	if (_mode == kLoopPalindrome) {
		movie.setRate(-rate);

		// The controller plays the other way too
		movie.controllerMovieChanged();
		return true;
	}

	TimeValue start, end;
	movie.activeSegment(start, end);
	movie.setCurrentTime(rate < 0 ? end : (start < 0 ? 0 : start));
	return true;
}

namespace {

// The ticks of the original are sixtieths of a second; the thumb of the time slider waits this long
// between two moves
const uint32 kThumbUpdateTicks = 30;

// The quotient of two numbers as a 16.16 number, as the original divides: the nearest one, a tie to
// the even one, the rest cut off
int32 mulDiv32(int32 numerator, int32 denominator) {
	if (denominator == 0)
		return numerator >= 0 ? INT32_MAX : INT32_MIN;

	const bool negative = (((uint32)numerator ^ (uint32)denominator) & 0x80000000u) != 0;
	int64 top = numerator == INT32_MIN ? INT32_MAX : numerator;
	int64 bottom = denominator == INT32_MIN ? INT32_MAX : denominator;
	if (top < 0)
		top = -top;

	if (bottom < 0)
		bottom = -bottom;

	const uint64 scaled = (uint64)top << 17;
	uint64 quotient = scaled / (uint64)bottom;
	const uint64 remainder = scaled % (uint64)bottom;
	if (remainder * 2 > (uint64)bottom || (remainder * 2 == (uint64)bottom && (quotient & 1)))
		quotient++;

	if (quotient >> 32)
		return negative ? INT32_MIN : INT32_MAX;

	const uint32 magnitude = (uint32)quotient >> 1;
	return negative ? -(int32)magnitude : (int32)magnitude;
}

const int kDefaultBarWidth = 160;

enum ControllerSelectorNumber {
	kSelectorSetMovie = 2,
	kSelectorRemoveAMovie = 3,
	kSelectorGetMovie = 4,
	kSelectorGetIndMovie = 5,
	kSelectorRemoveAllMovies = 6,
	kSelectorIsPlayerEvent = 7,
	kSelectorSetActionFilter = 8,
	kSelectorDoAction = 9,
	kSelectorSetVisible = 14,
	kSelectorGetVisible = 15,
	kSelectorGetControllerBoundsRect = 16,
	kSelectorMovieChanged = 20,
	kSelectorGetCurrentTime = 22,
	kSelectorActivate = 25,
	kSelectorIdle = 26,
	kSelectorKey = 27,
	kSelectorClick = 28,
	kSelectorGetControllerInfo = 37,
	kSelectorSetActionFilterWithRefCon = 45,
	kSelectorPtInController = 46
};

// The standard selectors of every component that the controller answers a CanDo of
const int16 kSelectorTarget = -6;
const int16 kSelectorVersion = -4;
const int16 kSelectorCanDo = -3;
const int16 kSelectorClose = -2;
const int16 kSelectorOpen = -1;

} // End of anonymous namespace

StandardController::StandardController() : ControllerComponent(0), _movie(nullptr), _version(kVersion1_1) {
	init();
}

StandardController::StandardController(ModernMovie &movie) : ControllerComponent(0), _movie(&movie), _version(movie.runtime().version()) {
	init();

	ModernRuntime &runtime = movie.runtime();
	_bar.reset(new ControllerBar(runtime.version(), runtime.options().resources));
	_badge.reset(new ControllerBadge(runtime.version(), runtime.options().resources));
	rebuildChapters();
	updateNextLink();
	updatePreview();
}

StandardController::~StandardController() {
}

void StandardController::init() {
	// A controller starts without a frame around the movie; a host that wants the frame clears the
	// flag
	_flags = kFlagSuppressMovieFrame;
	_visible = false;
	_active = true;
	_suspended = false;
	_keysEnabled = false;
	_controllerKeysEnabled = true;
	_looping = false;
	_palindrome = false;
	_playSelection = false;
	_playEveryFrame = false;
	_playEveryFrameOnce = false;
	_useBadge = false;
	_dragEnabled = false;
	_cursorSettingEnabled = false;
	_volumeStep = 0;
	_chapterCount = 0;
	_chapterTrack = nullptr;
	_chapterModeSlider = false;
	_previewStart = -1;
	_previewEnd = -1;
	_hasNextLink = false;
	_nextLinkFollowed = false;
	_endNotified = false;
	_lastClickTime = 0;
	_badgeWasShown = false;
	_badgeHeld = false;
	_badgeDrawn = false;
	_badgeDrawnHeld = false;
	_filter = nullptr;
	_filterRefCon = nullptr;

	_playRate = 0;
	_selectionStart = 0;
	_selectionDuration = 0;
	_maxLoadedTime = 0x7FFFFFFF;
	_playDirection = 0;
	_inScrub = false;
	_thumbValid = false;
	_thumbTime = 0;
	_nextUpdateTick = 0;
	_palindromeDeadline = 0;

	_drawn = false;

	_tracking = kTrackNone;
	_pressed = kElementNone;
	_inside = false;
	_thumbPressed = false;
	_nextRepeatTick = 0;
	_repeatDelay = 0;
	_trackModifiers = 0;
	_primaryAction = 0;
	_primaryValue = 0;
	_alternateAction = 0;
	_alternateValue = 0;
	_repeatAction = false;
	_slowRepeat = false;
	_volumeAtDown = 0;
	_volumeMax = 256;
	_volumePressY = 0;
	_volumeLocalY = 0;
	_popupInSurface = true;
	_volumeApplied = 0;
	_volumeFirst = false;
	_volumeSeenInside = false;
	_scrubStartTime = 0;
	_scrubFirst = false;
	_scrubStartedOutside = false;
	_scrubHintPending = false;
	_scrubRate = 0;
	_scrubPlayEveryFrame = false;
	_shuttleStartRate = 0;
	_shuttleRate = 0;
}

void StandardController::updatePreview() {
	// A movie that previews has the interval of its header as what it plays and what the slider shows
	_previewStart = -1;
	_previewEnd = -1;
	if (_movie && _movie->previewMode()) {
		_previewStart = _movie->info().previewTime;
		_previewEnd = _previewStart + _movie->info().previewDuration;
	}
}

uint32 StandardController::ticks() const {
	if (!_movie)
		return 0;

	// The clock of the runtime counts thousandths of a second
	return (uint32)((uint64)_movie->runtime().timeSource().millis() * 60 / 1000);
}

bool StandardController::hasSoundTrack() const {
	if (!_movie)
		return false;

	for (uint i = 0; i < _movie->trackCount(); i++) {
		const ModernTrack *track = _movie->trackAt(i);
		if (track->enabled() && track->handler() && track->handler()->hasCharacteristic(kAudioCharacteristic))
			return true;
	}

	return false;
}

Common::Rect StandardController::movieRect() const {
	return _movie ? _movie->box() : Common::Rect();
}

void StandardController::refreshLayout() {
	if (!_movie || !_visible) {
		_layout.place(Common::Rect(), _flags, false, false);
		return;
	}

	// The bar hangs under the movie and is as wide as it is; a movie without a picture has a bar of
	// a standard width
	const Common::Rect box = movieRect();
	const int width = box.isEmpty() ? kDefaultBarWidth : box.width();
	const int top = box.isEmpty() ? 0 : box.height();
	const bool showSound = hasSoundTrack() || _movie->duration() == 0;
	if (_version >= kVersion5_02)
		_layout.placeSlots(Common::Rect(0, top, width, top + kControllerBarHeight), _flags, showSound, !_growBox.isEmpty());
	else
		_layout.place(Common::Rect(0, top, width, top + kControllerBarHeight), _flags, showSound, !_growBox.isEmpty());
}

void StandardController::layoutChanged() {
	refreshLayout();
	_redrawn.clear();
}

void StandardController::setVisible(bool visible) {
	if (_visible == visible)
		return;

	_visible = visible;
	refreshLayout();

	// A bar that appears is drawn whole and shows the state of the movie as it is now
	_redrawn.clear();
	if (visible) {
		_thumbValid = false;
		_nextUpdateTick = 0;
		_thumbTime = _movie ? _movie->getCurrentTime() : 0;
		updatePlayState();
	}

	updateBadge();
}

Common::Rect StandardController::barRect() const {
	return _visible ? _layout.bar() : Common::Rect();
}

void StandardController::setSystemColors(uint32 face, uint32 text) {
	if (_bar)
		_bar->setSystemColors(face, text);
}

ControllerBarState StandardController::barState() const {
	ControllerBarState state;
	state.hasSound = hasSoundTrack();
	state.volume = _movie ? _movie->volume() : 0;
	state.playing = _playDirection != 0;
	// The speaker that mutes while it is held is drawn again by the volume that it sets, and that
	// is the look of a button that is up
	state.pressedElement = (_tracking == kTrackButton && _inside && _pressed != kElementSpeaker) || _tracking == kTrackVolume ? _pressed : (int)kElementNone;
	state.thumbPressed = _thumbPressed;
	// The slider stands for the whole movie, or for the chapter that the movie is in
	TimeValue rangeStart = 0;
	TimeValue rangeDuration = 0;
	if (_movie)
		sliderRange(rangeStart, rangeDuration);

	state.movieTime = _thumbTime - rangeStart;
	state.duration = rangeDuration;
	state.active = _active;
	state.redrawn = _redrawn;

	if (_tracking == kTrackShuttle && _movie) {
		state.shuttle = true;
		state.shuttleRate = fixDiv(_shuttleRate, _movie->preferredRate());
	}

	if (_tracking == kTrackVolume) {
		state.popup = true;
		state.popupOrigin = volumePopupRect().origin();
		state.popupClip = Common::Rect(_layout.bar().left, 0, _layout.bar().right, _layout.bar().bottom);
		state.popupVolume = volumePopupVolume();
		state.popupMaxVolume = _volumeMax;
	}

	return state;
}

Common::Rect StandardController::volumePopupRect() const {
	if (_tracking != kTrackVolume)
		return Common::Rect();

	const ControllerPopup popup = ControllerPopup::forVersion(_version);
	int top = _volumePressY - _volumeLocalY;
	int left = _layout.element(kElementSpeaker).left - popup.width - popup.gap;
	if (_popupInSurface) {
		// A slider that is drawn into the picture lies wholly inside it; the pointer makes the volume that it makes in the window of
		// the original, and the thumb shows it
		const int room = _layout.bar().bottom;
		top = popup.height <= room ? CLIP<int>(top, 0, room - popup.height) : 0;
		left = CLIP<int>(left, 0, MAX<int>(_layout.bar().right - popup.width, 0));
	}

	return Common::Rect(left, top, left + popup.width, top + popup.height);
}

Common::Rect StandardController::volumePopupArea() const {
	if (_tracking != kTrackVolume)
		return Common::Rect();

	Common::Rect area = volumePopupRect();
	area.clip(Common::Rect(_layout.bar().left, 0, _layout.bar().right, _layout.bar().bottom));
	return area;
}

bool StandardController::popupImage(QuickTime::PopupImage &image) {
	if (_tracking != kTrackVolume || !_bar)
		return false;

	image.rect = volumePopupRect();
	const int width = image.rect.width();
	const int height = image.rect.height();
	Graphics::ManagedSurface slider(width, height, Graphics::PixelFormat::createFormatRGBA32());
	_bar->drawPopup(slider, Common::Point(0, 0), Common::Rect(width, height), volumePopupVolume(), _volumeMax);

	image.pixels.resize(width * height);
	for (int y = 0; y < height; y++)
		memcpy(&image.pixels[y * width], slider.getBasePtr(0, y), width * sizeof(uint32));

	return true;
}

void StandardController::drawBarOnly(Graphics::ManagedSurface &surface) const {
	if (!_visible || !_bar || _layout.bar().isEmpty())
		return;

	ControllerBarState state = barState();
	state.popup = false;
	_bar->draw(surface, _layout, state);
}

void StandardController::drawBar(Graphics::ManagedSurface &surface) {
	if (!_visible || !_bar || _layout.bar().isEmpty())
		return;

	_drawnState = barState();
	_drawn = true;

	// The slider that is not in the picture is the host's to draw
	ControllerBarState shown = _drawnState;
	shown.popup = shown.popup && _popupInSurface;
	_bar->draw(surface, _layout, shown);
}

bool StandardController::needsDraw() const {
	if (!_visible)
		return badgeNeedsDraw();

	if (!_bar || _layout.bar().isEmpty())
		return false;

	return !_drawn || !(_drawnState == barState());
}

void StandardController::movieChanged() {
	if (!_movie)
		return;

	_nextUpdateTick = 0;
	updateNextLink();
	updatePreview();

	// A movie that the host started or stopped is a playing or a standing movie for the play button
	// too
	if (!_playEveryFrame && !_inScrub)
		_playRate = _movie->rate();

	updateBadge();
}

void StandardController::loopModeChanged(LoopMode mode) {
	// A movie that stops looping keeps the flag of the palindrome, as the action that sets the loop leaves it
	_looping = mode != kLoopNone;
	if (mode != kLoopNone)
		_palindrome = mode == kLoopPalindrome;

	movieChanged();
}

void StandardController::updateThumb(TimeValue movieTime) {
	if (movieTime == _thumbTime)
		return;

	// The track is drawn again when the thumb moves, and the first time after the whole bar was
	// drawn
	TimeValue rangeStart = 0;
	TimeValue duration = 0;
	if (_movie)
		sliderRange(rangeStart, duration);

	const bool moved = _bar && _bar->thumbPosition(_layout, movieTime - rangeStart, duration) != _bar->thumbPosition(_layout, _thumbTime - rangeStart, duration);
	if (_visible && (moved || !_thumbValid)) {
		if (_version >= kVersion4_12)
			_redrawn.add(kElementTrack);

		_thumbValid = true;
	}

	_thumbTime = movieTime;
}

void StandardController::updatePlayState() {
	if (!_movie || _inScrub || _pressed == kElementPlay)
		return;

	// The play button shows the pause symbol while the movie plays inside the range that it plays
	// in
	bool inside = false;
	const bool playing = _playRate != 0;
	TimeValue start, end;
	getPlayableRange(start, end);
	const TimeValue movieTime = _movie->getCurrentTime();

	if (end == start)
		inside = false;
	else if (_playRate < 0)
		inside = start < movieTime;
	else
		inside = end > movieTime;

	if (_looping && playing && end != start)
		inside = true;

	int direction = inside && playing ? 1 : 0;
	if (_playEveryFrame && playing)
		direction = _looping || inside ? 1 : 0;

	if (_playRate < 0)
		direction = -direction;

	// A movie that ran out of its range is stopped by the controller
	if (playing && direction == 0)
		doAction(kActionPlay, (intptr)0);

	// A movie with a badge that stopped at its end goes back to the start, where the badge shows it
	if (direction != _playDirection && direction == 0 && _useBadge && !_visible && (_movie->timeBase().status() & kTimeBaseAfterStopTime))
		goToTime(ControllerTime(0, _movie->timeScale()));

	// The play button shows another symbol
	if ((direction != 0) != (_playDirection != 0) && _visible)
		_redrawn.add(kElementPlay, playLook());

	_playDirection = direction;

	// A movie that reached its end follows its 'next' link; from 5.02 the filter is told as well
	if (_version >= kVersion5_02 ? playbackEnded() : (_version >= kVersion4_12 && _hasNextLink && playbackEnded()))
		linkToNextMovieAtEnd();
}

uint8 StandardController::playLook() const {
	// The play button is drawn again by the state of the movie while it is held; one release draws
	// it over its whole rectangle
	if (!(_tracking == kTrackButton && _inside && _pressed == kElementPlay))
		return ControllerRedrawList::kLookNormal;

	return _version == kVersion4_12 ? ControllerRedrawList::kLookHeldWhole : ControllerRedrawList::kLookHeld;
}

void StandardController::idle() {
	if (!_movie)
		return;

	// The objects of the tracks may have moved under the pointer
	wiredPointerIdle(*_movie);

	const uint32 now = ticks();

	// A movie that plays every frame is moved by the controller: it goes to the next frame when the
	// last one has been seen long enough
	if (_playEveryFrame && _playRate != 0 && now >= _palindromeDeadline) {
		TimeValue start, end;
		getPlayableRange(start, end);
		end--;

		TimeValue movieTime = _movie->getCurrentTime();
		TimeValue target = -1;
		bool wrapped = false;
		if ((movieTime >= end || movieTime <= start) && _looping) {
			if (_palindrome) {
				_playRate = -_playRate;
			} else if (_playRate > 0 && movieTime >= end) {
				target = start;
				wrapped = true;
			} else if (_playRate < 0 && movieTime <= start) {
				target = end - 1;
				wrapped = true;
			}
		}

		if (wrapped)
			movieTime = target;

		_movie->setActiveSegment(start, end - start + 1);
		TimeValue duration = 0;
		const TimeValue next = _movie->nextInterestingTime(kNextTimeStep, movieTime, _playRate < 0 ? -0x10000 : 0x10000, &duration);
		if (next == -1) {
			_palindromeDeadline = now + 1;
			target = _playRate < 0 ? start : end + 1;
		} else {
			// The wait is the duration of the picture over the rate, in sixtieths of a second:
			// 4.1.2 and later wait at least one
			const int32 absoluteRate = _playRate < 0 ? -_playRate : _playRate;
			const int32 fixedDuration = mulDiv32(duration, absoluteRate);
			const TimeScale scale = _movie->timeScale();
			TimeValue wait;
			if (_movie->runtime().version() >= kVersion4_12) {
				const int64 product = (int64)fixedDuration * 60;
				wait = (TimeValue)(product / scale);
				if (scale < 60 && product % scale != 0)
					wait++;

				if (wait < 1)
					wait = 1;
			} else {
				wait = (TimeValue)((int32)((uint32)fixedDuration * 60u) / scale);
			}

			_palindromeDeadline = now + wait;
			target = wrapped ? target : next;
		}

		goToTime(ControllerTime(target, _movie->timeScale()));
	}

	refreshDisplay();

	// A button that is held repeats, and the step buttons that are a slider of rates go on with the rate of the pointer
	if (_tracking == kTrackButton)
		trackButton(_lastPoint, true);
	else if (_tracking == kTrackShuttle)
		trackShuttle(_lastPoint, true);

	// A thumb that is still held after the first move of a movie that stood: the movie is scrubbed
	// from here on
	if (_scrubHintPending && _tracking == kTrackScrub) {
		_movie->setPlayHints(kHintScrubMode, kHintScrubMode);
		_scrubHintPending = false;
	}
}

void StandardController::refreshDisplay() {
	updatePlayState();
	updateBadge();

	// The thumb and the picture of the bar move twice a second, or at once when something asked for
	// it
	const uint32 now = ticks();
	if (_visible && (_nextUpdateTick == 0 || now > _nextUpdateTick)) {
		updateThumb(_movie->getCurrentTime());
		_nextUpdateTick = now + kThumbUpdateTicks;
	}
}

namespace {

// The badge stands 6 pixels from the left and from the bottom of the picture of the movie
const int kBadgeMargin = 6;

} // End of anonymous namespace

bool StandardController::badgeShown() const {
	if (!_movie || !_useBadge || _visible || _playRate != 0 || !_badge || _badge->isEmpty())
		return false;

	return !movieRect().isEmpty();
}

Common::Rect StandardController::badgeRect() const {
	if (!badgeShown())
		return Common::Rect();

	const int bottom = movieRect().height() - kBadgeMargin;
	return Common::Rect(kBadgeMargin, bottom - _badge->height(), kBadgeMargin + _badge->width(), bottom);
}

bool StandardController::badgeHit(const Common::Point &where) const {
	const Common::Rect area = badgeRect();
	if (area.isEmpty())
		return false;

	// The press is looked for in the smallest rectangle that holds the mask
	Common::Rect bounds = _badge->maskBounds();
	bounds.translate(area.left, area.top);
	return bounds.contains(where);
}

void StandardController::drawBadge(Graphics::ManagedSurface &surface) {
	const Common::Rect area = badgeRect();
	if (area.isEmpty())
		return;

	_badge->draw(surface, area.origin(), _badgeHeld);
	_badgeDrawn = true;
	_badgeDrawnHeld = _badgeHeld;
}

bool StandardController::badgeNeedsDraw() const {
	return badgeShown() && (!_badgeDrawn || _badgeDrawnHeld != _badgeHeld);
}

void StandardController::updateBadge() {
	if (!_movie)
		return;

	const bool shown = badgeShown();
	if (shown == _badgeWasShown)
		return;

	// The picture under the badge comes back when it goes, and the badge is drawn when it comes
	if (!shown)
		redrawArea(*_movie, _badgeArea);

	_badgeWasShown = shown;
	_badgeArea = badgeRect();
	_badgeDrawn = false;
}

uint32 StandardController::info() {
	uint32 info = 0;
	if (hasSoundTrack())
		info |= kInfoHasSound;

	updatePlayState();
	if (_playDirection)
		info |= kInfoIsPlaying;

	if (_looping) {
		info |= kInfoIsLooping;
		if (_palindrome)
			info |= kInfoIsInPalindrome;
	}

	if (_movie && _movie->hasTracksWith(MKTAG('a', 'c', 't', 'n')))
		info |= kInfoMovieIsInteractive;

	return info;
}

bool StandardController::answers(int16 selector) {
	if (selector < 0)
		return selector == kSelectorTarget || selector == kSelectorVersion || selector == kSelectorCanDo || selector == kSelectorClose ||
			selector == kSelectorOpen;

	// The selectors that the controller of a movie answers; the movie itself is given and taken away by the component
	// that opens the controllers
	switch (selector) {
	case kSelectorGetMovie:
	case kSelectorIsPlayerEvent:
	case kSelectorSetActionFilter:
	case kSelectorDoAction:
	case kSelectorSetVisible:
	case kSelectorGetVisible:
	case kSelectorGetControllerBoundsRect:
	case kSelectorMovieChanged:
	case kSelectorGetCurrentTime:
	case kSelectorActivate:
	case kSelectorIdle:
	case kSelectorKey:
	case kSelectorClick:
	case kSelectorGetControllerInfo:
	case kSelectorSetActionFilterWithRefCon:
	case kSelectorPtInController:
		return true;
	default:
		return false;
	}
}

ComponentResult StandardController::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kSelectorGetMovie:
		static_cast<ControllerCallMovie *>(params)->movie = _movie;
		return kNoErr;
	case kSelectorIsPlayerEvent:
		// The event goes through the movie, which gives it to the objects of the tracks first
		return _movie && _movie->handleEvent(*static_cast<const Common::Event *>(params)) ? 1 : 0;
	case kSelectorDoAction: {
		ControllerCallAction *call = static_cast<ControllerCallAction *>(params);
		return doAction(call->action, call->parameter);
	}
	case kSelectorMovieChanged:
		// The tracks of the movie may have changed
		if (_movie) {
			rebuildChapters();
			layoutChanged();
			movieChanged();
		}

		return kNoErr;
	case kSelectorGetCurrentTime: {
		ControllerCallTime *call = static_cast<ControllerCallTime *>(params);
		if (call->scale)
			*call->scale = _movie ? _movie->timeScale() : 0;

		return _movie ? _movie->getCurrentTime() : 0;
	}
	case kSelectorActivate:
		return doAction(*static_cast<const bool *>(params) ? kActionActivate : kActionDeactivate, (intptr)0);
	case kSelectorKey: {
		const ControllerCallKey *call = static_cast<const ControllerCallKey *>(params);
		ControllerEvent event;
		event.key = call->key;
		event.modifiers = call->modifiers;
		return doAction(kActionKey, &event);
	}
	case kSelectorClick: {
		const ControllerCallClick *call = static_cast<const ControllerCallClick *>(params);
		ControllerEvent event;
		event.where = call->where;
		event.modifiers = call->modifiers;
		event.when = call->when;
		return doAction(kActionMouseDown, &event);
	}
	case kSelectorPtInController:
		return _visible && _layout.bar().contains(*static_cast<const Common::Point *>(params)) ? 1 : 0;
	case kSelectorIdle:
		idle();
		return kNoErr;
	case kSelectorSetVisible:
		// The movie makes room for the bar
		if (_movie)
			_movie->setControllerVisible(*static_cast<const bool *>(params));
		else
			setVisible(*static_cast<const bool *>(params));

		return kNoErr;
	case kSelectorGetVisible:
		return _visible ? 1 : 0;
	case kSelectorGetControllerInfo:
		*static_cast<uint32 *>(params) = info();
		return kNoErr;
	case kSelectorGetControllerBoundsRect:
		*static_cast<Common::Rect *>(params) = _visible ? _layout.bar() : Common::Rect();
		return kNoErr;
	case kSelectorSetActionFilter:
	case kSelectorSetActionFilterWithRefCon: {
		ControllerCallFilter *call = static_cast<ControllerCallFilter *>(params);
		setActionFilter(call->filter, call->refCon);
		return kNoErr;
	}
	default:
		return kBadComponentSelector;
	}
}

} // End of namespace QuickTimeModern
