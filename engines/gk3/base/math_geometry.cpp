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

#include "common/textconsole.h"
#include "common/util.h"

#include "gk3/base/byte_lerp.h"
#include "gk3/base/chop_float.h"
#include "gk3/base/color_lerp.h"
#include "gk3/base/rect.h"
#include "gk3/base/rect_list.h"
#include "gk3/base/vec2.h"
#include "gk3/base/vec3.h"
#include "gk3/base/vec4.h"
#include "gk3/base/vector3.h"

namespace Gk3 {

static const double kVec2ApproxEqualTolerance = 0.0000009999999974752427;
static const float kTwoPi = 6.2831855f;

const Vec2 Vec2::zero = { 0.0f, 0.0f };
const Vec2 Vec2::one = { 1.0f, 1.0f };
const Vec2 Vec2::invalid = { 2147483648.0f, 2147483648.0f };

bool Vec2::isApproxEqual(const Vec2 *other) const {
	return fabs(x - other->x) < kVec2ApproxEqualTolerance && fabs(y - other->y) < kVec2ApproxEqualTolerance;
}

bool Vec2::isNear(const Vec2 *other, float distance) const {
	return distance > fabs(chopSub(x, other->x)) && distance > fabs(chopSub(y, other->y));
}

float Vec2::length() const {
	return (float)sqrt((double)chopAdd(chopMul(x, x), chopMul(y, y)));
}

float Vec2::headingTo(const Vec2 *other) const {
	Vec2 direction;

	direction.x = chopSub(other->x, x);
	direction.y = chopSub(other->y, y);
	direction.normalize();
	return direction.getHeading();
}

float Vec2::distanceTo(const Vec2 *other) const {
	Vec2 delta;

	delta.x = chopSub(x, other->x);
	delta.y = chopSub(y, other->y);
	return delta.length();
}

float Vec2::distanceSquared(const Vec2 *other) const {
	float deltaX = x - other->x;
	float deltaY = y - other->y;
	return deltaX * deltaX + deltaY * deltaY;
}

void Vec2::normalize() {
	float magnitude = sqrtf(x * x + y * y);
	if (magnitude != 0.0f) {
		x = 1.0f / magnitude * x;
		y = 1.0f / magnitude * y;
	}
}

double Vec2::crtAcos(float value) {
	if (value > -1.0f && value < 1.0f) {
		float sum = 1.0f + value;
		float difference = 1.0f - value;
		float product = sum * difference;
		float root = sqrtf(product);

		return atan2((double)root, (double)value);
	}

	return acos((double)value);
}

float Vec2::getHeading() const {
	double result = crtAcos(y);

	if (x < 0.0f)
		return kTwoPi - result;

	return result;
}

const Vec3 Vec3::zero = { 0.0f, 0.0f, 0.0f };
const Vec3 Vec3::one = { 1.0f, 1.0f, 1.0f };
const Vec3 Vec3::huge = { 2147483648.0f, 2147483648.0f, 2147483648.0f };

Vec3 Vec3::minimum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = second.x >= first.x ? first.x : second.x;
	result.y = second.y >= first.y ? first.y : second.y;
	result.z = second.z >= first.z ? first.z : second.z;
	return result;
}

Vec3 Vec3::maximum(const Vec3 &first, const Vec3 &second) {
	Vec3 result;

	result.x = first.x >= second.x ? first.x : second.x;
	result.y = first.y >= second.y ? first.y : second.y;
	result.z = first.z >= second.z ? first.z : second.z;
	return result;
}

const Vec4 Vec4::zero = { 0.0f, 0.0f, 0.0f, 0.0f };
const Vec4 Vec4::invalid = { 2147483648.0f, 2147483648.0f, 2147483648.0f, 2147483648.0f };

void Vec4::sortCorners() {
	if (minX > maxX) {
		float previous = minX;
		minX = maxX;
		maxX = previous;
	}

	if (minY > maxY) {
		float previous = minY;
		minY = maxY;
		maxY = previous;
	}
}

Vec2 Vec4::getCenter() const {
	Vec2 result;

	result.x = (maxX - minX) * 0.5f + minX;
	result.y = (minY - maxY) * 0.5f + maxY;
	return result;
}

Vec2 Vec4::center() const {
	return getCenter();
}

void Vec4::scaleAboutCenter(float scale) {
	Vec2 middle = center();
	float halfWidth = (middle.x - minX) * scale;
	float halfHeight = (middle.y - minY) * scale;

	minX = middle.x - halfWidth;
	minY = middle.y - halfHeight;
	maxX = middle.x + halfWidth;
	maxY = middle.y + halfHeight;
}

bool Vec4::contains(const Vec2 *point) const {
	return point->x >= minX && point->x <= maxX && point->y >= minY && point->y <= maxY;
}

bool Vec4::containsXZ(const float *point) const {
	return point[0] >= minX && point[0] <= maxX && point[2] >= minY && point[2] <= maxY;
}

Vec4 Vec4::operator*(float scale) const {
	Vec4 result;

	result.minX = scale * minX;
	result.minY = scale * minY;
	result.maxX = scale * maxX;
	result.maxY = scale * maxY;
	return result;
}

void Vec4::clampPointToRegion(const Vec2 *point, Vec2 *out) const {
	*out = *point;

	if (point->x >= minX) {
		if (point->x > maxX)
			out->x = maxX;
	} else {
		out->x = minX;
	}

	if (point->y >= maxY) {
		if (point->y > minY)
			out->y = minY;
	} else {
		out->y = maxY;
	}
}

bool Vec4::listContains(const Common::Array<Vec4> &list, const Vec2 *point) {
	for (uint32 i = 0; i < list.size(); i++) {
		if (list[i].contains(point))
			return true;
	}

	return false;
}

static const double kVector3ApproxEqualTolerance = 0.0000009999999974752427;
static const float kWrapAnglePi = 3.1415925f;
static const double kWrapAnglePiDouble = 3.14159265359;
static const double kWrapAngleTwoPiDouble = 6.28318530718;

Vector3::Vector3(float value) {
	x = value;
	y = value;
	z = value;
}

Vector3::Vector3(float xValue, float yValue, float zValue) {
	x = xValue;
	y = yValue;
	z = zValue;
}

Vector3::Vector3(int32 xValue, int32 yValue, int32 zValue) {
	x = xValue;
	y = yValue;
	z = zValue;
}

float *Vector3::negated(float *out) const {
	float negatedX = -x;
	float negatedY = -y;
	float negatedZ = -z;

	out[0] = negatedX;
	out[1] = negatedY;
	out[2] = negatedZ;
	return out;
}

float Vector3::headingTo(const float *target) const {
	float delta[3];

	subtract(delta, target, &x);
	return atan2((double)delta[0], (double)delta[2]);
}

double Vector3::length() const {
	return sqrtf(lengthSquared());
}

float Vector3::lengthSquared() const {
	return chopAdd(chopAdd(chopMul(x, x), chopMul(y, y)), chopMul(z, z));
}

double Vector3::distanceTo(const float *other) const {
	Vector3 delta;

	subtract(&delta.x, &x, other);
	return delta.length();
}

float Vector3::distanceSquaredTo(const float *other) const {
	Vector3 delta;

	subtract(&delta.x, &x, other);
	return delta.lengthSquared();
}

bool Vector3::approxEquals(const float *other) const {
	return fabs(x - other[0]) < kVector3ApproxEqualTolerance && fabs(y - other[1]) < kVector3ApproxEqualTolerance && fabs(z - other[2]) < kVector3ApproxEqualTolerance;
}

float *Vector3::midpointOfPair(float *out) const {
	float sum[3];
	float quotient[3];

	add(sum, &x, &this[1].x);
	divide(quotient, sum, 2.0f);
	out[0] = quotient[0];
	out[1] = quotient[1];
	out[2] = quotient[2];
	return out;
}

float *Vector3::spanOfPair(float *out) const {
	float difference[3];

	subtract(difference, &this[1].x, &x);
	out[0] = difference[0];
	out[1] = difference[1];
	out[2] = difference[2];
	return out;
}

float Vector3::getPitch() const {
	return atan2(-(double)y, (double)z);
}

float Vector3::getYaw() const {
	return atan2((double)x, (double)z);
}

void Vector3::normalize() {
	float magnitude = sqrtf(x * x + y * y + z * z);
	if (magnitude != 0.0f) {
		x = 1.0f / magnitude * x;
		y = 1.0f / magnitude * y;
		z = 1.0f / magnitude * z;
	}
}

float Vector3::yawTo(const float *target, float minDistance) const {
	float targetZ = target[2];
	float deltaZ = targetZ - z;

	if (deltaZ >= 0.0f) {
		if (deltaZ < minDistance)
			targetZ = minDistance + z;
	} else if (deltaZ > -minDistance) {
		targetZ = z - minDistance;
	}

	float deltaX = target[0] - x;
	return atan2((double)deltaX, (double)(targetZ - z));
}

float Vector3::pitchTo(const float *target, float minDistance) const {
	float targetZ = target[2];
	float deltaZ = targetZ - z;

	if (deltaZ >= 0.0f) {
		if (deltaZ < minDistance)
			targetZ = minDistance + z;
	} else if (deltaZ > -minDistance) {
		targetZ = z - minDistance;
	}

	float deltaY = target[1] - y;
	return atan2(-(double)deltaY, (double)(targetZ - z));
}

float *Vector3::add(float *out, const float *first, const float *second) {
	float sumX = chopAdd(first[0], second[0]);
	float sumY = chopAdd(first[1], second[1]);
	float sumZ = chopAdd(first[2], second[2]);

	out[0] = sumX;
	out[1] = sumY;
	out[2] = sumZ;
	return out;
}

float *Vector3::add(float *out, const float *vector, float value) {
	float sumX = chopAdd(value, vector[0]);
	float sumY = chopAdd(value, vector[1]);
	float sumZ = chopAdd(value, vector[2]);

	out[0] = sumX;
	out[1] = sumY;
	out[2] = sumZ;
	return out;
}

float *Vector3::subtract(float *out, const float *first, const float *second) {
	float differenceX = chopSub(first[0], second[0]);
	float differenceY = chopSub(first[1], second[1]);
	float differenceZ = chopSub(first[2], second[2]);

	out[0] = differenceX;
	out[1] = differenceY;
	out[2] = differenceZ;
	return out;
}

float *Vector3::multiply(float *out, const float *first, const float *second) {
	float productX = chopMul(first[0], second[0]);
	float productY = chopMul(first[1], second[1]);
	float productZ = chopMul(first[2], second[2]);

	out[0] = productX;
	out[1] = productY;
	out[2] = productZ;
	return out;
}

float *Vector3::multiply(float *out, const float *vector, float value) {
	float productX = chopMul(value, vector[0]);
	float productY = chopMul(value, vector[1]);
	float productZ = chopMul(value, vector[2]);

	out[0] = productX;
	out[1] = productY;
	out[2] = productZ;
	return out;
}

float *Vector3::divide(float *out, const float *vector, float value) {
	if (value == 0.0f)
		warning("Vector3::divide(): division by zero");

	float quotientX = chopDiv(vector[0], value);
	float quotientY = chopDiv(vector[1], value);
	float quotientZ = chopDiv(vector[2], value);

	out[0] = quotientX;
	out[1] = quotientY;
	out[2] = quotientZ;
	return out;
}

float *Vector3::cross(float *out, const float *first, const float *second) {
	float crossX = second[2] * first[1] - second[1] * first[2];
	float crossY = second[0] * first[2] - second[2] * first[0];
	float crossZ = second[1] * first[0] - second[0] * first[1];

	out[0] = crossX;
	out[1] = crossY;
	out[2] = crossZ;
	return out;
}

float *Vector3::normalizeAngles(float *out, float first, float second, float third) {
	float wrappedThird = wrapAngle(third);
	float wrappedSecond = wrapAngle(second);
	float wrappedFirst = wrapAngle(first);

	out[1] = wrappedSecond;
	out[0] = wrappedFirst;
	out[2] = wrappedThird;
	return out;
}

double Vector3::wrapAngle(float angle) {
	float result = angle;
	while (result >= kWrapAnglePi) {
		float reduced = result - kWrapAngleTwoPiDouble;
		if (reduced == result) {
			warning("Vector3::wrapAngle(): angle cannot be reduced");
			break;
		}

		result = reduced;
	}

	while (result <= -kWrapAnglePiDouble) {
		float raised = result + kWrapAngleTwoPiDouble;
		if (raised == result) {
			warning("Vector3::wrapAngle(): angle cannot be reduced");
			break;
		}

		result = raised;
	}

	return result;
}

const Rect Rect::zero(0, 0, 0, 0);

Rect::Rect(const Point *origin, const Point *size) {
	left = origin->x;
	right = left + size->x;
	top = origin->y;
	bottom = top + size->y;
}

Rect::Rect(int32 leftValue, int32 topValue, int32 rightValue, int32 bottomValue) {
	left = leftValue;
	top = topValue;
	right = rightValue;
	bottom = bottomValue;
}

bool Rect::operator!=(const Rect &other) const {
	return !(left == other.left && top == other.top && right == other.right && bottom == other.bottom);
}

Rect &Rect::operator-=(const Point &delta) {
	left -= delta.x;
	right -= delta.x;
	top -= delta.y;
	bottom -= delta.y;
	return *this;
}

void Rect::offset(int32 deltaX, int32 deltaY) {
	left += deltaX;
	top += deltaY;
	right += deltaX;
	bottom += deltaY;
}

Rect &Rect::offset(const Point *delta) {
	int32 deltaY = delta->y;
	int32 deltaX = delta->x;

	left += deltaX;
	top += deltaY;
	right += deltaX;
	bottom += deltaY;
	return *this;
}

Rect *Rect::offsetBy(Rect *out, const Point *delta) const {
	Rect result = *this;

	result.left += delta->x;
	result.right += delta->x;
	result.top += delta->y;
	result.bottom += delta->y;
	*out = result;
	return out;
}

void Rect::centerOn(const Rect *target) {
	int32 centerX = (left + right) / 2;
	int32 centerY = (top + bottom) / 2;
	Point delta((target->left + target->right) / 2 - centerX, (target->top + target->bottom) / 2 - centerY);

	offset(&delta);
}

void Rect::moveTo(const Point *position) {
	right += position->x - left;
	left = position->x;
	bottom += position->y - top;
	top = position->y;
}

bool Rect::moveInside(const Rect *bounds) {
	int32 shift;

	if (left >= bounds->left) {
		if (bounds->top <= top && right <= bounds->right && bottom <= bounds->bottom)
			return false;

		if (right > bounds->right) {
			shift = bounds->right - right;
			left += shift;
			right += shift;
		}
	} else {
		shift = bounds->left - left;
		left += shift;
		right += shift;
	}

	if (top < bounds->top) {
		shift = bounds->top - top;
		top += shift;
		bottom += shift;
	} else if (bottom > bounds->bottom) {
		shift = bounds->bottom - bottom;
		top += shift;
		bottom += shift;
	}

	return true;
}

void Rect::deflate(int32 deltaX, int32 deltaY) {
	top += deltaY;
	bottom -= deltaY;
	left += deltaX;
	right -= deltaX;
}

Point *Rect::getSize(Point *out) const {
	int32 height = bottom - top;

	out->x = right - left;
	out->y = height;
	return out;
}

bool Rect::isNonEmpty() const {
	return left < right && top < bottom;
}

bool Rect::intersect(const Rect *first, const Rect *second) {
	left = MAX(first->left, second->left);
	top = MAX(first->top, second->top);
	right = MIN(first->right, second->right);
	bottom = MIN(first->bottom, second->bottom);
	return left < right && top < bottom;
}

bool Rect::intersect(const Rect *other) {
	left = MAX(left, other->left);
	top = MAX(top, other->top);
	right = MIN(right, other->right);
	bottom = MIN(bottom, other->bottom);
	return left < right && top < bottom;
}

Rect *Rect::intersection(const Rect *first, const Rect *second) {
	left = MAX(first->left, second->left);
	top = MAX(first->top, second->top);
	right = MIN(first->right, second->right);
	bottom = MIN(first->bottom, second->bottom);
	if (!(left < right) || top >= bottom) {
		left = 0;
		top = 0;
		right = 0;
		bottom = 0;
	}

	return this;
}

Rect *Rect::unite(const Rect *other) {
	left = MIN(left, other->left);
	top = MIN(top, other->top);
	right = MAX(right, other->right);
	bottom = MAX(bottom, other->bottom);
	return this;
}

Rect *Rect::unite(const Rect *first, const Rect *second) {
	left = MIN(first->left, second->left);
	top = MIN(first->top, second->top);
	right = MAX(first->right, second->right);
	bottom = MAX(first->bottom, second->bottom);
	return this;
}

void Rect::getBorderRects(const Rect *inner, Rect *leftRect, Rect *topRect, Rect *rightRect, Rect *bottomRect) const {
	const Rect outer = *this;
	const Rect hole = *inner;
	if (hole.left - outer.left > 0)
		*leftRect = Rect(outer.left, hole.top, hole.left, hole.bottom);
	else
		*leftRect = zero;

	if (outer.right - hole.right > 0)
		*rightRect = Rect(hole.right, hole.top, outer.right, hole.bottom);
	else
		*rightRect = zero;

	if (hole.top - outer.top > 0)
		*topRect = Rect(outer.left, outer.top, outer.right, hole.top);
	else
		*topRect = zero;

	if (outer.bottom - hole.bottom > 0)
		*bottomRect = Rect(outer.left, hole.bottom, outer.right, outer.bottom);
	else
		*bottomRect = zero;
}

RectList::RectList() {
	_rects.reserve(32);
}

RectList::~RectList() {
	clear();
}

void RectList::clear() {
	_rects.clear();
}

void RectList::removeAll() {
	clear();
}

void RectList::add(const Rect *value) {
	if (!(value->left < value->right))
		return;

	if (!(value->top < value->bottom))
		return;

	uint32 index = 0;
	while (index < _rects.size()) {
		Rect &rect = _rects[index];
		if (value->left >= rect.left) {
			if (rect.top <= value->top && value->right <= rect.right && value->bottom <= rect.bottom)
				return;
		}

		if (value->left <= rect.left) {
			if (value->top <= rect.top && rect.right <= value->right && rect.bottom <= value->bottom) {
				rect = _rects.back();
				_rects.pop_back();
				continue;
			}
		}

		if (rect.left < value->right && rect.right > value->left && rect.top < value->bottom && rect.bottom > value->top) {
			int32 bandTop = MAX(rect.top, value->top);
			int32 bandBottom = MIN(rect.bottom, value->bottom);
			Rect band(MIN(rect.left, value->left), bandTop, MAX(rect.right, value->right), bandBottom);

			if (rect.top >= bandTop) {
				Rect upper(value->left, value->top, value->right, bandTop);

				if (rect.bottom <= bandBottom) {
					rect = _rects.back();
					_rects.pop_back();

					Rect lower(value->left, bandBottom, value->right, value->bottom);

					add(&upper);
					add(&band);
					add(&lower);
					return;
				}

				rect.top = bandBottom;
				add(&upper);
				add(&band);
				return;
			}

			Rect lower;

			if (value->bottom <= bandBottom)
				lower = Rect(rect.left, bandBottom, rect.right, rect.bottom);
			else
				lower = Rect(value->left, bandBottom, value->right, value->bottom);

			rect.bottom = bandTop;
			add(&lower);
			add(&band);
			return;
		}

		if (rect.left == value->left && rect.right == value->right) {
			if (rect.bottom == value->top) {
				Rect merged(value->left, rect.top, value->right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}

			if (rect.top == value->bottom) {
				Rect merged(value->left, value->top, value->right, rect.bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}
		}

		if (rect.top == value->top && rect.bottom == value->bottom) {
			if (rect.right == value->left) {
				Rect merged(rect.left, value->top, value->right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}

			if (rect.left == value->right) {
				Rect merged(value->left, value->top, rect.right, value->bottom);

				rect = _rects.back();
				_rects.pop_back();
				add(&merged);
				return;
			}
		}

		index++;
	}

	_rects.push_back(*value);
}

void RectList::addAll(const RectList *other) {
	for (uint32 i = 0; i < other->_rects.size(); i++)
		add(&other->_rects[i]);
}

bool RectList::intersects(const Rect *rect) const {
	for (uint32 i = 0; i < _rects.size(); i++) {
		const Rect &stored = _rects[i];
		if (stored.left < rect->right && stored.right > rect->left && stored.top < rect->bottom && stored.bottom > rect->top)
			return true;
	}

	return false;
}

Rect *RectList::getBounds(Rect *out) const {
	Rect bounds = Rect::zero;

	if (!_rects.empty()) {
		bounds = _rects[0];

		for (uint32 i = 1; i < _rects.size(); i++) {
			bounds.left = MIN(bounds.left, _rects[i].left);
			bounds.top = MIN(bounds.top, _rects[i].top);
			bounds.right = MAX(bounds.right, _rects[i].right);
			bounds.bottom = MAX(bounds.bottom, _rects[i].bottom);
		}
	}

	*out = bounds;
	return out;
}

bool RectList::clip(const Rect *region, RectList *out) const {
	out->clear();

	for (uint32 i = 0; i < _rects.size(); i++) {
		const Rect &rect = _rects[i];
		if (rect.left < region->right && rect.right > region->left && rect.top < region->bottom && rect.bottom > region->top) {
			Rect clipped(MAX(rect.left, region->left), MAX(rect.top, region->top), MIN(rect.right, region->right), MIN(rect.bottom, region->bottom));
			if (clipped.left >= clipped.right || clipped.top >= clipped.bottom)
				clipped = Rect(0, 0, 0, 0);

			out->_rects.push_back(clipped);
		}
	}

	return !out->_rects.empty();
}

ByteLerp::ByteLerp(const uint8 *start, const uint8 *end, int32 steps) {
	_index = 0;
	_steps = steps;
	_startValue = *start;
	_endValue = *end;

	if (_endValue == _startValue) {
		_stepDelta = 0.0f;
	} else {
		if (steps == 0)
			warning("ByteLerp::ByteLerp(): zero steps");

		_stepDelta = (float)(_endValue - _startValue) / steps;
	}
}

uint8 ByteLerp::valueAt(int32 index) const {
	if (index == _steps - 1)
		return _endValue;

	if (_stepDelta == 0.0f)
		return _startValue;

	float value = index * _stepDelta + _startValue;
	if (!(value > -9.2e18 && value < 9.2e18)) {
		warning("ByteLerp::valueAt(): value out of range");
		return 0;
	}

	return (uint8)(int64)value;
}

ColorLerp::ColorLerp(uint32 startRgb, uint32 endRgb, int32 steps) {
	uint8 start = startRgb & 0xFF;
	uint8 end = endRgb & 0xFF;

	_lowByteLerp = ByteLerp(&start, &end, steps);
	end = (endRgb >> 8) & 0xFF;
	start = (startRgb >> 8) & 0xFF;
	_midByteLerp = ByteLerp(&start, &end, steps);
	start = (startRgb >> 16) & 0xFF;
	end = (endRgb >> 16) & 0xFF;
	_highByteLerp = ByteLerp(&start, &end, steps);
}

uint32 ColorLerp::nextColor() {
	int32 lowIndex = _lowByteLerp._index++;
	uint8 mid = _midByteLerp.valueAt(_midByteLerp._index++);
	uint8 high = _highByteLerp.valueAt(_highByteLerp._index++);
	uint8 low = _lowByteLerp.valueAt(lowIndex);
	return (high << 16) | (mid << 8) | low;
}

} // End of namespace Gk3
