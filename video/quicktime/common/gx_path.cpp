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

#include "video/quicktime/common/gx_path.h"

#include "common/endian.h"

#include "video/quicktime/common/fixmath.h"

namespace QuickTime {

namespace {

// 1 / 65536: the value of the lowest bit of a 16.16 number
const double kUnit = 1.52587890625e-05;

const uint32 kFirstFlagBit = 0x80000000u;
const uint32 kNotFound = 0x80000000u;

int32 add32(int32 left, int32 right) {
	return (int32)((uint32)left + (uint32)right);
}

int32 sub32(int32 left, int32 right) {
	return (int32)((uint32)left - (uint32)right);
}

// A product is stored before it is added to another number. The original rounds every step to a
// double, and a compiler that fuses a product with a sum would round once.
double mul(double left, double right) {
	volatile double product = left * right;
	return product;
}

// The natural logarithm the way the original forms it, from the logarithm to base 2
double naturalLog(double value) {
	return 0.6931471805599453094 * log2(value);
}

// A double as a 32 bit integer, cut toward zero; a value that does not fit in 64 bits gives 0
int32 truncate(double value) {
	if (!(fabs(value) < 9223372036854775808.0))
		return 0;

	return (int32)(uint32)(int64)value;
}

int32 midpoint(int32 first, int32 second) {
	return (first >> 1) + (second >> 1) + (int32)((uint32)first & (uint32)second & 1u);
}

// Arithmetic of the 64 bit products that the root finding of a curve needs

int32 multiplyDivide(int32 first, int32 second, int32 divisor) {
	return divideWide((int64)first * second, divisor);
}

// The quotient of two numbers as a 2.30 number
int32 fractDivide(int32 dividend, int32 divisor) {
	return divideWide((int64)dividend * 0x40000000, divisor);
}

int32 fractMultiply(int32 first, int32 second) {
	return mulFixed30(first, second);
}

// The x or y of a point of a curve of three points at a parameter from 0 to 1.0 (2.30)
int32 curveCoordinate(int32 start, int32 control, int32 end, int32 parameter) {
	const int32 firstDifference = sub32(control, start);
	const int32 secondDifference = sub32(end, control);
	const int32 doubled = add32(firstDifference, firstDifference);
	const int32 curvature = sub32(secondDifference, firstDifference);

	if (parameter == 0)
		return start;

	if (parameter == 0x40000000)
		return end;

	// The differences are taken at full precision unless one of them overflows
	if (((control ^ firstDifference) & (start ^ control)) < 0 || ((end ^ secondDifference) & (control ^ end)) < 0 ||
			((firstDifference ^ secondDifference) & (secondDifference ^ curvature)) < 0 || (doubled ^ firstDifference) < 0 ||
			((end ^ sub32(end, start)) & (start ^ end)) < 0) {
		const int32 middle = add32(control, 2) >> 2;
		const int32 startToMiddle = sub32(middle, add32(start, 2) >> 2);
		const int32 scaled = fractMultiply(parameter, sub32(sub32(add32(end, 2) >> 2, middle), startToMiddle));
		const int32 doubledStart = add32(startToMiddle, startToMiddle);

		return add32(start, (int32)(4u * (uint32)fractMultiply(parameter, add32(scaled, doubledStart))));
	}

	return add32(start, fractMultiply(parameter, add32(doubled, fractMultiply(parameter, curvature))));
}

// The extreme value that a curve reaches along one axis, from its three coordinates
int32 curveExtreme(int32 start, int32 control, int32 end) {
	const int32 firstDifference = sub32(start, control);
	const int32 secondDifference = sub32(end, control);
	const int32 sum = add32(firstDifference, secondDifference);

	if (((control ^ start) & (firstDifference ^ start)) < 0 || ((end ^ control) & (secondDifference ^ end)) < 0 ||
			((firstDifference ^ sum) & (secondDifference ^ sum)) < 0) {
		const int32 base = add32(control, 2) >> 2;
		const int32 first = sub32(add32(start, 2) >> 2, base);
		const int32 second = sub32(add32(end, 2) >> 2, base);

		return add32(control, (int32)(4u * (uint32)multiplyDivide(first, second, add32(first, second))));
	}

	return add32(multiplyDivide(firstDifference, secondDifference, sum), control);
}

// The box of a curve of three points: left, top, right and bottom
void curveBounds(const int32 curve[6], int32 bounds[4]) {
	int32 left = curve[0];
	int32 top = curve[1];
	int32 right = curve[4];
	int32 bottom = curve[5];

	if (right < left) {
		const int32 swap = right;
		right = left;
		left = swap;
	}

	if (bottom < top) {
		const int32 swap = bottom;
		bottom = top;
		top = swap;
	}

	const int32 controlX = curve[2];
	if (controlX < left)
		left = curveExtreme(left, controlX, right);
	else if (controlX > right)
		right = curveExtreme(left, controlX, right);

	const int32 controlY = curve[3];
	if (controlY < top)
		top = curveExtreme(top, controlY, bottom);
	else if (controlY > bottom)
		bottom = curveExtreme(top, controlY, bottom);

	bounds[0] = left;
	bounds[1] = top;
	bounds[2] = right;
	bounds[3] = bottom;
}

// The root of the discriminant of the quadratic p0 - 2 * p1 * t + p2 * t * t (all the terms
// taken from three coordinates), or 0xFFFFFFFF when it has no real root
uint32 rootDiscriminant(int32 p0, int32 p1, int32 p2) {
	const int64 difference = (int64)((uint64)((int64)p1 * p1) - (uint64)((int64)p0 * p2));
	if (difference >= 0)
		return squareRootWide((uint64)difference);

	return 0xFFFFFFFFu;
}

// The parameters (2.30, from 0 to 1.0) at which a curve crosses zero along one axis, written to
// parameters; the number of them, or -1 when the three coordinates are all zero
int zeroParameters(int32 p0, int32 p1, int32 p2, int32 *parameters) {
	if (p0 == 0 && p1 == 0 && p2 == 0)
		return -1;

	int count = 0;
	int32 *out = parameters;

	int32 first = sub32(p0, p1);
	int32 second = sub32(p1, p2);
	int32 curvature = sub32(first, second);

	// The differences are taken at lower precision when one of them overflows
	if (((p2 ^ p0) & (sub32(p0, p2) ^ p0)) < 0 || ((first ^ p0) & (p1 ^ p0)) < 0 || ((second ^ p1) & (p2 ^ p1)) < 0 ||
			((second ^ first) & (first ^ curvature)) < 0) {
		p0 = add32(p0, 2) >> 2;
		p1 = add32(p1, 2) >> 2;
		p2 = add32(p2, 2) >> 2;
		curvature = add32(sub32(p2, add32(p1, p1)), p0);
	}

	if (p0 == 0) {
		*out++ = 0;
		count = 1;
	}

	if (curvature == 0) {
		if ((p0 > 0 && p2 < 0) || (p0 < 0 && p2 > 0)) {
			*out++ = fractDivide(p0, sub32(p0, p2));
			count++;
		}

		if (p2 == 0) {
			count++;
			*out = 0x40000000;
		}

		return count;
	}

	const bool signChange = ((p0 > 0 || (p0 == 0 && p1 > 0)) && (p2 < 0 || (p2 == 0 && p1 < 0))) ||
		((p0 < 0 || (p0 == 0 && p1 < 0)) && (p2 > 0 || (p2 == 0 && p1 > 0)));

	// With no crossing between the ends there are two only when both ends are on one side and
	// the control point on the other
	bool search = signChange || (p0 > 0 && p2 > 0 && p1 < 0) || (p0 < 0 && p2 < 0 && p1 > 0);
	int32 root = 0;
	if (search) {
		root = (int32)rootDiscriminant(p0, p1, p2);
		if (root == 0) {
			*out++ = fractDivide(sub32(p0, p1), curvature);
			count++;
			search = false;
		} else if (root == -1) {
			search = false;
		}
	}

	if (search) {
		if (root < 0)
			root = 0x7FFFFFFF;

		if (p1 > p0 || (p1 == p0 && p0 < 0))
			root = sub32(0, root);

		const int32 sum = add32(sub32(root, p1), p0);
		if (((root ^ sum) & (sub32(p0, p1) ^ sum)) < 0) {
			curvature >>= 1;
			p0 >>= 1;
			p1 >>= 1;
			p2 >>= 1;
			root >>= 1;
		}

		if (!signChange) {
			const int32 middle = add32(sub32(root, p1), p0);
			*out++ = fractDivide(p0, middle);
			*out++ = fractDivide(middle, curvature);
			count += 2;
		} else {
			bool secondForm;
			if (p1 > p0)
				secondForm = p0 < 0;
			else if (p1 == p0)
				secondForm = true;
			else
				secondForm = p0 > 0;

			if (secondForm)
				*out++ = fractDivide(p0, add32(sub32(root, p1), p0));
			else
				*out++ = fractDivide(add32(sub32(root, p1), p0), curvature);

			count++;
		}
	}

	// A curve that ends on zero has the parameter 1.0 as well
	if (p2 == 0) {
		count++;
		*out = 0x40000000;
	}

	return count;
}

// The x of a curve at a y, or the y at an x: the first parameter at which the curve crosses the
// value, evaluated; the curve is (x0, y0, x1, y1, x2, y2) and axis 0 is the one to find
int32 curveAt(const int32 curve[6], int32 value, int axis) {
	const int other = 1 - axis;
	const int32 first = sub32(curve[other], value);
	if (!first)
		return curve[axis];

	const int32 last = sub32(curve[4 + other], value);
	if (!last)
		return curve[4 + axis];

	// Room for the parameters, which stay 0 when the curve never crosses the value
	int32 parameters[4] = {0, 0, 0, 0};
	zeroParameters(first, sub32(curve[2 + other], value), last, parameters);
	return curveCoordinate(curve[axis], curve[2 + axis], curve[4 + axis], parameters[0]);
}

double segmentLength(const int32 segment[4]) {
	const double x = (double)sub32(segment[2], segment[0]) * kUnit;
	const double y = (double)sub32(segment[3], segment[1]) * kUnit;
	return sqrt(mul(y, y) + mul(x, x));
}

// x(t) = (a * t + b) * t + c, and the same for y, in whole units
struct Quadratic {
	double x0, xLinear, xQuadratic;
	double y0, yLinear, yQuadratic;
	bool isLine; // both quadratic terms are zero
};

void quadraticOf(const int32 curve[6], Quadratic &q) {
	const uint32 x0 = (uint32)curve[0], y0 = (uint32)curve[1];
	const uint32 x1 = (uint32)curve[2], y1 = (uint32)curve[3];
	const uint32 x2 = (uint32)curve[4], y2 = (uint32)curve[5];
	q.x0 = (double)curve[0] * kUnit;
	q.xLinear = (double)(int32)(2u * (x1 - x0)) * kUnit;
	q.xQuadratic = (double)(int32)(x2 - 2u * x1 + x0) * kUnit;
	q.y0 = (double)curve[1] * kUnit;
	q.yLinear = (double)(int32)(2u * (y1 - y0)) * kUnit;
	q.yQuadratic = (double)(int32)(y2 - 2u * y1 + y0) * kUnit;
	q.isLine = q.xQuadratic == 0.0 && q.yQuadratic == 0.0;
}

// The two points of a curve that are furthest apart, as a segment: the chord that is not shorter
// than the others
void curveChord(const int32 curve[6], int32 chord[4]) {
	const double x0 = (double)curve[0] * kUnit;
	const double y0 = (double)curve[1] * kUnit;
	const double x1 = (double)curve[2] * kUnit;
	const double y1 = (double)curve[3] * kUnit;
	const double x2 = (double)curve[4] * kUnit;
	const double y2 = (double)curve[5] * kUnit;
	const double d01 = mul(x1 - x0, x1 - x0) + mul(y1 - y0, y1 - y0);
	const double d02 = mul(x2 - x0, x2 - x0) + mul(y2 - y0, y2 - y0);
	const double d12 = mul(x2 - x1, x2 - x1) + mul(y2 - y1, y2 - y1);

	if (d02 < d01 && d12 < d01) {
		chord[0] = curve[0];
		chord[1] = curve[1];
		chord[2] = curve[2];
		chord[3] = curve[3];
	} else if (d02 > d01 && d12 < d02) {
		chord[0] = curve[0];
		chord[1] = curve[1];
		chord[2] = curve[4];
		chord[3] = curve[5];
	} else {
		chord[0] = curve[2];
		chord[1] = curve[3];
		chord[2] = curve[4];
		chord[3] = curve[5];
	}
}

// The length of a curve from its start to the parameter t, in whole units
double arcLength(const Quadratic &q, double t, Version version) {
	const double quadraticSquares = (mul(q.yQuadratic, q.yQuadratic) + mul(q.xQuadratic, q.xQuadratic)) * 4.0;
	if (quadraticSquares == 0.0)
		return 0.0;

	if (version >= kVersion4_12) {
		const double p = (mul(q.yLinear, q.yQuadratic) + mul(q.xLinear, q.xQuadratic)) * 4.0 / quadraticSquares;
		const double r2 = (mul(q.xLinear, q.xLinear) + mul(q.yLinear, q.yLinear)) / quadraticSquares;
		const double r = sqrt(r2);
		const double s = sqrt(mul(p + t, t) + r2);
		const double halfP = p * 0.5;
		const double logs = naturalLog(halfP + r) - naturalLog((halfP + s) + t);
		const double e = mul(logs, mul(p, p) - r2 * 4.0);
		const double w = mul(r - s, p);
		const double g = mul(s, t) * 4.0 - (w + w);

		return (e + g) * sqrt(quadraticSquares) * 0.125;
	}

	const double p = (mul(q.xLinear, q.xQuadratic) + mul(q.yQuadratic, q.yLinear)) / quadraticSquares * 4.0;
	const double r2 = (mul(q.yLinear, q.yLinear) + mul(q.xLinear, q.xLinear)) / quadraticSquares;
	const double r = sqrt(r2);
	const double s = sqrt(mul(t + p, t) + r2);
	const double halfP = 0.5 * p;
	const double logs = naturalLog(halfP + r) - naturalLog((t + s) + halfP);
	const double e = mul(logs, mul(p, p) - 4.0 * r2);
	const double f = mul(t, s) * 2.0 - mul(r - s, p);
	const double g = e + f * 2.0;

	return sqrt(quadraticSquares) * g * 0.125;
}

double curveLength(const int32 curve[6], Version version) {
	Quadratic q;
	quadraticOf(curve, q);
	if (q.isLine) {
		int32 chord[4];
		curveChord(curve, chord);
		return segmentLength(chord);
	}

	return arcLength(q, 1.0, version);
}

// The parameter of the point of a curve that is a distance along it: the bisection of the interval
// until the length is within 0.1 of the distance
double parameterAtLength(const Quadratic &q, double distance, Version version) {
	if (!(distance > 0.0))
		return 0.0;

	if (!(arcLength(q, 1.0, version) > distance))
		return 1.0;

	double upper = 1.0;
	double lower = 0.0;
	double middle = 0.5;
	// A run that does not settle is cut off where the interval cannot be halved any more
	for (int step = 0; step < 1100; step++) {
		middle = (upper + lower) * 0.5;
		const double difference = distance - arcLength(q, middle, version);
		if (difference < 0.0)
			upper = middle;
		else
			lower = middle;

		if (!(fabs(difference) > 0.1))
			break;
	}

	return middle;
}

// The point of a segment at a distance from its start, and its direction
void pointOnSegment(double distance, const int32 segment[4], int32 point[2], int32 tangent[2]) {
	const double length = segmentLength(segment);
	const double ratio = length == 0.0 ? 0.0 : distance / length;
	const int32 dx = sub32(segment[2], segment[0]);
	const int32 dy = sub32(segment[3], segment[1]);

	point[0] = add32(truncate((double)dx * ratio), segment[0]);
	point[1] = add32(truncate((double)dy * ratio), segment[1]);

	if (length != 0.0) {
		const int32 scaled = truncate(length * 65536.0);
		tangent[0] = fixDiv(dx, scaled);
		tangent[1] = fixDiv(dy, scaled);
	}
}

void pointOnCurve(double distance, const int32 curve[6], int32 point[2], int32 tangent[2], Version version) {
	Quadratic q;
	quadraticOf(curve, q);
	if (q.isLine) {
		int32 chord[4];
		curveChord(curve, chord);
		pointOnSegment(distance, chord, point, tangent);
		return;
	}

	const double t = parameterAtLength(q, distance, version);
	point[0] = truncate((mul(mul(q.xQuadratic, t) + q.xLinear, t) + q.x0) * 65536.0);
	point[1] = truncate((mul(mul(q.yQuadratic, t) + q.yLinear, t) + q.y0) * 65536.0);

	const double dx = mul(mul(q.xQuadratic, t), 2.0) + q.xLinear;
	const double dy = mul(mul(q.yQuadratic, t), 2.0) + q.yLinear;
	const double magnitude = sqrt(mul(dy, dy) + mul(dx, dx));
	if (!(magnitude > 0.0))
		return;

	// The first release divides before it scales
	if (version >= kVersion4_12) {
		tangent[0] = truncate(dx * 65536.0 / magnitude);
		tangent[1] = truncate(dy * 65536.0 / magnitude);
	} else {
		tangent[0] = truncate(dx / magnitude * 65536.0);
		tangent[1] = truncate(dy / magnitude * 65536.0);
	}
}

// Adds up the lengths of the pieces
class LengthVisitor : public GxPath::Visitor {
public:
	LengthVisitor(Version version) : _version(version), _total(0.0) {
		_current[0] = _current[1] = 0;
	}

	bool moveTo(const Fixed point[2]) override {
		_current[0] = point[0];
		_current[1] = point[1];
		return false;
	}

	bool lineTo(const Fixed point[2]) override {
		const int32 segment[4] = {_current[0], _current[1], point[0], point[1]};
		_current[0] = point[0];
		_current[1] = point[1];
		_total = segmentLength(segment) + _total;
		return false;
	}

	bool curveTo(const Fixed curve[6]) override {
		_current[0] = curve[4];
		_current[1] = curve[5];
		_total = curveLength(curve, _version) + _total;
		return false;
	}

	double total() const { return _total; }

private:
	Version _version;
	int32 _current[2];
	double _total;
};

// Stops at the piece that holds a distance
class ProbeVisitor : public GxPath::Visitor {
public:
	ProbeVisitor(double target, Version version) : _version(version), _target(target), _total(0.0) {
		_current[0] = _current[1] = 0;
		_point[0] = _point[1] = 0;
		_tangent[0] = _tangent[1] = 0;
	}

	bool moveTo(const Fixed point[2]) override {
		_current[0] = point[0];
		_current[1] = point[1];
		return false;
	}

	bool lineTo(const Fixed point[2]) override {
		const int32 segment[4] = {_current[0], _current[1], point[0], point[1]};
		_current[0] = point[0];
		_current[1] = point[1];

		const double length = segmentLength(segment);
		const bool reached = length + _total >= _target;
		if (reached)
			pointOnSegment(_target - _total, segment, _point, _tangent);

		_total = _total + length;
		return reached;
	}

	bool curveTo(const Fixed curve[6]) override {
		_current[0] = curve[4];
		_current[1] = curve[5];

		const double length = curveLength(curve, _version);
		const bool reached = length + _total >= _target;
		if (reached)
			pointOnCurve(_target - _total, curve, _point, _tangent, _version);

		_total = _total + length;
		return reached;
	}

	const int32 *point() const { return _point; }
	const int32 *tangent() const { return _tangent; }

private:
	Version _version;
	double _target;
	double _total;
	int32 _current[2];
	int32 _point[2];
	int32 _tangent[2];
};

// Stops at the first piece that holds a coordinate
class FindVisitor : public GxPath::Visitor {
public:
	FindVisitor(Fixed coordinate, bool coordinateIsX) : _coordinate(coordinate), _isX(coordinateIsX), _found(false), _result(0) {
		_current[0] = _current[1] = 0;
	}

	bool moveTo(const Fixed point[2]) override {
		_current[0] = point[0];
		_current[1] = point[1];
		return false;
	}

	bool lineTo(const Fixed point[2]) override {
		const int32 previous[2] = {_current[0], _current[1]};
		_current[0] = point[0];
		_current[1] = point[1];

		// The coordinate has to lie along the line in the direction of the path
		const int axis = _isX ? 0 : 1;
		const int other = 1 - axis;
		if (_coordinate >= previous[axis] && _coordinate <= point[axis]) {
			_result = previous[other];
			_found = true;
			if (point[axis] != previous[axis]) {
				const int32 slope = fixDiv(sub32(point[other], previous[other]), sub32(point[axis], previous[axis]));
				_result = add32(previous[other], fixMul(sub32(_coordinate, previous[axis]), slope));
			}
		}

		return _found;
	}

	bool curveTo(const Fixed curve[6]) override {
		_current[0] = curve[4];
		_current[1] = curve[5];

		int32 bounds[4];
		curveBounds(curve, bounds);
		const int axis = _isX ? 0 : 1;
		if (bounds[axis] <= _coordinate && bounds[2 + axis] >= _coordinate) {
			_found = true;
			_result = curveAt(curve, _coordinate, 1 - axis);
		}

		return _found;
	}

	bool found() const { return _found; }
	int32 result() const { return _result; }

private:
	Fixed _coordinate;
	bool _isX;
	bool _found;
	int32 _result;
	int32 _current[2];
};


} // End of anonymous namespace

GxPath::GxPath(Version version) : _version(version), _loaded(false) {
}

void GxPath::load(const byte *data, uint32 size) {
	_bytes.resize(size);
	if (size)
		memcpy(_bytes.data(), data, size);

	_loaded = true;
}

// The data past the end of the path read as zero
uint32 GxPath::word(uint32 index) const {
	if ((uint64)(index + 1) * 4 > _bytes.size())
		return 0;

	return READ_BE_UINT32(_bytes.data() + 4 * (size_t)index);
}

// The flag of the point that comes next; the flags are read from the top bit of each word down
bool GxPath::takeFlag(uint32 &flagWord, uint32 &mask) const {
	const bool offCurve = (mask & word(flagWord)) != 0;
	mask >>= 1;
	if (!mask) {
		flagWord++;
		mask = kFirstFlagBit;
	}

	return offCurve;
}

uint32 GxPath::pointCount() const {
	if (word(0) == 0)
		return 0;

	return word(1);
}

bool GxPath::point(uint32 index, Fixed point[2], bool &onCurve) const {
	if (word(0) == 0)
		return false;

	const uint32 count = word(1);
	if (count <= index)
		return false;

	const uint32 flagStart = 2;
	const uint32 pointsStart = flagStart + ((count + 31u) >> 5);
	point[0] = (Fixed)word(pointsStart + 2 * index);
	point[1] = (Fixed)word(pointsStart + 2 * index + 1);
	onCurve = (word(flagStart + (index >> 5)) & (kFirstFlagBit >> (index & 31))) == 0;
	return true;
}

Fixed GxPath::length() const {
	LengthVisitor visitor(_version);
	walk(visitor);

	// A path longer than the 16.16 numbers hold has no length
	const double total = visitor.total();
	double length = 0.0;
	if (total < 32767.9999 && total > -32768.9999)
		length = total;

	return truncate(length * 65536.0);
}

bool GxPath::pointAtLength(Fixed distance, Fixed point[2], Fixed tangent[2]) const {
	ProbeVisitor visitor((double)distance * kUnit, _version);
	if (!walk(visitor))
		return false;

	point[0] = visitor.point()[0];
	point[1] = visitor.point()[1];
	tangent[0] = visitor.tangent()[0];
	tangent[1] = visitor.tangent()[1];
	return true;
}

uint32 GxPath::findCoordinate(Fixed coordinate, bool coordinateIsX) const {
	FindVisitor visitor(coordinate, coordinateIsX);
	walk(visitor);

	return visitor.found() ? (uint32)visitor.result() : kNotFound;
}

bool GxPath::walk(Visitor &visitor) const {
	const int32 contourCount = (int32)word(0);
	uint32 cursor = 1;

	for (int32 contour = 0; contour < contourCount; contour++) {
		int32 pointCount = (int32)word(cursor);
		cursor++;
		if (pointCount <= 0)
			continue;

		const uint32 flagStart = cursor;
		const uint32 flagWords = ((uint32)pointCount + 31u) / 32u;
		const uint32 pointsStart = cursor + flagWords;

		// A contour that has more points than the data holds ends the path
		if ((uint64)pointsStart + 2 * (uint64)pointCount > wordCount())
			return false;

		// The first point is on the curve when its flag is clear; one release also looks at the
		// flag of the point 16
		const uint32 firstFlags = word(flagStart);
		bool firstOnCurve = (firstFlags & kFirstFlagBit) == 0;
		if (_version >= kVersion4_12 && _version < kVersion5_02 && (firstFlags & 0x8000u) != 0)
			firstOnCurve = false;

		// The flag word of the last point stays that of the whole contour when a last point equal
		// to the first is dropped
		const uint32 lastFlagWord = flagStart + flagWords - 1;
		const uint32 first[2] = {word(pointsStart), word(pointsStart + 1)};
		uint32 last[2] = {word(pointsStart + 2 * pointCount - 2), word(pointsStart + 2 * pointCount - 1)};
		bool lastOnCurve = ((kFirstFlagBit >> ((pointCount - 1) & 0x1F)) & word(lastFlagWord)) == 0;

		// A last point that repeats the first one is dropped unless both are on the curve
		if (last[0] == first[0] && last[1] == first[1] && (!firstOnCurve || !lastOnCurve)) {
			pointCount--;
			lastOnCurve = ((kFirstFlagBit >> ((pointCount - 1) & 0x1F)) & word(lastFlagWord)) == 0;
			last[0] = word(pointsStart + 2 * pointCount - 2);
			last[1] = word(pointsStart + 2 * pointCount - 1);
		}

		uint32 flagWord = flagStart;
		uint32 flagMask = kFirstFlagBit;
		uint32 pointCursor = pointsStart;
		int32 segmentCount;
		int32 pointIndex;
		Fixed start[2];
		Fixed end[2];

		if (firstOnCurve) {
			// The contour starts at the first point and goes on from the second
			start[0] = (Fixed)first[0];
			start[1] = (Fixed)first[1];
			pointIndex = 0;
			flagMask = kFirstFlagBit >> 1;
			pointCursor += 2;
			if (lastOnCurve) {
				end[0] = (Fixed)last[0];
				end[1] = (Fixed)last[1];
				segmentCount = pointCount;
			} else {
				end[0] = start[0];
				end[1] = start[1];
				segmentCount = pointCount + 1;
			}
		} else {
			pointIndex = -1;
			if (lastOnCurve) {
				// The contour starts at the last point and the first one is a control point
				end[0] = (Fixed)last[0];
				end[1] = (Fixed)last[1];
				segmentCount = pointCount;
			} else {
				// Both ends are control points: the contour starts halfway between them
				end[0] = midpoint((int32)first[0], (int32)last[0]);
				end[1] = midpoint((int32)first[1], (int32)last[1]);
				segmentCount = pointCount + 1;
			}

			start[0] = end[0];
			start[1] = end[1];
		}

		if (visitor.moveTo(start))
			return true;

		bool nextIsOffCurve = takeFlag(flagWord, flagMask);
		bool controlPending = false;
		Fixed control[2] = {0, 0};
		Fixed pen[2] = {start[0], start[1]};

		pointIndex++;
		while (segmentCount - 1 > pointIndex) {
			const Fixed x = (Fixed)word(pointCursor);
			const Fixed y = (Fixed)word(pointCursor + 1);

			if (nextIsOffCurve && controlPending) {
				// Two control points in a row: the curve ends halfway between them
				const Fixed curve[6] = {pen[0], pen[1], control[0], control[1], midpoint(control[0], x), midpoint(control[1], y)};
				if (visitor.curveTo(curve))
					return true;

				controlPending = false;
				pen[0] = curve[4];
				pen[1] = curve[5];
			} else if (nextIsOffCurve) {
				controlPending = true;
				control[0] = x;
				control[1] = y;
				pointCursor += 2;
				nextIsOffCurve = takeFlag(flagWord, flagMask);
				pointIndex++;
			} else if (controlPending) {
				// The control point reaches the visitor with its bytes swapped, as the original
				// hands it over when the curve ends on a point of the curve
				const Fixed curve[6] = {pen[0], pen[1], (Fixed)SWAP_BYTES_32((uint32)control[0]), (Fixed)SWAP_BYTES_32((uint32)control[1]), x, y};
				pointCursor += 2;
				if (visitor.curveTo(curve))
					return true;

				controlPending = false;
				pen[0] = x;
				pen[1] = y;
				pointIndex++;
				nextIsOffCurve = takeFlag(flagWord, flagMask);
			} else {
				const Fixed point[2] = {x, y};
				if (visitor.lineTo(point))
					return true;

				pointCursor += 2;
				pointIndex++;
				pen[0] = x;
				pen[1] = y;
				nextIsOffCurve = takeFlag(flagWord, flagMask);
			}
		}

		if (controlPending) {
			const Fixed curve[6] = {pen[0], pen[1], control[0], control[1], end[0], end[1]};
			if (visitor.curveTo(curve))
				return true;
		} else if (visitor.lineTo(end)) {
			return true;
		}

		cursor = pointsStart + 2 * (uint32)pointCount;
	}

	return false;
}

} // End of namespace QuickTime
