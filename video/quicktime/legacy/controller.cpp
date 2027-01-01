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

#include "common/textconsole.h"
#include "common/util.h"

#include "video/quicktime/common/timemap.h"
#include "video/quicktime/legacy/errors.h"
#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

namespace {

// The rectangle of the original that stands for the whole display: the grow box is allowed as far
// as it
const int kDesktopSide = 32767;

bool isZeroSize(const Common::Rect &rect) {
	return rect.left == rect.right && rect.top == rect.bottom;
}

bool isEmptyRect(const Common::Rect &rect) {
	return rect.right <= rect.left || rect.bottom <= rect.top;
}

// UnionRect of Windows: an empty rectangle does not count
Common::Rect unionOf(const Common::Rect &first, const Common::Rect &second) {
	if (isEmptyRect(first))
		return isEmptyRect(second) ? Common::Rect() : second;

	if (isEmptyRect(second))
		return first;

	Common::Rect result = first;
	result.extend(second);
	return result;
}

} // End of anonymous namespace

StandardController::StandardController(LegacyMovie &movie) : ControllerComponent(movie.version() == kVersion1_1 ? 22 : 24), _movie(movie),
		_version(movie.runtime().version()) {
	init();
	setMovie();
}

StandardController::~StandardController() {
}

void StandardController::init() {
	_button = kControllerBarHeight;
	_bar.reset(new ControllerBar(_version, _button, _movie.options().resources));

	_controllerFlags = 0;
	_hidden = false;
	_active = true;
	_keysEnabled = false;
	_looping = false;
	_palindrome = false;
	_playSelection = false;
	_playEveryFrame = false;
	_useBadge = false;
	_growBoxBounds = Common::Rect(0, 0, kDesktopSide, kDesktopSide);
	_filter = nullptr;
	_filterRefCon = nullptr;

	_playing = false;
	_hasSound = false;
	_selectionGrows = false;
	_dragging = false;
	_growBoxHeld = false;
	_stickyError = 0;
	_videoTrackError = 0;
	_playRate = 0;
	_savedPlayRate = 0;
	_selectionBegin = -1;
	_selectionDuration = 0;
	_selectionAnchor = -1;
	_savedCurrentTime = 0;
	_lastDisplayedTime = 0;
	_movieTime = 0;
	_currentTime = 0;
	_nextUpdateTime = 0;
	_trackWidth = 0;
	_sliderSized = false;
	_fetchedVolume = 0;
	_faderVolume = 0;
	_faderPlaceLeft = 0;
	_popupInSurface = true;
	_lastClickTime = 0;
	_lastStopClickTime = 0;
	_lastPressTime = 0;
	_taskDone = false;
	_badgeOnScreen = false;

	_captureKind = kCaptureNone;
	_capturePart = kPartNone;
	_faderShown = false;
	_stepFirstDue = 0;
	_stepRepeatDue = 0;
	_stepPart = kPartNone;
	_modifiers = 0;

	_drawnLayout = -1;
	_drawn = false;
}

Common::Rect StandardController::movieBox() const {
	return _movie.box();
}

Common::Rect StandardController::barUnder(const Common::Rect &box) const {
	return Common::Rect(box.left, box.bottom, box.right, box.bottom + _button);
}

Common::Rect StandardController::barInMovie() const {
	return _ownBar;
}

Common::Point StandardController::pictureOffset() const {
	const Common::Rect box = movieBox();
	return isZeroSize(box) ? Common::Point(_ownBar.left, _ownBar.top) : Common::Point(box.left, box.top);
}

Common::Rect StandardController::barRect() const {
	if (_hidden)
		return Common::Rect();

	Common::Rect bar = barInMovie();
	bar.translate(-pictureOffset().x, -pictureOffset().y);
	return bar;
}

int16 StandardController::movieVolume() const {
	// The first release reads the volume from the sound track, so that a movie without one has none
	if (_version < kVersion2_01 && _movie.playersOfKind(kPlayerSound).empty())
		return 0;

	return _movie.volume();
}

uint32 StandardController::clockMillis() const {
	return _movie.runtime().timeSource().millis();
}

TimeValue StandardController::movieDuration() const {
	return _movie.duration();
}

TimeValue StandardController::movieTime() const {
	return _movie.getCurrentTime();
}

void StandardController::updateLayout() {
	const Common::Rect bar = barInMovie();
	const bool growBox = !isEmptyRect(_growBoxBounds);
	_layout.place(bar.width(), bar.height(), _button, _controllerFlags, growBox);

	// The slider hears of its size when it is placed
	if (_layout.shown(kPartSlider) && !isEmptyRect(_layout.client(kPartSlider))) {
		_trackWidth = _bar->trackWidth(_layout.rect(kPartSlider).width());
		_sliderSized = true;
	}
}

void StandardController::layoutChanged() {
	const Common::Rect box = movieBox();
	if (!isZeroSize(box))
		_ownBar = barUnder(box);

	updateLayout();
	_drawn = false;
}

void StandardController::setMovie() {
	// What the controller learns about the movie when it takes it: the tracks decide what the
	// speaker and the steps do
	clearSelectionBounds();

	// A movie without a picture gets a bar of ten buttons
	const Common::Rect shown = movieBox();
	_ownBar = isZeroSize(shown) ? Common::Rect(0, 0, defaultBarWidth(), _button) : barUnder(shown);

	const bool video = !_movie.playersOfKind(kPlayerVideo).empty();
	const bool sound = !_movie.playersOfKind(kPlayerSound).empty();
	const bool music = !_movie.playersOfKind(kPlayerMusic).empty();
	const bool mpeg = !_movie.playersOfKind(kPlayerMpeg).empty();

	_videoTrackError = video ? 0 : kNoVideoTrackInMovie;

	if (_version >= kVersion2_01) {
		// 2.01 and 2.12: the movie has sound when it has a sound, a music or an MPEG track
		_stickyError = 0;
		_hasSound = true;
		if (!sound && !music && !mpeg) {
			_stickyError = kNoSoundTrackInMovie;
			_hasSound = false;
		}
	} else {
		// 1.1: only a sound track counts
		_stickyError = sound ? 0 : kNoSoundTrackInMovie;
		_hasSound = sound;
	}

	updateLayout();
	_lastDisplayedTime = movieDuration();
}

void StandardController::clearSelectionBounds() {
	_playSelection = false;
	_playing = false;

	if (_version >= kVersion2_01)
		_timeSliderRect = Common::Rect();

	int32 begin, duration;
	_lastDisplayedTime = movieDuration();
	doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(_movie.rate())), true);

	TimeValue start = 0, length = 0;
	_movie.getSelection(start, length);
	begin = start;
	duration = length;

	if (begin == 0 && _lastDisplayedTime == duration) {
		begin = -1;
		duration = 0;
	}

	ControllerTime record((uint32)begin, 0);
	doActionNow(kActionSetSelectionBegin, &record, true);
	record.value = (uint32)duration;
	doActionNow(kActionSetSelectionDuration, &record, true);
}

void StandardController::updateMovieDisplay(bool forcePlayback) {
	_movie.invalidate();

	if (forcePlayback) {
		runMovieTask();
	} else if (!_playing && _hidden && _useBadge) {
		runMovieTask();
		drawBadge();
	}
}

// The badge is 13 by 15 pixels, 9 pixels from the left and 22 above the bottom of the box of the movie
Common::Rect StandardController::badgeArea() const {
	const Common::Rect box = movieBox();
	return Common::Rect(box.left + 9, box.bottom - 22, box.left + 22, box.bottom - 22 + 15);
}

void StandardController::drawBadge() {
	// A movie without a picture has no badge
	if (isZeroSize(movieBox()))
		return;

	_badgeRegion = badgeArea();
}

bool StandardController::badgeShown() const {
	return _hidden && _useBadge && !_playing && !_badgeRegion.isEmpty() && !isZeroSize(movieBox());
}

const Graphics::Surface *StandardController::composeBadge(const MovieOutput &output) {
	if (!badgeShown()) {
		_badgeOnScreen = false;
		return nullptr;
	}

	const Graphics::ManagedSurface &movieSurface = output.surface();
	if (!_picture || _picture->w != movieSurface.w || _picture->h != movieSurface.h || _picture->format != output.display().frameFormat()) {
		_picture.reset(new Graphics::ManagedSurface());
		_picture->create(movieSurface.w, movieSurface.h, output.display().frameFormat());
	}

	if (output.display().isIndexed())
		_picture->setPalette(output.display().palette, 0, 256);

	for (int y = 0; y < movieSurface.h; y++)
		memcpy(_picture->getBasePtr(0, y), movieSurface.getBasePtr(0, y), movieSurface.w * _picture->format.bytesPerPixel);

	// The icon is the size of its picture, so that it reaches past the rectangle of the badge
	const Common::Rect area = badgeArea();
	const Common::Point offset = pictureOffset();
	_bar->drawBadge(*_picture, Common::Point(area.left - offset.x, area.top - offset.y), output.display());
	_badgeOnScreen = true;
	return &_picture->rawSurface();
}

void StandardController::runMovieTask() {
	if (_taskDone)
		return;

	_movie.runtime().scheduler().moviesTask(&_movie, clockMillis());
}

TimeValue StandardController::nextFrameTime(TimeValue time, int direction) const {
	const FrameSchedule *schedule = _movie.videoSchedule();

	// A movie without a picture has no frames to count
	if (!schedule)
		return 0;

	return schedule->timeAfterFrameStep(time, direction);
}

void StandardController::setVisible(bool visible) {
	if (_hidden == !visible)
		return;

	_hidden = !visible;

	// The bar is the part of the picture that is added or taken away
	_drawn = false;
	doActionNow(kActionControllerSizeChanged, nullptr, true);
	updateMovieDisplay(false);
}

QuickTime::TimeValue StandardController::currentTime(TimeScale *scale) const {
	if (scale)
		*scale = _movie.timeScale();

	return movieTime();
}

Common::Rect StandardController::controllerBounds() const {
	Common::Rect box = movieBox();
	const Common::Rect bar = _hidden ? Common::Rect() : barInMovie();

	if (isZeroSize(bar))
		return box;

	box.top += box.bottom - bar.top;
	return unionOf(box, bar);
}

ComponentResult StandardController::setControllerBounds(const Common::Rect &bounds) {
	Common::Rect area = bounds;
	if (!_hidden)
		area.bottom -= _button;

	if (!isEmptyRect(area)) {
		if (area.top >= area.bottom)
			area.bottom = area.top + 1;

		if (area.right <= area.left)
			area.right = area.left + 1;
	}

	// The bar goes under what is left for the movie; a movie that has a picture takes that area as
	// its box
	if (!isZeroSize(area) && !isZeroSize(movieBox()))
		_movie.setBox(area);

	_ownBar = barUnder(area);
	updateLayout();
	_drawn = false;
	doActionNow(kActionControllerSizeChanged, nullptr, true);
	updateMovieDisplay(true);
	return 0;
}

ComponentResult StandardController::movieChanged() {
	// 1.1 has no such selector
	if (_version < kVersion2_01)
		return kBadComponentSelector;

	layoutChanged();
	return 0;
}

uint32 StandardController::info() const {
	uint32 bits = 0;
	if (_hasSound)
		bits |= kInfoHasSound;

	if (_playing)
		bits |= kInfoIsPlaying;

	if (_looping)
		bits |= kInfoIsLooping;

	if (_palindrome)
		bits |= kInfoIsInPalindrome;

	return bits;
}

ComponentResult StandardController::activate(bool active) {
	return doActionNow(active ? kActionActivate : kActionDeactivate, nullptr, true);
}

ComponentResult StandardController::draw() {
	return doActionNow(kActionDraw, nullptr, true);
}

ComponentResult StandardController::key(uint16 code, int32 flags) {
	ControllerKey pressed(code, flags);
	return doActionNow(kActionKey, &pressed, true);
}

ComponentResult StandardController::click(const Common::Point &where, uint32 when, uint16 modifiers) {
	// 1.1 has no such selector
	if (_version < kVersion2_01)
		return kBadComponentSelector;

	ControllerMouseDown event;
	event.where = where;
	event.when = when;
	event.modifiers = modifiers;
	return doActionNow(kActionMouseDown, &event, true);
}

void StandardController::setActionFilter(ActionFilter filter, void *refCon) {
	_filter = filter;
	_filterRefCon = refCon;
}

QuickTime::Movie *StandardController::movie() const {
	return &_movie;
}

int StandardController::capturedPart() const {
	return _captureKind == kCapturePart ? _capturePart : (int)kPartNone;
}

Common::Rect StandardController::faderRect() const {
	if (!_faderShown)
		return Common::Rect();

	Common::Rect window = _faderRect;
	if (!_popupInSurface)
		window.moveTo(_faderPlaceLeft, window.top);

	return window;
}

bool StandardController::popupImage(QuickTime::PopupImage &image, const QuickTime::DisplayModel &display) const {
	if (!_faderShown)
		return false;

	image.rect = faderRect();
	const int width = image.rect.width();
	const int height = image.rect.height();
	Graphics::ManagedSurface slider(width, height, display.frameFormat());
	if (display.isIndexed())
		slider.setPalette(display.palette, 0, 256);

	_bar->drawFader(slider, Common::Point(0, 0), Common::Rect(width, height), display, _faderVolume);

	// The slider has the colours of the display: the entries of its table, or the colours that its format keeps
	const Graphics::PixelFormat format = Graphics::PixelFormat::createFormatRGBA32();
	image.pixels.resize(width * height);
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			byte red, green, blue;
			const uint32 pixel = slider.getPixel(x, y);
			if (display.isIndexed()) {
				red = display.palette[pixel * 3];
				green = display.palette[pixel * 3 + 1];
				blue = display.palette[pixel * 3 + 2];
			} else {
				slider.format.colorToRGB(pixel, red, green, blue);
			}

			image.pixels[y * width + x] = format.ARGBToColor(255, red, green, blue);
		}
	}

	return true;
}

Common::Rect StandardController::faderArea() const {
	if (!_faderShown)
		return Common::Rect();

	// The window of the original, as far as the picture reaches
	Common::Rect area = _faderRect;
	area.clip(Common::Rect(barRect().left, 0, barRect().right, barRect().bottom));
	return area;
}

ControllerBarState StandardController::barState() const {
	ControllerBarState state;
	state.active = _active;
	state.playing = _playing;
	state.pressedPart = _captureKind == kCapturePart ? _capturePart : (int)kPartNone;
	state.volumePressed = (_captureKind == kCapturePart && _capturePart == kPartVolume) || _captureKind == kCaptureFader;
	state.growBoxPressed = _growBoxHeld;
	state.thumbPressed = _dragging;
	state.fader = _faderShown;
	if (_faderShown) {
		state.faderOrigin = _faderRect.origin();
		state.faderClip = Common::Rect(barRect().left, 0, barRect().right, barRect().bottom);
		state.faderVolume = _faderVolume;
	}

	state.movieTime = movieTime();
	state.duration = _lastDisplayedTime == 0 ? 1 : _lastDisplayedTime;
	state.selectionStart = _selectionBegin;
	state.selectionDuration = _selectionDuration;
	state.trackWidth = _trackWidth;

	// The speaker shows the volume of the movie unless there is nothing to hear or the controller
	// plays every frame
	if (_stickyError == kSoundSupportNotAvailable) {
		state.speaker = kSpeakerNoSupport;
	} else if (_stickyError == kNoSoundTrackInMovie || _playEveryFrame) {
		state.speaker = kSpeakerMuted;
	} else {
		const int16 volume = movieVolume();
		const int magnitude = volume < 0 ? -volume : volume;
		if (magnitude > 192)
			state.speaker = kSpeakerLoud;
		else if (magnitude > 64)
			state.speaker = kSpeakerMedium;
		else if (magnitude > 0)
			state.speaker = kSpeakerLow;
		else
			state.speaker = kSpeakerSilent;
	}

	return state;
}

void StandardController::updateSliderThumb(TimeValue time) {
	// A hidden bar draws nothing, and a slider that never had a size has no track to draw the thumb
	// on
	if (_hidden || !_sliderSized)
		return;

	// From 2.01 on the slider keeps the rectangle of the thumb for the action that asks for it
	if (_version < kVersion2_01)
		return;

	const int position = _bar->thumbPosition(_trackWidth, time, _lastDisplayedTime == 0 ? 1 : _lastDisplayedTime) - 1;
	_timeSliderRect = Common::Rect(position, 0, position + _bar->metrics().thumbWidth, _button);
}

bool StandardController::needsDraw() {
	if (_hidden)
		return badgeShown() != _badgeOnScreen;

	if (isEmptyRect(barRect()))
		return false;

	const ControllerBarState now = barState();
	if (!_drawn || _drawnLayout != _layout.number() || _drawnBar != barRect())
		return true;

	// The thumb moves by pixels, not by units of time
	const int thumbNow = _bar->thumbPosition(now.trackWidth, now.movieTime, now.duration);
	const int thumbDrawn = _bar->thumbPosition(_drawnState.trackWidth, _drawnState.movieTime, _drawnState.duration);
	if (thumbNow != thumbDrawn)
		return true;

	return now.active != _drawnState.active || now.playing != _drawnState.playing || now.pressedPart != _drawnState.pressedPart ||
		now.volumePressed != _drawnState.volumePressed || now.growBoxPressed != _drawnState.growBoxPressed || now.thumbPressed != _drawnState.thumbPressed ||
		now.speaker != _drawnState.speaker || now.selectionStart != _drawnState.selectionStart || now.selectionDuration != _drawnState.selectionDuration ||
		now.duration != _drawnState.duration || now.trackWidth != _drawnState.trackWidth || now.fader != _drawnState.fader ||
		(now.fader && (now.faderOrigin != _drawnState.faderOrigin || now.faderClip != _drawnState.faderClip || now.faderVolume != _drawnState.faderVolume));
}

void StandardController::drawBarOnly(Graphics::ManagedSurface &surface, const DisplayModel &display) const {
	const Common::Rect bar = barRect();
	if (isEmptyRect(bar))
		return;

	ControllerBarState state = barState();
	state.monochrome = display.depth == 1;
	_bar->draw(surface, bar, display, _layout, state);
}

const Graphics::Surface *StandardController::compose(const MovieOutput &output) {
	const Common::Rect bar = barRect();
	if (isEmptyRect(bar))
		return &output.surface().rawSurface();

	const Common::Rect box = output.box();
	const Graphics::ManagedSurface &movieSurface = output.surface();
	const int movieHeight = isZeroSize(box) ? 0 : movieSurface.h;
	const int width = MAX<int>(bar.width(), 1);
	const int height = bar.bottom;

	if (!_picture || _picture->w != width || _picture->h != height || _picture->format != output.display().frameFormat()) {
		_picture.reset(new Graphics::ManagedSurface());
		_picture->create(width, height, output.display().frameFormat());
	}

	if (output.display().isIndexed())
		_picture->setPalette(output.display().palette, 0, 256);

	for (int y = 0; y < movieHeight && y < height; y++)
		memcpy(_picture->getBasePtr(0, y), movieSurface.getBasePtr(0, y), MIN(width, (int)movieSurface.w) * _picture->format.bytesPerPixel);

	ControllerBarState state = barState();
	state.monochrome = output.display().depth == 1;
	_bar->draw(*_picture, bar, output.display(), _layout, state);

	if (state.fader && _popupInSurface)
		_bar->drawFader(*_picture, state.faderOrigin, state.faderClip, output.display(), state.faderVolume);

	_drawnState = state;
	_drawnLayout = _layout.number();
	_drawnBar = bar;
	_drawn = true;
	return &_picture->rawSurface();
}

ComponentResult StandardController::dispatch(ComponentInstance *instance, int16 selector, void *params) {
	if (selector < 0 || (uint)selector >= selectorCount())
		return kBadComponentSelector;

	return controllerCall(instance, selector, params);
}

ComponentResult StandardController::controllerCall(ComponentInstance *instance, int16 selector, void *params) {
	switch (selector) {
	case kControllerActivate:
		return activate(*static_cast<const bool *>(params));
	case kControllerDoAction: {
		ControllerCallAction *call = static_cast<ControllerCallAction *>(params);
		return doAction(call->action, call->parameter);
	}
	case kControllerDraw:
		return draw();
	case kControllerGetControllerBoundsRect:
		*static_cast<Common::Rect *>(params) = controllerBounds();
		return kNoErr;
	case kControllerGetControllerInfo:
		*static_cast<uint32 *>(params) = info();
		return kNoErr;
	case kControllerGetCurrentTime: {
		ControllerCallTime *call = static_cast<ControllerCallTime *>(params);
		return currentTime(call->scale);
	}
	case kControllerGetVisible:
		return isVisible() ? 1 : 0;
	case kControllerIdle:
		idle();
		return kNoErr;
	case kControllerIsControllerAttached:
		return 1;
	case kControllerIsPlayerMessage: {
		const ControllerCallMessage *call = static_cast<const ControllerCallMessage *>(params);
		return isPlayerMessage(call->message, call->wParam, call->lParam);
	}
	case kControllerKey: {
		const ControllerCallKey *call = static_cast<const ControllerCallKey *>(params);
		return key(call->code, call->flags);
	}
	case kControllerSetActionFilter: {
		ControllerCallFilter *call = static_cast<ControllerCallFilter *>(params);
		setActionFilter(call->filter, call->refCon);
		return kNoErr;
	}
	case kControllerSetControllerBoundsRect:
		return setControllerBounds(*static_cast<const Common::Rect *>(params));
	case kControllerSetVisible:
		setVisible(*static_cast<const bool *>(params));
		return kNoErr;
	case kControllerMovieChanged:
		return movieChanged();
	case kControllerClick: {
		const ControllerCallClick *call = static_cast<const ControllerCallClick *>(params);
		return click(call->where, call->when, call->modifiers);
	}
	default:
		return kBadComponentSelector;
	}
}

} // End of namespace QuickTimeLegacy
