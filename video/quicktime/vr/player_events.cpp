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

// The swing and the keys work out their steps in the order and with the roundings of the original.
#pragma STDC FP_CONTRACT OFF

#include "common/keyboard.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVr {

// The radians of the half turn and of the whole turn, as the original wrote them.
static const double kPi = 3.1415926535898;
static const double kTwoPi = 6.2831853071796;

static uint32 floatBits(float value) {
	union {
		float f;
		uint32 u;
	} bits;

	bits.f = value;
	return bits.u;
}

uint32 Vr2Player::keyFlags() const {
	uint32 flags = _requestedKeyFlags;

	// The zoom keys count while the pointer is over the picture or a press that began in it goes
	// on.
	if (_keysEnabled && _active && (pointerInView() || _pressInView)) {
		const int modifiers = _host->modifiers();

		if ((modifiers & Common::KBD_SHIFT) != 0)
			flags |= kKeyZoomIn;

		if ((modifiers & (Common::KBD_CTRL | Common::KBD_META)) != 0)
			flags |= kKeyZoomOut;
	}

	return flags;
}

bool Vr2Player::translateKeyHeld() const {
	return (_host->modifiers() & Common::KBD_ALT) != 0;
}

void Vr2Player::showCursor(const CursorRef &cursor, bool requireInView) {
	if (_version >= QuickTime::kVersion4_12 && !_active)
		return;

	if (!_cursorSettingEnabled)
		return;

	if (requireInView && !pointerInView())
		return;

	if (_cursor.arrow == cursor.arrow && _cursor.resourceId == cursor.resourceId && _cursor.custom == cursor.custom)
		return;

	_cursor = cursor;
	_host->cursorChanged(cursor);
}

void Vr2Player::pointerLeft() {
	if (_cursor.arrow)
		return;

	_cursor = arrowCursor();
	_host->cursorChanged(_cursor);
}

bool Vr2Player::handleEvent(const Common::Event &event) {
	if (!_view)
		return false;

	activate();

	switch (event.type) {
	case Common::EVENT_MOUSEMOVE:
		_mouse = event.mouse;
		_mouseKnown = true;
		return pointerInView() || barContains(_mouse);
	case Common::EVENT_LBUTTONDOWN:
		return mouseDown(event.mouse);
	case Common::EVENT_LBUTTONUP:
		return mouseUp(event.mouse);
	case Common::EVENT_KEYDOWN:
		return keyDown(event.kbd);
	default:
		break;
	}

	return false;
}

bool Vr2Player::mouseDown(const Common::Point &point) {
	_mouse = point;
	_mouseKnown = true;

	// A press that was never released ends before the new one begins.
	if (_pressed || _barPressed)
		mouseUp(point);

	bool handled = false;

	// The bar answers the mouse in its strip; what is pressed there never reaches the view
	if (barContains(point)) {
		_barPressed = _bar->mouseDown(barPoint(point));
		return _barPressed;
	}

	if (_viewRect.contains(point)) {
		if (isPanorama())
			handled = _panoramaPointer.begin(point, _host->ticks());
		else if (isObject())
			handled = _objectPointer->down(point, _host->ticks());
	}

	_pressed = handled;
	_pressInView = handled;
	return handled;
}

void Vr2Player::mouseStillDown() {
	if (isPanorama())
		_panoramaPointer.step(_mouse, _host->ticks());
	else if (isObject())
		_objectPointer->stillDown(_mouse);
}

bool Vr2Player::mouseUp(const Common::Point &point) {
	_mouse = point;
	_mouseKnown = true;

	if (_version >= QuickTime::kVersion4_12 && _clickedHotSpot != 0) {
		runNodeEvent(MKTAG('c', 'e', 'n', 'd'), _clickedHotSpot);
		_clickedHotSpot = 0;
	}

	if (_barPressed) {
		_barPressed = false;
		_bar->mouseUp(barPoint(point));
		return true;
	}

	if (!_pressed)
		return false;

	_pressed = false;

	if (isPanorama())
		_panoramaPointer.end();
	else if (isObject())
		_objectPointer->up(point);

	_pressInView = false;
	return true;
}

void Vr2Player::enterBar() {
	_overBar = true;
	_hotSpots.pointerOver(0);
	_bar->enter();
}

void Vr2Player::leaveBar() {
	_overBar = false;
	_bar->leave();
}

void Vr2Player::mouseEnter() {
	if (barContains(_mouse)) {
		enterBar();
		return;
	}

	_overContent = true;

	if (isPanorama()) {
		// A view that is being zoomed does not look for hot spots.
		if (!_panoramaPointer.zooming()) {
			if (!_hotSpots.pointerOver(hotSpotAt(_mouse)))
				showCursor(panoramaCursor(0), true);
		}
	} else if (isObject()) {
		_objectPointer->enter(_mouse);
	}
}

void Vr2Player::mouseWithin() {
	// Over the bar the buttons name themselves; the view and its hot spots are left
	if (barContains(_mouse)) {
		if (_overContent)
			leaveContent();

		if (!_overBar)
			enterBar();

		_bar->hover(barPoint(_mouse));
		_hotSpots.pointerOver(0);
		return;
	}

	if (_overBar)
		leaveBar();

	if (!_overContent)
		mouseEnter();

	if (isPanorama()) {
		if (!_panoramaPointer.zooming()) {
			if (!_hotSpots.pointerOver(hotSpotAt(_mouse)))
				showCursor(panoramaCursor(0), true);
		}
	} else if (isObject()) {
		_objectPointer->within(_mouse);

		// Over the movie but not over the picture of the object it is the ordinary arrow.
		if (!_objectPointer->handledOver())
			showCursor(arrowCursor(), true);
	}
}

void Vr2Player::leaveContent() {
	if (_overContent) {
		_overContent = false;

		if (isPanorama())
			_panoramaPointer.leave();
		else if (isObject())
			_objectPointer->leave(_mouse);
	}

	_hotSpots.pointerOver(0);
}

void Vr2Player::mouseLeave() {
	leaveContent();

	if (_overBar)
		leaveBar();
}

void Vr2Player::pollMouse() {
	if (!_mouseOverTracking)
		return;

	const bool over = _mouseKnown && (pointerInView() || barContains(_mouse));

	if (over) {
		if (_mouseWasOver) {
			mouseWithin();
		} else {
			mouseEnter();
			_mouseWasOver = true;
		}
	} else if (_mouseWasOver) {
		mouseLeave();
		_mouseWasOver = false;
	}
}

void Vr2Player::idle() {
	if (!_view)
		return;

	activate();
	updateMovieStatus();
	sendIdleEvent();

	// A press on the bar is followed once at every idle, and the view goes on moving meanwhile: a
	// held zoom button zooms
	if (_barPressed) {
		_bar->stillDown(barPoint(_mouse));

		if (barContains(_mouse))
			_hotSpots.pointerOver(0);

		_bar->idle();
	} else if (_pressed) {
		mouseStillDown();
		return;
	} else {
		if (_bar)
			_bar->idle();

		pollMouse();
	}

	if (!_swing.done)
		stepSwing();

	if (isPanorama())
		_panoramaPointer.idle();
	else if (isObject())
		_objectPointer->idle();
}

bool Vr2Player::nudgeFromKey(int degrees) {
	if (isPanorama())
		return _panoramaPointer.nudge(degrees);

	// An object moves as the user chose, and tries once more as a turn when that cannot be done.
	const bool folded = _version >= QuickTime::kVersion5_02;
	const float angle = degreesToRadians((float)degrees, folded);

	if (_objectPointer->nudge(angle, 1.0f, _objectTuning.nudgeMode) == kErrNone) {
		invalidate();
		return true;
	}

	if (_objectPointer->nudge(angle, 1.0f, 0) == kErrNone) {
		invalidate();
		return true;
	}

	return false;
}

bool Vr2Player::keyDown(const Common::KeyState &key) {
	if (!_active || !_keysEnabled)
		return false;

	// With the control key held the up and down arrows belong to the volume of the movie.
	const bool volume = (key.flags & (Common::KBD_CTRL | Common::KBD_META)) != 0;

	switch (key.keycode) {
	case Common::KEYCODE_LEFT:
		return nudgeFromKey(180);
	case Common::KEYCODE_RIGHT:
		return nudgeFromKey(0);
	case Common::KEYCODE_UP:
		return volume ? volumeKey(key) : nudgeFromKey(90);
	case Common::KEYCODE_DOWN:
		return volume ? volumeKey(key) : nudgeFromKey(270);
	default:
		break;
	}

	// The other keys are the object's: Space and Return start and stop its animation.
	return isObject() && objectKey(key);
}

bool Vr2Player::barContains(const Common::Point &point) const {
	return _bar && barRect().contains(point);
}

Common::Point Vr2Player::barPoint(const Common::Point &point) const {
	const Common::Rect strip = barRect();

	return Common::Point(point.x - strip.left, point.y - strip.top);
}

void Vr2Player::startSwing() {
	const ViewState now = _view->viewState();
	Swing swing;

	swing.target[0] = now.pan;
	swing.target[1] = now.tilt;
	swing.target[2] = now.fieldOfView;

	// A swing starts from the angles that the view had before they were last changed, or where it
	// was last drawn when the view does not keep them.
	ViewState before = _drawn;
	_views->previousViewState(*_view, before);
	swing.start[0] = before.pan;
	swing.start[1] = before.tilt;
	swing.start[2] = before.fieldOfView;

	// The pan turns the short way round unless the host chose a direction.
	const float difference = (float)((double)swing.target[0] - (double)swing.start[0]);
	const double wide = (double)difference;
	float shortest = difference;
	float longest = difference;

	if (wide > kPi)
		shortest = (float)(wide - kTwoPi);
	else if (!(wide >= -kPi))
		shortest = (float)(wide + kTwoPi);
	else if ((int32)floatBits(difference) <= 0)
		longest = (float)(wide + kTwoPi);
	else
		longest = (float)(wide - kTwoPi);

	float chosen;

	if (_transitionDirection == 0)
		chosen = floatBits(shortest) > 0x80000000u ? shortest : longest;
	else if (_transitionDirection == 180 && (int32)floatBits(shortest) <= 0)
		chosen = longest;
	else
		chosen = shortest;

	swing.delta[0] = chosen;
	swing.delta[1] = (float)((double)swing.target[1] - (double)swing.start[1]);
	swing.delta[2] = (float)((double)swing.target[2] - (double)swing.start[2]);

	for (int i = 0; i < 3; i++)
		swing.current[i] = swing.start[i];

	swing.stepIndex = 0;
	swing.done = false;

	// As many steps as the longest of the three turns needs, one at least.
	int32 steps = 0;

	for (int i = 0; i < 3; i++) {
		int32 count = ftol32((double)swing.delta[i] / (double)_transitionStep);

		if (count < 0)
			count = (int32)(0u - (uint32)count);

		if (count > steps)
			steps = count;
	}

	if (steps < 1)
		steps = 1;

	swing.stepCount = steps;

	for (int i = 0; i < 3; i++)
		swing.stepSize[i] = (float)((double)swing.delta[i] / (double)swing.stepCount);

	_swing = swing;
	stepSwing();
}

void Vr2Player::stepSwing() {
	_swing.stepIndex++;

	if (_swing.stepCount > _swing.stepIndex) {
		for (int i = 0; i < 3; i++)
			_swing.current[i] = (float)((double)_swing.stepSize[i] + (double)_swing.current[i]);
	} else {
		_swing.current[0] = _swing.target[0];
		_swing.current[1] = _swing.target[1];
		_swing.current[2] = _swing.target[2];
		_swing.done = true;
	}

	_view->setFieldOfView(_swing.current[2]);
	_view->setTilt(_swing.current[1]);
	_view->setPan(_swing.current[0]);
	invalidate();
}

} // End of namespace QuickTimeVr
