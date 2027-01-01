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

// The view works out every number in doubles and stores it in a float, as the original did; a
// product that is added to another number must not be fused with it.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "video/quicktime/vr/panorama_model.h"

#include "common/util.h"

#include "video/quicktime/vr/numerics.h"
#include "video/quicktime/vr/types.h"

namespace QuickTimeVr {

// A comparison is written as the opposite of the comparison that it is not, so that a number that
// is not a number takes the branch that the original took.

namespace {

const double kTwoPi = 6.2831853071796;

bool isFullCircle(float span) {
	double distance = fabs((double)span - kTwoPi);
	return !(distance >= 0.0001);
}

double floatMin(float a, float b) {
	if ((double)a > (double)b)
		return (double)b;

	return (double)a;
}

double floatMax(float a, float b) {
	if (!((double)a >= (double)b))
		return (double)b;

	return (double)a;
}

// The tangent of an angle that the 3.0 code takes as a float.
double tangentOfFloat(float angle) {
	return tan((double)angle);
}

} // End of anonymous namespace

PanoramaModel::PanoramaModel(QuickTime::Version version)
	: _version(version), _hasTiles(false), _width(0), _height(0), _projectionHeight(0.0f), _zoom(1.0f), _halfTiltRange(0.7853982f), _tiltCenter(0.0f),
	  _panRangeMin(0.0f), _panRangeMax(6.2831855f), _clampPanFlag(false), _clampTiltFlag(false), _tiltFloor(0.0f), _tiltCeiling(0.0f),
	  _tiltCeilingSpan(0.0f), _tiltConstrainMin(0.0f), _tiltConstrainMax(0.0f), _halfFieldOfView(0.0f), _tilt(0.0f), _sinTilt(0.0f), _cosTilt(0.0f),
	  _panPixel(0.0f), _tiltMax(0.0f), _tiltMin(0.0f), _panMin(0.0f), _panMax(0.0f), _panWraps(false), _fieldOfViewMin(0.0f), _fieldOfViewMax(0.0f),
	  _verticalScale(0.0f), _horizontalScale(0.0f), _verticalOffset(0.0f), _focalLength(0.0f), _previousHalfFieldOfView(0.0f), _previousTiltA(0.0f),
	  _previousTiltB(0.0f), _previousPanPixel(0.0f), _halfHorizontalFieldOfView(0.0f), _tanHalfTiltRange(0.0f), _tanTop(0.0f), _tanBottom(0.0f),
	  _maxTiltForFieldOfView(0.0f), _visibleHalfWidth(0.0f), _fullCircle(true), _projectionKind(2), _limitFlags(0) {
	if (inset()) {
		_tiltFloor = -1.5707964f;
		_tiltCeiling = 1.5707964f;
		_tiltCeilingSpan = 3.1415927f;
	}

	// There are no tiles yet: the three calls only store the limits.
	setPanLimits(_panRangeMin, _panRangeMax);
	setTiltLimits(-1.5707964f, 1.5707964f);
	setFieldOfViewLimits(0.017453292f, 1.5707964f);
}

int PanoramaModel::rowsExtent() const {
	if (_tiles.tileRows == _tiles.canvasRows)
		return _tiles.tileWidth * _tiles.canvasRows;

	return _tiles.tileWidth * (_tiles.canvasRows - 1);
}

int PanoramaModel::columnsExtent() const {
	if (_tiles.tileColumns == _tiles.canvasColumns)
		return _tiles.tileHeight * _tiles.canvasColumns;

	return _tiles.tileHeight * (_tiles.canvasColumns - 1);
}

double PanoramaModel::tiltTop() const {
	float center = _tiltCenter;

	if (_version >= QuickTime::kVersion5_02) {
		if (!(center > 0.0f) && !(center < 0.0f))
			return (double)_halfTiltRange;

		return ((double)_halfTiltRange + (double)_tiltCenter) - fabs((double)center);
	}

	if (center == 0.0f)
		return (double)_halfTiltRange;

	return ((double)_halfTiltRange - fabs((double)center)) + (double)_tiltCenter;
}

double PanoramaModel::tiltBottom() const {
	float center = _tiltCenter;

	if (_version >= QuickTime::kVersion5_02) {
		if (!(center > 0.0f) && !(center < 0.0f))
			return -(double)_halfTiltRange;

		return fabs((double)center) + ((double)_tiltCenter - (double)_halfTiltRange);
	}

	if (center == 0.0f)
		return -(double)_halfTiltRange;

	return (fabs((double)center) - (double)_halfTiltRange) + (double)_tiltCenter;
}

void PanoramaModel::getPanLimits(float &minimum, float &maximum) const {
	minimum = _panMin;
	maximum = _panMax;
}

void PanoramaModel::getTiltLimits(float &minimum, float &maximum) const {
	minimum = _tiltMin;
	maximum = _tiltMax;
}

void PanoramaModel::getPanRange(float &minimum, float &maximum) const {
	minimum = _panRangeMin;
	maximum = _panRangeMax;
}

void PanoramaModel::getTiltRange(float &minimum, float &maximum) const {
	minimum = (float)tiltBottom();
	maximum = (float)tiltTop();
}

double PanoramaModel::panToPixel(float pan) const {
	return ((double)pan - (double)_panRangeMin) * (double)_horizontalScale;
}

double PanoramaModel::pixelToPan(float pixel) const {
	return (double)pixel / (double)_horizontalScale + (double)_panRangeMin;
}

float PanoramaModel::pan() const {
	return (float)pixelToPan(_panPixel);
}

float PanoramaModel::previousPan() const {
	return (float)pixelToPan(_previousPanPixel);
}

float PanoramaModel::fieldOfView() const {
	return (float)((double)_halfFieldOfView * 2.0);
}

float PanoramaModel::horizontalFieldOfView() const {
	if (inset()) {
		// The later releases take it from the shape of the picture.
		if (_height == 0)
			return 0.0f;

		return (float)((double)_width / (double)_height * (double)_halfFieldOfView * 2.0);
	}

	return (float)((double)_halfHorizontalFieldOfView * 2.0);
}

float PanoramaModel::previousFieldOfView() const {
	return (float)((double)_previousHalfFieldOfView * 2.0);
}

int PanoramaModel::setPanLimits(float minPan, float maxPan) {
	if (_version >= QuickTime::kVersion5_02) {
		// The two full circle tests work on the unrounded difference of the limits. The span of the
		// new limits is rounded to a float only to be reduced; the remainder stays a double until
		// minPan is added.
		double rangeDistance = fabs((double)_panRangeMax - (double)_panRangeMin - kTwoPi);

		if (!(rangeDistance >= 0.0001)) {
			double distance = (double)maxPan - (double)minPan;
			float distanceFloat = (float)distance;

			_panWraps = !(distance >= 0.0);
			double remainder = fmod((double)distanceFloat, kTwoPi);
			if (!(remainder > 0.0001))
				remainder = remainder + kTwoPi;

			_panMin = minPan;
			_panMax = (float)(remainder + (double)minPan);
		} else {
			_panWraps = false;
			_panMin = !(minPan >= _panRangeMin) ? _panRangeMin : minPan;
			_panMax = !(maxPan > _panRangeMax) ? maxPan : _panRangeMax;
		}

		_fullCircle = !(fabs((double)_panMax - (double)_panMin - kTwoPi) >= 0.0001);
		_limitFlags = 0;
		constrainAll();
		return 0;
	}

	float span = (float)((double)_panRangeMax - (double)_panRangeMin);

	if (isFullCircle(span)) {
		double distance = (double)maxPan - (double)minPan;

		_panWraps = !(distance >= 0.0);
		float remainder = (float)fmod(distance, kTwoPi);
		if (!((double)remainder > 0.0001))
			remainder = (float)((double)remainder + kTwoPi);

		_panMin = minPan;
		_panMax = (float)((double)remainder + (double)minPan);
	} else {
		_panWraps = false;
		_panMin = !(minPan >= _panRangeMin) ? _panRangeMin : minPan;
		_panMax = !(maxPan > _panRangeMax) ? maxPan : _panRangeMax;
	}

	float newSpan = (float)((double)_panMax - (double)_panMin);
	_limitFlags = 0;
	_fullCircle = isFullCircle(newSpan);
	constrainAll();
	return 0;
}

void PanoramaModel::setTiltLimits(float minTilt, float maxTilt) {
	if (!(maxTilt >= minTilt))
		return;

	float bottom;
	float top;
	double topValue;

	if (inset()) {
		bottom = _tiltFloor;
		topValue = _tiltCeiling;
		top = _tiltCeiling;
	} else {
		bottom = (float)tiltBottom();
		topValue = tiltTop();
		top = (float)topValue;
	}

	if (_version >= QuickTime::kVersion5_02) {
		// The ceiling test goes on when the minimum is below the ceiling, the floor test ends it
		// when the maximum is not above the floor, and a minimum below the floor is taken as the
		// floor.
		if (!(minTilt < topValue))
			return;

		if (!(maxTilt > bottom))
			return;

		_tiltMin = !(minTilt >= bottom) ? bottom : minTilt;
		_tiltMax = (maxTilt > top) ? top : maxTilt;
	} else {
		if (!(topValue > minTilt))
			return;

		if (!(bottom < maxTilt))
			return;

		_tiltMin = !(bottom > minTilt) ? minTilt : bottom;
		_tiltMax = !(top >= maxTilt) ? top : maxTilt;
	}

	setFieldOfViewLimits(_fieldOfViewMin, _fieldOfViewMax);
	_limitFlags = 0;
	constrainAll();
}

void PanoramaModel::setFieldOfViewLimits(float minFov, float maxFov) {
	if (inset() ? !(maxFov >= minFov) : (minFov > maxFov))
		return;

	if (_version >= QuickTime::kVersion5_02) {
		// The two limits are kept as unrounded values and stored with one rounding each.
		double lowerValue = !(minFov > 0.017453292519943334) ? 0.017453292519943334 : (double)minFov;

		_fieldOfViewMin = (float)lowerValue;
		double upperValue = !(lowerValue > (double)maxFov) ? (double)maxFov : lowerValue;
		_fieldOfViewMax = (float)upperValue;
		_fieldOfViewMax = (float)(!(_tiltCeilingSpan > upperValue) ? (double)_tiltCeilingSpan : upperValue);

		if (_hasTiles) {
			int extent = _tiles.rotated ? rowsExtent() : columnsExtent();
			double value = (double)_projectionHeight - (double)(extent + extent);

			if (value > 0.0) {
				double ratio = value * (double)_tanHalfTiltRange / (double)_projectionHeight;
				double result = (double)_halfTiltRange - atan2(ratio, 1.0);

				if (!(result >= (double)_fieldOfViewMax))
					_fieldOfViewMax = (float)result;
			}
		}

		_limitFlags = 0;
		constrainAll();
		return;
	}

	_fieldOfViewMin = (float)floatMax(minFov, 0.017453292f);
	_fieldOfViewMax = (float)floatMax(_fieldOfViewMin, maxFov);

	float limit;
	if (inset())
		limit = _tiltCeilingSpan;
	else
		limit = (float)(((double)_halfTiltRange - fabs((double)_tiltCenter)) * 2.0 - (double)9.99999975e-05f);

	_fieldOfViewMax = (float)floatMin(_fieldOfViewMax, limit);

	if (_hasTiles) {
		int extent = _tiles.rotated ? rowsExtent() : columnsExtent();
		double value = (double)_projectionHeight - (double)(extent + extent);
		float scaled = (float)value;

		if (value > 0.0) {
			double ratio = (double)_tanHalfTiltRange / (double)_projectionHeight * (double)scaled;

			// The 4.1.2 code gives the product to the arc tangent as it is; the 3.0 code stores it
			// in a float first.
			double arc = _version == QuickTime::kVersion3_0 ? atan2((double)(float)ratio, 1.0) : atan2(ratio, 1.0);
			double result = (double)_halfTiltRange - arc;
			float resultFloat = (float)result;

			if (!(result >= (double)_fieldOfViewMax))
				_fieldOfViewMax = resultFloat;
		}
	}

	_limitFlags = 0;
	constrainAll();
}

void PanoramaModel::getFieldOfViewLimits(float &minFov, float &maxFov) const {
	float tiltMin;
	float tiltMax;

	minFov = _fieldOfViewMin;
	maxFov = _fieldOfViewMax;
	getTiltLimits(tiltMin, tiltMax);

	if (inset()) {
		double span;

		if (_projectionKind)
			span = (double)tiltMax - (double)tiltMin;
		else
			span = halfAngleBetween(tiltMin, tiltMax);

		if (_version >= QuickTime::kVersion5_02) {
			// The span replaces a limit that is not below it.
			if (!(span > (double)minFov))
				minFov = (float)span;

			if (!(span > (double)maxFov))
				maxFov = (float)span;

			return;
		}

		float capped = (float)span;

		minFov = (float)floatMin(minFov, capped);
		maxFov = (float)floatMin(maxFov, capped);
		return;
	}

	float span = (float)((double)tiltMax - (double)tiltMin);

	minFov = (float)floatMin(minFov, span);
	maxFov = (float)floatMin(maxFov, span);
}

void PanoramaModel::setProjectionKind(int kind) {
	if (_projectionKind != kind) {
		_projectionKind = kind;
		if (inset())
			updateTiltBounds();

		constrainAll();
	}
}

void PanoramaModel::setZoom(float zoom) {
	if (_hasTiles && zoom >= 0.01f) {
		_limitFlags = 0;
		_zoom = zoom;
		constrainAll();
	}
}

void PanoramaModel::setTiles(const PanoramaTiles &tiles) {
	_tiles = tiles;
	_hasTiles = true;

	float previousHorizontalScale = _horizontalScale;

	updateScales();

	// The extent of the image seen from the top: the pan runs the other way in a rotated canvas.
	int extent = !_tiles.rotated ? _tiles.tileHeight * _tiles.tileColumns : _tiles.tileRows * (int)(int16)(_tiles.tileWidth & 0xFFFC);

	if (_version >= QuickTime::kVersion5_02) {
		_tanHalfTiltRange = (float)tan((double)_halfTiltRange);
		float tanTop = (float)tan(tiltTop());
		double tanBottom = tan(tiltBottom());

		_projectionHeight = (float)((double)extent * (double)_tanHalfTiltRange * 2.0 / ((double)tanTop - tanBottom));

		if (previousHorizontalScale > 0.0f || previousHorizontalScale < 0.0f)
			_panPixel = (float)((double)_horizontalScale / (double)previousHorizontalScale * (double)_panPixel);
	} else {
		_tanHalfTiltRange = (float)tangentOfFloat(_halfTiltRange);

		float tanTop = (float)tangentOfFloat((float)tiltTop());
		double tanBottom;

		if (inset())
			tanBottom = tan(tiltBottom());
		else
			tanBottom = tangentOfFloat((float)tiltBottom());

		_projectionHeight = (float)((double)extent / ((double)tanTop - tanBottom) * (double)_tanHalfTiltRange * 2.0f);

		if (previousHorizontalScale != 0.0f)
			_panPixel = (float)((double)_panPixel / (double)previousHorizontalScale * (double)_horizontalScale);
	}

	constrainAll();
}

void PanoramaModel::updateScales() {
	float tanTopValue;
	double verticalScale;

	if (_version >= QuickTime::kVersion5_02) {
		// The spans of the tangents and of the pan range and the vertical scale are kept unrounded.
		tanTopValue = (float)tan(tiltTop());
		double tanSpan = (double)tanTopValue - tan(tiltBottom());
		double panSpan = (double)_panRangeMax - (double)_panRangeMin;
		int extent;

		if (!_tiles.rotated)
			extent = _tiles.tileRows * _tiles.tileWidth;
		else
			extent = _tiles.tileColumns * _tiles.tileHeight;

		extent -= (_fullCircle == false);
		_horizontalScale = (float)((double)extent / panSpan);

		if (!_tiles.rotated)
			extent = _tiles.tileColumns * _tiles.tileHeight;
		else
			extent = _tiles.tileRows * (int)(int16)(_tiles.tileWidth & 0xFFFC);

		extent -= 1;
		verticalScale = (double)extent / tanSpan;
		_verticalScale = (float)verticalScale;
		_verticalOffset = (float)(verticalScale * (double)tanTopValue);

		double tanHalf = tan((double)_halfTiltRange);

		_tanHalfTiltRange = (float)tanHalf;
		_projectionHeight = (float)(tanHalf * verticalScale * 2.0);
		updateTiltBounds();
		return;
	}

	tanTopValue = (float)tan(tiltTop());
	float tanSpan = (float)((double)tanTopValue - tan(tiltBottom()));
	float panSpan = (float)((double)_panRangeMax - (double)_panRangeMin);
	int extent;

	if (!_tiles.rotated)
		extent = _tiles.tileRows * _tiles.tileWidth;
	else
		extent = _tiles.tileColumns * _tiles.tileHeight;

	extent -= (_fullCircle == false);
	float extentFloat = (float)(double)extent;

	_horizontalScale = (float)((double)extentFloat / (double)panSpan);

	if (!_tiles.rotated)
		extent = _tiles.tileColumns * _tiles.tileHeight;
	else
		extent = _tiles.tileRows * (int)(int16)(_tiles.tileWidth & 0xFFFC);

	extent -= 1;
	verticalScale = (double)extent / (double)tanSpan;
	_verticalScale = (float)verticalScale;
	_verticalOffset = (float)(verticalScale * (double)tanTopValue);

	double tanHalf = tan((double)_halfTiltRange);

	_tanHalfTiltRange = (float)tanHalf;
	_projectionHeight = (float)(tanHalf * (double)_verticalScale * 2.0);

	if (inset())
		updateTiltBounds();
}

double PanoramaModel::halfAngleBetween(float first, float second) const {
	if (_version >= QuickTime::kVersion5_02)
		return atan2((tan((double)second) - tan((double)first)) * 0.5, 1.0) * 2.0;

	float tangent = (float)tan((double)second);

	return atan2((tangent - tan((double)first)) * 0.5, 1.0) * 2.0;
}

double PanoramaModel::tiltMargin(float pixels, float verticalScale, float angle) const {
	double magnitude = fabs((double)angle);
	double cosine = cos(magnitude);

	if (_version >= QuickTime::kVersion5_02)
		return sin(magnitude * 2.0) * (double)0.000155f + cosine * cosine * (double)pixels / (double)verticalScale;

	return sin(magnitude * 2.0) * (double)0.000155f + cosine * cosine / verticalScale * pixels;
}

double PanoramaModel::tiltInset(float halfHeight, float focalLength, float angle) const {
	double magnitude = fabs((double)angle);
	double cosine = cos(magnitude);

	if (_version >= QuickTime::kVersion5_02) {
		float cosineFloat = (float)cosine;
		float quotient = (float)((double)focalLength / (double)cosineFloat);
		double radicand = (double)quotient * (double)quotient + (double)halfHeight * (double)halfHeight -
		                  sin(magnitude) * ((double)quotient * (double)halfHeight + (double)quotient * (double)halfHeight);

		return asin((double)cosineFloat * (double)halfHeight / sqrt(radicand));
	}

	return asin(cosine / sqrt(focalLength / cosine * (sin(magnitude) * halfHeight * -2.0 + focalLength / cosine) + halfHeight * halfHeight) * halfHeight);
}

void PanoramaModel::updateTiltBounds() {
	float tiltTopValue = (float)tiltTop();
	float tiltBottomValue = (float)tiltBottom();

	if (_projectionKind) {
		double floorValue = tiltMargin(1.5f, _verticalScale, tiltBottomValue);

		_tiltFloor = (float)(floorValue + tiltBottomValue);
		double ceilingValue = tiltTopValue - tiltMargin(0.5f, _verticalScale, tiltTopValue);

		_tiltCeiling = (float)ceilingValue;
		_tiltCeilingSpan = (float)(ceilingValue - _tiltFloor);
	} else {
		float halfRange = (float)((tiltBottomValue - tiltTopValue) * 0.5);
		double floorValue = tiltMargin(1.5f, _verticalScale, halfRange);

		_tiltFloor = (float)(floorValue + tiltBottomValue);

		double inset = tiltMargin(0.5f, _verticalScale, halfRange);

		_tiltCeiling = (float)(tiltTopValue - inset);
		_tiltCeilingSpan = (float)halfAngleBetween(_tiltFloor, _tiltCeiling);
	}
}

void PanoramaModel::setPanRange(float rangeMin, float rangeMax) {
	if (!_hasTiles)
		return;

	if (!(rangeMax > rangeMin))
		return;

	float span = (float)((double)rangeMax - (double)rangeMin);

	_panRangeMin = rangeMin;
	_panRangeMax = rangeMax;
	_panMin = rangeMin;
	_panMax = rangeMax;
	_limitFlags = 0;

	if (_version >= QuickTime::kVersion5_02)
		_fullCircle = !(fabs((double)rangeMax - (double)rangeMin - kTwoPi) >= 0.0001);
	else
		_fullCircle = isFullCircle(span);

	updateScales();
	constrainAll();
}

void PanoramaModel::setTiltRange(float rangeMin, float rangeMax) {
	if (!_hasTiles)
		return;

	if (!(rangeMax > rangeMin))
		return;

	if (_version >= QuickTime::kVersion5_02) {
		// The larger magnitude replaces the half range when it is not smaller. The bottom of the
		// tilt range stays an unrounded value, so a minimum tilt that it is above is taken as it.
		_halfTiltRange = (float)fabs((double)rangeMax);
		if (!(_halfTiltRange >= fabs((double)rangeMin)))
			_halfTiltRange = (float)fabs((double)rangeMin);

		_tiltCenter = (float)(((double)rangeMin + (double)rangeMax) * 0.5);
		updateScales();

		float top = (float)tiltTop();
		double bottomValue = tiltBottom();

		if (_tiltMax > top)
			_tiltMax = top;

		if (bottomValue > (double)_tiltMin)
			_tiltMin = (float)bottomValue;

		_limitFlags = 0;
		constrainAll();
		return;
	}

	_halfTiltRange = (float)fabs((double)rangeMax);

	float magnitude = (float)fabs((double)rangeMin);

	if (fabs((double)rangeMin) > (double)_halfTiltRange)
		_halfTiltRange = magnitude;

	_tiltCenter = (float)(((double)rangeMax + (double)rangeMin) * 0.5);
	updateScales();

	float top = (float)tiltTop();
	float bottom = (float)tiltBottom();

	if (_tiltMax > top)
		_tiltMax = top;

	if (!(_tiltMin >= bottom))
		_tiltMin = bottom;

	_limitFlags = 0;
	constrainAll();
}

void PanoramaModel::setViewSize(int width, int height) {
	_width = width;
	_height = height;
	constrainAll();
}

double PanoramaModel::maxHalfFieldOfView() const {
	bool vertical = _tiles.rotated;

	if (_fullCircle) {
		int canvasExtent;
		int imageExtent;

		if (vertical) {
			canvasExtent = _tiles.tileHeight * _tiles.canvasColumns;
			imageExtent = _tiles.tileHeight * _tiles.tileColumns;
		} else {
			canvasExtent = _tiles.canvasRows * _tiles.tileWidth;
			imageExtent = _tiles.tileWidth * _tiles.tileRows;
		}

		if (!(canvasExtent < imageExtent)) {
			// The 4.1.2 code never allows more than 1.4765486.
			return inset() ? (double)1.4765486f : (double)3.1415927f;
		}
	}

	float halfSpan = (float)(((double)_panMax - (double)_panMin) * 0.5);
	int extent = vertical ? columnsExtent() : rowsExtent();

	if (_version >= QuickTime::kVersion5_02) {
		// A half span that is not above the candidate is kept; the cap is a float compare.
		double candidate = (double)extent * 0.5 / (double)_horizontalScale;

		if (candidate < (double)halfSpan)
			halfSpan = (float)candidate;

		if (halfSpan > 1.4765486f)
			halfSpan = 1.4765486f;

		return (double)halfSpan;
	}

	double candidate = (double)extent / (double)_horizontalScale * 0.5;

	if (!(candidate >= (double)halfSpan))
		halfSpan = (float)candidate;

	if (inset()) {
		union {
			float f;
			int32 i;
		} bits;
		bits.f = halfSpan;
		if (bits.i > 1069350795)
			halfSpan = 1.4765486f;
	}

	return (double)halfSpan;
}

void PanoramaModel::updateVisibleWidth() const {
	int width = _width - 1;
	float halfWidth = (float)((double)width * 0.5);

	if (_projectionKind != 0) {
		int height = _height - 1;
		double halfHeight = (double)height * 0.5;
		double horizontal = (double)_focalLength * (double)_cosTilt;
		double vertical = halfHeight * fabs((double)_sinTilt);
		double ratio = (double)halfWidth / (horizontal - vertical);

		if (_version == QuickTime::kVersion3_0)
			_visibleHalfWidth = (float)(atan2((double)(float)ratio, 1.0) * (double)_horizontalScale);
		else
			_visibleHalfWidth = (float)(atan2(ratio, 1.0) * (double)_horizontalScale);
	} else {
		_visibleHalfWidth = (float)((double)_horizontalScale / (double)_focalLength * (double)halfWidth);
	}
}

void PanoramaModel::updateFocalLength() {
	double tanHalf = tan((double)_halfFieldOfView);
	int height = _height - 1;

	_focalLength = (float)((double)height / tanHalf * 0.5);
}

void PanoramaModel::constrainAll() {
	constrainFieldOfView();
	constrainTilt();
	constrainPan();
}

void PanoramaModel::constrainFieldOfView() {
	if (!_hasTiles)
		return;

	if (inset())
		constrainFieldOfViewInset();
	else
		constrainFieldOfViewPlain();
}

void PanoramaModel::constrainTilt() {
	if (!_hasTiles)
		return;

	if (inset())
		constrainTiltInset();
	else
		constrainTiltPlain();
}

void PanoramaModel::constrainFieldOfViewPlain() {
	float minLimit;
	float maxLimit;

	_clampTiltFlag = false;
	_clampPanFlag = false;
	_limitFlags &= 0xFFCF;
	getFieldOfViewLimits(minLimit, maxLimit);
	minLimit = (float)((double)minLimit * 0.5);
	maxLimit = (float)((double)maxLimit * 0.5);

	if (!(_halfFieldOfView >= minLimit)) {
		_limitFlags |= kLimitFovMin;
		_halfFieldOfView = minLimit;
	} else if (_halfFieldOfView > maxLimit) {
		_limitFlags |= kLimitFovMax;

		// A field of view that the tilt range cuts is reported as a limit of the tilt too.
		if (_version == QuickTime::kVersion3_0 && !((double)maxLimit * 2.0 >= (double)_fieldOfViewMax)) {
			_clampTiltFlag = true;
			_limitFlags |= kLimitTiltHigh | kLimitTiltLow;
		}

		_halfFieldOfView = maxLimit;
	}

	updateFocalLength();

	float widthScaled = (float)((double)_width * (double)_zoom);
	double horizontal = ((double)widthScaled - 1.0) / (double)_focalLength * (double)_zoom * 0.5;

	if (_projectionKind != 0)
		horizontal = atan2(horizontal, 1.0);

	_halfHorizontalFieldOfView = (float)horizontal;

	float limitHalf = (float)maxHalfFieldOfView();
	double halfSpan = ((double)_panMax - (double)_panMin) * 0.5;
	float panHalf = (float)halfSpan;
	float chosen = limitHalf;

	if (!(halfSpan >= limitHalf))
		chosen = panHalf;

	if (_halfHorizontalFieldOfView > chosen) {
		_limitFlags |= kLimitFovMax;
		if (!_fullCircle)
			_limitFlags |= kLimitPanHigh | kLimitPanLow;

		_clampPanFlag = true;
		_halfHorizontalFieldOfView = chosen;

		float height = (float)((double)(_height - 1) / ((double)_zoom * (double)widthScaled));

		if (_projectionKind != 0)
			_halfFieldOfView = (float)atan2(tan((double)chosen) * (double)height, 1.0);
		else
			_halfFieldOfView = (float)((double)height * (double)chosen);

		updateFocalLength();
	}

	double cosRatio = cos((double)_halfFieldOfView) / (double)limitHalf * (double)_halfHorizontalFieldOfView;
	float ratio = (float)cosRatio;

	if (!(cosRatio >= -1.0))
		ratio = -1.0f;
	else if (ratio > 1.0f)
		ratio = 1.0f;

	_maxTiltForFieldOfView = (float)acos((double)ratio);
}

void PanoramaModel::constrainTiltPlain() {
	float tiltMin;
	float tiltMax;
	float tilt = _tilt;

	getTiltLimits(tiltMin, tiltMax);

	uint32 flags = _limitFlags;

	if ((flags & kLimitFovMax) && _clampTiltFlag)
		flags |= kLimitTiltHigh | kLimitTiltLow;
	else
		flags &= 0xFFF3;

	double sum = (double)_halfFieldOfView + (double)tilt;

	_limitFlags = flags;
	if (sum > (double)tiltMax) {
		_limitFlags |= kLimitTiltHigh;
		tilt = (float)((double)tiltMax - (double)_halfFieldOfView);
	} else {
		double difference = (double)tilt - (double)_halfFieldOfView;

		if (!(difference >= (double)tiltMin)) {
			_limitFlags |= kLimitTiltLow;
			tilt = (float)((double)_halfFieldOfView + (double)tiltMin);
		}
	}

	// A tilt that is not level also has to keep the corners of the picture inside the image.
	if (tilt != 0.0f) {
		double limit = maxHalfFieldOfView();

		if (!(limit >= 3.1405926535898)) {
			bool clampedAbove = false;
			float maxTilt = _maxTiltForFieldOfView;

			if (!(0.0f >= tilt)) {
				double above = (double)maxTilt - (double)_halfFieldOfView;
				float candidate = (float)above;

				if (!(above >= (double)tilt)) {
					_limitFlags |= kLimitTiltHigh;
					tilt = candidate;
					clampedAbove = true;
				}
			}

			if (!clampedAbove && (0.0f > tilt)) {
				double below = (double)_halfFieldOfView - (double)maxTilt;
				float candidate = (float)below;

				if (below > (double)tilt) {
					_limitFlags |= kLimitTiltLow;
					tilt = candidate;
				}
			}
		}
	}

	_tilt = tilt;
	_sinTilt = (float)sin((double)tilt);
	_cosTilt = (float)cos((double)tilt);
	_tanTop = (float)tan((double)_halfFieldOfView + (double)tilt);
	_tanBottom = (float)tan((double)tilt - (double)_halfFieldOfView);
}

void PanoramaModel::constrainFieldOfViewInset() {
	const bool extended = _version >= QuickTime::kVersion5_02;
	float minFov;
	float maxFov;

	_clampTiltFlag = false;
	_clampPanFlag = false;
	_limitFlags &= 0xFFCF;
	getFieldOfViewLimits(minFov, maxFov);

	double halfLimit = (double)minFov * 0.5;

	minFov = (float)halfLimit;

	// The 5.02 code also takes the minimum when the numbers cannot be compared.
	if (extended ? !(_halfFieldOfView >= minFov) : (halfLimit > (double)_halfFieldOfView)) {
		_limitFlags |= kLimitFovMin;
		_halfFieldOfView = minFov;
	} else {
		halfLimit = (double)maxFov * 0.5;
		maxFov = (float)halfLimit;
		if (extended ? (_halfFieldOfView > maxFov) : !(halfLimit >= (double)_halfFieldOfView)) {
			_limitFlags |= kLimitFovMax;
			_halfFieldOfView = maxFov;
		}
	}

	updateFocalLength();

	float width = (float)((double)_width * (double)_zoom);
	double maxHalfValue = maxHalfFieldOfView();
	float maxHalf = (float)maxHalfValue;

	if (extended) {
		double divisor = _projectionKind ? tan(maxHalfValue) : maxHalfValue;

		halfLimit = (((double)width - (double)_zoom) * 0.5) / divisor;
	} else {
		float tangent = _projectionKind ? (float)tan((double)maxHalf) : maxHalf;

		halfLimit = (((double)width - (double)_zoom) / (double)tangent) * 0.5;
	}

	float focalLimit = (float)halfLimit;

	if (halfLimit > (double)_focalLength) {
		_focalLength = focalLimit;
		if (!_fullCircle)
			_limitFlags |= kLimitPanHigh | kLimitPanLow;

		_clampPanFlag = true;

		if (extended)
			_halfFieldOfView = (float)atan2(((double)(_height - 1) * 0.5) / halfLimit, 1.0);
		else
			_halfFieldOfView = (float)atan2((double)(_height - 1) / (double)focalLimit * 0.5, 1.0);
	}

	float tiltMin;
	float tiltMax;

	getTiltLimits(tiltMin, tiltMax);

	if (_projectionKind && extended) {
		double unroundedMin = (double)_halfFieldOfView + (double)tiltMin;
		double unroundedMax = (double)tiltMax - (double)_halfFieldOfView;

		_tiltConstrainMin = (float)unroundedMin;
		_tiltConstrainMax = (float)unroundedMax;

		double rows = (double)(_height - 1);
		double rowsSquared = rows * rows;
		double tangentValue = tan((double)maxHalf);
		float tangentSquared = (float)(tangentValue * tangentValue);
		double span = (double)width - (double)_zoom;
		float spanFloat = (float)span;
		float squared = (float)(span * (double)spanFloat);
		double numerator = (double)tangentSquared * rows * (double)_focalLength * 2.0 -
		                   sqrt(((double)_focalLength * (double)_focalLength * 4.0 + rowsSquared) * (double)tangentSquared - (double)squared) *
		                   (double)spanFloat;
		double denominator = (double)tangentSquared * rowsSquared - (double)squared;
		float angle = (float)atan2(numerator / denominator, 1.0);

		if (unroundedMax > (double)angle)
			_tiltConstrainMax = angle;

		angle = -angle;
		if (!(unroundedMin >= (double)angle))
			_tiltConstrainMin = angle;
	} else if (_projectionKind) {
		_tiltConstrainMin = (float)((double)_halfFieldOfView + (double)tiltMin);
		_tiltConstrainMax = (float)((double)tiltMax - (double)_halfFieldOfView);

		double rows = (double)(_height - 1);
		double rowsSquared = rows * rows;
		double tangentSquared = tan((double)maxHalf);

		tangentSquared = tangentSquared * tangentSquared;

		double span = (double)width - (double)_zoom;
		float squared = (float)(span * span);
		double numerator = tangentSquared * rows * (double)_focalLength * 2.0 -
		                   span * sqrt(((double)_focalLength * (double)_focalLength * 4.0 + rowsSquared) * tangentSquared - (double)squared);
		double denominator = tangentSquared * rowsSquared - (double)squared;
		double result = atan2(numerator / denominator, 1.0);
		float angle = (float)result;

		if (!(result >= (double)_tiltConstrainMax))
			_tiltConstrainMax = angle;

		angle = (float)-(double)angle;
		if ((double)angle > (double)_tiltConstrainMin)
			_tiltConstrainMin = angle;
	} else {
		float halfHeight = (float)((double)(_height - 1) * 0.5);

		_tiltConstrainMin = (float)(tiltInset(halfHeight, _focalLength, tiltMin) + (double)tiltMin);
		_tiltConstrainMax = (float)((double)tiltMax - tiltInset(halfHeight, _focalLength, tiltMax));
	}

	if (_tiltConstrainMin > _tiltConstrainMax) {
		_tiltConstrainMax = (float)(((double)_tiltConstrainMin + (double)_tiltConstrainMax) * 0.5);
		_tiltConstrainMin = _tiltConstrainMax;
	}
}

void PanoramaModel::constrainTiltInset() {
	uint32 flags = _limitFlags;
	float tilt;

	if ((flags & kLimitFovMax) && _clampTiltFlag)
		flags |= kLimitTiltHigh | kLimitTiltLow;
	else
		flags &= 0xFFF3;

	tilt = _tilt;
	_limitFlags = flags;
	if (!(_tilt > _tiltConstrainMax)) {
		// The 5.02 code also takes the lower limit for a tilt that cannot be compared.
		if (_version >= QuickTime::kVersion5_02 ? !(tilt >= _tiltConstrainMin) : (_tiltConstrainMin > tilt)) {
			_limitFlags |= kLimitTiltLow;
			tilt = _tiltConstrainMin;
		}
	} else {
		_limitFlags |= kLimitTiltHigh;
		tilt = _tiltConstrainMax;
	}

	_tilt = tilt;
	_sinTilt = (float)sin((double)tilt);
	_cosTilt = (float)cos((double)tilt);
	_tanTop = (float)tan((double)_halfFieldOfView + (double)tilt);
	_tanBottom = (float)tan((double)tilt - (double)_halfFieldOfView);
}

void PanoramaModel::constrainPan() {
	if (!_hasTiles)
		return;

	int extent = !_tiles.rotated ? _tiles.tileRows * _tiles.tileWidth : _tiles.tileColumns * _tiles.tileHeight;
	float imageWidth = (float)extent;

	if (_version >= QuickTime::kVersion5_02) {
		// The upper edge and the distance from the lower edge are kept unrounded; only the lower
		// edge is a float.
		if (!_fullCircle) {
			updateVisibleWidth();

			uint32 flags = _limitFlags;

			if ((flags & kLimitFovMax) && _clampPanFlag)
				flags |= kLimitPanHigh | kLimitPanLow;
			else
				flags &= 0xFFFC;

			_limitFlags = flags;

			float lowest = (float)(panToPixel(_panMin) + (double)_visibleHalfWidth);
			double highest = panToPixel(_panMax) - (double)_visibleHalfWidth;

			if (_panWraps) {
				double difference = (double)_panPixel - (double)lowest;

				if (!(difference >= 0.0)) {
					double other = (highest - (double)_panPixel) - (double)imageWidth;

					if (!(difference >= other)) {
						lowest = (float)((double)lowest - (double)imageWidth);
						highest = highest - (double)imageWidth;
					}
				}
			}

			if (lowest >= _panPixel) {
				_limitFlags |= kLimitPanLow;
				_panPixel = (float)((double)lowest + 1.0f);
			}

			if (!(highest > (double)_panPixel)) {
				_limitFlags |= kLimitPanHigh;
				_panPixel = (float)(highest - 1.0f);

				if (_limitFlags & kLimitPanLow)
					_panPixel = (float)((highest + (double)lowest) * 0.5f);
			}
		}

		if (!(_panPixel >= 0.0f) || _panPixel >= imageWidth) {
			double remainder = fmod((double)_panPixel, (double)imageWidth);

			_panPixel = (float)remainder;
			if (!(remainder >= 0.0))
				_panPixel = (float)(remainder + (double)imageWidth);
		}

		return;
	}

	if (!_fullCircle) {
		updateVisibleWidth();

		uint32 flags = _limitFlags;

		if ((flags & kLimitFovMax) && _clampPanFlag)
			flags |= kLimitPanHigh | kLimitPanLow;
		else
			flags &= 0xFFFC;

		_limitFlags = flags;

		float lowest = (float)(panToPixel(_panMin) + (double)_visibleHalfWidth);
		float highest = (float)(panToPixel(_panMax) - (double)_visibleHalfWidth);

		if (_panWraps) {
			double differenceValue = (double)_panPixel - (double)lowest;
			float difference = (float)differenceValue;

			if (!(differenceValue >= 0.0)) {
				double other = ((double)highest - (double)_panPixel) - (double)imageWidth;

				if (other > (double)difference) {
					lowest = (float)((double)lowest - (double)imageWidth);
					highest = (float)((double)highest - (double)imageWidth);
				}
			}
		}

		if (!(_panPixel > lowest)) {
			_limitFlags |= kLimitPanLow;
			_panPixel = (float)((double)lowest + 1.0);
		}

		if (_panPixel >= highest) {
			_limitFlags |= kLimitPanHigh;
			_panPixel = (float)((double)highest - 1.0);

			if (_limitFlags & kLimitPanLow)
				_panPixel = (float)(((double)highest + (double)lowest) * 0.5);
		}
	}

	if (_panPixel < 0.0f || _panPixel >= imageWidth) {
		_panPixel = (float)fmod((double)_panPixel, (double)imageWidth);
		if (_panPixel < 0.0f)
			_panPixel = (float)((double)_panPixel + (double)imageWidth);
	}
}

void PanoramaModel::setFieldOfView(float fieldOfView) {
	_previousHalfFieldOfView = _halfFieldOfView;
	_halfFieldOfView = (float)((double)fieldOfView * 0.5);
	constrainAll();
}

void PanoramaModel::setTilt(float tilt) {
	// A tilt that is the one that the view has leaves it alone.
	if ((double)_tilt < (double)tilt || (double)_tilt > (double)tilt) {
		_previousTiltA = _previousTiltB;
		_previousTiltB = tilt;
		_tilt = tilt;
		constrainTilt();

		if (!_fullCircle)
			constrainPan();
	}
}

void PanoramaModel::setPan(float pan) {
	_previousPanPixel = _panPixel;
	_panPixel = (float)panToPixel(pan);
	constrainPan();
}

double PanoramaModel::tiltToY(float tilt) const {
	if (_version >= QuickTime::kVersion5_02) {
		// Only the top of the tilt range is a float; the bottom stays unrounded and so does the
		// result.
		float topFloat = (float)tiltTop();
		double bottomValue = tiltBottom();
		float heightFloat = (float)(_tiles.tileColumns * _tiles.tileHeight);

		if (_projectionKind == 0)
			return ((double)topFloat - (double)tilt) * (double)heightFloat / ((double)topFloat - bottomValue);

		float tanBottomFloat = (float)tan(bottomValue);
		double ratio = (tan((double)tilt) - (double)tanBottomFloat) / (tan((double)topFloat) - (double)tanBottomFloat);

		return (1.0 - ratio) * (double)heightFloat;
	}

	float top = (float)tiltTop();
	float bottom = (float)tiltBottom();
	float result;
	// The 4.1.2 code takes the height of the tile columns instead of the projection height.
	float height = inset() ? (float)(_tiles.tileColumns * _tiles.tileHeight) : _projectionHeight;

	if (_projectionKind == 0) {
		result = (float)((((double)top - (double)tilt) / ((double)top - (double)bottom)) * (double)height);
	} else {
		double tanTopValue = tan((double)top);
		double tanBottomValue = tan((double)bottom);
		double tanTilt = tan((double)tilt);
		double ratio = (tanTilt - tanBottomValue) / (tanTopValue - tanBottomValue);

		result = (float)((1.0f - ratio) * (double)height);
	}

	return (double)result;
}

double PanoramaModel::yToTilt(float y) const {
	if (_version >= QuickTime::kVersion5_02) {
		float topFloat = (float)tiltTop();
		double bottomValue = tiltBottom();
		float heightFloat = (float)(_tiles.tileColumns * _tiles.tileHeight);

		if (_projectionKind == 0)
			return (double)topFloat - ((double)topFloat - bottomValue) * (double)y / (double)heightFloat;

		double tanBottomValue = tan(bottomValue);
		double tanTopValue = tan((double)topFloat);

		return atan2(tanBottomValue + (tanTopValue - tanBottomValue) * (1.0f - (double)y / (double)heightFloat), 1.0);
	}

	float top = (float)tiltTop();
	float bottom = (float)tiltBottom();
	float result;
	float height = inset() ? (float)(_tiles.tileColumns * _tiles.tileHeight) : _projectionHeight;

	if (_projectionKind == 0) {
		result = (float)((double)top - ((double)top - (double)bottom) / (double)height * (double)y);
	} else {
		double tanTopValue = tan((double)top);
		double tanBottomValue = tan((double)bottom);
		double ratio = 1.0f - (double)y / (double)height;

		result = (float)atan2(tanBottomValue + ratio * (tanTopValue - tanBottomValue), 1.0);
	}

	return (double)result;
}

void PanoramaModel::projectPoint(int x, int y, float &panPixelOut, float &tiltPixelOut) const {
	int width = _width - 1;
	int height = _height - 1;
	float dx = (float)((double)x - (double)width * 0.5);
	double verticalTerm = (double)y - (double)height * 0.5;
	float py = (float)verticalTerm;
	int extent = !_tiles.rotated ? _tiles.tileRows * _tiles.tileWidth : _tiles.tileColumns * _tiles.tileHeight;
	float imageWidth = (float)extent;
	double wrapped;

	if (_version >= QuickTime::kVersion5_02) {
		if (_projectionKind == 0) {
			float inverseFocal = (float)(1.0f / (double)_focalLength);

			panPixelOut = (float)((((double)_panRangeMax - pixelToPan(_panPixel)) + (double)inverseFocal * (double)dx) * (double)_horizontalScale);
			tiltPixelOut = (float)(((double)inverseFocal * (double)py - (double)_sinTilt / (double)_cosTilt) * (double)_verticalScale +
			                      (double)_verticalOffset);
		} else {
			double negSin = -(double)_sinTilt;
			double cosine = (double)_cosTilt;
			double denominator = (double)_focalLength * cosine - negSin * (double)py;
			double inverse = 1.0f / denominator;
			double numerator = (double)_focalLength * negSin + cosine * (double)py;
			float scaledX = (float)(inverse * (double)dx);
			float e = (float)(numerator * inverse);

			panPixelOut = (float)((((double)_panRangeMax - pixelToPan(_panPixel)) + atan2((double)scaledX, 1.0)) * (double)_horizontalScale);
			tiltPixelOut = (float)(((double)e / sqrt((double)scaledX * (double)scaledX + 1.0f)) * (double)_verticalScale + (double)_verticalOffset);
		}

		wrapped = (double)extent - (double)panPixelOut;
		panPixelOut = (float)wrapped;

		// The values that come out of the loops are in range for every view that is set up; a view
		// that is not cannot loop for ever.
		for (int guard = 0; guard < 1024 && wrapped >= (double)imageWidth; guard++) {
			wrapped = (double)panPixelOut - (double)imageWidth;
			panPixelOut = (float)wrapped;
		}

		for (int guard = 0; guard < 1024 && !(panPixelOut >= 0.0f); guard++) {
			wrapped = (double)imageWidth + (double)panPixelOut;
			panPixelOut = (float)wrapped;
		}

		return;
	}

	double tilted;

	if (_projectionKind == 0) {
		double inverseFocal = 1.0f / (double)_focalLength;

		dx = (float)((double)dx * inverseFocal);
		py = (float)(inverseFocal * (double)py);
		panPixelOut = (float)((((double)_panRangeMax - pixelToPan(_panPixel)) + (double)dx) * (double)_horizontalScale);
		tilted = ((double)py - (double)_sinTilt / (double)_cosTilt) * (double)_verticalScale;
	} else {
		double negSin = -(double)_sinTilt;
		double cosine = (double)_cosTilt;
		double denominator = (double)_focalLength * cosine - (double)py * negSin;
		double inverse = 1.0f / denominator;
		double numerator = cosine * (double)py + negSin * (double)_focalLength;

		dx = (float)((double)dx * inverse);

		float e = (float)(inverse * numerator);
		float panAngle = (float)((double)_panRangeMax - pixelToPan(_panPixel));

		panPixelOut = (float)((atan2((double)dx, 1.0) + (double)panAngle) * (double)_horizontalScale);
		tilted = (double)_verticalScale / sqrt((double)dx * (double)dx + 1.0f) * (double)e;
	}

	tiltPixelOut = (float)(tilted + (double)_verticalOffset);
	wrapped = (double)imageWidth - (double)panPixelOut;
	panPixelOut = (float)wrapped;

	if (wrapped >= (double)imageWidth) {
		double value = (double)panPixelOut;

		for (int guard = 0; guard < 1024; guard++) {
			value = value - (double)imageWidth;
			if (!(value >= (double)imageWidth))
				break;
		}

		panPixelOut = (float)value;
	}

	if (panPixelOut < 0.0f) {
		double value = (double)panPixelOut;

		for (int guard = 0; guard < 1024; guard++) {
			value = value + (double)imageWidth;
			if (!(value < 0.0))
				break;
		}

		panPixelOut = (float)value;
	}
}

void PanoramaModel::projectViewPoint(int x, int y, float &panPixelOut, float &tiltPixelOut) const {
	if (_width <= 0 || _height <= 0) {
		tiltPixelOut = 0.0f;
		panPixelOut = 0.0f;
		return;
	}

	if (x < 0)
		x = 0;
	else if (!(_width > x))
		x = _width - 1;

	if (y < 0)
		y = 0;
	else if (!(_height > y))
		y = _height - 1;

	projectPoint(x, y, panPixelOut, tiltPixelOut);
}

void PanoramaModel::anglesToPoint(float panPixel, float tiltY, float &h, float &v) const {
	int width = _width;
	int height = _height;
	float x;
	float y;

	if (_version >= QuickTime::kVersion5_02) {
		float currentPan = pan();
		double currentTilt = (double)_tilt;
		float tanHalf = (float)tan((double)_halfFieldOfView);
		float delta = (float)((double)currentPan - (double)panPixel / (double)_horizontalScale);
		double scaled = ((1.0f - ((double)tiltY + (double)tiltY) / (double)_projectionHeight) * (double)_tanHalfTiltRange) / cos((double)delta);
		double angle = atan2(scaled, 1.0);
		double tanTilt = tan(currentTilt - angle);
		float horizontal = (float)(tan((double)delta) * ((double)_sinTilt * tanTilt + (double)_cosTilt) / ((double)width / (double)height * (double)tanHalf));

		y = (float)((tanTilt / (double)tanHalf + 1.0f) * 0.5f);
		x = (float)(((double)horizontal + 1.0f) * 0.5f);
	} else if (inset()) {
		double currentPan = pixelToPan(_panPixel);
		double tanHalf = tan((double)_halfFieldOfView);
		double delta = currentPan - (double)panPixel / (double)_horizontalScale;
		double scaled = ((double)tiltY / (double)_projectionHeight * -2.0 + 1.0) / cos(delta);
		double angle = atan2(scaled * (double)_tanHalfTiltRange, 1.0);
		float tanTilt = (float)tan((double)_tilt - angle);
		double aspect = (double)width / (double)height;
		double horizontal = tan(delta) * (((double)_sinTilt * (double)tanTilt + (double)_cosTilt) / (aspect * tanHalf));

		y = (float)((double)tanTilt / tanHalf * 0.5 + 0.5);
		x = (float)(horizontal * 0.5 + 0.5);
	} else {
		double currentPan = pixelToPan(_panPixel);
		float currentTilt = _tilt;
		float aspect = (float)((double)width / (double)height);
		float tanHalf = (float)tan((double)_halfFieldOfView);
		float delta = (float)(currentPan - (double)panPixel / (double)_horizontalScale);
		double scaled = (double)tiltY / (double)_projectionHeight * -2.0f + 1.0f;
		float argument = (float)((double)_tanHalfTiltRange * (scaled / cos((double)delta)));
		double tiltDelta = (double)currentTilt - atan2((double)argument, 1.0);
		double tanTiltDelta = tan(tiltDelta);
		double tanDelta = tan((double)delta);
		double horizontal = tanDelta * ((double)_sinTilt * tanTiltDelta + (double)_cosTilt) / ((double)tanHalf * (double)aspect);

		y = (float)(tanTiltDelta / (double)tanHalf * 0.5 + 0.5f);
		x = (float)(horizontal * 0.5 + 0.5f);
	}

	v = (float)((double)(int)(int16)height * (double)y);
	h = (float)((double)(int)(int16)width * (double)x);
}

void PanoramaModel::visiblePanRange(int &first, int &last) const {
	int extent = !_tiles.rotated ? _tiles.tileRows * _tiles.tileWidth : _tiles.tileColumns * _tiles.tileHeight;
	bool spansFullCircle;

	if (_version >= QuickTime::kVersion5_02)
		spansFullCircle = !(fabs((double)_panRangeMax - (double)_panRangeMin - kTwoPi) >= 0.0001);
	else
		spansFullCircle = isFullCircle((float)((double)_panRangeMax - (double)_panRangeMin));

	updateVisibleWidth();

	int16 low;
	int16 high;

	if (_tiles.rotated) {
		low = (int16)(ftol32((double)_panPixel - (double)_visibleHalfWidth) - 1);
		high = (int16)(ftol32((double)_panPixel + (double)_visibleHalfWidth) + 1);

		if (spansFullCircle) {
			if (!((int)high < extent))
				high = (int16)(high - (int16)extent);

			if (low < 0)
				low = (int16)(low + (int16)extent);
		}
	} else {
		// The pan of an upright canvas runs from its right edge.
		double size = (double)extent;

		low = (int16)ftol32(size - ((double)_panPixel + (double)_visibleHalfWidth) - 1.0);
		high = (int16)ftol32(size - ((double)_panPixel - (double)_visibleHalfWidth) + 1.0);

		if (spansFullCircle) {
			if (!((int)high < extent))
				high = (int16)(high - (int16)extent);

			if (low < 0)
				low = (int16)(low + (int16)extent);
		} else {
			if (!((int)high < extent))
				high = (int16)(extent - 1);

			if (low < 0)
				low = 0;
		}
	}

	first = low;
	last = high;
}

} // End of namespace QuickTimeVr
