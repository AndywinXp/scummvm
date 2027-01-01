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

#include "video/quicktime/legacy/movie.h"
#include "video/quicktime/legacy/runtime.h"

namespace QuickTimeLegacy {

using namespace QuickTime;

namespace {

// The messages of Windows that the player hands to the controller, and the registered message that
// tells it to idle
enum PlayerMessage {
	kMessagePaint = 0x000F,
	kMessageKeyDown = 0x0100,
	kMessageKeyUp = 0x0101,
	kMessageButtonDown = 0x0201,
	kMessageDoubleClick = 0x0203
};

// The bits of the first parameter of a mouse message
const uint32 kButtonShift = 4;

// A held step button repeats after the delay of the keyboard, and then at every turn of the loop of
// the player
const uint32 kRepeatDelayMillis = 500;

// Two presses that are this close in time and in distance are a double click; and a double click of
// the 1.1 controller comes at least this long after the press that stopped the movie
const uint32 kDoubleClickMillis = 500;
const int kDoubleClickDistance = 2;

// The virtual key of a key of the keyboard, or 0 for a key that the controller does not use
uint16 virtualKeyOf(const Common::KeyState &key) {
	switch (key.keycode) {
	case Common::KEYCODE_RETURN:
	case Common::KEYCODE_KP_ENTER:
		return kVkReturn;
	case Common::KEYCODE_SPACE:
		return kVkSpace;
	case Common::KEYCODE_LSHIFT:
	case Common::KEYCODE_RSHIFT:
		return kVkShift;
	case Common::KEYCODE_LCTRL:
	case Common::KEYCODE_RCTRL:
		return kVkControl;
	case Common::KEYCODE_END:
		return kVkEnd;
	case Common::KEYCODE_HOME:
		return kVkHome;
	case Common::KEYCODE_LEFT:
		return kVkLeft;
	case Common::KEYCODE_UP:
		return kVkUp;
	case Common::KEYCODE_RIGHT:
		return kVkRight;
	case Common::KEYCODE_DOWN:
		return kVkDown;
	default:
		return 0;
	}
}

// The coordinate of a mouse message as the window procedure of the release reads it: a signed 16
// bit value, or an unsigned one in 2.12
int mouseCoordinate(int value, bool unsignedWords) {
	return unsignedWords ? (int)(uint16)value : (int)(int16)value;
}

} // End of anonymous namespace

bool StandardController::handleEvent(const Common::Event &event) {
	switch (event.type) {
	case Common::EVENT_LBUTTONDOWN:
		_modifiers = event.kbd.flags;
		return mouseDown(event.mouse, (event.kbd.flags & Common::KBD_SHIFT) ? kButtonShift : 0);
	case Common::EVENT_MOUSEMOVE:
		_modifiers = event.kbd.flags;
		return mouseMove(event.mouse);
	case Common::EVENT_LBUTTONUP:
		_modifiers = event.kbd.flags;
		return mouseUp(event.mouse);
	case Common::EVENT_KEYDOWN:
	case Common::EVENT_KEYUP: {
		_modifiers = event.kbd.flags;
		const uint16 code = virtualKeyOf(event.kbd);
		if (code == 0)
			return false;

		const bool up = event.type == Common::EVENT_KEYUP;
		const int32 flags = (up ? (int32)0x80000000 : 0) | (event.kbdRepeat ? 0x40000000 : 0);
		const uint32 message = up ? kMessageKeyUp : kMessageKeyDown;
		const bool taken = (!up || code == kVkShift || code == kVkControl) && _keysEnabled;
		isPlayerMessage(message, code, (uint32)flags);
		return taken;
	}
	default:
		return false;
	}
}

ComponentResult StandardController::isPlayerMessage(uint32 message, uint32 wParam, uint32 lParam) {
	const uint32 now = clockMillis();
	const bool needsActive = _version < kVersion2_01;

	if (message == kPlayerMessageIdle) {
		doActionNow(kActionIdle, nullptr, false);
		return 0;
	}

	switch (message) {
	case kMessagePaint:
		doActionNow(kActionDraw, nullptr, true);
		return 0;
	case kMessageKeyDown:
		if (_keysEnabled && (!needsActive || _active))
			key((uint16)wParam, (int32)lParam);

		return 0;
	case kMessageKeyUp:
		if (_keysEnabled && (!needsActive || _active) && (wParam == kVkShift || wParam == kVkControl))
			key((uint16)wParam, (int32)lParam);

		return 0;
	case kMessageButtonDown:
	case kMessageDoubleClick: {
		const Common::Point where((int16)(lParam & 0xFFFF), (int16)(lParam >> 16));

		if (_version >= kVersion2_01) {
			click(where, now, (wParam & kButtonShift) ? 0x200 : 0);
		} else {
			movieClick(where, message == kMessageDoubleClick, now);
		}

		return 0;
	}
	default:
		return 0;
	}
}

// What the 1.1 controller does with a press that the player forwards: a press stops a movie that
// plays, and a double click after that interval starts it
void StandardController::movieClick(const Common::Point &where, bool doubleClick, uint32 now) {
	if (!doubleClick) {
		// The place where the badge was drawn takes the press, and the bar is shown
		if (!_badgeRegion.isEmpty() && _active && _badgeRegion.contains(where)) {
			doActionNow(kActionBadgeClick, nullptr, true);
			_movie.setControllerVisible(true);
			return;
		}

		if (_playing && _active && movieBox().contains(where)) {
			doActionNow(kActionPlay, nullptr, true);
			_lastStopClickTime = now;
		}

		return;
	}

	if (!_playing && _active && movieBox().contains(where) && (int32)(kDoubleClickMillis + _lastStopClickTime) < (int32)now) {
		doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(_movie.timeBase().preferredRate())), true);
		_lastStopClickTime = 0;
	}
}

void StandardController::setCapture(int part) {
	_captureKind = part == kPartNone ? kCaptureNone : kCapturePart;
	_capturePart = part;
}

void StandardController::releaseCapture() {
	_captureKind = kCaptureNone;
	_capturePart = kPartNone;
}

bool StandardController::mouseDown(const Common::Point &where, uint32 wParam) {
	// A press while something holds the mouse goes to what holds it
	if (_captureKind != kCaptureNone)
		return true;

	// A hidden bar has no rectangle: a press can only be on the movie
	const Common::Rect bar = barRect();
	if (bar.contains(where)) {
		const Common::Point local(where.x - bar.left, where.y - bar.top);
		const int part = _layout.hitTest(local);
		if (part != kPartNone) {
			const Common::Rect inside = _layout.client(part);
			deliverDown(part, Common::Point(local.x - inside.left, local.y - inside.top), wParam);
		}

		return true;
	}

	// The movie is in the coordinates of the window that it is shown in
	const Common::Point offset = pictureOffset();
	const Common::Point inMovie(where.x + offset.x, where.y + offset.y);
	return movieBox().contains(inMovie) && moviePress(inMovie, wParam);
}

bool StandardController::moviePress(const Common::Point &where, uint32 wParam) {
	// What the window system makes of two quick presses; the player hands the controller either
	// message
	const uint32 now = clockMillis();
	const bool doubleClick = _lastPressTime != 0 && now - _lastPressTime <= kDoubleClickMillis && ABS(where.x - _lastPress.x) <= kDoubleClickDistance &&
		ABS(where.y - _lastPress.y) <= kDoubleClickDistance;

	_lastPress = where;
	_lastPressTime = doubleClick ? 0 : now;

	const uint32 position = (uint32)(uint16)where.x | ((uint32)(uint16)where.y << 16);
	isPlayerMessage(doubleClick ? kMessageDoubleClick : kMessageButtonDown, wParam | 1, position);
	return true;
}

bool StandardController::mouseMove(const Common::Point &where) {
	if (_captureKind == kCaptureNone)
		return false;

	const Common::Rect bar = barRect();
	const uint32 wParam = _modifiers & Common::KBD_SHIFT ? kButtonShift : 0;

	if (_captureKind == kCaptureFader) {
		faderMove(Common::Point(where.x - _faderRect.left, where.y - _faderRect.top));
		return true;
	}

	const Common::Rect inside = _layout.client(_capturePart);
	deliverMove(_capturePart, Common::Point(where.x - bar.left - inside.left, where.y - bar.top - inside.top), wParam | 1);
	return true;
}

bool StandardController::mouseUp(const Common::Point &where) {
	if (_captureKind == kCaptureNone)
		return false;

	if (_captureKind == kCaptureFader) {
		faderUp();
		return true;
	}

	const int part = _capturePart;
	deliverUp(part);
	return true;
}

void StandardController::deliverDown(int part, const Common::Point &local, uint32 wParam) {
	switch (part) {
	case kPartPlay:
		playDown();
		break;
	case kPartStepBack:
	case kPartStepForward:
		stepDown(part, false);
		break;
	case kPartSlider:
		sliderDown(local, wParam);
		break;
	case kPartVolume:
		volumeDown();
		break;
	case kPartGrowBox:
		growBoxDown();
		break;
	default:
		break;
	}
}

void StandardController::deliverMove(int part, const Common::Point &local, uint32 wParam) {
	switch (part) {
	case kPartSlider:
		sliderMove(local, wParam);
		break;
	case kPartVolume:
		volumeMove(local);
		break;
	default:
		break;
	}
}

void StandardController::deliverUp(int part) {
	switch (part) {
	case kPartPlay:
		playUp();
		break;
	case kPartStepBack:
	case kPartStepForward:
		stepUp();
		break;
	case kPartSlider:
		sliderUp();
		break;
	case kPartVolume:
		volumeUp();
		break;
	case kPartGrowBox:
		growBoxUp();
		break;
	default:
		break;
	}
}

void StandardController::playDown() {
	if (!_active)
		return;

	setCapture(kPartPlay);
	const int32 rate = _playing ? 0 : _movie.timeBase().preferredRate();
	doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(rate)), true);
}

void StandardController::playUp() {
	if (_captureKind == kCapturePart && _capturePart == kPartPlay)
		releaseCapture();
}

void StandardController::stepDown(int part, bool repeat) {
	if (!_active)
		return;

	if (!repeat)
		setCapture(part);

	_stepPart = part;
	doActionNow(kActionStep, reinterpret_cast<void *>(static_cast<intptr>(part == kPartStepForward ? 1 : -1)), true);

	// The delay before the repeat starts again at every step; the repeat timer takes over from the
	// first of them
	_stepFirstDue = clockMillis() + kRepeatDelayMillis;
}

void StandardController::stepUp() {
	releaseCapture();
	_stepFirstDue = 0;
	_stepRepeatDue = 0;
}

void StandardController::stepTimers() {
	if (_stepPart == kPartNone || (_stepFirstDue == 0 && _stepRepeatDue == 0))
		return;

	const uint32 now = clockMillis();
	const bool repeatDue = _stepRepeatDue != 0 && now >= _stepRepeatDue;
	const bool firstDue = _stepFirstDue != 0 && now >= _stepFirstDue;

	// The repeat timer was started last, so it is the first to be heard
	if (repeatDue) {
		_stepRepeatDue = now + 1;
		stepDown(_stepPart, true);
	}

	if (firstDue && _stepFirstDue != 0) {
		_stepFirstDue = 0;
		_stepRepeatDue = now + 1;
		stepDown(_stepPart, true);
	}
}

void StandardController::volumeDown() {
	if (!_active || _playEveryFrame || _stickyError != 0)
		return;

	setCapture(kPartVolume);
	showFader();

	// 2.12 hands the mouse to the slider as soon as it is there; the older releases when the
	// pointer gets over it
	if (_version >= kVersion2_12)
		_captureKind = kCaptureFader;
}

void StandardController::showFader() {
	_fetchedVolume = movieVolume();
	_faderVolume = _fetchedVolume;

	// The slider pops up left of the speaker, with the knob at the height of the middle of the
	// button at the volume that the movie has
	const ControllerMetrics &m = _bar->metrics();
	const Common::Rect bar = barRect();
	const Common::Rect inside = _layout.client(kPartVolume);
	const int centerY = bar.top + inside.top + inside.height() / 2;
	int left = bar.left + inside.left - m.panelWidth - 1;
	int top = centerY - _bar->knobPosition(_fetchedVolume);

	if (left + m.panelWidth < 0)
		left = -m.panelWidth;

	_faderPlaceLeft = left;
	if (left < 0)
		left = 0;

	// A slider that is drawn into the picture lies wholly inside it; otherwise the window is the
	// one of the original, which stays below the top of the screen
	if (_popupInSurface) {
		left = CLIP<int>(left, 0, MAX<int>(bar.right - m.panelWidth, 0));
		top = m.panelHeight <= bar.bottom ? CLIP<int>(top, 0, bar.bottom - m.panelHeight) : 0;
	} else if (top < 0) {
		top = 0;
	}

	_faderRect = Common::Rect(left, top, left + m.panelWidth, top + m.panelHeight);
	_faderShown = true;
}

void StandardController::hideFader() {
	_faderShown = false;
}

void StandardController::volumeMove(const Common::Point &local) {
	// The speaker has the mouse and the pointer is over the slider: the slider takes it
	const Common::Rect bar = barRect();
	const Common::Rect inside = _layout.client(kPartVolume);
	const Common::Point screen(bar.left + inside.left + local.x, bar.top + inside.top + local.y);

	if (_captureKind == kCapturePart && _capturePart == kPartVolume && _faderShown && _faderRect.contains(screen))
		_captureKind = kCaptureFader;
}

void StandardController::volumeUp() {
	if ((_captureKind == kCapturePart && _capturePart == kPartVolume) || _captureKind == kCaptureFader) {
		releaseCapture();
		hideFader();
		updateMovieDisplay(false);
	}
}

int StandardController::faderVolumeAt(int y) const {
	const ControllerMetrics &m = _bar->metrics();
	int position = y;

	if (position < m.faderY)
		position = m.faderY;

	if (position > m.faderY + m.faderTrack)
		position = m.faderY + m.faderTrack;

	int volume = ((m.faderTrack + m.faderY - position) << 8) / m.faderTrack;
	if (_fetchedVolume < 0)
		volume = -volume;

	return volume;
}

void StandardController::faderMove(const Common::Point &local) {
	const ControllerMetrics &m = _bar->metrics();
	const bool wide = _version >= kVersion2_12;
	const int x = mouseCoordinate(local.x, wide);
	const int y = mouseCoordinate(local.y, wide);
	int16 volume;

	// A pointer far from the slider gives the volume back that the movie had when the slider came
	// up
	if (x < -m.panelWidth || x > 2 * m.panelWidth || y < -m.panelWidth || y > m.panelWidth + m.panelHeight)
		volume = _fetchedVolume;
	else
		volume = (int16)faderVolumeAt(y);

	doActionNow(kActionSetVolume, reinterpret_cast<void *>(static_cast<intptr>(volume)), true);
	_faderVolume = volume;
}

void StandardController::faderUp() {
	// The speaker is told that the mouse button is up
	_fetchedVolume = movieVolume();
	_faderVolume = _fetchedVolume;
	volumeUp();
}

void StandardController::sliderDown(const Common::Point &local, uint32 wParam) {
	if (!_active)
		return;

	const int x = mouseCoordinate(local.x, _version >= kVersion2_12);
	const ControllerMetrics &m = _bar->metrics();

	setCapture(kPartSlider);
	_dragging = true;

	if (_playEveryFrame)
		_savedPlayRate = _playRate;
	else
		_savedPlayRate = _movie.rate();

	_savedCurrentTime = movieTime();
	doActionNow(kActionPlay, nullptr, true);
	const uint32 scrubHintMask = _version >= kVersion2_12 ? 1 : 2;

	_movie.setPlayHints(scrubHintMask, scrubHintMask);

	if (_lastDisplayedTime == 0)
		_lastDisplayedTime = 1;

	// The thumb is hit when the press is on it, counted from the left of the slider
	const int thumbLeft = _bar->thumbPosition(_trackWidth, movieTime(), _lastDisplayedTime);
	if (x >= thumbLeft && thumbLeft + m.thumbWidth > x && !(wParam & kButtonShift)) {
		_selectionAnchor = movieTime();
		updateSliderThumb(_selectionAnchor);
		return;
	}

	int position = x - m.sliderX;
	if (position >= _trackWidth)
		position = _trackWidth;

	if (position <= 0)
		position = 0;

	ControllerTime record(0, _movie.timeScale());
	if (wParam & kButtonShift) {
		if (_selectionBegin == -1 || _selectionDuration == 0) {
			setSelectionLimits((uint32)_bar->positionToTime(_trackWidth, position, _lastDisplayedTime));
		} else if (_bar->thumbPosition(_trackWidth, _selectionBegin, _lastDisplayedTime) > position) {
			// A press before the selection moves its beginning and keeps its end
			const int32 selectionEnd = _selectionBegin + _selectionDuration;
			record.value = (uint32)_bar->positionToTime(_trackWidth, position, _lastDisplayedTime);
			doActionNow(kActionSetSelectionBegin, &record, true);
			record.value = (uint32)(selectionEnd - _selectionBegin);
			doActionNow(kActionSetSelectionDuration, &record, true);
			_selectionAnchor = selectionEnd;
		} else {
			record.value = (uint32)_bar->positionToTime(_trackWidth, position, _lastDisplayedTime) - (uint32)_selectionBegin;
			doActionNow(kActionSetSelectionDuration, &record, true);
			_selectionAnchor = _selectionBegin;
		}
	} else {
		record.value = 0xFFFFFFFFu;
		doActionNow(kActionSetSelectionBegin, &record, true);
		record.value = 0;
		doActionNow(kActionSetSelectionDuration, &record, true);
	}

	record.value = (uint32)_bar->positionToTime(_trackWidth, position, _lastDisplayedTime);
	if ((uint32)movieDuration() <= record.value)
		record.value = (uint32)movieDuration();

	doActionNow(kActionGoToTime, &record, true);
}

void StandardController::sliderMove(const Common::Point &local, uint32 wParam) {
	if (!_dragging)
		return;

	const bool wide = _version >= kVersion2_12;
	const int x = mouseCoordinate(local.x, wide);
	const int y = mouseCoordinate(local.y, wide);
	const Common::Rect inside = _layout.client(kPartSlider);
	const int width = inside.width(), height = inside.height();
	const ControllerMetrics &m = _bar->metrics();
	ControllerTime record(0, _movie.timeScale());

	// A pointer that leaves the slider by more than its height puts the movie back where it was
	if (x < -height || width + height < x || y < -height || 2 * height < y) {
		record.value = (uint32)_savedCurrentTime;
	} else {
		int position = x - m.sliderX;
		if (position >= _trackWidth)
			position = _trackWidth;

		if (position <= 0)
			position = 0;

		if (_trackWidth < 1)
			_trackWidth = 1;

		record.value = (uint32)_bar->positionToTime(_trackWidth, position, _lastDisplayedTime);
		if ((uint32)movieDuration() <= record.value)
			record.value = (uint32)movieDuration();

		if (wParam & kButtonShift)
			setSelectionLimits(record.value);
	}

	doActionNow(kActionGoToTime, &record, true);
}

void StandardController::sliderUp() {
	if (!(_captureKind == kCapturePart && _capturePart == kPartSlider))
		return;

	releaseCapture();
	_dragging = false;
	_movie.setPlayHints(0, _version >= kVersion2_12 ? 1 : 2);
	doActionNow(kActionPlay, reinterpret_cast<void *>(static_cast<intptr>(_savedPlayRate)), true);
	_savedPlayRate = 0;

	if (_selectionDuration == 0) {
		ControllerTime record(0xFFFFFFFFu, _movie.timeScale());
		doActionNow(kActionSetSelectionBegin, &record, true);
	}

	updateSliderThumb(movieTime());
}

void StandardController::growBoxDown() {
	// The drag of the grow box resizes the window of the player, which the picture of the movie
	// does not have: the box only looks held
	if (!_active)
		return;

	setCapture(kPartGrowBox);
	_growBoxHeld = true;
}

void StandardController::growBoxUp() {
	if (_captureKind == kCapturePart && _capturePart == kPartGrowBox) {
		releaseCapture();
		_growBoxHeld = false;
	}
}

} // End of namespace QuickTimeLegacy
