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

// The set-up arithmetic below follows the order and the roundings of the original: every product is
// rounded before it is added.
#pragma STDC FP_CONTRACT OFF

#include "common/util.h"

#include "video/quicktime/vr/input.h"
#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

// What the user feels as a part of a second: a float of one millionth, as the steps of a drag are
// timed with.
static const float kMicrosecond = 1.0e-6f;

// A step that took longer than this is a pause of the machine and counts as a tenth of a second.
static const uint32 kLongestStep = 100000;

static const uint32 kLongestAverage = 500000;
static const uint32 kFirstAverage = 10000;

uint32 DragClock::step(uint64 now) {
	const uint32 nowLow = (uint32)now;
	const uint32 nowHigh = (uint32)(now >> 32);
	const uint32 lastLow = (uint32)_last;
	const uint32 lastHigh = (uint32)(_last >> 32);
	uint32 result;

	if (_last != 0) {
		result = nowLow - lastLow;

		// The low word of the clock wrapped around between the two steps, or it did not go back.
		if (nowLow >= lastLow || lastHigh - nowHigh == 0xFFFFFFFFu) {
			if (_average != 0)
				result = (uint32)((int32)(result - _average) >> 4) + _average;

			_average = result;
		} else if (_average != 0) {
			result = _average;
		}

		if (result > kLongestAverage)
			result = kLongestAverage;
	} else {
		if (_average == 0)
			_average = kFirstAverage;

		result = _average;
	}

	_last = now;
	return result;
}

PanoramaPointer::PanoramaPointer(ControlHost &host, const PanoramaTuning &tuning)
	: _host(host), _tuning(tuning), _clockStarted(false), _phase(kIdle), _startTime(0), _hotSpotId(0), _clickKeys(0), _boxKnown(false),
	  _focalLength(0.0f), _pan(0.0f), _tilt(0.0f), _motion(0), _redrawPending(false) {
}

double PanoramaPointer::focalLength(float fieldOfView, int height) {
	return (double)(height - 1) * (double)0.5f / tan((double)fieldOfView * (double)0.5f);
}

double PanoramaPointer::fieldOfViewOf(float focalLength, int height) {
	return atan2((double)(height - 1) / (double)focalLength * (double)0.5f, 1.0) * 2.0;
}

int PanoramaPointer::dampen(int delta) const {
	int16 value = (int16)delta;

	if (value >= 0) {
		value = (int16)(value - _tuning.hysteresis);
		if (value < 0)
			value = 0;
	} else {
		value = (int16)(value + _tuning.hysteresis);
		if (value > 0)
			value = 0;
	}

	return value;
}

bool PanoramaPointer::begin(const Common::Point &point, uint32 when) {
	_clickKeys = _host.keyFlags();
	_start = point;
	_startTime = when;
	_boxKnown = false;
	_hotSpotId = 0;

	if (!_host.viewRect().contains(point))
		return false;

	const ViewState state = _host.view().viewState();
	_focalLength = (float)focalLength(state.fieldOfView, _host.viewRect().height());
	_pan = state.pan;
	_tilt = state.tilt;

	if ((_clickKeys & (kKeyZoomIn | kKeyZoomOut)) != 0) {
		_phase = kZoomPending;
		return true;
	}

	_phase = kDragPending;

	uint32 id = _host.hotSpotAt(point);
	if (id != 0) {
		_hotSpotId = id;

		// The first generation holds the press on any hot spot and tells it again at every step;
		// the later ones tell it once, and a hot spot that does not answer is no click.
		if (_host.version() == QuickTime::kVersion3_0 || _host.hotSpotPressed(id))
			_phase = kHotSpotDown;
	}

	return true;
}

void PanoramaPointer::step(const Common::Point &point, uint32 when) {
	int deltaH = dampen(_start.x - point.x);
	int deltaV = dampen(_start.y - point.y);

	if (_phase == kHotSpotDown) {
		_clickKeys = _host.keyFlags();

		if (deltaH != 0 || deltaV != 0) {
			_phase = kDragPending;
		} else if ((_clickKeys & (kKeyZoomIn | kKeyZoomOut)) != 0) {
			_phase = kZoomPending;
		} else if (when - _startTime <= _tuning.clickTimeout) {
			// A press that stays put is a click until the time for one is over.
			if (_host.version() != QuickTime::kVersion3_0)
				return;

			if (!_host.hotSpotPressed(_hotSpotId))
				return;
		} else {
			_phase = kDragPending;
		}
	}

	if (!_boxKnown) {
		_clock.restart();
		_host.setDrawMode(kImagingMotion);
		_box = _host.viewRect();
		_boxKnown = true;
	}

	const uint32 frameTime = _clock.step(_host.microseconds());

	if (_phase == kZoomPending)
		_phase = kZooming;
	else if (_phase == kDragPending)
		_phase = kDragging;

	bool moved = false;
	const uint32 status = _host.view().constraintStatus();
	const int towardsH = deltaH;
	const int towardsV = deltaV;

	_motion = kMotionDrag;

	// The view does not try to go past a limit that it is at.
	if (deltaH > 0 && (status & kLimitPanHigh) != 0)
		deltaH = 0;
	else if (deltaH < 0 && (status & kLimitPanLow) != 0)
		deltaH = 0;

	if (deltaV < 0 && (status & kLimitTiltLow) != 0)
		deltaV = 0;
	else if (deltaV > 0 && (status & kLimitTiltHigh) != 0)
		deltaV = 0;

	if (_phase == kDragging) {
		const int cursorIndex = panoramaDragCursorIndex(towardsH, towardsV, status);

		if (_box.contains(point)) {
			// The cursor of a drag gives way to the one of a hot spot that answers.
			if (!_host.hotSpotOver(_host.hotSpotAt(point)))
				_host.showCursor(panoramaCursor(cursorIndex));
		}

		if (deltaH != 0 || deltaV != 0) {
			scroll(deltaH, deltaV, _tuning.panTiltSpeed, frameTime);
			moved = true;
		}
	} else if (_phase == kZooming) {
		float factor = 1.0f;
		int cursorIndex;

		if ((_clickKeys & kKeyZoomIn) != 0 && (_clickKeys & kKeyZoomOut) != 0) {
			_motion |= kMotionZoomingIn | kMotionZoomingOut;
			cursorIndex = kCursorZoomBoth;
		} else if ((_clickKeys & kKeyZoomIn) != 0) {
			_motion |= kMotionZoomingIn;
			if ((status & kLimitFovMin) != 0) {
				cursorIndex = kCursorZoomInLimit;
				_motion |= kMotionZoomLimit;
			} else {
				cursorIndex = kCursorZoomIn;
				factor = _tuning.zoomSpeed;
			}
		} else if ((_clickKeys & kKeyZoomOut) != 0) {
			_motion |= kMotionZoomingOut;
			if ((status & kLimitFovMax) != 0) {
				cursorIndex = kCursorZoomOutLimit;
				_motion |= kMotionZoomLimit;
			} else {
				cursorIndex = kCursorZoomOut;
				factor = (float)(1.0 / (double)_tuning.zoomSpeed);
			}
		} else {
			// The keys were let go since the last step.
			_motion |= kMotionZoomingIn | kMotionZoomingOut;
			cursorIndex = kCursorZoomBoth;
		}

		_host.showCursor(zoomCursor(cursorIndex));
		scroll(deltaH, deltaV, _tuning.panTiltSpeed, frameTime);
		applyZoom(factor, frameTime);
		moved = true;
	}

	if (moved)
		_host.updateView(kImagingMotion);

	_clickKeys = _host.keyFlags();

	if ((_clickKeys & (kKeyZoomIn | kKeyZoomOut)) != 0) {
		if (_phase != kZooming)
			_phase = kZoomPending;
	} else if (_phase == kZooming) {
		_phase = kDragPending;
	}
}

void PanoramaPointer::end() {
	if (_phase == kIdle)
		return;

	const bool keysHeld = (_host.keyFlags() & (kKeyZoomIn | kKeyZoomOut)) != 0;

	// What was moved is drawn again at rest.
	if (_boxKnown && !keysHeld)
		_host.updateView(kImagingStatic);

	if (_phase == kHotSpotDown)
		_host.hotSpotReleased(_hotSpotId);

	if (!keysHeld)
		_motion = 0;

	_phase = kIdle;
}

void PanoramaPointer::scroll(int deltaH, int deltaV, float speed, uint32 frameTime) {
	double interval = (double)0.1f;
	if (frameTime != 0 && frameTime < kLongestStep)
		interval = (double)frameTime * (double)kMicrosecond;

	float step;
	if (_host.version() >= QuickTime::kVersion5_02)
		step = (float)((interval * (double)speed) / (double)_focalLength);
	else
		step = (float)(((double)(float)interval / (double)_focalLength) * (double)speed);

	NodeView &view = _host.view();

	if (deltaH != 0) {
		_pan = (float)((double)(int16)deltaH * (double)step + (double)_pan);
		view.setPan(_pan);
		_pan = view.viewState().pan;
	}

	if (deltaV != 0) {
		_tilt = (float)((double)(int16)deltaV * (double)step + (double)_tilt);
		view.setTilt(_tilt);
		_tilt = view.viewState().tilt;
	}
}

void PanoramaPointer::applyZoom(float factor, uint32 frameTime) {
	if (factor == 1.0f)
		return;

	NodeView &view = _host.view();
	float fieldOfView = view.viewState().fieldOfView;
	const int height = _box.height();
	float focal = (float)focalLength(fieldOfView, height);
	float exponent = 0.1f;

	if (frameTime != 0 && frameTime < kLongestStep)
		exponent = (float)((double)frameTime * (double)kMicrosecond);

	focal = (float)(pow((double)factor, (double)exponent) * (double)focal);
	fieldOfView = (float)fieldOfViewOf(focal, height);
	_focalLength = focal;
	view.setFieldOfView(fieldOfView);
}

bool PanoramaPointer::zoomWithKeys() {
	const uint32 keys = _host.keyFlags();
	const bool zoomIn = (keys & kKeyZoomIn) != 0;
	const bool zoomOut = (keys & kKeyZoomOut) != 0;

	if (!zoomIn && !zoomOut)
		return false;

	if (!_clockStarted) {
		_clock.restart();
		_clockStarted = true;
	}

	if (zoomIn && zoomOut) {
		_host.showCursor(zoomCursor(kCursorZoomBoth));
		_motion = kMotionZoomingIn | kMotionZoomingOut;
		return false;
	}

	const uint32 frameTime = _clock.step(_host.microseconds());
	const uint32 status = _host.view().constraintStatus();
	float factor = 1.0f;

	if (zoomOut) {
		if ((status & kLimitFovMax) != 0) {
			_host.showCursor(zoomCursor(kCursorZoomOutLimit));
			_motion = kMotionZoomingOut | kMotionZoomLimit;
		} else {
			_host.showCursor(zoomCursor(kCursorZoomOut));
			_motion = kMotionZoomingOut;
			factor = (float)(1.0 / (double)_tuning.zoomSpeed);
		}
	} else {
		if ((status & kLimitFovMin) != 0) {
			_host.showCursor(zoomCursor(kCursorZoomInLimit));
			_motion = kMotionZoomingIn | kMotionZoomLimit;
		} else {
			_host.showCursor(zoomCursor(kCursorZoomIn));
			_motion = kMotionZoomingIn;
			factor = _tuning.zoomSpeed;
		}
	}

	if (factor == 1.0f)
		return false;

	applyZoom(factor, frameTime);
	_host.updateView(kImagingMotion);
	_redrawPending = true;
	return true;
}

bool PanoramaPointer::nudge(int direction) {
	NodeView &view = _host.view();
	const uint32 status = view.constraintStatus();
	const ViewState state = view.viewState();
	const float tiltStep = (float)((double)_tuning.keyStepScale * (double)state.fieldOfView);
	const float panStep = (float)((double)_tuning.keyStepScale * (double)_host.horizontalFieldOfView());
	int panDirection = 0;
	int tiltDirection = 0;

	// Zero is the right arrow and the directions turn counter-clockwise; the pan grows to the left.
	switch (direction) {
	case 0:
		panDirection = -1;
		break;
	case 45:
		tiltDirection = 1;
		panDirection = -1;
		break;
	case 90:
		tiltDirection = 1;
		break;
	case 135:
		tiltDirection = 1;
		panDirection = 1;
		break;
	case 180:
		panDirection = 1;
		break;
	case 225:
		tiltDirection = -1;
		panDirection = 1;
		break;
	case 270:
		tiltDirection = -1;
		break;
	case 315:
		tiltDirection = -1;
		panDirection = -1;
		break;
	default:
		break;
	}

	float panDelta = 0.0f;
	float tiltDelta = 0.0f;

	if (tiltDirection > 0 && (status & kLimitTiltHigh) == 0)
		tiltDelta = tiltStep;
	else if (tiltDirection < 0 && (status & kLimitTiltLow) == 0)
		tiltDelta = -tiltStep;

	if (panDirection > 0 && (status & kLimitPanHigh) == 0)
		panDelta = panStep;
	else if (panDirection < 0 && (status & kLimitPanLow) == 0)
		panDelta = -panStep;

	if (panDelta == 0.0f && tiltDelta == 0.0f)
		return false;

	if (panDelta != 0.0f)
		view.setPan((float)((double)panDelta + (double)view.viewState().pan));

	if (tiltDelta != 0.0f)
		view.setTilt((float)((double)view.viewState().tilt + (double)tiltDelta));

	_host.updateView(kImagingStatic);
	_redrawPending = false;
	return true;
}

void PanoramaPointer::idle() {
	const bool keysHeld = (_host.keyFlags() & (kKeyZoomIn | kKeyZoomOut)) != 0;
	bool zoomed = false;

	if (keysHeld) {
		zoomed = zoomWithKeys();
	} else {
		_clockStarted = false;
		_motion = 0;
	}

	if (!zoomed && !keysHeld && _redrawPending) {
		_host.updateView(kImagingStatic);
		_redrawPending = false;
	}
}

void PanoramaPointer::leave() {
	_clockStarted = false;
}

} // End of namespace QuickTimeVr
