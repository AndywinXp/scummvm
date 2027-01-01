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

// The speeds of the properties are worked out in the order and with the roundings of the original.
#pragma STDC FP_CONTRACT OFF

#include "video/quicktime/vr/numerics.h"

#include "video/quicktime/vr/player_vr2.h"

namespace QuickTimeVr {

// The part of a property number that names the property: its other bit says that the default is
// meant.
static const uint32 kPropertyMask = 0x4FFFFFFFu;

// A property of the wait of the loop of the original: nothing is done for it here.
static const uint32 kPropertyMouseDownWait = 5;

// What the calls by number answer for a value that is missing, and for a combination that does not
// exist.
static const int32 kErrMissingValue = -2202;
static const int32 kErrUnsupportedCombination = -2053;

// The steps of a speed from 1 to 10: a quarter of a hundredth of the square of the number, as a
// float of 0.04.
static const double kSpeedStep = (double)0.04f;

// A degree and two degrees of the swing in radians, as the releases wrote them.
static const double kSwingStepPerUnit = 0.006981317007977334;

int32 Vr2Player::update(ImagingMode mode) {
	if (!_view)
		return kErrParam;

	if ((uint32)mode > 2)
		return kErrParam;

	activate();

	if ((uint32)mode != 0)
		_drawMode = mode;

	// An update that is asked for while a swing goes on replaces it.
	_swing.done = true;

	if (!_transitionEnabled || !isPanorama()) {
		invalidate();
		return kErrNone;
	}

	startSwing();
	return kErrNone;
}

void Vr2Player::setImagingSlot(int slot, uint32 property, int32 value) {
	const uint32 kind = property & 0x7FFFFFFFu;
	const bool restore = (property & 0x80000000u) != 0;

	switch (kind) {
	case kPropertyCorrection:
		_imaging[slot].correction = restore ? _imagingDefaults[slot].correction : (uint16)value;
		break;
	case kPropertyQuality:
		_imaging[slot].quality = restore ? _imagingDefaults[slot].quality : (uint32)value;
		break;
	case kPropertyDirectDraw:
		_imaging[slot].directDraw = restore ? _imagingDefaults[slot].directDraw : (value == 0 ? 1 : 3);
		break;
	default:
		break;
	}
}

int32 Vr2Player::setImagingProperty(ImagingMode mode, ImagingProperty property, int32 value) {
	if (!_view)
		return kErrParam;

	if (mode == kImagingStatic || mode == kImagingMotion) {
		setImagingSlot(mode, (uint32)property, value);
		pushImaging(mode);
	} else if (mode == kImagingAll) {
		setImagingSlot(kImagingStatic, (uint32)property, value);
		setImagingSlot(kImagingMotion, (uint32)property, value);
		pushImaging(kImagingStatic);
		pushImaging(kImagingMotion);
	}

	// What the user sees at rest follows the new settings.
	if (mode != kImagingMotion)
		invalidate();

	return kErrNone;
}

int32 Vr2Player::enableTransition(bool enable) {
	_transitionEnabled = enable;
	return kErrNone;
}

int32 Vr2Player::setTransitionProperty(uint32 property, int32 value) {
	if (property == kTransitionSpeed) {
		if (value < 1 || value > 10)
			return kErrParam;

		if (_version >= QuickTime::kVersion5_02)
			_transitionStep = (float)((double)value * kSwingStepPerUnit);
		else
			_transitionStep = (float)((double)value * (double)0.006981316953897476f);
	} else if (property == kTransitionDirection) {
		if (value != 0 && value != 180 && value != -1)
			return kErrParam;

		_transitionDirection = value;
	}

	return kErrNone;
}

int32 Vr2Player::setPanoramaProperty(uint32 property, double value) {
	const uint32 kind = property & kPropertyMask;
	const int32 number = (int32)value;

	if ((property & kInteractionRestoreDefault) != 0) {
		switch (kind) {
		case kInteractionHysteresis:
			_panoramaTuning.hysteresis = _panoramaDefaults.hysteresis;
			break;
		case kInteractionClickTimeout:
			_panoramaTuning.clickTimeout = _panoramaDefaults.clickTimeout;
			break;
		case kInteractionPanTiltSpeed:
			_panoramaTuning.panTiltSpeed = _panoramaDefaults.panTiltSpeed;
			break;
		case kInteractionZoomSpeed:
			_panoramaTuning.zoomSpeed = _panoramaDefaults.zoomSpeed;
			break;
		default:
			return kErrBadProperty;
		}

		return kErrNone;
	}

	switch (kind) {
	case kInteractionHysteresis:
		_panoramaTuning.hysteresis = (int16)number;
		break;
	case kInteractionClickTimeout:
		_panoramaTuning.clickTimeout = (uint32)number;
		break;
	case kInteractionPanTiltSpeed:
		if (number < 1 || number > 10)
			return kErrParam;

		_panoramaTuning.panTiltSpeed = (float)(((double)number * ((double)_panoramaDefaults.panTiltSpeed * (double)number)) * kSpeedStep);
		break;
	case kInteractionZoomSpeed:
		if (number < 1 || number > 10)
			return kErrParam;

		_panoramaTuning.zoomSpeed = (float)((((double)number * (((double)_panoramaDefaults.zoomSpeed - 1.0) * (double)number)) * kSpeedStep) + 1.0);
		break;
	default:
		return kErrBadProperty;
	}

	return kErrNone;
}

int32 Vr2Player::setMouseMotionScale(float scale) {
	int32 error = kErrNone;
	const float smallest = 0.017453292f;
	const bool tooSmall = _version >= QuickTime::kVersion5_02 ? (double)scale < 0.017453292519943334 : scale < smallest;

	// A turn of less than a degree across the picture is not allowed.
	if (tooSmall) {
		error = kErrScaleTooSmall;
		scale = smallest;
	}

	_objectTuning.mouseMotionScale = scale;
	_objectPointer->refresh();
	return error;
}

int32 Vr2Player::setObjectProperty(uint32 property, double value) {
	const uint32 kind = property & kPropertyMask;
	const int32 number = (int32)value;

	// What a call answers when it took the property: nothing is wrong, or in the first release a
	// parameter error.
	const int32 took = _version == QuickTime::kVersion3_0 ? kErrParam : kErrNone;

	if ((property & kInteractionRestoreDefault) == 0) {
		switch (kind) {
		case kInteractionHysteresis:
			if (_version < QuickTime::kVersion4_12)
				return kErrBadProperty;

			_objectTuning.hysteresis = number;
			return kErrNone;
		case kInteractionZoomSpeed:
			if (number < 1 || number > 10)
				return kErrParam;

			_objectTuning.zoomSpeed = number;
			return kErrNone;
		case kInteractionTranslateOnMouseDown:
			_objectTuning.translateOnMouseDown = number != 0;
			return kErrNone;
		case kInteractionMouseMotionScale: {
			float scale = (float)value;

			if (_version >= QuickTime::kVersion4_12)
				scale = toRadians(scale);

			return setMouseMotionScale(scale);
		}
		case kInteractionNudgeMode:
			if (number < 0 || number > 2)
				return kErrParam;

			_objectTuning.nudgeMode = number;
			return took;
		default:
			break;
		}

		return kErrBadProperty;
	}

	// Putting a default back is answered like a call that took the property.
	switch (kind) {
	case kInteractionHysteresis:
		_objectTuning.hysteresis = _objectDefaults.hysteresis;
		break;
	case kInteractionZoomSpeed:
		_objectTuning.zoomSpeed = _objectDefaults.zoomSpeed;
		break;
	case kInteractionTranslateOnMouseDown:
		_objectTuning.translateOnMouseDown = _objectDefaults.translateOnMouseDown;
		break;
	case kInteractionMouseMotionScale:
		_objectTuning.mouseMotionScale = _objectDefaults.mouseMotionScale;
		_objectPointer->refresh();
		break;
	case kInteractionNudgeMode:
		_objectTuning.nudgeMode = _objectDefaults.nudgeMode;
		break;
	default:
		return kErrBadProperty;
	}

	return took;
}

int32 Vr2Player::setInteractionProperty(uint32 property, double value) {
	if (!_view)
		return kErrParam;

	// The wait of the loop that tracks the pointer: the player has no such loop.
	if ((property & kPropertyMask) == kPropertyMouseDownWait)
		return kErrNone;

	// Both kinds of node hear of a setting, the objects first. The part for the objects answers
	// that it did not handle the call while a panorama is shown, and that answer stands for the
	// whole call: it is no error, and what the panoramas answered is lost.
	const bool objects = worldHas(kNodeObject);
	const bool panoramas = worldHas(kNodePanorama);
	const int32 kNotHandled = 1;
	int32 error = kErrNone;

	if (objects)
		error = isObject() ? setObjectProperty(property, value) : kNotHandled;

	if (panoramas) {
		const int32 other = setPanoramaProperty(property, value);

		if (error == kErrNone)
			error = other;
	}

	return error == kNotHandled ? kErrNone : error;
}

int32 Vr2Player::getPanoramaProperty(uint32 property, double &value) const {
	const uint32 kind = property & kPropertyMask;

	if ((property & kInteractionRestoreDefault) != 0) {
		switch (kind) {
		case kInteractionHysteresis:
			value = _panoramaDefaults.hysteresis;
			break;
		case kInteractionClickTimeout:
			value = _panoramaDefaults.clickTimeout;
			break;
		case kInteractionPanTiltSpeed:
		case kInteractionZoomSpeed:
			value = 5;
			break;
		default:
			return kErrBadProperty;
		}

		return kErrNone;
	}

	switch (kind) {
	case kInteractionHysteresis:
		value = _panoramaTuning.hysteresis;
		break;
	case kInteractionClickTimeout:
		value = _panoramaTuning.clickTimeout;
		break;
	case kInteractionPanTiltSpeed:
		value = ftol32(sqrt((double)_panoramaTuning.panTiltSpeed / (double)_panoramaDefaults.panTiltSpeed) * 5.0 + 0.5);
		break;
	case kInteractionZoomSpeed: {
		// The first release answers the speed of the pan for the zoom.
		const bool pan = _version == QuickTime::kVersion3_0;
		const double current = pan ? _panoramaTuning.panTiltSpeed : _panoramaTuning.zoomSpeed;
		const double defaults = pan ? _panoramaDefaults.panTiltSpeed : _panoramaDefaults.zoomSpeed;

		value = ftol32(sqrt((current - 1.0) / (defaults - 1.0)) * 5.0 + 0.5);
		break;
	}
	default:
		return kErrBadProperty;
	}

	return kErrNone;
}

int32 Vr2Player::getObjectProperty(uint32 property, double &value) const {
	const uint32 kind = property & kPropertyMask;
	int32 error = kErrParam;
	const bool defaults = (property & kInteractionRestoreDefault) != 0;
	const ObjectTuning &tuning = defaults ? _objectDefaults : _objectTuning;

	switch (kind) {
	case kInteractionHysteresis:
		// The first release reads the value and answers a parameter error all the same.
		value = tuning.hysteresis;
		error = _version >= QuickTime::kVersion4_12 ? kErrNone : kErrParam;
		break;
	case kInteractionZoomSpeed:
		value = tuning.zoomSpeed;
		error = kErrNone;
		break;
	case kInteractionTranslateOnMouseDown:
		value = tuning.translateOnMouseDown ? 1 : 0;
		error = kErrNone;
		break;
	case kInteractionMouseMotionScale:
		value = tuning.mouseMotionScale;

		// Only the property itself is converted, not the call for its default.
		if ((_version == QuickTime::kVersion3_0 || _version >= QuickTime::kVersion5_02) && !defaults)
			value = toUnits(tuning.mouseMotionScale);

		error = kErrNone;
		break;
	case kInteractionNudgeMode:
		value = tuning.nudgeMode;
		error = kErrNone;
		break;
	default:
		error = kErrBadProperty;
		break;
	}

	return error;
}

int32 Vr2Player::getInteractionProperty(uint32 property, double &value) const {
	if (!_view)
		return kErrParam;

	if (isObject())
		return getObjectProperty(property, value);

	return getPanoramaProperty(property, value);
}

int32 Vr2Player::getViewValue(uint32 parameter, float &x, float &y) const {
	const ViewState state = _view->viewState();

	switch (parameter) {
	case kParameterPan:
		x = state.pan;
		break;
	case kParameterTilt:
		x = state.tilt;
		break;
	case kParameterFieldOfView:
		x = state.fieldOfView;
		break;
	case kParameterCenter:
		x = state.centerX;
		y = state.centerY;
		break;
	default:
		return kErrMissingValue;
	}

	return kErrNone;
}

int32 Vr2Player::setViewValue(uint32 parameter, float x, float y) {
	switch (parameter) {
	case kParameterPan:
		return _view->setPan(x);
	case kParameterTilt:
		return _view->setTilt(x);
	case kParameterFieldOfView:
		return _view->setFieldOfView(x);
	case kParameterCenter:
		return _view->setViewCenter(x, y);
	default:
		break;
	}

	return kErrMissingValue;
}

int32 Vr2Player::setViewParameter(uint32 parameter, float x, float y, uint32 flags) {
	if (_version < QuickTime::kVersion5_02 || !_view)
		return kErrUnimplemented;

	int32 error = kErrNone;

	switch (parameter) {
	case kParameterCenter:
	case kParameterPan:
	case kParameterTilt:
		// A rate has no meaning for these, and the user's preference only for the field of view.
		if ((flags & kParameterRate) != 0)
			return kErrUnsupportedCombination;

		if (parameter != kParameterCenter && (flags & kParameterUserPreference) != 0)
			return kErrMissingValue;

		if ((flags & kParameterRelative) != 0) {
			float currentX = 0.0f;
			float currentY = 0.0f;

			error = getViewValue(parameter, currentX, currentY);
			if (error != kErrNone)
				return error;

			x = currentX + x;
			y = currentY + y;
		}

		error = setViewValue(parameter, x, y);
		break;
	case kParameterFieldOfView:
		if ((flags & kParameterRate) == 0) {
			if ((flags & kParameterUserPreference) != 0)
				return kErrMissingValue;

			if ((flags & kParameterRelative) != 0) {
				float current = 0.0f;
				float ignored = 0.0f;

				error = getViewValue(parameter, current, ignored);
				if (error != kErrNone)
					return error;

				x = current + x;
			}

			error = setViewValue(parameter, x, y);
		} else if ((flags & kParameterRelative) != 0) {
			return kErrUnsupportedCombination;
		} else if ((flags & kParameterUserPreference) != 0) {
			// A rate of the user's choosing is a zoom key that is held: one way for a positive
			// rate, the other for a negative one.
			_requestedKeyFlags = x > 0.0f ? kKeyZoomOut : (x < 0.0f ? kKeyZoomIn : 0);
			error = kErrNone;
		} else {
			return kErrUnsupportedCombination;
		}

		break;
	case kParameterHotSpotsVisible:
		if ((flags & (kParameterRate | kParameterUserPreference)) != 0)
			return kErrUnsupportedCombination;

		// A relative request with a value toggles what is shown, and one without keeps it.
		if ((flags & kParameterRelative) != 0)
			_overlayVisible = x != 0.0f ? !_overlayVisible : _overlayVisible;
		else
			_overlayVisible = x != 0.0f;

		invalidate();
		break;
	case 0x102:
	case 0x300:
	case 1:
		return kErrUnsupportedCombination;
	default:
		return kErrMissingValue;
	}

	if (error == kErrNone || error == kErrConstrained)
		invalidate();

	return error;
}

int32 Vr2Player::getViewParameter(uint32 parameter, uint32 flags, float &x, float &y, uint32 &flagsOut) {
	flagsOut = 0;

	if (_version < QuickTime::kVersion5_02 || !_view)
		return kErrUnimplemented;

	switch (parameter) {
	case kParameterCenter:
	case kParameterFieldOfView:
	case kParameterTilt:
	case kParameterPan:
		if ((flags & kParameterRelative) != 0)
			return kErrMissingValue;

		if ((flags & kParameterRate) != 0)
			return kErrUnsupportedCombination;

		if ((flags & kParameterUserPreference) != 0)
			return kErrMissingValue;

		return getViewValue(parameter, x, y);
	case kParameterHotSpotsVisible:
		if ((flags & (kParameterRelative | kParameterRate)) != 0)
			return kErrMissingValue;

		if ((flags & kParameterUserPreference) != 0) {
			x = 0.0f;
			flagsOut = kParameterUserPreference;
			return kErrNone;
		}

		x = _overlayVisible ? 1.0f : 0.0f;
		return kErrNone;
	case 0x102:
	case 0x300:
	case 1:
		return kErrUnsupportedCombination;
	default:
		break;
	}

	return kErrMissingValue;
}

} // End of namespace QuickTimeVr
