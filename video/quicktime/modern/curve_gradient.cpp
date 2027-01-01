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

#include "video/quicktime/modern/curve_gradient.h"

#include "common/endian.h"
#include "common/util.h"

#include "video/quicktime/modern/shape_math.h"
#include "video/quicktime/modern/smpte_wipes.h"

namespace QuickTimeModern {

using namespace QuickTime;
using namespace ShapeMath;

namespace {

enum Channel {
	kRed,
	kGreen,
	kBlue,
	kAlpha
};

// What a pixel of a row is moved by, one row after the other, so that the colours of a flat area do not form bands
const int32 kDither[2] = {-512, 256};

// The same for the two pixels of a pair of 16 bit pixels
const int32 kPairDither[2][2] = {{-512, 512}, {256, -768}};

int32 clampComponent(int32 value) {
	return CLIP<int32>(value, 0, 0xFFFF) >> 8;
}

uint32 sumOfSquares(int32 first, int32 second) {
	return SmpteWipes::compSquareRoot((uint64)((int64)first * first) + (uint64)((int64)second * second));
}

} // End of anonymous namespace

static void readStop(Version version, const byte *data, RampStop &stop) {
	uint16 *components[4] = {&stop.alpha, &stop.red, &stop.green, &stop.blue};
	for (int i = 0; i < 4; i++)
		*components[i] = version >= kVersion5_02 ? READ_BE_UINT16(data + 2 * i) : READ_LE_UINT16(data + 2 * i);

	stop.position = (int32)READ_BE_UINT32(data + 8);
}

uint readRampStops(Version version, const byte *data, uint32 size, Common::Array<RampStop> &stops) {
	stops.clear();

	uint first = 0;
	for (uint32 offset = 0; offset + 12 <= size; offset += 12) {
		RampStop stop;
		readStop(version, data + offset, stop);
		stops.push_back(stop);
	}

	return first;
}

CurveGradient::CurveGradient() : _version(kVersion4_12), _stops(nullptr), _stopCount(0), _first(0), _current(0), _kind(0), _row(-0x7FFFFFFF - 1), _column(0),
		_position(0), _step(0), _ditherPhase(0), _rowOrigin(0), _offsetX(0), _offsetY(0), _signX(0), _signY(0), _slope(0), _bias(0), _length(0), _tangent(0),
		_inverseTangent(0), _intercept(0), _scale(0), _distance(0), _centerX(0), _centerY(0) {
	for (int i = 0; i < 4; i++) {
		_bounds[i] = 0;
		_channel[i] = 0;
		_channelStep[i] = 0;
	}
}

int32 CurveGradient::stopComponent(uint stop, int channel) const {
	const RampStop &entry = _stops[stop];
	switch (channel) {
	case kRed:
		return entry.red;
	case kGreen:
		return entry.green;
	case kBlue:
		return entry.blue;
	default:
		return entry.alpha;
	}
}

void CurveGradient::setup(Version version, int32 kind, const Common::Array<RampStop> &stops, uint first, int32 value, int32 centerX, int32 centerY,
		const int32 bounds[4]) {
	_version = version;
	_stops = stops.data();
	_stopCount = stops.size();
	_first = first;
	_current = first;
	_kind = kind;
	_row = -0x7FFFFFFF - 1;
	_centerX = centerX;
	_centerY = centerY;
	for (int i = 0; i < 4; i++)
		_bounds[i] = bounds[i];

	float angle;
	if (kind != 0) {
		angle = (float)((double)value / 65536.0);
	} else {
		// The angle is kept away from what the arithmetic of the rows cannot make a gradient of, then turned around
		int32 clamped = value;
		if ((uint32)value < 0x8000u)
			clamped = 0x8000;

		if (clamped > -32768 && clamped <= 0)
			clamped = -32768;

		if (clamped < 11829248 && clamped > 11763712)
			clamped = 11763712;

		angle = (float)((double)(11796480 - clamped) / 65536.0);
	}

	if (kind == 1) {
		// Up to 4.1.2 the centre is taken from the box of the shape; later it is in the pixels of the picture
		if (_version >= kVersion4_12) {
			_centerX = add(_centerX, 1);
		} else {
			_centerX = add(_centerX, bounds[0] + 1);
			_centerY = add(_centerY, bounds[1]);
		}

		_scale = SmpteWipes::x2Fix((double)angle);
	} else if (kind == 0) {
		setupLinear(angle, _centerX, _centerY);
	}
}

// The line that a linear gradient goes along, as the numbers that the rows use: the angle is brought into the range of 0 to 90 degrees
// by turning the box over, and the gradient runs from the corner that the line passes first to the one it passes last
void CurveGradient::setupLinear(float angle, int32 centerX, int32 centerY) {
	const int32 height = (int16)(_bounds[3] - _bounds[1]);
	const int32 width = (int16)(_bounds[2] - _bounds[0]);
	int32 rightOffset = 0;
	int32 bottomOffset = 0;
	_signY = -1;
	_signX = -1;

	if (angle > 90.0f) {
		_signX = 1;
		angle = (float)(180.0 - (double)angle);
		bottomOffset = height;
	}

	if (angle < -90.0f) {
		_signX = 1;
		angle = (float)(-180.0 - (double)angle);
		bottomOffset = height;
	}

	if (angle < 0.0f) {
		_signY = 1;
		angle = -angle;
		rightOffset = width;
	}

	_offsetX = (int16)((int16)centerX + rightOffset);
	_offsetY = (int16)((int16)centerY + bottomOffset);

	if (angle <= 89.0f || angle >= 91.0f) {
		double scaled = (double)angle * (double)0.0055555557f;
		scaled = scaled * (double)3.1415f;
		_tangent = SmpteWipes::x2Fix(tan(scaled));
		if (_tangent < 2048)
			_tangent = 2048;

		_inverseTangent = fixedMultiply(-131072, _tangent);
	} else if (_version >= kVersion4_12) {
		// A vertical line has a tangent that depends on the width of the box
		_tangent = width ? (int32)((uint32)(16000 / width) << 16) : 6553600;
		_inverseTangent = fixedMultiply(-131072, _tangent);
	} else {
		_inverseTangent = -13107200;
		_tangent = 6553600;
	}

	const int32 heightFixed = (int32)((uint32)height << 16);
	const int32 widthFixed = (int32)((uint32)width << 16);
	const int32 halfWidth = fixedDivide(widthFixed, 0x20000);
	const int32 startY = sub(fixedDivide(heightFixed, 0x20000), fixedMultiply(halfWidth, _tangent));
	_intercept = startY;
	if (_tangent) {
		const int32 startX = fixedDivide(sub(startY, add(fixedMultiply(_tangent, widthFixed), heightFixed)), _inverseTangent);
		const int32 endX = add(startY, fixedMultiply(_tangent, startX));
		_slope = fixedDivide(startY, _inverseTangent);
		_bias = add(_intercept, fixedMultiply(_tangent, _slope));
		_length = (int32)sumOfSquares(sub(endX, _bias), sub(startX, _slope));
	} else {
		_slope = 0;
		_bias = 0;
		_length = heightFixed;
	}
}

// The colours of the stops that the position is between, as the part of the way that it is: from the first stop to the second one
// for each component, and the step that a pixel makes
void CurveGradient::beginRow(int32 row) {
	_current = _first;
	if (_kind == 0) {
		const int32 span = _stops[_first + 1].position - _stops[_first].position;
		for (int c = 0; c < 4; c++)
			_channel[c] = fixedDivide(stopComponent(_first + 1, c) - stopComponent(_first, c), span);

		if (_tangent) {
			const int32 width = (int16)(_bounds[2] - _bounds[0]);
			const int32 rowFromTop = sub(row, _bounds[1]);
			const int32 scaled = fixedMultiply(_tangent, (int32)((uint32)_offsetX << 16));
			const int32 shifted = (int32)((uint32)sub(_offsetY, rowFromTop * _signX) << 16);
			const int32 startX = fixedDivide(sub(_intercept, add(scaled, shifted)), _inverseTangent);
			const int32 startY = fixedMultiply(_tangent, startX);
			_position = (int32)sumOfSquares(sub(add(startY, _intercept), _bias), sub(startX, _slope));

			const int32 endX = fixedMultiply(_tangent, (int32)((uint32)sub(_offsetX, _signY * width) << 16));
			const int32 endDelta = fixedDivide(sub(_intercept, add(endX, shifted)), _inverseTangent);
			const int32 endY = fixedMultiply(_tangent, endDelta);
			const int32 endDistance = (int32)sumOfSquares(sub(add(endY, _intercept), _bias), sub(endDelta, _slope));

			_step = fixedDivide(sub(endDistance, _position), (int32)((uint32)width << 16));
			_position = fixedDivide(_position, _length);
			_step = fixedDivide(_step, _length);
		} else {
			_position = fixedDivide((int32)((uint32)sub(row, _bounds[1]) << 16), _length);
			_step = 0;
		}

		for (int c = 0; c < 4; c++)
			_channelStep[c] = fixedMultiply(_step, _channel[c]);

		const int32 scale = sub(_position, _stops[_first].position);
		for (int c = 0; c < 4; c++)
			_channel[c] = fixedMultiply(_channel[c], scale);
	} else if (_kind == 1) {
		const int32 dy = (int32)((uint32)sub(_centerY, row) << 16);
		const int32 dx = (int32)((uint32)sub(_centerX, _bounds[0]) << 16);
		_distance = (int32)sumOfSquares(dx, dy);
		_step = 0;
	}

	_row = row;
	_column = _bounds[0];
}

// Follow the position along the ramp: the stop that it is after, and whether that changed
bool CurveGradient::trackStop(int32 position) {
	bool changed = false;
	if (_stops[_current].position > position) {
		changed = true;
		for (;;) {
			if (_current == _first)
				break;

			_current--;
			if (position >= _stops[_current].position)
				break;
		}
	}

	if (_current + 2 < _stopCount && _stops[_current + 1].position < position) {
		changed = true;
		do {
			_current++;
		} while (_current + 2 < _stopCount && _stops[_current + 1].position < position);
	}

	return changed;
}

// Go one pixel along the row: the position along the ramp and the parts of the colour that the stop adds to it
void CurveGradient::advance() {
	if (_kind == 1)
		_position = fixedDivide(_scale - _distance, _scale);

	const bool changed = trackStop(_position);
	if (_kind == 1 || changed) {
		const int32 span = _stops[_current + 1].position - _stops[_current].position;
		for (int c = 0; c < 4; c++)
			_channel[c] = fixedDivide(stopComponent(_current + 1, c) - stopComponent(_current, c), span);

		if (_kind == 0) {
			for (int c = 0; c < 4; c++)
				_channelStep[c] = fixedMultiply(_step, _channel[c]);
		}

		const int32 scale = sub(_position, _stops[_current].position);
		for (int c = 0; c < 4; c++)
			_channel[c] = fixedMultiply(_channel[c], scale);
	}

	if (_kind != 0) {
		const int32 step = fixedDivide(add((int32)((uint32)sub(_column, _centerX) << 16), 0x8000), _distance);
		_step = step;
		_distance = add(_distance, step);
	} else {
		for (int c = 0; c < 4; c++)
			_channel[c] = add(_channel[c], _channelStep[c]);

		_position = CLIP<int32>(add(_position, _step), 0, 0x10000);
	}
}

void CurveGradient::beginSpan(int32 row, int32 column) {
	if (!_stops || _stopCount < _first + 2)
		return;

	if (row != _row)
		beginRow(row);

	_ditherPhase = (int32)(((uint32)(row + _rowOrigin) - 1u) & 1u);

	// The pixels before the span are made and thrown away, and the position along the row moves with them
	for (int32 before = column - _column; before > 0; before--) {
		_column = add(_column, 1);
		advance();
	}
}

// The pixel that comes after the one before it: the components as 8 bit numbers
void CurveGradient::nextComponents(int32 dither, int32 &red, int32 &green, int32 &blue, int32 &alpha) {
	advance();
	red = clampComponent(add(add(stopComponent(_current, kRed), _channel[kRed]), dither));
	blue = clampComponent(add(add(stopComponent(_current, kBlue), _channel[kBlue]), dither));
	green = clampComponent(add(add(stopComponent(_current, kGreen), _channel[kGreen]), dither));
	alpha = clampComponent(add(add(stopComponent(_current, kAlpha), _channel[kAlpha]), dither));
	_column = add(_column, 1);
}

uint32 CurveGradient::next() {
	if (!_stops || _stopCount < _first + 2)
		return 0;

	int32 red, green, blue, alpha;
	nextComponents(kDither[_ditherPhase], red, green, blue, alpha);
	return ((uint32)alpha << 24) | ((uint32)red << 16) | ((uint32)green << 8) | (uint32)blue;
}

uint32 CurveGradient::nextDithered(int32 dither) {
	if (!_stops || _stopCount < _first + 2)
		return 0;

	int32 red, green, blue, alpha;
	nextComponents(dither, red, green, blue, alpha);
	return ((uint32)alpha << 24) | ((uint32)red << 16) | ((uint32)green << 8) | (uint32)blue;
}

// The pixels of a pair are dithered by different numbers
uint32 CurveGradient::nextPair16() {
	if (!_stops || _stopCount < _first + 2)
		return 0;

	uint32 pair = 0;
	for (int i = 0; i < 2; i++) {
		int32 red, green, blue, alpha;
		nextComponents(kPairDither[_ditherPhase][i], red, green, blue, alpha);
		pair = (pair << 16) | (((uint32)red & 0xF8u) << 7) | (((uint32)green & 0xF8u) << 2) | ((uint32)blue >> 3);
	}

	return pair;
}

} // End of namespace QuickTimeModern
