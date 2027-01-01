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

// The limits and the matrices are worked out in doubles and stored as floats, in the order that the
// original did.
#if defined(__clang__)
#pragma STDC FP_CONTRACT OFF
#elif defined(_MSC_VER)
#pragma fp_contract(off)
#elif defined(__GNUC__)
#pragma GCC optimize("fp-contract=off")
#endif

#include "common/util.h"

#include "video/quicktime/vr/cubic_camera.h"
#include "video/quicktime/vr/numerics.h"

namespace QuickTimeVr {

namespace {

const float kHalfPi = 1.5707964f;
const float kHalfPiBelow = 1.5707963f;
const float kTwoPi = 6.2831855f;
const float kOneDegree = 0.017453292f;
const float kMaxFieldOfView = 3.0f;

// A tilt bound beyond these counts as open.
const float kTiltOpen = 15706.392578125f;

// Pi with the digits that the original wrote.
const double kPi = 3.1415926535898;

const double kInfinity = HUGE_VAL;

// The comparison "a == b" that is also true when one of the numbers is not a number.
bool equalOrUnordered(double value, float reference) {
	return !(value > reference) && !(value < reference);
}

} // End of anonymous namespace

CubicCamera::CubicCamera(int width, int height) : _width(width), _height(height) {
	_pan = 0.0f;
	_tilt = 0.0f;
	_fieldOfView = 1.0f;
	updateFocalLength();
	_panRangeMin = 0.0f;
	_panRangeMax = kTwoPi;
	_tiltRangeMin = -kHalfPi;
	_tiltRangeMax = kHalfPi;
	_tiltClampMin = -kHalfPi;
	_tiltClampMax = kHalfPi;
	_viewLimitsWrap = true;
	_panWraps = true;
	_panLimitMin = 0.0f;
	_panLimitMax = kTwoPi;
	_tanHalfPanSpan = (float)kInfinity;
	_tiltLimitMax = kHalfPi;
	_tiltViewMax = kHalfPi;
	_tiltLimitMin = -kHalfPi;
	_fovMax = kMaxFieldOfView;
	_fovMaxEffective = kMaxFieldOfView;
	_tiltViewMin = -kHalfPi;
	_fovMin = kOneDegree;
}

void CubicCamera::setSize(int width, int height) {
	bool changed = width != _width || height != _height;

	_width = width;
	_height = height;
	if (changed) {
		updateMaxFieldOfView();
		updateFocalLength();
		constrain(true);
	}
}

// The focal length that makes the field of view fit the height of the picture.
void CubicCamera::updateFocalLength() {
	_focalLength = (float)((double)(_height - 1) * 0.5 / tan((double)_fieldOfView * 0.5));
}

// A view that does not go around cannot be wider than its pan range is.
void CubicCamera::updateMaxFieldOfView() {
	if (_panWraps || _tanHalfPanSpan >= kInfinity) {
		_fovMaxEffective = _fovMax;
		return;
	}

	float focalLength = (float)((double)(_width - 1) * 0.5 / (double)_tanHalfPanSpan);
	double halfAngle = atan2((double)(_height - 1) * 0.5 / focalLength, 1.0);

	_fovMaxEffective = (float)(halfAngle + halfAngle);
	if (_fovMaxEffective > _fovMax)
		_fovMaxEffective = _fovMax;
}

// The range that the tilt of the centre of the view stays in: the limits of the tilt less what the
// field of view needs of them, and for a pan that does not go around, less what the corners of its
// range allow.
void CubicCamera::updateTiltViewRange() {
	double tiltLow = _tiltLimitMin;
	float lowLimit = _tiltLimitMin;
	float highLimit = _tiltLimitMax;

	if (!_panWraps && cubicLess(_tanHalfPanSpan, kInfinity)) {
		double spanReach = (double)_focalLength * (double)_tanHalfPanSpan;
		double ratio = cos((double)_fieldOfView * 0.5) * (double)(_width - 1) / (spanReach + spanReach);
		float ratioFloat = (float)ratio;
		double tiltBound = 0.0;

		if (cubicLessOrEqual(ratio, 1.0f))
			tiltBound = acos((double)ratioFloat);

		if (highLimit > tiltBound)
			highLimit = (float)tiltBound;

		float negativeBound = (float)-tiltBound;

		tiltLow = lowLimit;
		if (cubicLess(lowLimit, negativeBound))
			tiltLow = negativeBound;
	}

	double halfFieldOfView = (double)_fieldOfView * 0.5;

	if (!(equalOrUnordered(highLimit, kHalfPi) && _panWraps))
		highLimit = (float)((double)highLimit - halfFieldOfView);

	if (equalOrUnordered(tiltLow, -kHalfPi) && _panWraps)
		_tiltViewMin = (float)tiltLow;
	else
		_tiltViewMin = (float)(tiltLow + halfFieldOfView);

	_tiltViewMax = highLimit;
}

double CubicCamera::wrapAngle(float angle, float rangeMin, float rangeMax) {
	if (!cubicLess(angle, rangeMin) && cubicLess(angle, rangeMax))
		return angle;

	float range = (float)((double)rangeMax - (double)rangeMin);
	double offset = (double)angle - (double)rangeMin;
	int32 wholeRanges = ftol32(offset / (double)range);
	double wrapped = offset - (double)wholeRanges * (double)range;

	if (cubicLess(wrapped, 0.0))
		wrapped = wrapped + (double)range;

	return wrapped + (double)rangeMin;
}

// Bring the view inside its limits. The field of view is only checked when it changed. A tilt that
// is above and below at the same time goes to the middle, and so does a pan that does not go
// around.
int CubicCamera::constrain(bool fieldOfViewChanged) {
	int flags = 0;

	if (fieldOfViewChanged) {
		if (cubicLess(_fieldOfView, _fovMin)) {
			flags = kConstrainFovMin;
			_fieldOfView = _fovMin;
		}

		if (_fieldOfView > _fovMaxEffective) {
			flags |= kConstrainFovMax;
			_fieldOfView = _fovMaxEffective;
		}

		if (flags & (kConstrainFovMin | kConstrainFovMax))
			updateFocalLength();

		updateTiltViewRange();
	}

	if (_tilt > _tiltViewMax) {
		flags |= kConstrainTiltHigh;
		_tilt = _tiltViewMax;
	}

	if (cubicLess(_tilt, _tiltViewMin)) {
		flags |= kConstrainTiltLow;
		_tilt = _tiltViewMin;
	}

	if ((flags & (kConstrainTiltHigh | kConstrainTiltLow)) == (kConstrainTiltHigh | kConstrainTiltLow))
		_tilt = (float)(((double)_tiltViewMax + (double)_tiltViewMin) * 0.5);

	if (_panWraps) {
		_pan = (float)wrapAngle(_pan, _panRangeMin, _panRangeMax);
		return flags;
	}

	// A pan that does not go around keeps the whole width of the picture inside the pan limits; the
	// picture is widest at its edge furthest from the horizon.
	double cosine = cos(fabs((double)_tilt) + (double)_fieldOfView * 0.5);

	if (cubicLess(cosine, 0.0))
		cosine = 0.0;

	double reach = cosine * (double)_focalLength;
	double panReach = atan2((double)(_width - 1) / (reach + reach), 1.0);
	double highPan = (double)_panLimitMax - panReach;

	if (cubicLess(highPan, _pan)) {
		_pan = (float)highPan;
		flags |= kConstrainPanHigh;
	}

	double lowPan = panReach + (double)_panLimitMin;

	if (lowPan > _pan) {
		_pan = (float)lowPan;
		flags |= kConstrainPanLow;
	}

	if ((flags & (kConstrainPanHigh | kConstrainPanLow)) == (kConstrainPanHigh | kConstrainPanLow))
		_pan = (float)(((double)_panLimitMax + (double)_panLimitMin) * 0.5);

	return flags;
}

int CubicCamera::setViewLimits(bool wrap, float panMin, float panMax, float tiltMin, float tiltMax) {
	int openBounds = 0;

	// The original compares the lower bound with a high mark and the upper bound with a low one, so
	// that every tilt that a node can have counts as open and becomes the pole.
	if (cubicLessOrEqual(tiltMin, kTiltOpen)) {
		tiltMin = wrap ? -kHalfPi : -kHalfPiBelow;
		openBounds = 1;
	}

	if (!cubicLess(tiltMax, -kTiltOpen)) {
		tiltMax = wrap ? kHalfPi : kHalfPiBelow;
		openBounds |= 2;
	}

	switch (openBounds) {
	case 0:
		_tiltClampMin = tiltMin;
		_tiltClampMax = tiltMax;
		break;

	case 1:
		_tiltClampMin = (float)(-kPi - (double)tiltMax);
		_tiltClampMax = tiltMax;
		break;

	case 2:
		_tiltClampMin = tiltMin;
		_tiltClampMax = (float)(kPi - (double)tiltMin);
		break;

	default:
		_tiltClampMin = (float)-kInfinity;
		_tiltClampMax = (float)kInfinity;
		break;
	}

	_viewLimitsWrap = wrap;
	_panRangeMin = panMin;
	_panRangeMax = panMax;
	_tiltRangeMin = tiltMin;
	_tiltRangeMax = tiltMax;
	setPanLimits(wrap, panMin, panMax);

	return setTiltLimits(tiltMin, tiltMax);
}

void CubicCamera::getViewLimits(bool &wrap, float &panMin, float &panMax, float &tiltMin, float &tiltMax) const {
	wrap = _viewLimitsWrap;
	panMin = _panRangeMin;
	panMax = _panRangeMax;
	tiltMin = _tiltRangeMin;
	tiltMax = _tiltRangeMax;
}

void CubicCamera::setPanLimits(bool wrap, float panMin, float panMax) {
	if (cubicLess(panMin, _panRangeMin))
		panMin = _panRangeMin;

	if (panMax > _panRangeMax)
		panMax = _panRangeMax;

	_panWraps = wrap;
	_panLimitMin = panMin;
	_panLimitMax = panMax;

	// The tangent of half the span tells how wide a view can be inside a pan range that does not go
	// around; half a turn or more does not limit it.
	if (wrap) {
		_tanHalfPanSpan = (float)kInfinity;
	} else {
		double halfSpan = ((double)panMax - (double)panMin) * 0.5;

		if (cubicLess(halfSpan, kHalfPi))
			_tanHalfPanSpan = (float)tan(halfSpan);
		else
			_tanHalfPanSpan = (float)kInfinity;
	}

	updateMaxFieldOfView();
}

void CubicCamera::getPanLimits(bool &wrap, float &panMin, float &panMax) const {
	wrap = _panWraps;
	panMin = _panLimitMin;
	panMax = _panLimitMax;
}

// An upper limit that is beyond the clamp is replaced by the lower clamp, as the original does.
int CubicCamera::setTiltLimits(float tiltMin, float tiltMax) {
	if (cubicLess(tiltMin, _tiltClampMin))
		tiltMin = _tiltClampMin;

	if (tiltMax > _tiltClampMax)
		tiltMax = _tiltClampMin;

	double tiltSpan = (double)tiltMax - (double)tiltMin;

	_tiltLimitMin = tiltMin;
	_tiltLimitMax = tiltMax;
	if (cubicLess(tiltSpan, _fovMax))
		_fovMax = (float)tiltSpan;

	updateMaxFieldOfView();
	updateTiltViewRange();
	return constrain(false);
}

void CubicCamera::getTiltLimits(float &tiltMin, float &tiltMax) const {
	tiltMin = _tiltLimitMin;
	tiltMax = _tiltLimitMax;
}

void CubicCamera::setFieldOfViewLimits(float fovMin, float fovMax) {
	if (cubicLess(fovMin, kOneDegree))
		fovMin = kOneDegree;

	float tiltSpan = (float)((double)_tiltLimitMax - (double)_tiltLimitMin);
	double newMax = fovMax;

	if (fovMax > tiltSpan)
		newMax = tiltSpan;

	if (newMax > kMaxFieldOfView)
		newMax = kMaxFieldOfView;

	_fovMin = fovMin;
	_fovMax = (float)newMax;
	updateMaxFieldOfView();
}

void CubicCamera::getFieldOfViewLimits(float &fovMin, float &fovMax) const {
	fovMin = _fovMin;
	fovMax = _fovMax;
}

int CubicCamera::setView(float pan, float tilt, float fieldOfView) {
	bool fieldOfViewChanged = false;

	_pan = pan;
	_tilt = tilt;
	if ((double)fieldOfView < 0.0 || (double)fieldOfView > 0.0) {
		double previous = _fieldOfView;

		_fieldOfView = fieldOfView;
		if (previous < (double)fieldOfView || previous > (double)fieldOfView) {
			updateFocalLength();
			fieldOfViewChanged = true;
		}
	}

	return constrain(fieldOfViewChanged);
}

// The rotation by the pan and the tilt, and the camera: the plane of the picture is at the focal
// length and the x of the picture runs the other way.
void CubicCamera::viewMatrix(CubicMatrix &matrix) const {
	CubicMatrix rotationY;
	CubicMatrix rotationX;
	CubicMatrix rotation;
	CubicMatrix intrinsic;

	cubicRotationY(-_pan, rotationY);
	cubicRotationX(-_tilt, rotationX);
	cubicMultiply(rotationY, rotationX, rotation);

	intrinsic.m[0] = -_focalLength;
	intrinsic.m[1] = 0.0f;
	intrinsic.m[2] = 0.0f;
	intrinsic.m[3] = 0.0f;
	intrinsic.m[4] = _focalLength;
	intrinsic.m[5] = 0.0f;
	intrinsic.m[6] = (float)((double)(_width - 1) * 0.5);
	intrinsic.m[7] = (float)((double)(_height - 1) * 0.5);
	intrinsic.m[8] = 1.0f;
	cubicMultiply(rotation, intrinsic, matrix);
}

void cubicDefaultFace(uint index, CubicFace &face) {
	// The orientations (w, x, y, z) of the faces after the first, which is the identity; the sixth
	// is the identity again.
	static const float kCycle[6][4] = {
		{0.70710677f, 0.0f, -0.70710677f, 0.0f},
		{0.0f, 0.0f, 1.0f, 0.0f},
		{0.70710677f, 0.0f, 0.70710677f, 0.0f},
		{0.70710677f, 0.70710677f, 0.0f, 0.0f},
		{0.70710677f, -0.70710677f, 0.0f, 0.0f},
		{1.0f, 0.0f, 0.0f, 0.0f}
	};

	face = CubicFace();
	if (index == 0)
		return;

	const float *cycle = kCycle[(index - 1) % 6];

	face.w = cycle[0];
	face.x = cycle[1];
	face.y = cycle[2];
	face.z = cycle[3];
}

namespace {

// The rotation of a quaternion (w, x, y, z), with the sums formed as the original did: each pair is
// added once and the sum doubled.
void quaternionMatrix(float w, float x, float y, float z, CubicMatrix &out) {
	double xx = (double)x * x;
	double yy = (double)y * y;
	double zz = (double)z * z;
	double sum = zz + yy;

	out.m[0] = (float)(1.0 - (sum + sum));
	sum = zz + xx;
	out.m[4] = (float)(1.0 - (sum + sum));
	sum = yy + xx;
	out.m[8] = (float)(1.0 - (sum + sum));

	double yx = (double)y * x;
	double zw = (double)z * w;

	sum = zw + yx;
	out.m[1] = (float)(sum + sum);
	sum = yx - zw;
	out.m[3] = (float)(sum + sum);

	double zy = (double)z * y;
	double wx = (double)w * x;

	sum = wx + zy;
	out.m[5] = (float)(sum + sum);
	sum = zy - wx;
	out.m[7] = (float)(sum + sum);

	double zx = (double)z * x;
	double yw = (double)y * w;

	sum = yw + zx;
	out.m[6] = (float)(sum + sum);
	sum = zx - yw;
	out.m[2] = (float)(sum + sum);
}

} // End of anonymous namespace

// The quaternion is brought to unit length, and the square of its length scales the focal length of
// the face, which is half its height. The scalar part is negated to turn the rotation back; the
// matrix is the inverse of the camera of the face times the transposed rotation.
void cubicFaceMatrix(int width, int height, const CubicFace &face, CubicMatrix &matrix) {
	float half = (float)((double)(uint32)(height - 1) * 0.5);
	float source[4] = {face.w, face.x, face.y, face.z};
	float normalized[4] = {0.0f, 0.0f, 0.0f, 0.0f};
	double length = cubicNormalize(source, normalized, 4);
	float focalLength = (float)(length * length * half);
	CubicMatrix rotation;

	quaternionMatrix(-normalized[0], normalized[1], normalized[2], normalized[3], rotation);

	float centerX = (float)((double)half * face.centerX);
	float centerY = (float)-((double)half * face.centerY);

	// The inverse of the camera of the face, from a pixel of the face to a ray.
	CubicMatrix intrinsic;
	double reciprocal = 1.0 / focalLength;
	double horizontalScale = (double)face.aspect / focalLength;

	intrinsic.m[1] = 0.0f;
	intrinsic.m[2] = 0.0f;
	intrinsic.m[5] = 0.0f;
	intrinsic.m[8] = 1.0f;
	intrinsic.m[0] = (float)-horizontalScale;
	intrinsic.m[3] = (float)-(horizontalScale * face.skew);
	intrinsic.m[4] = (float)reciprocal;
	intrinsic.m[6] = (float)(((double)(uint32)(width - 1) * 0.5 - centerX) * horizontalScale);
	intrinsic.m[7] = (float)-(((double)(uint32)(height - 1) * 0.5 - centerY) * reciprocal);

	CubicMatrix transposed;

	transposed.m[0] = rotation.m[0];
	transposed.m[1] = rotation.m[3];
	transposed.m[2] = rotation.m[6];
	transposed.m[3] = rotation.m[1];
	transposed.m[4] = rotation.m[4];
	transposed.m[5] = rotation.m[7];
	transposed.m[6] = rotation.m[2];
	transposed.m[7] = rotation.m[5];
	transposed.m[8] = rotation.m[8];
	cubicMultiply(intrinsic, transposed, matrix);
}

bool cubicProjectToFace(const CubicMatrix &projection, int width, int height, float x, float y, float &faceX, float &faceY) {
	CubicMatrix inverse;

	for (int i = 0; i < 9; i++)
		inverse.m[i] = 0.0f;

	cubicInvert(projection, inverse);

	float projected[3];

	cubicTransformPoint(inverse, x, y, projected);
	if (!((double)projected[2] > 0.0))
		return false;

	float u = (float)((double)projected[0] / (double)projected[2]);
	float v = (float)((double)projected[1] / (double)projected[2]);

	// The last row and the last column of the face are not shown by this: a point is on the face
	// from its first pixel to the one before the last.
	if (0 > u || cubicLessOrEqual(width - 1, u) || 0 > v || cubicLessOrEqual(height - 1, v))
		return false;

	faceX = u;
	faceY = v;
	return true;
}

} // End of namespace QuickTimeVr
