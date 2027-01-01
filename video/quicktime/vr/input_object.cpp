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
#include "video/quicktime/vr/input.h"

#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

enum PointerEvent {
	kEventEnter,
	kEventWithin,
	kEventLeave,
	kEventDown,
	kEventStillDown,
	kEventUp
};

// One degree and a half degree in radians, as the original wrote them.
static const double kHalfDegree = 0.008726646259971667;
static const double kPi = 3.1415926535898;
static const double kTwoPi = 6.2831853071796;

// A drag of an object across the picture takes this many ticks of a held zoom key between two
// steps.
static const uint32 kZoomStepTicks = 3;

// The slopes of the sectors of a joystick, tangents of thirty and of sixty degrees as 16.16
// numbers.
static const int32 kSlopeThirty = 37837;
static const int32 kSlopeSixty = 113512;

// The fastest an object is steered, in degrees per step.
static const double kFastestSteer = 34.0;

static int absoluteValue(int value) {
	return value < 0 ? -value : value;
}

ObjectPointer::ObjectPointer(ControlHost &host, ObjectTuning &tuning)
	: _host(host), _tuning(tuning), _regionMode(0), _lastRegion(0), _lastMoveTime(0), _radiansPerPixel(0.0f), _insideExclude(false),
	  _scrolling(false), _overPicture(false), _hotSpotHandled(false), _pressed(false), _hotSpotUnder(0), _mouseDownHotSpot(0), _trackedHotSpot(0),
	  _mouseDownTime(0), _lastZoomStep(0) {
	refresh();
}

int ObjectPointer::interfaceType() const {
	return _host.node().object.interface;
}

bool ObjectPointer::swapped() const {
	return (_host.node().object.controlSettings & kSwapHorizontalVertical) != 0;
}

bool ObjectPointer::reversedH() const {
	return (_host.node().object.controlSettings & kReverseHorizontal) != 0;
}

bool ObjectPointer::reversedV() const {
	return (_host.node().object.controlSettings & kReverseVertical) != 0;
}

bool ObjectPointer::wrapsPan() const {
	return (_host.node().object.controlSettings & kWrapPan) != 0;
}

bool ObjectPointer::wrapsTilt() const {
	return (_host.node().object.controlSettings & kWrapTilt) != 0;
}

bool ObjectPointer::canZoom() const {
	return (_host.node().object.controlSettings & kCanZoom) != 0;
}

bool ObjectPointer::canTranslate() const {
	return (_host.node().object.controlSettings & kTranslation) != 0;
}

int ObjectPointer::modifierMode() const {
	const uint32 keys = _host.keyFlags();
	int mode = 0;

	if ((keys & kKeyZoomIn) != 0)
		mode = 1;

	if ((keys & kKeyZoomOut) != 0)
		mode += 2;

	return mode;
}

double ObjectPointer::zoomRatio(float fieldOfView) const {
	const bool folded = _host.version() >= QuickTime::kVersion5_02;
	const float reference = _host.node().object.fieldOfView;

	// The zoom of the original is worked out in degrees rounded to 1/65536, which is what a host
	// reads the angles in.
	const int32 referenceFixed = ftol32((double)reference * (folded ? 57.295779513082195 : 0.31830988618378997 * 180.0) * 65536.0);
	const int32 fieldFixed = ftol32((double)fieldOfView * (folded ? 57.295779513082195 : 0.31830988618378997 * 180.0) * 65536.0);

	return ((double)referenceFixed * (double)1.52587890625e-05f) / ((double)fieldFixed * (double)1.52587890625e-05f);
}

void ObjectPointer::refresh() {
	_viewport = _host.viewRect();

	int smaller = _viewport.width() < _viewport.height() ? _viewport.width() : _viewport.height();
	_radiansPerPixel = smaller != 0 ? (float)((double)_tuning.mouseMotionScale / (double)smaller) : 0.0f;

	switch (interfaceType()) {
	case kObjectOldJoystick:
	case kObjectJoystick: {
		const int centerH = (_viewport.left + _viewport.right) / 2;
		const int centerV = (_viewport.top + _viewport.bottom) / 2;
		const int quarter = smaller / 4;

		if (swapped()) {
			_exclude.left = centerV - quarter;
			_exclude.right = centerV + quarter;
			_exclude.top = centerH - quarter;
			_exclude.bottom = centerH + quarter;
		} else {
			_exclude.left = centerH - quarter;
			_exclude.right = centerH + quarter;
			_exclude.top = centerV - quarter;
			_exclude.bottom = centerV + quarter;
		}

		_regionMode = kClassifyRadial;
		break;
	}
	case kObjectGrabber:
	case kObjectAbsolute:
		break;
	default: {
		const ObjectSample &sample = _host.node().object;
		int inset = smaller / 10;
		if (!(inset * 4 < smaller))
			inset = 3;

		_exclude = _viewport;

		if (swapped()) {
			if (sample.columns > 1) {
				_exclude.top += inset;
				_exclude.bottom -= inset;
			}

			if (sample.rows > 1) {
				_exclude.left += inset;
				_exclude.right -= inset;
			}
		} else {
			if (sample.columns > 1) {
				_exclude.left += inset;
				_exclude.right -= inset;
			}

			if (sample.rows > 1) {
				_exclude.top += inset;
				_exclude.bottom -= inset;
			}
		}

		_regionMode = kClassifyDominantAxis;
		break;
	}
	}
}

void ObjectPointer::showCursor(int kind, int index) {
	if (_hotSpotHandled)
		return;

	if (!_host.viewRect().contains(_position) || !_viewport.contains(_position))
		return;

	_overPicture = true;

	if (_host.version() == QuickTime::kVersion3_0 && _host.hotSpotAt(_position) != 0)
		return;

	const bool translating = _tuning.translateOnMouseDown || _host.translateKeyHeld();

	// A zoom key holds the cursor to the ones of the zoom family, and so does the translation.
	if (modifierMode() != 0 && !_tuning.translateOnMouseDown && !_host.translateKeyHeld()) {
		if (kind != kObjectCursorZoom || index > kCursorZoomInLimit + 1 || index < 0)
			return;
	}

	if (translating) {
		if (kind != kObjectCursorZoom || index > kCursorTranslateLimit || index < kCursorTranslate)
			return;
	}

	CursorRef cursor;
	if (objectCursor(kind, index, cursor))
		_host.showCursor(cursor);
}

void ObjectPointer::enter(const Common::Point &point) {
	moveOver(point);
	pointerEvent(kEventEnter);
	_lastPosition = point;
}

void ObjectPointer::within(const Common::Point &point) {
	_overPicture = false;
	moveOver(point);
	pointerEvent(kEventWithin);
	_lastPosition = point;
}

void ObjectPointer::leave(const Common::Point &point) {
	_position = point;
	pointerEvent(kEventLeave);
	_lastPosition = point;
}

void ObjectPointer::moveOver(const Common::Point &point) {
	_position = point;
	_hotSpotHandled = false;

	if (!_viewport.contains(point))
		return;

	const uint32 id = _host.hotSpotAt(point);

	if (_host.version() < QuickTime::kVersion4_12 || modifierMode() == 0)
		_hotSpotHandled = _host.hotSpotOver(id);

	// An object that is moved by its picture shows what a drag would do.
	if (_tuning.translateOnMouseDown || _host.translateKeyHeld()) {
		if (canTranslate() && fieldOfViewBelowLargest())
			showCursor(kObjectCursorZoom, kCursorTranslate);
		else
			showCursor(kObjectCursorZoom, kCursorTranslateLimit);
	}
}

bool ObjectPointer::fieldOfViewBelowLargest() const {
	return _host.view().viewState().fieldOfView < _host.node().object.fieldOfView;
}

void ObjectPointer::pointerEvent(int event) {
	switch (interfaceType()) {
	case kObjectOldJoystick:
	case kObjectJoystick:
		switch (event) {
		case kEventEnter:
		case kEventWithin:
			updateRegionCursor(classify(_position));
			break;
		case kEventLeave:
		case kEventUp:
			_scrolling = false;
			break;
		case kEventDown:
			joystickDown();
			break;
		case kEventStillDown:
			joystickStillDown();
			break;
		default:
			break;
		}

		break;
	case kObjectGrabber:
		switch (event) {
		case kEventEnter:
		case kEventWithin:
			showCursor(kObjectCursorGrabber, 0);
			break;
		case kEventDown:
			showCursor(kObjectCursorGrabber, 1);
			break;
		case kEventStillDown:
			grabberStillDown();
			break;
		default:
			break;
		}

		break;
	case kObjectAbsolute:
		switch (event) {
		case kEventEnter:
		case kEventWithin:
			showCursor(kObjectCursorAbsolute, 0);
			break;
		case kEventDown:
		case kEventStillDown:
			absoluteStillDown();
			break;
		default:
			break;
		}

		break;
	default:
		switch (event) {
		case kEventEnter:
		case kEventWithin:
			if (_exclude.contains(_position)) {
				showCursor(kObjectCursorGrabber, 0);
				_scrolling = false;
			} else {
				updateRegionCursor(classify(_position));
			}

			break;
		case kEventDown:
			if (_exclude.contains(_position)) {
				showCursor(kObjectCursorGrabber, 1);
				_insideExclude = true;
				_scrolling = false;
			} else {
				_insideExclude = false;
				joystickDown();
			}

			break;
		case kEventStillDown:
			if (!_insideExclude) {
				if (!_exclude.contains(_position)) {
					int ignored;
					const int code = classifyDominantAxis(_position, ignored, ignored, ignored);

					if (_lastRegion == code)
						joystickStillDown();
					else
						joystickDown();

					break;
				}

				_insideExclude = true;
			}

			_scrolling = false;
			grabberStillDown();
			break;
		default:
			break;
		}

		break;
	}
}

int ObjectPointer::classify(const Common::Point &point) {
	int rowDirection, columnDirection, distance;
	return classify(point, rowDirection, columnDirection, distance);
}

int ObjectPointer::classify(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) {
	switch (_regionMode) {
	case kClassifyDominantAxis:
		return classifyDominantAxis(point, rowDirection, columnDirection, distance);
	case kClassifyCorners:
		return classifyCorners(point, rowDirection, columnDirection, distance);
	case kClassifyRadial:
		return classifyRadial(point, rowDirection, columnDirection, distance);
	default:
		break;
	}

	rowDirection = columnDirection = distance = 0;
	return kRegionInside;
}

int ObjectPointer::classifyRadial(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const {
	rowDirection = columnDirection = distance = 0;

	if (_exclude.contains(point))
		return kRegionInside;

	const int dh = point.x - (_exclude.left + _exclude.right) / 2;
	const int dv = (_exclude.top + _exclude.bottom) / 2 - point.y;
	int code;

	if (dh == 0) {
		code = dv > 0 ? kRegionTop : kRegionBottom;
	} else {
		const int32 slope = (int32)((uint32)dv << 16) / absoluteValue(dh);

		if (dh > 0) {
			if (slope <= -kSlopeSixty)
				code = kRegionBottom;
			else if (slope < -kSlopeThirty)
				code = kRegionBottom | kRegionRight;
			else if (slope <= kSlopeThirty)
				code = kRegionRight;
			else
				code = slope < kSlopeSixty ? kRegionTop | kRegionRight : kRegionTop;
		} else {
			if (slope <= -kSlopeSixty)
				code = kRegionBottom;
			else if (slope < -kSlopeThirty)
				code = kRegionBottom | kRegionLeft;
			else if (slope <= kSlopeThirty)
				code = kRegionLeft;
			else
				code = slope < kSlopeSixty ? kRegionTop | kRegionLeft : kRegionTop;
		}
	}

	int rowDistance = 0;
	int columnDistance = 0;

	if ((code & kRegionTop) != 0) {
		rowDirection = 1;
		rowDistance = _exclude.top - point.y;
	} else if ((code & kRegionBottom) != 0) {
		rowDirection = -1;
		rowDistance = point.y - _exclude.bottom + 1;
	}

	if ((code & kRegionRight) != 0) {
		columnDirection = -1;
		columnDistance = point.x - _exclude.right + 1;
	} else if ((code & kRegionLeft) != 0) {
		columnDirection = 1;
		columnDistance = _exclude.left - point.x;
	}

	distance = (int16)(absoluteValue(rowDistance) + absoluteValue(columnDistance));
	return code;
}

int ObjectPointer::classifyCorners(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const {
	int code = kRegionInside;
	int rowDistance = 0;
	int columnDistance = 0;

	rowDirection = columnDirection = 0;

	if (_exclude.top > point.y) {
		code = kRegionTop;
		rowDirection = 1;
		rowDistance = _exclude.top - point.y;
	} else if (_exclude.bottom <= point.y) {
		code = kRegionBottom;
		rowDirection = -1;
		rowDistance = point.y - _exclude.bottom + 1;
	}

	if (_exclude.left > point.x) {
		code += kRegionLeft;
		columnDirection = 1;
		columnDistance = _exclude.left - point.x;
	} else if (_exclude.right <= point.x) {
		code += kRegionRight;
		columnDirection = -1;
		columnDistance = point.x - _exclude.right + 1;
	}

	distance = rowDistance + columnDistance;
	return code;
}

int ObjectPointer::classifyDominantAxis(const Common::Point &point, int &rowDirection, int &columnDirection, int &distance) const {
	int code = kRegionInside;
	int rowDistance = 0;
	int columnDistance = 0;

	rowDirection = columnDirection = 0;

	if (_exclude.top > point.y) {
		code = kRegionTop;
		rowDirection = 1;
		rowDistance = _exclude.top - point.y;
	} else if (_exclude.bottom <= point.y) {
		code = kRegionBottom;
		rowDirection = -1;
		rowDistance = point.y - _exclude.bottom + 1;
	}

	// Of the two directions the pointer is out of, the longer one wins.
	if (point.x < _exclude.left) {
		columnDistance = _exclude.left - point.x;
		if (rowDistance < columnDistance) {
			code = kRegionLeft;
			rowDistance = 0;
			columnDirection = 1;
			rowDirection = 0;
		} else {
			columnDistance = 0;
		}
	} else if (point.x >= _exclude.right) {
		columnDistance = point.x - _exclude.right + 1;
		if (rowDistance < columnDistance) {
			code = kRegionRight;
			rowDistance = 0;
			columnDirection = -1;
			rowDirection = 0;
		} else {
			columnDistance = 0;
		}
	}

	distance = columnDistance + rowDistance;
	return code;
}

void ObjectPointer::updateRegionCursor(int region) {
	const ObjectSample &sample = _host.node().object;
	NodeView &view = _host.view();
	const ViewState state = view.viewState();
	bool wrapPan = wrapsPan();
	bool wrapTilt = wrapsTilt();

	if (swapped()) {
		wrapPan = wrapsTilt();
		wrapTilt = wrapsPan();
	}

	if (interfaceType() != kObjectGrabberScroller) {
		static const int kIndexOfRegion[11] = {0, 1, 2, -1, 3, 4, 5, -1, 6, 7, 8};
		int index = region >= 0 && region < 11 ? kIndexOfRegion[region] : -1;

		if (index < 0)
			index = 0;

		if (_pressed)
			index += 9;

		showCursor(kObjectCursorJoystick, index);
		return;
	}

	float panMin = 0.0f, panMax = 0.0f, tiltMin = 0.0f, tiltMax = 0.0f;
	view.getConstraints(kViewPan, panMin, panMax);
	view.getConstraints(kViewTilt, tiltMin, tiltMax);

	int maxRow = 0, maxColumn = 0, minRow = 0, minColumn = 0, probeRow = 0, probeColumn = 0;
	_host.objectCell(panMax, tiltMax, maxRow, maxColumn);
	_host.objectCell(panMin, tiltMin, minRow, minColumn);

	const double panRange = (double)sample.maxPan - (double)sample.minPan;
	const double tiltRange = (double)sample.maxTilt - (double)sample.minTilt;
	int index = 0;
	bool found = true;

	switch (region) {
	case kRegionLeft:
	case kRegionRight: {
		const bool left = region == kRegionLeft;
		float tilt;

		if (swapped())
			tilt = (float)(fabs((double)state.pan) / panRange * tiltRange + (double)tiltMin);
		else
			tilt = state.tilt;

		index = tiltCursorBase(tilt) + (left ? 0 : 1);

		// At the end of the row of views, if it does not wrap, the arrow shows that it is the end.
		if (!wrapPan) {
			if (swapped()) {
				_host.objectCell(state.pan, constrained(kViewTilt, state.tilt), probeRow, probeColumn);

				const bool atEnd = left ? (reversedV() ? probeRow == maxRow : probeRow == minRow) : (reversedV() ? probeRow == minRow : probeRow == maxRow);
				if (atEnd)
					index += 20;
			} else {
				_host.objectCell(constrained(kViewPan, state.pan), state.tilt, probeRow, probeColumn);

				const bool atEnd = left ? (reversedH() ? probeColumn == minColumn : probeColumn == maxColumn)
				                        : (reversedH() ? probeColumn == maxColumn : probeColumn == minColumn);
				if (atEnd)
					index += 20;
			}
		}

		break;
	}
	case kRegionBottom:
	case kRegionTop: {
		const bool top = region == kRegionTop;

		index = top ? 0 : 1;

		if (!wrapTilt) {
			if (swapped()) {
				_host.objectCell(constrained(kViewPan, state.pan), state.tilt, probeRow, probeColumn);

				const bool atEnd = top ? (reversedH() ? probeColumn == minColumn : probeColumn == maxColumn)
				                       : (reversedH() ? probeColumn == maxColumn : probeColumn == minColumn);
				if (atEnd)
					index += 20;
			} else {
				_host.objectCell(state.pan, constrained(kViewTilt, state.tilt), probeRow, probeColumn);

				const bool atEnd = top ? (reversedV() ? probeRow == maxRow : probeRow == minRow)
				                       : (reversedV() ? probeRow == minRow : probeRow == maxRow);
				if (atEnd)
					index += 20;
			}
		}

		break;
	}
	default:
		found = false;
		break;
	}

	if (found)
		showCursor(kObjectCursorTilt, index);
	else
		showCursor(kObjectCursorZoom, -1);
}

float ObjectPointer::constrained(ViewKind kind, float value) {
	float result = value;
	const int32 error = _host.view().wrapAndConstrain(kind, value, result);

	return error == kErrNone || error == kErrConstrained ? result : value;
}

void ObjectPointer::joystickDown() {
	int rowDirection, columnDirection, distance;
	const int code = classify(_position, rowDirection, columnDirection, distance);

	updateRegionCursor(code);
	_lastRegion = code;

	if (code != 0) {
		_lastMoveTime = _host.ticks();
		_scrolling = true;
	}
}

void ObjectPointer::joystickStillDown() {
	int rowDirection, columnDirection, distance;
	const int code = classify(_position, rowDirection, columnDirection, distance);

	updateRegionCursor(code);
	_lastRegion = code;

	if (code == 0)
		return;

	// A corner is farther away than the sum of its two distances.
	switch (code) {
	case kRegionBottom | kRegionLeft:
	case kRegionBottom | kRegionRight:
	case kRegionTop | kRegionLeft:
	case kRegionTop | kRegionRight:
		distance = (int16)(distance * 10000 / 14142);
		break;
	default:
		break;
	}

	const int32 elapsed = (int32)(_host.ticks() - _lastMoveTime);
	if (elapsed < 1)
		return;

	const bool doubles = _host.version() >= QuickTime::kVersion5_02;
	const bool folded = _host.version() >= QuickTime::kVersion5_02;
	double rate = (double)distance * (double)elapsed * 0.1666667;
	float speed = 0.0f;

	if (doubles) {
		if (rate > kFastestSteer)
			rate = kFastestSteer;
	} else {
		speed = (float)rate;
		if (speed > (float)kFastestSteer)
			speed = (float)kFastestSteer;

		rate = (double)speed;
	}

	if (swapped()) {
		const int exchange = rowDirection;
		rowDirection = columnDirection;
		columnDirection = exchange;
	}

	const ViewState state = _host.view().viewState();
	float pan;
	float tilt;

	if (reversedH())
		pan = (float)((double)state.pan - toRadians((double)columnDirection * rate, folded));
	else
		pan = (float)(toRadians((double)columnDirection * rate, folded) + (double)state.pan);

	if (reversedV())
		tilt = (float)(toRadians((double)rowDirection * rate, folded) + (double)state.tilt);
	else
		tilt = (float)((double)state.tilt - toRadians((double)rowDirection * rate, folded));

	setAnglesIfChanged(pan, tilt);
	_lastMoveTime = _host.ticks();
	_scrolling = true;
}

double ObjectPointer::toRadians(double degrees, bool folded) {
	return folded ? degrees * 0.017453292519943334 : degrees * kPi * 0.005555555555555556;
}

void ObjectPointer::grabberStillDown() {
	if (_host.version() >= QuickTime::kVersion4_12 && _mouseDownHotSpot != 0 &&
			_host.ticks() - _mouseDownTime > 30u) {
		_mouseDownHotSpot = 0;
		releaseHotSpotPress();
	}

	if (_lastPosition != _position) {
		showCursor(kObjectCursorGrabber, 1);

		int columnDelta = _lastPosition.x - _position.x;
		int rowDelta = _lastPosition.y - _position.y;
		const ViewState state = _host.view().viewState();
		float pan = state.pan;
		float tilt = state.tilt;

		if (swapped()) {
			const int exchange = columnDelta;
			columnDelta = rowDelta;
			rowDelta = exchange;
		}

		if (reversedH()) {
			if (columnDelta != 0)
				pan = (float)((double)pan - (double)_radiansPerPixel * 1.0 * (double)columnDelta);
		} else if (columnDelta != 0) {
			pan = (float)((double)_radiansPerPixel * 1.0 * (double)columnDelta + (double)pan);
		}

		if (reversedV()) {
			if (rowDelta != 0)
				tilt = (float)(1.0 * (double)_radiansPerPixel * (double)rowDelta + (double)tilt);
		} else if (rowDelta != 0) {
			tilt = (float)((double)tilt - 1.0 * (double)_radiansPerPixel * (double)rowDelta);
		}

		setAnglesIfChanged(pan, tilt);
	}

	_lastMoveTime = _host.ticks();
}

void ObjectPointer::absoluteStillDown() {
	const ObjectSample &sample = _host.node().object;
	NodeView &view = _host.view();

	showCursor(kObjectCursorAbsolute, 0);
	_viewport = _host.viewRect();

	int h = _position.x;
	int v = _position.y;

	if (_viewport.left > h)
		h = _viewport.left;
	else if (_viewport.right < h)
		h = _viewport.right - 1;

	if (_viewport.top > v)
		v = _viewport.top;
	else if (_viewport.bottom < v)
		v = _viewport.bottom - 1;

	const int width = _viewport.width();
	const int height = _viewport.height();
	int rowOffset;
	int columnOffset;

	if (swapped()) {
		rowOffset = reversedV() ? _viewport.right - h : h - _viewport.left;
		columnOffset = reversedH() ? v - _viewport.top : _viewport.bottom - v;
	} else {
		rowOffset = reversedV() ? _viewport.bottom - v : v - _viewport.top;
		columnOffset = reversedH() ? h - _viewport.left : _viewport.right - h;
	}

	if (rowOffset == height)
		rowOffset = height - 1;

	if (columnOffset == width)
		columnOffset = width - 1;

	const int rowDenominator = swapped() ? width : height;
	const int columnDenominator = swapped() ? height : width;
	float panMin = 0.0f, panMax = 0.0f, tiltMin = 0.0f, tiltMax = 0.0f;

	view.getConstraints(kViewPan, panMin, panMax);
	view.getConstraints(kViewTilt, tiltMin, tiltMax);

	const double panRange = (double)sample.maxPan - (double)sample.minPan;
	const double tiltRange = (double)sample.maxTilt - (double)sample.minTilt;
	const float tilt = (float)(tiltRange * (double)rowOffset / (double)rowDenominator + (double)tiltMin);
	const float pan = (float)(panRange * (double)columnOffset / (double)columnDenominator + (double)panMin);

	setAnglesIfChanged(pan, tilt);
}

void ObjectPointer::setAnglesIfChanged(float pan, float tilt) {
	NodeView &view = _host.view();
	const ViewState state = view.viewState();

	if (state.pan != pan)
		view.setPan(pan);

	if (state.tilt != tilt)
		view.setTilt(tilt);

	_host.updateView(kImagingStatic);
}

void ObjectPointer::releaseHotSpotPress() {
	if (_mouseDownHotSpot == 0 || _trackedHotSpot == 0) {
		_mouseDownHotSpot = 0;
		_hotSpotHandled = _host.hotSpotOver(0);
	}
}

void ObjectPointer::trackHotSpotPress(const Common::Point &point) {
	const uint32 id = _host.hotSpotAt(point);

	if (absoluteValue(_downPosition.x - point.x) > 5 || absoluteValue(_downPosition.y - point.y) > 5)
		_mouseDownHotSpot = 0;

	if (_hotSpotUnder != id)
		_mouseDownHotSpot = 0;

	_tracking = id;
}

bool ObjectPointer::scrollViewCenter(float deltaH, float deltaV) {
	NodeView &view = _host.view();
	const ViewState before = view.viewState();
	const double ratio = zoomRatio(before.fieldOfView);
	const float centerH = (float)((double)deltaH / ratio + (double)before.centerX);
	const float centerV = (float)((double)deltaV / ratio + (double)before.centerY);

	view.setViewCenter(centerH, centerV);

	const ViewState after = view.viewState();
	const bool moved = after.centerX != before.centerX || after.centerY != before.centerY;

	if (moved)
		_host.updateView(kImagingStatic);

	return moved;
}

bool ObjectPointer::stepZoom() {
	NodeView &view = _host.view();
	const ViewState before = view.viewState();
	float fieldOfView = before.fieldOfView;
	const uint32 now = _host.ticks();
	const int mode = modifierMode();

	if (mode == 0)
		return false;

	_mouseDownHotSpot = 0;

	if (now - _lastZoomStep < kZoomStepTicks)
		return false;

	_lastZoomStep = now;

	float constraintMin = 0.0f, constraintMax = 0.0f;
	view.getConstraints(kViewFieldOfView, constraintMin, constraintMax);
	const double step = (double)(100 / _tuning.zoomSpeed);
	const bool translating = _tuning.translateOnMouseDown || _host.translateKeyHeld();

	if (mode == 3) {
		showCursor(kObjectCursorZoom, kCursorZoomBoth);
		return false;
	}

	if (mode == 1)
		fieldOfView = (float)((double)fieldOfView - (double)fieldOfView / step);
	else
		fieldOfView = (float)((double)fieldOfView / step + (double)fieldOfView);

	if (!translating) {
		if (mode == 1) {
			if (canZoom() && constraintMin < fieldOfView)
				showCursor(kObjectCursorZoom, kCursorZoomIn);
			else
				showCursor(kObjectCursorZoom, kCursorZoomInLimit);
		} else {
			if (canZoom() && constraintMax > fieldOfView)
				showCursor(kObjectCursorZoom, kCursorZoomOut);
			else
				showCursor(kObjectCursorZoom, kCursorZoomOutLimit);
		}
	} else if (before.fieldOfView < _host.node().object.fieldOfView && canTranslate()) {
		showCursor(kObjectCursorZoom, kCursorTranslate);
	} else {
		showCursor(kObjectCursorZoom, kCursorTranslateLimit);
	}

	if (canZoom())
		view.setFieldOfView(fieldOfView);

	// The original sets the zoom matrix of the image track as it sets the field of view, so the picture
	// is drawn again at the same moment, with a key or a button of the bar as well as with the mouse.
	const bool zoomed = view.viewState().fieldOfView != before.fieldOfView;

	if (zoomed)
		_host.updateView(kImagingStatic);

	return zoomed;
}

void ObjectPointer::buttonStep(const Common::Point &point, int event) {
	bool zoomed = false;
	bool scrolled = false;

	_position = point;
	_hotSpotUnder = _host.hotSpotAt(point);

	const bool translating = _tuning.translateOnMouseDown || _host.translateKeyHeld();

	if (translating || modifierMode() != 0) {
		if (canTranslate() && fieldOfViewBelowLargest()) {
			const int deltaH = _lastPosition.x - _position.x;
			const int deltaV = _lastPosition.y - _position.y;

			showCursor(kObjectCursorZoom, kCursorTranslate);

			if (absoluteValue(deltaH) > _tuning.hysteresis || absoluteValue(deltaV) > _tuning.hysteresis ||
			    (_host.version() >= QuickTime::kVersion4_12 &&
					_host.ticks() - _mouseDownTime > 30u)) {
				if (_host.version() >= QuickTime::kVersion4_12)
					_mouseDownHotSpot = 0;

				releaseHotSpotPress();
			}

			if (deltaH != 0 || deltaV != 0)
				scrolled = scrollViewCenter((float)deltaH, (float)deltaV);
		} else {
			showCursor(kObjectCursorZoom, kCursorTranslateLimit);
		}

		zoomed = stepZoom();
	}

	const bool idleModifier = !(zoomed || modifierMode() == 0 || _scrolling);

	if (!scrolled && !translating && !idleModifier)
		pointerEvent(event);

	_lastPosition = point;
}

bool ObjectPointer::down(const Common::Point &point, uint32 when) {
	if (!_viewport.contains(point))
		return false;

	_pressed = true;
	_hotSpotUnder = _host.hotSpotAt(point);
	_mouseDownHotSpot = _hotSpotUnder;
	_trackedHotSpot = _hotSpotUnder;
	_mouseDownTime = when;
	_downPosition = point;

	if (_hotSpotUnder != 0)
		_hotSpotHandled = _host.hotSpotPressed(_hotSpotUnder);

	if (!_tuning.translateOnMouseDown && !_host.translateKeyHeld())
		_host.stopViewAnimation();

	_host.setObjectViewState(_host.node().object.mouseDownViewState);
	buttonStep(point, kEventDown);
	return true;
}

void ObjectPointer::stillDown(const Common::Point &point) {
	trackHotSpotPress(point);
	const uint32 id = _tracking;

	if (id == 0) {
		releaseHotSpotPress();
	} else {
		_hotSpotUnder = id;
		_trackedHotSpot = id;

		if (_mouseDownHotSpot == id)
			_hotSpotHandled = _host.hotSpotPressed(id);
		else if (_host.version() < QuickTime::kVersion4_12 || (!_tuning.translateOnMouseDown && !_host.translateKeyHeld()))
			_hotSpotHandled = _host.hotSpotOver(id);
	}

	buttonStep(point, kEventStillDown);
}

void ObjectPointer::up(const Common::Point &point) {
	trackHotSpotPress(point);
	const uint32 id = _tracking;

	_host.setObjectViewState(_host.node().object.defaultViewState);
	buttonStep(point, kEventUp);

	if (_trackedHotSpot != 0 && _mouseDownHotSpot != 0 && id != 0 && _trackedHotSpot == _mouseDownHotSpot)
		_hotSpotHandled = _host.hotSpotReleased(_hotSpotUnder);

	_pressed = false;
	_trackedHotSpot = 0;
	_mouseDownHotSpot = 0;
	_scrolling = false;
}

void ObjectPointer::idle() {
	stepZoom();
}

int32 ObjectPointer::nudge(float angle, float distance, int mode) {
	// The direction is turned to the nearest of eight, with half a degree of room against an angle
	// that is exactly on the border.
	double direction = (double)angle + kHalfDegree;

	while (direction > kTwoPi)
		direction -= kTwoPi;

	while (direction < 0.0)
		direction += kTwoPi;

	int stepMode = mode;
	bool reverse = false;

	if (stepMode == 2) {
		if (_tuning.translateOnMouseDown || _host.translateKeyHeld()) {
			stepMode = 1;
		} else {
			stepMode = 0;
			reverse = true;
		}
	} else if (stepMode != 1) {
		reverse = true;
	}

	if (reverse) {
		if (reversedH())
			direction = (direction > kPi ? 3.0 * kPi : kPi) - direction;

		if (reversedV() && direction > 0.0)
			direction = kTwoPi - direction;
	}

	const int amount = (int16)(int32)(int64)distance;
	int octant = 0;

	while (octant < 8 && direction > (double)(2 * octant + 1) * kPi / 8.0)
		octant++;

	static const int kRows[8] = {0, 1, 1, 1, 0, -1, -1, -1};
	static const int kColumns[8] = {-1, -1, 0, 1, 1, 1, 0, -1};

	if (octant == 8)
		octant = 0;

	return nudgeStep(kRows[octant] * amount, kColumns[octant] * amount, stepMode);
}

int32 ObjectPointer::nudgeStep(int deltaRow, int deltaColumn, int mode) {
	NodeView &view = _host.view();
	const ViewState state = view.viewState();

	if (mode == 0) {
		int rowDelta = deltaRow;
		int columnDelta = deltaColumn;

		if (swapped()) {
			columnDelta = deltaRow;
			rowDelta = deltaColumn;
		}

		int row, column;
		float pan, tilt;

		_host.objectCell(state.pan, state.tilt, row, column);
		_host.objectAngles(row + rowDelta, column + columnDelta, pan, tilt);

		if (_host.version() >= QuickTime::kVersion4_12) {
			if (columnDelta == 0)
				pan = state.pan;

			if (rowDelta == 0)
				tilt = state.tilt;
		}

		float newPan = pan;
		float newTilt = tilt;

		if (columnDelta != 0 && view.wrapAndConstrain(kViewPan, pan, newPan) != kErrNone)
			return kErrConstrained;

		if (rowDelta != 0 && view.wrapAndConstrain(kViewTilt, tilt, newTilt) != kErrNone)
			return kErrConstrained;

		setAnglesIfChanged(newPan, newTilt);
		return kErrNone;
	}

	if (mode == 1) {
		const float centerH = (float)((double)deltaColumn + (double)state.centerX);
		const float centerV = (float)((double)deltaRow + (double)state.centerY);
		float limitedH = centerH;
		float limitedV = centerV;

		if (view.wrapAndConstrain(kViewCenterH, centerH, limitedH) != kErrNone || view.wrapAndConstrain(kViewCenterV, centerV, limitedV) != kErrNone)
			return kErrConstrained;

		view.setViewCenter(limitedH, limitedV);
		return kErrNone;
	}

	return mode == 2 ? kErrNone : kErrParam;
}

} // End of namespace QuickTimeVr
